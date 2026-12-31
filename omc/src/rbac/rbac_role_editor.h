/**
* @file
* @brief RbacRoleEditor：角色信息与功能权限同屏编辑弹窗（独立于单记录 CRUD 框架）
* @author wuxw
*/

#pragma once

#include "rbac/rbac_service.h"

#include "qu_dialog.h"

#include <QJsonObject>
#include <QList>

class OmcStore;
class QAbstractButton;
class QLabel;
class RecordFormWidget;
class RbacChangePreview;
class RbacPermissionSelector;

/**
 * @brief 新建 / 修改角色的专用 RBAC 弹窗
 *
 * 一屏内同时完成「角色信息 + 权限配置」，一次保存提交：
 *  - 角色字段由 RecordSchema::formFields() 动态生成，复用统一校验；
 *  - 权限清单在线读 /data/permission（失败降级配置），支持搜索、仅看已选、分类全选 / 清空；
 *  - 实时展示变更影响预览与高危权限二次确认；
 *  - 在线模式先写角色信息再写角色权限，任一步失败都会明确提示未生效部分与重试路径；
 *    离线模式把权限编号与角色信息合并为一次本地写入。
 */
class RbacRoleEditor : public QUDialog {
    Q_OBJECT
public:
    enum class Mode { Create, Edit };

    RbacRoleEditor(const OmcModuleDef *roleModule, const OmcConfig *config, OmcStore *store,
                   Mode mode, const QJsonObject &record, QWidget *parent = nullptr);

    void setConfirmationsEnabled(bool enabled);
    bool confirmationsEnabled() const { return m_confirmationsEnabled; }

    QJsonObject formValues() const;
    QList<int> selectedPermissionIds() const;
    QString lastError() const { return m_lastError; }

    /// 校验、二次确认并执行保存；成功返回 true，失败时留在弹窗内展示错误
    bool save();

private:
    void refreshPreview();
    void updateSaveState();
    void showError(const QString &message);
    void clearError();

    const OmcModuleDef *m_roleModule = nullptr;
    OmcStore *m_store = nullptr;
    Rbac::Service m_service;
    Mode m_mode = Mode::Create;
    qint64 m_roleId = 0;
    QJsonObject m_record;
    QList<int> m_baselineIds;

    RecordFormWidget *m_form = nullptr;
    RbacPermissionSelector *m_selector = nullptr;
    RbacChangePreview *m_preview = nullptr;
    QLabel *m_errorLabel = nullptr;
    QAbstractButton *m_saveButton = nullptr;

    QList<OmcPermission> m_permissions;
    QString m_lastError;
    bool m_dirty = false;
    bool m_confirmationsEnabled = true;
};
