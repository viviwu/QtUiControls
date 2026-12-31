/**
* @file
* @brief RbacService：用户 ↔ 角色 ↔ 权限授权图的数据协调、安全边界与变更计算
* @author wuxw
*/

#pragma once

#include "app/omc_config.h"

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QString>

class OmcStore;
class OmcRemoteRepository;

namespace Rbac {

/// RBAC 业务类别：admin（管理用户 / 管理员角色 / 管理权限）与 trader（交易用户 / 交易员角色 / 交易权限）
QString categoryLabel(const QString &rbacCategory);
/// 该类别允许配置的权限分类（管理权限 / 交易权限）
QString allowedPermissionCategory(const QString &rbacCategory);
/// 权限项是否允许授予该类别的角色
bool permissionAllowedForCategory(const QString &rbacCategory, const OmcPermission &permission);

/// 权限编号规范化（升序去重，丢弃非正数）
QList<int> normalizeIds(const QList<int> &ids);
/// "101,102,103" → 权限编号列表
QList<int> parseIds(const QString &text);
/// 权限编号列表 → "101,102,103"
QString joinIds(const QList<int> &ids);

/// 高危权限判定（高危操作或权限管理类能力，用于二次确认与变更摘要）
bool isHighRiskPermission(int permissionId, const QString &name = QString());
/// 高危角色判定（授予此类角色需二次确认）
bool isHighRiskRole(const QString &roleName);

/// 授权集合变更（新增 / 移除）
struct ChangeSet {
    QList<int> added;
    QList<int> removed;

    bool empty() const { return added.isEmpty() && removed.isEmpty(); }
    /// 变更摘要："新增 2 项（重启系统、系统配置），移除 1 项（登录日志）"
    QString summary(const QList<OmcPermission> &catalog) const;
    /// 变更中涉及的高危项名称
    QStringList highRiskNames(const QList<OmcPermission> &catalog) const;
};

ChangeSet diff(const QList<int> &before, const QList<int> &after);
QList<OmcPermission> itemsByIds(const QList<OmcPermission> &catalog, const QList<int> &ids);
QStringList namesByIds(const QList<OmcPermission> &catalog, const QList<int> &ids);

/// 候选角色（严格按角色模块隔离管理员 / 交易员角色）
struct RoleOption {
    qint64 id = 0;
    QString name;
    QString info;
    int state = 1;
    QString permissionIds; ///< 离线数据或接口回传的逗号分隔权限编号（可能为空）
};

/**
 * @brief RBAC 数据服务（在线 OMS 接口 / 离线演示双路径）
 *
 * 安全边界：
 *  - 用户可授予的角色集合只由 OmcApiActionDef::roleModule 决定，管理员与交易员角色严格隔离；
 *  - 在线权限清单从 /data/permission 动态读取，失败时明确降级到 config/omc.json 并回报错误；
 *  - 读取角色权限、用户已绑定角色失败时不静默清空勾选，而是把错误交回调用方；
 *  - 停用角色 / 停用权限不允许新授予，已绑定的保留可见并标记为不可用。
 *
 * 高效性：权限目录按角色模块缓存，同一次编辑会话中复用；在线读取一次即可完成同屏配置。
 */
class Service {
public:
    Service(const OmcConfig *config, OmcStore *store);

    bool isOnline() const;
    OmcRemoteRepository *remote(const QString &moduleKey) const;
    const OmcModuleDef *module(const QString &moduleKey) const;

    /// 权限目录：在线 GET /data/permission，失败降级配置；按角色类别仅保留对应权限分类
    QList<OmcPermission> permissions(const QString &roleModuleKey, QString *error = nullptr,
                                     bool *fromServer = nullptr) const;
    /// 校验用户模块与候选角色模块的 RBAC 类别是否一致；不一致时返回明确错误
    bool validateCategoryPair(const QString &userModuleKey, const QString &roleModuleKey,
                              QString *error = nullptr) const;
    /// 角色当前权限编号：在线 GET /data/role_permission?role_id=，离线读 permission_ids
    QList<int> rolePermissionIds(const QString &roleModuleKey, qint64 roleId,
                                 const QJsonObject &roleRecord, QString *error = nullptr) const;
    /// 保存角色权限：在线调用角色模块的 permissions 动作，离线写 permission_ids
    bool saveRolePermissions(const QString &roleModuleKey, qint64 roleId, const QList<int> &ids,
                             QString *error = nullptr) const;

    /// 候选角色（按 roleModuleKey 严格隔离，仅返回状态正常的角色）
    QList<RoleOption> candidateRoles(const QString &roleModuleKey, QString *error = nullptr) const;
    /// 用户已绑定角色编号：在线 GET 绑定关系，离线读 userRecord.role_ids
    QList<int> boundRoleIds(const QString &userModuleKey, const OmcApiActionDef &rolesAction,
                            qint64 userId, const QJsonObject &userRecord,
                            QString *error = nullptr) const;
    /// 保存用户角色绑定：在线调用 roles 动作（PUT role_id_list），离线写 role_ids
    bool saveUserRoles(const QString &userModuleKey, const OmcApiActionDef &rolesAction,
                       const QJsonObject &userRecord, const QList<int> &roleIds,
                       QString *error = nullptr) const;

private:
    const OmcConfig *m_config = nullptr;
    OmcStore *m_store = nullptr;
    mutable QHash<QString, QList<OmcPermission>> m_permissionCache;
};

/// 若开启确认，则对高危变更做二次确认；返回 false 表示用户放弃
bool confirmHighRiskChange(QWidget *parent, const ChangeSet &change,
                           const QList<OmcPermission> &catalog, bool enabled);

} // namespace Rbac
