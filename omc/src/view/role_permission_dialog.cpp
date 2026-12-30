/**
* @file
* @brief RolePermissionDialog 实现
* @author wuxw
*/

#include "view/role_permission_dialog.h"

#include <QCheckBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

RolePermissionDialog::RolePermissionDialog(const QString &roleName,
                                           const QList<OmcPermission> &permissions,
                                           const QList<int> &selectedIds, QWidget *parent)
    : QUDialog(parent)
    , m_permissions(permissions)
{
    setTitle(QStringLiteral("角色权限配置"));
    setCloseButtonEnabled(true);
    for (int id : selectedIds) {
        if (id > 0)
            m_checked.insert(id);
    }

    auto *content = new QWidget(contentWidget());
    content->setObjectName(QStringLiteral("permContent"));
    auto *contentColumn = new QVBoxLayout(content);
    contentColumn->setContentsMargins(0, 0, 0, 0);
    contentColumn->setSpacing(8);

    auto *summary = new QLabel(QStringLiteral("为角色「%1」勾选可用的功能权限").arg(roleName), content);
    summary->setObjectName(QStringLiteral("formSubtitle"));
    summary->setWordWrap(true);
    contentColumn->addWidget(summary);

    auto *searchRow = new QHBoxLayout;
    searchRow->setContentsMargins(0, 0, 0, 0);
    searchRow->setSpacing(8);
    m_searchEdit = new QLineEdit(content);
    m_searchEdit->setObjectName(QStringLiteral("permSearch"));
    m_searchEdit->setPlaceholderText(QStringLiteral("搜索权限项或分类…"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setFixedHeight(34);
    m_summaryLabel = new QLabel(content);
    m_summaryLabel->setObjectName(QStringLiteral("statusLabel"));
    searchRow->addWidget(m_searchEdit, 1);
    searchRow->addWidget(m_summaryLabel);
    contentColumn->addLayout(searchRow);

    m_scroll = new QScrollArea(content);
    m_scroll->setObjectName(QStringLiteral("permScroll"));
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setFixedHeight(288);

    m_listWidget = new QWidget(m_scroll);
    m_listLayout = new QVBoxLayout(m_listWidget);
    m_listLayout->setContentsMargins(8, 8, 8, 8);
    m_listLayout->setSpacing(8);
    m_listLayout->addStretch(1);
    m_scroll->setWidget(m_listWidget);
    contentColumn->addWidget(m_scroll);

    contentLayout()->addWidget(content);

    rebuildGroups();
    updateSummary();

    connect(m_searchEdit, &QLineEdit::textChanged, this, [this](const QString &) {
        rebuildGroups();
    });

    auto *cancelButton = createButton(QStringLiteral("取消"), false, this);
    auto *saveButton = createButton(QStringLiteral("保存权限"), true, this);
    addButton(cancelButton, false);
    addButton(saveButton, true);
    connect(cancelButton, &QAbstractButton::clicked, this, &QDialog::reject);
    connect(saveButton, &QAbstractButton::clicked, this, &QDialog::accept);
}

QList<int> RolePermissionDialog::parseIds(const QString &text)
{
    QList<int> ids;
    const QStringList parts = text.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        bool ok = false;
        const int id = part.trimmed().toInt(&ok);
        if (ok && id > 0 && !ids.contains(id))
            ids.append(id);
    }
    return ids;
}

QString RolePermissionDialog::joinIds(const QList<int> &ids)
{
    QList<int> sorted = ids;
    std::sort(sorted.begin(), sorted.end());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
    QStringList parts;
    for (int id : sorted)
        parts.append(QString::number(id));
    return parts.join(QLatin1Char(','));
}

QList<int> RolePermissionDialog::selectedIds() const
{
    QList<int> ids;
    for (const OmcPermission &permission : m_permissions) {
        if (m_checked.contains(permission.permissionId))
            ids.append(permission.permissionId);
    }
    return ids;
}

void RolePermissionDialog::toggleCategory(const QString &category, bool checked)
{
    for (const OmcPermission &permission : m_permissions) {
        if (permission.category != category)
            continue;
        if (checked)
            m_checked.insert(permission.permissionId);
        else
            m_checked.remove(permission.permissionId);
    }
    rebuildGroups();
    updateSummary();
}

void RolePermissionDialog::rebuildGroups()
{
    while (QLayoutItem *item = m_listLayout->takeAt(0)) {
        if (QWidget *widget = item->widget())
            widget->deleteLater();
        delete item;
    }

    const QString keyword = m_searchEdit ? m_searchEdit->text().trimmed() : QString();
    QStringList categories;
    for (const OmcPermission &permission : m_permissions) {
        if (!categories.contains(permission.category))
            categories.append(permission.category);
    }

    int visibleCount = 0;
    for (const QString &category : categories) {
        QList<OmcPermission> items;
        for (const OmcPermission &permission : m_permissions) {
            if (permission.category != category)
                continue;
            if (!keyword.isEmpty() && !permission.name.contains(keyword, Qt::CaseInsensitive)
                && !category.contains(keyword, Qt::CaseInsensitive)) {
                continue;
            }
            items.append(permission);
        }
        if (items.isEmpty())
            continue;

        auto *group = new QFrame(m_listWidget);
        group->setObjectName(QStringLiteral("permGroup"));
        group->setAttribute(Qt::WA_StyledBackground, true);
        auto *groupLayout = new QVBoxLayout(group);
        groupLayout->setContentsMargins(10, 8, 10, 10);
        groupLayout->setSpacing(6);

        auto *header = new QHBoxLayout;
        header->setContentsMargins(0, 0, 0, 0);
        header->setSpacing(6);
        auto *title = new QLabel(category, group);
        title->setObjectName(QStringLiteral("permGroupTitle"));
        auto *selectAll = new QPushButton(QStringLiteral("全选"), group);
        selectAll->setObjectName(QStringLiteral("permLink"));
        selectAll->setCursor(Qt::PointingHandCursor);
        selectAll->setFlat(true);
        auto *clearAll = new QPushButton(QStringLiteral("清空"), group);
        clearAll->setObjectName(QStringLiteral("permLink"));
        clearAll->setCursor(Qt::PointingHandCursor);
        clearAll->setFlat(true);
        header->addWidget(title);
        header->addStretch(1);
        header->addWidget(selectAll);
        header->addWidget(clearAll);
        groupLayout->addLayout(header);

        // 单列纵向排布：权限项名称较长（如「盘前根据条件自动撤单权限(华鑫资管)」），
        // 两列会在 352px 内容宽度内被截断
        auto *grid = new QGridLayout;
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setHorizontalSpacing(12);
        grid->setVerticalSpacing(6);
        int index = 0;
        for (const OmcPermission &permission : items) {
            auto *check = new QCheckBox(permission.name, group);
            check->setObjectName(QStringLiteral("permItem"));
            check->setChecked(m_checked.contains(permission.permissionId));
            check->setCursor(Qt::PointingHandCursor);
            const int permissionId = permission.permissionId;
            connect(check, &QCheckBox::toggled, this, [this, permissionId](bool on) {
                if (on)
                    m_checked.insert(permissionId);
                else
                    m_checked.remove(permissionId);
                updateSummary();
            });
            grid->addWidget(check, index, 0);
            ++index;
            ++visibleCount;
        }
        grid->setColumnStretch(0, 1);
        groupLayout->addLayout(grid);
        m_listLayout->addWidget(group);

        connect(selectAll, &QPushButton::clicked, this, [this, category]() {
            toggleCategory(category, true);
        });
        connect(clearAll, &QPushButton::clicked, this, [this, category]() {
            toggleCategory(category, false);
        });
    }

    if (visibleCount == 0) {
        auto *empty = new QLabel(QStringLiteral("未找到匹配的权限项"), m_listWidget);
        empty->setObjectName(QStringLiteral("emptyHint"));
        empty->setAlignment(Qt::AlignCenter);
        m_listLayout->addWidget(empty);
    }
    m_listLayout->addStretch(1);
}

void RolePermissionDialog::updateSummary()
{
    if (m_summaryLabel) {
        m_summaryLabel->setText(QStringLiteral("已选 %1 / %2").arg(m_checked.size()).arg(m_permissions.size()));
    }
}
