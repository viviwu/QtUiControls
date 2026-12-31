/**
* @file
* @brief RbacUserRoleEditor 实现
* @author wuxw
*/

#include "rbac/rbac_user_role_editor.h"

#include "app/omc_store.h"
#include "qu_notice_dialog.h"
#include "rbac/rbac_change_preview.h"

#include <QCheckBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <algorithm>

RbacUserRoleEditor::RbacUserRoleEditor(const OmcModuleDef *userModule,
                                       const OmcApiActionDef &rolesAction,
                                       const OmcConfig *config, OmcStore *store,
                                       const QJsonObject &userRecord, QWidget *parent)
    : QUDialog(parent)
    , m_userModule(userModule)
    , m_rolesAction(rolesAction)
    , m_store(store)
    , m_service(config, store)
    , m_userRecord(userRecord)
{
    m_userId = userRecord.value(QStringLiteral("id")).toVariant().toLongLong();
    const QString userLabel = userModule ? userModule->schema.displayValue(userRecord)
                                         : QString::number(m_userId);
    setTitle(QStringLiteral("用户角色授权"));
    setCloseButtonEnabled(true);

    auto *content = new QWidget(contentWidget());
    content->setObjectName(QStringLiteral("permContent"));
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    const QString roleCategory = rolesAction.roleModule == QLatin1String("tradeuser_role")
        ? QStringLiteral("交易员角色（仅交易类权限，只能登录交易客户端）")
        : QStringLiteral("管理员角色（仅管理类权限，只能登录 OMC）");
    auto *subtitle = new QLabel(
        QStringLiteral("为「%1」授予角色。按用户类型严格隔离：仅可勾选%2。").arg(userLabel, roleCategory),
        content);
    subtitle->setObjectName(QStringLiteral("formSubtitle"));
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    m_searchEdit = new QLineEdit(content);
    m_searchEdit->setObjectName(QStringLiteral("permSearch"));
    m_searchEdit->setPlaceholderText(QStringLiteral("搜索角色名称或描述…"));
    m_searchEdit->setClearButtonEnabled(true);
    layout->addWidget(m_searchEdit);

    auto *metaRow = new QHBoxLayout;
    metaRow->setContentsMargins(0, 0, 0, 0);
    metaRow->setSpacing(8);
    m_onlySelectedCheck = new QCheckBox(QStringLiteral("仅看已选"), content);
    m_onlySelectedCheck->setObjectName(QStringLiteral("permOnlySelected"));
    m_onlySelectedCheck->setCursor(Qt::PointingHandCursor);
    m_summaryLabel = new QLabel(content);
    m_summaryLabel->setObjectName(QStringLiteral("statusLabel"));
    metaRow->addWidget(m_onlySelectedCheck);
    metaRow->addStretch(1);
    metaRow->addWidget(m_summaryLabel);
    layout->addLayout(metaRow);

    m_scroll = new QScrollArea(content);
    m_scroll->setObjectName(QStringLiteral("permScroll"));
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setFixedHeight(260);
    m_listWidget = new QWidget(m_scroll);
    m_listLayout = new QVBoxLayout(m_listWidget);
    m_listLayout->setContentsMargins(8, 8, 8, 8);
    m_listLayout->setSpacing(8);
    m_listLayout->addStretch(1);
    m_scroll->setWidget(m_listWidget);
    layout->addWidget(m_scroll);

    m_preview = new RbacChangePreview(content);
    m_preview->setTitle(QStringLiteral("授权变更预览"));
    m_preview->setNotice(QStringLiteral("停用角色不可新授予；清空全部角色可能导致用户失去操作权限。"));
    layout->addWidget(m_preview);

    m_errorLabel = new QLabel(content);
    m_errorLabel->setObjectName(QStringLiteral("dialogError"));
    m_errorLabel->setWordWrap(true);
    m_errorLabel->hide();
    layout->addWidget(m_errorLabel);

    contentLayout()->addWidget(content);

    auto *cancelButton = createButton(QStringLiteral("取消"), false, this);
    m_saveButton = createButton(QStringLiteral("保存角色授权"), true, this);
    addButton(cancelButton, false);
    addButton(m_saveButton, true);
    connect(cancelButton, &QAbstractButton::clicked, this, &QDialog::reject);
    connect(m_saveButton, &QAbstractButton::clicked, this, [this]() { save(); });

    connect(m_searchEdit, &QLineEdit::textChanged, this, [this](const QString &) { rebuildRoles(); });
    connect(m_onlySelectedCheck, &QCheckBox::toggled, this, [this](bool) { rebuildRoles(); });

    // 安全边界：用户类别与候选角色类别必须一致；当前绑定读取失败时禁止保存
    QString categoryError;
    if (!m_service.validateCategoryPair(userModule ? userModule->key : QString(),
                                        rolesAction.roleModule, &categoryError)) {
        m_fatalError = categoryError;
    }
    QString loadError;
    m_roles = m_service.candidateRoles(rolesAction.roleModule, &loadError);
    if (!loadError.isEmpty())
        m_fatalError = QStringLiteral("读取候选角色失败（%1），请稍后重试").arg(loadError);
    else if (m_roles.isEmpty())
        m_fatalError = QStringLiteral("未读取到可授权的%1，请先在对应角色模块中建立角色").arg(roleCategory);

    QString bindError;
    m_baselineIds = m_service.boundRoleIds(userModule ? userModule->key : QString(),
                                           rolesAction, m_userId, userRecord, &bindError);
    if (!bindError.isEmpty()) {
        const QString detail = QStringLiteral("读取用户当前角色失败（%1）；为避免误清空授权，本次不允许保存。")
                                   .arg(bindError);
        m_fatalError = m_fatalError.isEmpty() ? detail : m_fatalError + QStringLiteral("；") + detail;
    }
    if (!m_fatalError.isEmpty())
        showError(m_fatalError);

    for (int id : m_baselineIds)
        m_checked.insert(id);
    rebuildRoles();
    refreshPreview();
    updateSaveState();
}

