/**
* @file
* @brief RbacPermissionSelector：按分类分组的权限勾选择器（搜索 / 仅看已选 / 分类全选清空 / 高危确认）
* @author wuxw
*/

#pragma once

#include "rbac/rbac_service.h"

#include <QList>
#include <QSet>
#include <QString>
#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QScrollArea;
class QVBoxLayout;

/**
 * @brief 可复用的权限勾选择器
 *
 * 供「角色信息与权限同屏编辑」和「独立权限配置弹窗」共用，保证两处交互完全一致：
 *  - 分类卡片 + 关键词搜索 + 仅看已选 + 分类全选 / 清空；
 *  - 高危权限显式标注，新勾选时二次确认，放弃则回退勾选；
 *  - 变更集合与摘要可直接交给 RbacChangePreview 做影响预览。
 */
class RbacPermissionSelector : public QWidget {
    Q_OBJECT
public:
    explicit RbacPermissionSelector(QWidget *parent = nullptr);

    void setPermissions(const QList<OmcPermission> &permissions);
    QList<OmcPermission> permissions() const { return m_permissions; }
    void setCheckedIds(const QList<int> &ids);
    QList<int> selectedIds() const;
    int permissionCount() const { return m_permissions.size(); }
    int selectedCount() const { return m_checked.size(); }

    void setOnlySelectedVisible(bool visible);
    bool onlySelectedVisible() const;
    void setConfirmationsEnabled(bool enabled) { m_confirmationsEnabled = enabled; }
    bool confirmationsEnabled() const { return m_confirmationsEnabled; }

    /// 相对 baselineIds 的变更集合
    Rbac::ChangeSet changeFrom(const QList<int> &baselineIds) const;
    QString changeSummary(const QList<int> &baselineIds) const;

signals:
    /// 用户主动改变勾选时发出（程序化 setCheckedIds 不触发）
    void changed();

private:
    void rebuildGroups();
    void updateSummary();
    void toggleCategory(const QString &category, bool checked);
    bool confirmHighRisk(const OmcPermission &permission);

    QList<OmcPermission> m_permissions;
    QSet<int> m_checked;
    QLineEdit *m_searchEdit = nullptr;
    QCheckBox *m_onlySelectedCheck = nullptr;
    QLabel *m_summaryLabel = nullptr;
    QScrollArea *m_scroll = nullptr;
    QWidget *m_listWidget = nullptr;
    QVBoxLayout *m_listLayout = nullptr;
    bool m_confirmationsEnabled = true;
};
