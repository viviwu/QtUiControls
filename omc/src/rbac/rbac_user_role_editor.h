/**
* @file
* @brief RbacUserRoleEditor：用户 ↔ 角色授权弹窗（用户类型隔离 / 影响预览 / 高危角色确认）
* @author wuxw
*/

#pragma once

#include "rbac/rbac_service.h"

#include "qu_dialog.h"

#include <QJsonObject>
#include <QList>
#include <QSet>
#include <QString>

class OmcStore;
class QAbstractButton;
class QCheckBox;
class QLabel;
class QLineEdit;
class QScrollArea;
class QVBoxLayout;
class RbacChangePreview;

/**
 * @brief 用户角色授权专用弹窗
 *
 * 严格按用户模块配置的 roles 动作隔离候选角色：管理员用户只能勾选管理员角色，
 * 交易员用户只能勾选交易员角色；在线从绑定接口读取当前角色，读取失败时禁止保存，
 * 避免因误判当前授权而清空用户角色。
 */
class RbacUserRoleEditor : public QUDialog {
    Q_OBJECT
public:
    RbacUserRoleEditor(const OmcModuleDef *userModule, const OmcApiActionDef &rolesAction,
                       const OmcConfig *config, OmcStore *store, const QJsonObject &userRecord,
                       QWidget *parent = nullptr);

    void setConfirmationsEnabled(bool enabled) { m_confirmationsEnabled = enabled; }
    QList<int> selectedRoleIds() const;
    QString lastError() const { return m_lastError; }

    bool save();

private:
    void rebuildRoles();
    void updateSummary();
    void refreshPreview();
    void updateSaveState();
    bool confirmHighRiskRole(const Rbac::RoleOption &option);
    void showError(const QString &message);

    const OmcModuleDef *m_userModule = nullptr;
    OmcApiActionDef m_rolesAction;
    OmcStore *m_store = nullptr;
    Rbac::Service m_service;
    QJsonObject m_userRecord;
    qint64 m_userId = 0;

    QList<Rbac::RoleOption> m_roles;
    QList<int> m_baselineIds;
    QSet<qint64> m_checked;

    QLineEdit *m_searchEdit = nullptr;
    QCheckBox *m_onlySelectedCheck = nullptr;
    QLabel *m_summaryLabel = nullptr;
    QScrollArea *m_scroll = nullptr;
    QWidget *m_listWidget = nullptr;
    QVBoxLayout *m_listLayout = nullptr;
    RbacChangePreview *m_preview = nullptr;
    QLabel *m_errorLabel = nullptr;
    QAbstractButton *m_saveButton = nullptr;

    QString m_lastError;
    QString m_fatalError;
    bool m_dirty = false;
    bool m_confirmationsEnabled = true;
};