QList<int> RbacUserRoleEditor::selectedRoleIds() const
{
    QList<qint64> ids(m_checked.begin(), m_checked.end());
    QList<int> result;
    for (qint64 id : ids) {
        if (id > 0)
            result.append(static_cast<int>(id));
    }
    std::sort(result.begin(), result.end());
    return result;
}

void RbacUserRoleEditor::showError(const QString &message)
{
    m_lastError = message;
    if (m_errorLabel) {
        m_errorLabel->setText(message);
        m_errorLabel->show();
    }
}

bool RbacUserRoleEditor::confirmHighRiskRole(const Rbac::RoleOption &option)
{
    if (!m_confirmationsEnabled || !Rbac::isHighRiskRole(option.name))
        return true;
    return QUNoticeDialog::confirm(
        this, QStringLiteral("授予高权限角色"),
        QStringLiteral("「%1」属于高权限角色，授予后该用户将获得该角色下的全部功能权限。确定授予吗？")
            .arg(option.name),
        QStringLiteral("确认授予"), QStringLiteral("取消"));
}

void RbacUserRoleEditor::rebuildRoles()
{
    while (QLayoutItem *item = m_listLayout->takeAt(0)) {
        if (QWidget *widget = item->widget())
            widget->deleteLater();
        delete item;
    }

    const QString keyword = m_searchEdit ? m_searchEdit->text().trimmed() : QString();
    const bool onlySelected = m_onlySelectedCheck && m_onlySelectedCheck->isChecked();

    auto *group = new QFrame(m_listWidget);
    group->setObjectName(QStringLiteral("permGroup"));
    group->setAttribute(Qt::WA_StyledBackground, true);
    auto *groupLayout = new QVBoxLayout(group);
    groupLayout->setContentsMargins(10, 8, 10, 10);
    groupLayout->setSpacing(6);

    auto *title = new QLabel(QStringLiteral("可授权角色（按用户类型隔离）"), group);
    title->setObjectName(QStringLiteral("permGroupTitle"));
    groupLayout->addWidget(title);

    auto *grid = new QGridLayout;
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(6);
    int index = 0;
    for (const Rbac::RoleOption &option : m_roles) {
        if (onlySelected && !m_checked.contains(option.id))
            continue;
        if (!keyword.isEmpty() && !option.name.contains(keyword, Qt::CaseInsensitive)
            && !option.info.contains(keyword, Qt::CaseInsensitive)) {
            continue;
        }
        const bool disabled = option.state == 0;
        const bool alreadyBound = m_baselineIds.contains(static_cast<int>(option.id));

        auto *row = new QWidget(group);
        row->setObjectName(QStringLiteral("permRow"));
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        rowLayout->setSpacing(6);
        auto *check = new QCheckBox(option.name, row);
        check->setObjectName(QStringLiteral("permItem"));
        check->setChecked(m_checked.contains(option.id));
        check->setEnabled(disabled ? alreadyBound : true);
        check->setCursor(disabled ? Qt::ForbiddenCursor : Qt::PointingHandCursor);
        const QString permSummary = option.permissionIds.isEmpty()
            ? QString()
            : QStringLiteral(" · %1 项权限").arg(Rbac::parseIds(option.permissionIds).size());
        check->setToolTip(option.info.isEmpty() ? option.name : option.info + permSummary);
        rowLayout->addWidget(check, 1);

        if (disabled) {
            auto *tag = new QLabel(QStringLiteral("停用"), row);
            tag->setObjectName(QStringLiteral("permRiskTag"));
            rowLayout->addWidget(tag);
        } else if (Rbac::isHighRiskRole(option.name)) {
            auto *tag = new QLabel(QStringLiteral("高危"), row);
            tag->setObjectName(QStringLiteral("permRiskTag"));
            tag->setToolTip(QStringLiteral("授予时需二次确认"));
            rowLayout->addWidget(tag);
        }
        grid->addWidget(row, index, 0);
        ++index;

        const qint64 roleId = option.id;
        Rbac::RoleOption copy = option;
        connect(check, &QCheckBox::toggled, this, [this, copy, roleId](bool on) {
            if (on && !confirmHighRiskRole(copy)) {
                m_checked.remove(roleId);
                rebuildRoles();
                updateSummary();
                refreshPreview();
                updateSaveState();
                return;
            }
            if (on)
                m_checked.insert(roleId);
            else
                m_checked.remove(roleId);
            m_dirty = true;
            updateSummary();
            refreshPreview();
            updateSaveState();
        });
    }
    grid->setColumnStretch(0, 1);
    groupLayout->addLayout(grid);

    if (index == 0) {
        auto *empty = new QLabel(QStringLiteral("未找到匹配的角色"), group);
        empty->setObjectName(QStringLiteral("emptyHint"));
        empty->setAlignment(Qt::AlignCenter);
        groupLayout->addWidget(empty);
    }
    m_listLayout->addWidget(group);
    m_listLayout->addStretch(1);
    updateSummary();
}

