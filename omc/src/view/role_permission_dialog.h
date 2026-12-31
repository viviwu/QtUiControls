/**
* @file
* @brief RolePermissionDialog：基于 QUDialog 的独立角色权限配置弹窗（委托 RbacPermissionSelector）
* @author wuxw
*/

#pragma once

#include "app/omc_config.h"
#include "rbac/rbac_service.h"
#include "qu_dialog.h"

#include <QList>

class RbacPermissionSelector;

/**
 * @brief 角色权限配置弹窗（兼容入口，用于单独修改已有角色权限）
 *
 * 交互与「新建 / 修改角色」内嵌权限选择器完全共用 RbacPermissionSelector：
 * 分类分组勾选、搜索、仅看已选、高危权限二次确认与变更摘要。
 */
class RolePermissionDialog : public QUDialog {
    Q_OBJECT
public:
    RolePermissionDialog(const QString &roleName, const QList<OmcPermission> &permissions,
                         const QList<int> &selectedIds, QWidget *parent = nullptr);

    QList<int> selectedIds() const;
    int permissionCount() const;
    /// 变更影响摘要（新增/移除数量与高危权限名称）
    QString changeSummary() const;
    void setConfirmationsEnabled(bool enabled);

    /// 将 "101,102,103" 解析为权限编号列表
    static QList<int> parseIds(const QString &text);
    /// 将权限编号列表序列化为 "101,102,103"（升序去重）
    static QString joinIds(const QList<int> &ids);

private:
    RbacPermissionSelector *m_selector = nullptr;
    QList<int> m_baselineIds;
};
