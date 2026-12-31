/**
* @file
* @brief RbacRoleEditor 实现
* @author wuxw
*/

#include "rbac/rbac_role_editor.h"

#include "app/omc_store.h"
#include "net/omc_remote_repository.h"
#include "qu_notice_dialog.h"
#include "rbac/rbac_change_preview.h"
#include "rbac/rbac_permission_selector.h"
#include "storage/record_repository.h"
#include "view/record_form_widget.h"
#include "viewmodel/record_view_model.h"

#include <QAbstractButton>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

RbacRoleEditor::RbacRoleEditor(const OmcModuleDef *roleModule, const OmcConfig *config,
                               OmcStore *store, Mode mode, const QJsonObject &record,
                               QWidget *parent)
    : QUDialog(parent)
    , m_roleModule(roleModule)
    , m_store(store)
    , m_service(config, store)
    , m_mode(mode)
    , m_record(record)
{
    setTitle(m_mode == Mode::Create
                 ? QStringLiteral("新建%1").arg(roleModule ? roleModule->schema.titleOrName() : QStringLiteral("角色"))
                 : QStringLiteral("编辑%1").arg(roleModule ? roleModule->schema.titleOrName() : QStringLiteral("角色")));
    setCloseButtonEnabled(true);

    m_roleId = record.value(QStringLiteral("id")).toVariant().toLongLong();

    auto *content = new QWidget(contentWidget());
    content->setObjectName(QStringLiteral("permContent"));
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    const QString categoryNote = Rbac::allowedPermissionCategory(
        roleModule ? roleModule->rbacCategory : QString());
    auto *subtitle = new QLabel(
        (m_mode == Mode::Create
             ? QStringLiteral("填写角色信息并勾选「%1」，保存后一次性生效。")
             : QStringLiteral("修改角色信息与「%1」，保存后同步生效；高危权限需二次确认。"))
            .arg(categoryNote),
        content);
    subtitle->setObjectName(QStringLiteral("formSubtitle"));
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    // 角色基础字段：直接复用配置 Schema 的表单字段与校验规则
    RecordSchema formSchema = roleModule ? roleModule->schema : RecordSchema();
    formSchema.fields = formSchema.formFields(m_mode == Mode::Create);
    m_form = new RecordFormWidget(content);
    m_form->setObjectName(QStringLiteral("recordFormWidget"));
    m_form->setSchema(formSchema);
    if (m_mode == Mode::Create)
        m_form->resetToDefaults();
    else
        m_form->setValues(record);
    layout->addWidget(m_form);

    QString permError;
    bool fromServer = false;
    m_permissions = m_service.permissions(roleModule ? roleModule->key : QString(),
                                          &permError, &fromServer);
    if (m_mode == Mode::Edit && m_roleId > 0) {
        QString readError;
        m_baselineIds = m_service.rolePermissionIds(roleModule ? roleModule->key : QString(),
                                                    m_roleId, record, &readError);
        if (!readError.isEmpty()) {
            permError = permError.isEmpty()
                ? QStringLiteral("读取角色权限失败（%1），请核对后再保存").arg(readError)
                : permError + QStringLiteral("；读取角色权限失败（%1）").arg(readError);
        }
    }
    if (!permError.isEmpty()) {
        auto *warn = new QLabel(permError, content);
        warn->setObjectName(QStringLiteral("dialogError"));
        warn->setWordWrap(true);
        layout->addWidget(warn);
    }

    m_selector = new RbacPermissionSelector(content);
    m_selector->setPermissions(m_permissions);
    m_selector->setCheckedIds(m_baselineIds);
    m_selector->setConfirmationsEnabled(m_confirmationsEnabled);
    layout->addWidget(m_selector);

    m_preview = new RbacChangePreview(content);
    m_preview->setTitle(m_mode == Mode::Create ? QStringLiteral("本次授权预览")
                                               : QStringLiteral("变更影响预览"));
    if (m_mode == Mode::Edit)
        m_preview->setNotice(QStringLiteral("删除角色不会自动回收已授权用户的角色绑定，请先改配相关用户。"));
    layout->addWidget(m_preview);

    m_errorLabel = new QLabel(content);
    m_errorLabel->setObjectName(QStringLiteral("dialogError"));
    m_errorLabel->setWordWrap(true);
    m_errorLabel->hide();
    layout->addWidget(m_errorLabel);

    contentLayout()->addWidget(content);

    auto *cancelButton = createButton(QStringLiteral("取消"), false, this);
    m_saveButton = createButton(m_mode == Mode::Create ? QStringLiteral("保存角色与权限")
                                                       : QStringLiteral("保存修改"), true, this);
    addButton(cancelButton, false);
    addButton(m_saveButton, true);
    connect(cancelButton, &QAbstractButton::clicked, this, &QDialog::reject);
    connect(m_saveButton, &QAbstractButton::clicked, this, [this]() { save(); });

    connect(m_form, &RecordFormWidget::valueChanged, this, [this](const QString &) {
        m_dirty = true;
        updateSaveState();
    });
    connect(m_selector, &RbacPermissionSelector::changed, this, [this]() {
        m_dirty = true;
        refreshPreview();
        updateSaveState();
    });

    refreshPreview();
    updateSaveState();
}