void RbacUserRoleEditor::updateSummary()
{
    if (m_summaryLabel) {
        int enabledCount = 0;
        for (const Rbac::RoleOption &option : m_roles) {
            if (option.state != 0 || m_baselineIds.contains(static_cast<int>(option.id)))
                ++enabledCount;
        }
        m_summaryLabel->setText(QStringLiteral("已选 %1 / %2").arg(m_checked.size()).arg(enabledCount));
    }
}

void RbacUserRoleEditor::refreshPreview()
{
    if (!m_preview)
        return;
    const QList<int> after = selectedRoleIds();
    const Rbac::ChangeSet change = Rbac::diff(m_baselineIds, after);
    auto nameOf = [this](int id) {
        for (const Rbac::RoleOption &option : m_roles) {
            if (option.id == id)
                return option.name;
        }
        return QString::number(id);
    };
    QStringList addedNames, removedNames, riskNames;
    for (int id : change.added) {
        addedNames.append(nameOf(id));
        if (Rbac::isHighRiskRole(nameOf(id)))
            riskNames.append(nameOf(id));
    }
    for (int id : change.removed)
        removedNames.append(nameOf(id));
    m_preview->setChange(addedNames, removedNames, QStringLiteral("个角色"),
                         riskNames.join(QStringLiteral("、")));
}

void RbacUserRoleEditor::updateSaveState()
{
    if (!m_saveButton)
        return;
    m_saveButton->setEnabled(m_fatalError.isEmpty() && m_dirty);
}

bool RbacUserRoleEditor::save()
{
    if (!m_userModule || !m_store || !m_fatalError.isEmpty())
        return false;
    const QList<int> selected = selectedRoleIds();
    const Rbac::ChangeSet change = Rbac::diff(m_baselineIds, selected);
    if (change.empty())
        return false;

    auto nameOf = [this](int id) {
        for (const Rbac::RoleOption &option : m_roles) {
            if (option.id == id)
                return option.name;
        }
        return QString::number(id);
    };
    QStringList riskNames;
    for (int id : change.added) {
        if (Rbac::isHighRiskRole(nameOf(id)))
            riskNames.append(nameOf(id));
    }
    if (!riskNames.isEmpty() && m_confirmationsEnabled) {
        if (!QUNoticeDialog::confirm(
                this, QStringLiteral("高危角色授权确认"),
                QStringLiteral("本次将授予高权限角色：%1。保存后该用户立即获得对应权限，确定继续吗？")
                    .arg(riskNames.join(QStringLiteral("、"))),
                QStringLiteral("确认授权"), QStringLiteral("返回修改"))) {
            return false;
        }
    }
    if (selected.isEmpty() && !m_baselineIds.isEmpty()) {
        if (!QUNoticeDialog::confirm(
                this, QStringLiteral("清空用户角色"),
                QStringLiteral("保存后该用户将不绑定任何角色，可能失去全部功能权限。确定继续吗？"),
                QStringLiteral("确认清空"), QStringLiteral("返回修改"))) {
            return false;
        }
    }

    QString error;
    if (!m_service.saveUserRoles(m_userModule->key, m_rolesAction, m_userRecord, selected, &error)) {
        showError(QStringLiteral("保存角色授权失败：%1").arg(error));
        if (m_confirmationsEnabled)
            QUNoticeDialog::alert(this, QStringLiteral("授权失败"), m_lastError,
                                  QStringLiteral("知道了"));
        return false;
    }
    accept();
    return true;
}
