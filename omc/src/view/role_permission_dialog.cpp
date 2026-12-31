/**
* @file
* @brief RolePermissionDialog 实现（委托 RbacPermissionSelector）
* @author wuxw
*/

#include "view/role_permission_dialog.h"

#include "rbac/rbac_permission_selector.h"

#include <QAbstractButton>
#include <QLabel>
#include <QVBoxLayout>

RolePermissionDialog::RolePermissionDialog(const QString &roleName,
                                           const QList<OmcPermission> &permissions,
                                           const QList<int> &selectedIds, QWidget *parent)
    : QUDialog(parent)
    , m_baselineIds(Rbac::normalizeIds(selectedIds))
{
    setTitle(QStringLiteral("角色权限配置"));
    setCloseButtonEnabled(true);

    auto *content = new QWidget(contentWidget());
    content->setObjectName(QStringLiteral("permContent"));
    auto *layout = new QVBoxLayout(content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto *summary = new QLabel(QStringLiteral("为角色「%1」勾选可用的功能权限").arg(roleName), content);
    summary->setObjectName(QStringLiteral("formSubtitle"));
    summary->setWordWrap(true);
    layout->addWidget(summary);

    m_selector = new RbacPermissionSelector(content);
    m_selector->setPermissions(permissions);
    m_selector->setCheckedIds(m_baselineIds);
    layout->addWidget(m_selector);
    contentLayout()->addWidget(content);

    auto *cancelButton = createButton(QStringLiteral("取消"), false, this);
    auto *saveButton = createButton(QStringLiteral("保存权限"), true, this);
    addButton(cancelButton, false);
    addButton(saveButton, true);
    connect(cancelButton, &QAbstractButton::clicked, this, &QDialog::reject);
    connect(saveButton, &QAbstractButton::clicked, this, &QDialog::accept);
}

QList<int> RolePermissionDialog::parseIds(const QString &text)
{
    return Rbac::parseIds(text);
}

QString RolePermissionDialog::joinIds(const QList<int> &ids)
{
    return Rbac::joinIds(ids);
}

QList<int> RolePermissionDialog::selectedIds() const
{
    return m_selector ? m_selector->selectedIds() : QList<int>();
}

int RolePermissionDialog::permissionCount() const
{
    return m_selector ? m_selector->permissionCount() : 0;
}

QString RolePermissionDialog::changeSummary() const
{
    return m_selector ? m_selector->changeSummary(m_baselineIds) : QString();
}

void RolePermissionDialog::setConfirmationsEnabled(bool enabled)
{
    if (m_selector)
        m_selector->setConfirmationsEnabled(enabled);
}
