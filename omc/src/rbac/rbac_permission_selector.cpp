/**
* @file
* @brief RbacPermissionSelector 实现
* @author wuxw
*/

#include "rbac/rbac_permission_selector.h"

#include "qu_notice_dialog.h"

#include <QCheckBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

RbacPermissionSelector::RbacPermissionSelector(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("permContent"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(8);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setObjectName(QStringLiteral("permSearch"));
    m_searchEdit->setPlaceholderText(QStringLiteral("搜索权限项或分类…"));
    m_searchEdit->setClearButtonEnabled(true);
    root->addWidget(m_searchEdit);

    auto *metaRow = new QHBoxLayout;
    metaRow->setContentsMargins(0, 0, 0, 0);
    metaRow->setSpacing(8);
    m_onlySelectedCheck = new QCheckBox(QStringLiteral("仅看已选"), this);
    m_onlySelectedCheck->setObjectName(QStringLiteral("permOnlySelected"));
    m_onlySelectedCheck->setCursor(Qt::PointingHandCursor);

    m_summaryLabel = new QLabel(this);
    m_summaryLabel->setObjectName(QStringLiteral("statusLabel"));

    metaRow->addWidget(m_onlySelectedCheck);
    metaRow->addStretch(1);
    metaRow->addWidget(m_summaryLabel);
    root->addLayout(metaRow);

    m_scroll = new QScrollArea(this);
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
    root->addWidget(m_scroll);

    connect(m_searchEdit, &QLineEdit::textChanged, this, [this](const QString &) {
        rebuildGroups();
    });
    connect(m_onlySelectedCheck, &QCheckBox::toggled, this, [this](bool) {
        rebuildGroups();
    });
}

void RbacPermissionSelector::setPermissions(const QList<OmcPermission> &permissions)
{
    m_permissions.clear();
    QSet<int> seen;
    for (const OmcPermission &item : permissions) {
        if (item.permissionId > 0 && item.state != 0 && !seen.contains(item.permissionId)) {
            seen.insert(item.permissionId);
            m_permissions.append(item);
        }
    }
    QSet<int> valid = seen;
    for (int id : m_checked) {
        if (!valid.contains(id))
            m_checked.remove(id);
    }
    rebuildGroups();
    updateSummary();
}

void RbacPermissionSelector::setCheckedIds(const QList<int> &ids)
{
    m_checked = QSet<int>(ids.begin(), ids.end());
    rebuildGroups();
    updateSummary();
}

QList<int> RbacPermissionSelector::selectedIds() const
{
    return Rbac::normalizeIds(QList<int>(m_checked.begin(), m_checked.end()));
}

void RbacPermissionSelector::setOnlySelectedVisible(bool visible)
{
    m_onlySelectedCheck->setChecked(visible);
}

bool RbacPermissionSelector::onlySelectedVisible() const
{
    return m_onlySelectedCheck->isChecked();
}

Rbac::ChangeSet RbacPermissionSelector::changeFrom(const QList<int> &baselineIds) const
{
    return Rbac::diff(baselineIds, selectedIds());
}

QString RbacPermissionSelector::changeSummary(const QList<int> &baselineIds) const
{
    return changeFrom(baselineIds).summary(m_permissions);
}

bool RbacPermissionSelector::confirmHighRisk(const OmcPermission &permission)
{
    if (!m_confirmationsEnabled || !Rbac::isHighRiskPermission(permission.permissionId, permission.name))
        return true;
    return QUNoticeDialog::confirm(
        this, QStringLiteral("授予高危权限"),
        QStringLiteral("「%1」属于高危权限，持有该角色的用户将获得相应操作能力。确定授予吗？")
            .arg(permission.name),
        QStringLiteral("确认授予"), QStringLiteral("取消"));
}

void RbacPermissionSelector::toggleCategory(const QString &category, bool checked)
{
    QList<OmcPermission> riskItems;
    for (const OmcPermission &item : m_permissions) {
        if (item.category != category)
            continue;
        if (checked && !m_checked.contains(item.permissionId)
            && Rbac::isHighRiskPermission(item.permissionId, item.name)) {
            riskItems.append(item);
        }
    }
    if (checked && !riskItems.isEmpty() && m_confirmationsEnabled) {
        QStringList names;
        for (const OmcPermission &item : riskItems)
            names.append(item.name);
        if (!QUNoticeDialog::confirm(
                this, QStringLiteral("授予高危权限"),
                QStringLiteral("本分类包含高危权限：%1。全选将一并授予这些能力，确定继续吗？")
                    .arg(names.join(QStringLiteral("、"))),
                QStringLiteral("确认全选"), QStringLiteral("取消"))) {
            return;
        }
    }
    for (const OmcPermission &item : m_permissions) {
        if (item.category != category)
            continue;
        if (checked)
            m_checked.insert(item.permissionId);
        else
            m_checked.remove(item.permissionId);
    }
    rebuildGroups();
    updateSummary();
    emit changed();
}

void RbacPermissionSelector::rebuildGroups()
{
    while (QLayoutItem *item = m_listLayout->takeAt(0)) {
        if (QWidget *widget = item->widget())
            widget->deleteLater();
        delete item;
    }

    const QString keyword = m_searchEdit ? m_searchEdit->text().trimmed() : QString();
    const bool onlySelected = m_onlySelectedCheck && m_onlySelectedCheck->isChecked();
    QStringList categories;
    for (const OmcPermission &item : m_permissions) {
        if (!categories.contains(item.category))
            categories.append(item.category);
    }

    int visibleCount = 0;
    for (const QString &category : categories) {
        QList<OmcPermission> items;
        for (const OmcPermission &item : m_permissions) {
            if (item.category != category)
                continue;
            if (onlySelected && !m_checked.contains(item.permissionId))
                continue;
            if (!keyword.isEmpty() && !item.name.contains(keyword, Qt::CaseInsensitive)
                && !category.contains(keyword, Qt::CaseInsensitive)
                && !item.info.contains(keyword, Qt::CaseInsensitive)) {
                continue;
            }
            items.append(item);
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

        // 单列纵向排布：权限项名称较长（如「盘前根据条件自动撤单权限(华鑫资管)」）避免截断
        auto *grid = new QGridLayout;
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setHorizontalSpacing(10);
        grid->setVerticalSpacing(6);
        int index = 0;
        for (const OmcPermission &item : items) {
            auto *row = new QWidget(group);
            row->setObjectName(QStringLiteral("permRow"));
            auto *rowLayout = new QHBoxLayout(row);
            rowLayout->setContentsMargins(0, 0, 0, 0);
            rowLayout->setSpacing(6);
            auto *check = new QCheckBox(item.name, row);
            check->setObjectName(QStringLiteral("permItem"));
            check->setChecked(m_checked.contains(item.permissionId));
            check->setCursor(Qt::PointingHandCursor);
            check->setToolTip(item.info.isEmpty() ? item.name : item.info);
            rowLayout->addWidget(check, 1);
            if (Rbac::isHighRiskPermission(item.permissionId, item.name)) {
                auto *riskTag = new QLabel(QStringLiteral("高危"), row);
                riskTag->setObjectName(QStringLiteral("permRiskTag"));
                riskTag->setToolTip(QStringLiteral("授予或回收该项需二次确认"));
                rowLayout->addWidget(riskTag);
            }
            grid->addWidget(row, index, 0);
            ++index;
            ++visibleCount;

            const int permissionId = item.permissionId;
            OmcPermission copy = item;
            connect(check, &QCheckBox::toggled, this, [this, copy, permissionId](bool on) {
                if (on && !confirmHighRisk(copy)) {
                    m_checked.remove(permissionId);
                    rebuildGroups();
                    updateSummary();
                    return;
                }
                if (on)
                    m_checked.insert(permissionId);
                else
                    m_checked.remove(permissionId);
                updateSummary();
                emit changed();
            });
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

void RbacPermissionSelector::updateSummary()
{
    if (m_summaryLabel)
        m_summaryLabel->setText(QStringLiteral("已选 %1 / %2").arg(m_checked.size()).arg(m_permissions.size()));
}