void RbacRoleEditor::setConfirmationsEnabled(bool enabled)
{
    m_confirmationsEnabled = enabled;
    if (m_selector)
        m_selector->setConfirmationsEnabled(enabled);
}

QJsonObject RbacRoleEditor::formValues() const
{
    return m_form ? m_form->values() : QJsonObject();
}

QList<int> RbacRoleEditor::selectedPermissionIds() const
{
    return m_selector ? m_selector->selectedIds() : QList<int>();
}

void RbacRoleEditor::refreshPreview()
{
    if (!m_preview || !m_selector)
        return;
    const Rbac::ChangeSet change = m_selector->changeFrom(m_baselineIds);
    m_preview->setChange(Rbac::namesByIds(m_permissions, change.added),
                         Rbac::namesByIds(m_permissions, change.removed),
                         QStringLiteral("项权限"), change.highRiskNames(m_permissions).join(QStringLiteral("、")));
}

void RbacRoleEditor::updateSaveState()
{
    if (!m_saveButton)
        return;
    m_saveButton->setEnabled(m_mode == Mode::Create || m_dirty);
}

void RbacRoleEditor::showError(const QString &message)
{
    m_lastError = message;
    if (m_errorLabel) {
        m_errorLabel->setText(message);
        m_errorLabel->show();
    }
}

void RbacRoleEditor::clearError()
{
    m_lastError.clear();
    if (m_errorLabel)
        m_errorLabel->hide();
}

bool RbacRoleEditor::save()
{
    if (!m_roleModule || !m_store || !m_form || !m_selector)
        return false;
    clearError();

    if (!m_form->validate()) {
        showError(QStringLiteral("请检查角色信息中的必填项与格式错误（字段：%1）")
                      .arg(m_form->firstInvalidFieldKey()));
        return false;
    }

    const QList<int> selected = selectedPermissionIds();
    const Rbac::ChangeSet change = m_selector->changeFrom(m_baselineIds);
    if (!Rbac::confirmHighRiskChange(this, change, m_permissions, m_confirmationsEnabled))
        return false;
    if (m_mode == Mode::Edit && selected.isEmpty()
        && !Rbac::parseIds(m_record.value(QStringLiteral("permission_ids")).toString()).isEmpty()) {
        if (!QUNoticeDialog::confirm(
                this, QStringLiteral("清空角色权限"),
                QStringLiteral("保存后该角色将不拥有任何功能权限，已绑定用户可能失去相关操作能力。确定继续吗？"),
                QStringLiteral("确认清空"), QStringLiteral("返回修改"))) {
            return false;
        }
    }

    RecordRepository *repo = m_store->repository(m_roleModule->key);
    if (!repo) {
        showError(QStringLiteral("角色仓储不可用：%1").arg(m_store->lastError()));
        return false;
    }

    QJsonObject values = formValues();
    const bool online = m_service.isOnline();
    if (!online)
        values.insert(QStringLiteral("permission_ids"), Rbac::joinIds(selected));

    QString error;
    qint64 roleId = m_roleId;
    if (m_mode == Mode::Create) {
        const std::optional<QJsonObject> created = repo->insert(values, &error);
        if (!created) {
            showError(QStringLiteral("新建角色失败：%1").arg(error));
            return false;
        }
        roleId = created->value(QStringLiteral("id")).toVariant().toLongLong();
    } else {
        values.insert(QStringLiteral("id"), m_roleId);
        if (!repo->update(values, &error)) {
            showError(QStringLiteral("保存角色信息失败：%1").arg(error));
            return false;
        }
    }

    if (online && !m_service.saveRolePermissions(m_roleModule->key, roleId, selected, &error)) {
        showError(QStringLiteral("角色信息已保存，但权限配置未生效：%1。请重新打开「权限配置」或再次保存。")
                      .arg(error));
        if (m_confirmationsEnabled)
            QUNoticeDialog::alert(this, QStringLiteral("权限未生效"), m_lastError,
                                  QStringLiteral("知道了"));
        return false;
    }

    if (RecordViewModel *vm = m_store->viewModel(m_roleModule->key))
        vm->reload();

    accept();
    return true;
}
