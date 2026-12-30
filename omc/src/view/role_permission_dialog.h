/**
* @file
* @brief RolePermissionDialog：基于 QUDialog 的角色功能权限配置弹窗（按分类分组勾选、搜索、全选）
* @author wuxw
*/

#pragma once

#include "app/omc_config.h"
#include "qu_dialog.h"

#include <QList>
#include <QSet>

class QLabel;
class QLineEdit;
class QScrollArea;
class QVBoxLayout;

/**
 * @brief 角色权限配置弹窗
 *
 * 左侧按权限分类分组展示复选项，支持关键词过滤与分组全选；点击保存后通过
 * selectedIds() 返回勾选的权限编号列表。权限清单来自 omc.json 的 permissions 节点。
 */
class RolePermissionDialog : public QUDialog {
    Q_OBJECT
public:
    RolePermissionDialog(const QString &roleName, const QList<OmcPermission> &permissions,
                         const QList<int> &selectedIds, QWidget *parent = nullptr);

    QList<int> selectedIds() const;
    int permissionCount() const { return m_permissions.size(); }

    /// 将 "101,102,103" 解析为权限编号列表
    static QList<int> parseIds(const QString &text);
    /// 将权限编号列表序列化为 "101,102,103"（升序去重）
    static QString joinIds(const QList<int> &ids);

private:
    void rebuildGroups();
    void updateSummary();
    void toggleCategory(const QString &category, bool checked);

    QList<OmcPermission> m_permissions;
    QSet<int> m_checked;
    QLineEdit *m_searchEdit = nullptr;
    QScrollArea *m_scroll = nullptr;
    QWidget *m_listWidget = nullptr;
    QVBoxLayout *m_listLayout = nullptr;
    QLabel *m_summaryLabel = nullptr;
};
