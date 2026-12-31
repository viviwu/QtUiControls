/**
* @file
* @brief RbacService 实现：授权变更计算、在线/离线数据协调与安全边界
* @author wuxw
*/

#include "rbac/rbac_service.h"

#include "app/omc_store.h"
#include "net/omc_remote_repository.h"
#include "qu_notice_dialog.h"
#include "storage/record_repository.h"
#include "viewmodel/record_view_model.h"

#include <QJsonArray>
#include <QSet>
#include <QWidget>
#include <algorithm>

namespace Rbac {

namespace {

/// 高危权限关键词：系统管理、重启、角色/人员管理、自动/一键撤单、作废冻结等
const QStringList &highRiskKeywords()
{
    static const QStringList keywords = {
        QStringLiteral("系统管理员"), QStringLiteral("超级"), QStringLiteral("重启"),
        QStringLiteral("系统配置"), QStringLiteral("系统管理人员"),
        QStringLiteral("管理员角色"), QStringLiteral("交易员角色"),
        QStringLiteral("权限配置"), QStringLiteral("一键撤单"), QStringLiteral("自动撤单"),
        QStringLiteral("作废"), QStringLiteral("冻结"), QStringLiteral("删除"),
        QStringLiteral("role"), QStringLiteral("admin")
    };
    return keywords;
}

/// 配置中明确列出的高危权限编号（不依赖名称关键词）
const QSet<int> &highRiskPermissionIds()
{
    static const QSet<int> ids = { 8, 10, 100, 10000, 10100, 10106, 10108, 10109, 10110 };
    return ids;
}

} // namespace

QString categoryLabel(const QString &rbacCategory)
{
    return rbacCategory == QLatin1String("trader")
        ? QStringLiteral("交易用户 / 交易员角色")
        : QStringLiteral("管理用户 / 管理员角色");
}

QString allowedPermissionCategory(const QString &rbacCategory)
{
    return rbacCategory == QLatin1String("trader")
        ? QStringLiteral("交易权限") : QStringLiteral("管理权限");
}

bool permissionAllowedForCategory(const QString &rbacCategory, const OmcPermission &permission)
{
    if (rbacCategory != QLatin1String("admin") && rbacCategory != QLatin1String("trader"))
        return false;
    return permission.permissionId > 0 && permission.state != 0
        && permission.category == allowedPermissionCategory(rbacCategory);
}

namespace {

QString nameFor(const QList<OmcPermission> &catalog, int id)
{
    for (const OmcPermission &item : catalog) {
        if (item.permissionId == id)
            return item.name.isEmpty() ? QString::number(id) : item.name;
    }
    return QString::number(id);
}

QString joinNames(const QStringList &names)
{
    if (names.size() <= 4)
        return names.join(QStringLiteral("、"));
    return QStringList(names.mid(0, 4)).join(QStringLiteral("、"))
        + QStringLiteral(" 等 %1 项").arg(names.size());
}

} // namespace

QList<int> normalizeIds(const QList<int> &ids)
{
    QList<int> result;
    for (int id : ids) {
        if (id > 0 && !result.contains(id))
            result.append(id);
    }
    std::sort(result.begin(), result.end());
    return result;
}

QList<int> parseIds(const QString &text)
{
    QList<int> ids;
    const QStringList parts = text.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        bool ok = false;
        const int id = part.trimmed().toInt(&ok);
        if (ok && id > 0 && !ids.contains(id))
            ids.append(id);
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

QString joinIds(const QList<int> &ids)
{
    QStringList parts;
    for (int id : normalizeIds(ids))
        parts.append(QString::number(id));
    return parts.join(QLatin1Char(','));
}

bool isHighRiskPermission(int permissionId, const QString &name)
{
    if (highRiskPermissionIds().contains(permissionId))
        return true;
    const QString lower = name.toLower();
    if (lower.isEmpty())
        return false;
    for (const QString &keyword : highRiskKeywords()) {
        if (lower.contains(keyword.toLower()))
            return true;
    }
    return false;
}

bool isHighRiskRole(const QString &roleName)
{
    const QString lower = roleName.toLower();
    for (const QString &keyword : { QStringLiteral("系统管理员"), QStringLiteral("超级"),
                                    QStringLiteral("root"), QStringLiteral("admin"),
                                    QStringLiteral("运维管理") }) {
        if (lower.contains(keyword.toLower()))
            return true;
    }
    return false;
}

QList<OmcPermission> itemsByIds(const QList<OmcPermission> &catalog, const QList<int> &ids)
{
    QList<OmcPermission> items;
    for (int id : ids) {
        for (const OmcPermission &item : catalog) {
            if (item.permissionId == id) {
                items.append(item);
                break;
            }
        }
    }
    return items;
}

QStringList namesByIds(const QList<OmcPermission> &catalog, const QList<int> &ids)
{
    QStringList names;
    for (int id : ids)
        names.append(nameFor(catalog, id));
    return names;
}

ChangeSet diff(const QList<int> &before, const QList<int> &after)
{
    const QSet<int> oldSet(before.begin(), before.end());
    const QSet<int> newSet(after.begin(), after.end());
    ChangeSet change;
    for (int id : newSet) {
        if (!oldSet.contains(id))
            change.added.append(id);
    }
    for (int id : oldSet) {
        if (!newSet.contains(id))
            change.removed.append(id);
    }
    std::sort(change.added.begin(), change.added.end());
    std::sort(change.removed.begin(), change.removed.end());
    return change;
}

QString ChangeSet::summary(const QList<OmcPermission> &catalog) const
{
    QStringList parts;
    if (!added.isEmpty())
        parts.append(QStringLiteral("新增 %1 项（%2）").arg(added.size())
                         .arg(joinNames(namesByIds(catalog, added))));
    if (!removed.isEmpty())
        parts.append(QStringLiteral("移除 %1 项（%2）").arg(removed.size())
                         .arg(joinNames(namesByIds(catalog, removed))));
    return parts.isEmpty() ? QStringLiteral("无变更") : parts.join(QStringLiteral("；"));
}

QStringList ChangeSet::highRiskNames(const QList<OmcPermission> &catalog) const
{
    QStringList names;
    for (const OmcPermission &item : itemsByIds(catalog, added)) {
        if (isHighRiskPermission(item.permissionId, item.name))
            names.append(item.name);
    }
    return names;
}

bool confirmHighRiskChange(QWidget *parent, const ChangeSet &change,
                           const QList<OmcPermission> &catalog, bool enabled)
{
    if (!enabled || change.added.isEmpty())
        return true;
    const QStringList riskNames = change.highRiskNames(catalog);
    if (riskNames.isEmpty())
        return true;
    return QUNoticeDialog::confirm(
        parent, QStringLiteral("高危授权确认"),
        QStringLiteral("本次授权包含高危权限：%1。\n\n持有该角色的用户将获得相应操作能力，确定继续保存吗？")
            .arg(joinNames(riskNames)),
        QStringLiteral("确认授权"), QStringLiteral("返回修改"));
}

Service::Service(const OmcConfig *config, OmcStore *store)
    : m_config(config), m_store(store)
{}

bool Service::isOnline() const
{
    return m_store && m_store->isOnline();
}

OmcRemoteRepository *Service::remote(const QString &moduleKey) const
{
    if (!isOnline())
        return nullptr;
    return dynamic_cast<OmcRemoteRepository *>(m_store->repository(moduleKey));
}

const OmcModuleDef *Service::module(const QString &moduleKey) const
{
    return m_config ? m_config->module(moduleKey) : nullptr;
}

bool Service::validateCategoryPair(const QString &userModuleKey, const QString &roleModuleKey,
                                   QString *error) const
{
    const OmcModuleDef *userModule = module(userModuleKey);
    const OmcModuleDef *roleModule = module(roleModuleKey);
    if (!userModule || !roleModule || userModule->rbacCategory.isEmpty()
        || roleModule->rbacCategory.isEmpty()) {
        if (error)
            *error = QStringLiteral("用户或角色模块未声明 RBAC 类别，拒绝授权");
        return false;
    }
    if (userModule->rbacCategory != roleModule->rbacCategory) {
        if (error)
            *error = QStringLiteral("用户与角色类别不匹配：%1与%2不可互相授权")
                         .arg(categoryLabel(userModule->rbacCategory),
                              categoryLabel(roleModule->rbacCategory));
        return false;
    }
    if (error)
        error->clear();
    return true;
}

QList<OmcPermission> Service::permissions(const QString &roleModuleKey, QString *error,
                                          bool *fromServer) const
{
    if (error)
        error->clear();
    if (fromServer)
        *fromServer = false;
    const OmcModuleDef *roleModule = module(roleModuleKey);
    const QString category = roleModule ? roleModule->rbacCategory : QString();
    if (category != QLatin1String("admin") && category != QLatin1String("trader")) {
        if (error)
            *error = QStringLiteral("角色模块未声明有效的 RBAC 类别");
        return {};
    }

    auto filterAllowed = [&category](const QList<OmcPermission> &source) {
        QList<OmcPermission> filtered;
        QSet<int> seen;
        for (const OmcPermission &item : source) {
            if (permissionAllowedForCategory(category, item) && !seen.contains(item.permissionId)) {
                seen.insert(item.permissionId);
                filtered.append(item);
            }
        }
        std::sort(filtered.begin(), filtered.end(),
                  [](const OmcPermission &a, const OmcPermission &b) {
                      return a.permissionId < b.permissionId;
                  });
        return filtered;
    };

    if (m_permissionCache.contains(roleModuleKey)) {
        if (fromServer)
            *fromServer = true;
        return m_permissionCache.value(roleModuleKey);
    }

    if (OmcRemoteRepository *repo = remote(roleModuleKey)) {
        QList<OmcPermission> online;
        QString fetchError;
        if (repo->fetchAllPermissions(&online, &fetchError) && !online.isEmpty()) {
            const QList<OmcPermission> normalized = filterAllowed(online);
            if (!normalized.isEmpty()) {
                m_permissionCache.insert(roleModuleKey, normalized);
                if (fromServer)
                    *fromServer = true;
                return normalized;
            }
            fetchError = QStringLiteral("未返回「%1」分类下的权限项")
                             .arg(allowedPermissionCategory(category));
        }
        if (error)
            *error = QStringLiteral("读取在线权限清单失败（%1），已回退本地配置").arg(fetchError);
    }

    const QList<OmcPermission> fallback = m_config
        ? filterAllowed(m_config->permissions.value(roleModuleKey))
        : QList<OmcPermission>();
    return fallback;
}

QList<int> Service::rolePermissionIds(const QString &roleModuleKey, qint64 roleId,
                                      const QJsonObject &roleRecord, QString *error) const
{
    if (error)
        error->clear();
    QList<int> ids;
    if (OmcRemoteRepository *repo = remote(roleModuleKey)) {
        QString fetchError;
        ids = repo->fetchRolePermissionIds(roleId, &fetchError);
        if (!fetchError.isEmpty()) {
            if (error)
                *error = fetchError;
            return {};
        }
    } else {
        ids = parseIds(roleRecord.value(QStringLiteral("permission_ids")).toString());
    }
    // 仅保留该角色类别允许的权限，避免越类别权限被带入编辑界面
    QSet<int> allowed;
    for (const OmcPermission &item : permissions(roleModuleKey))
        allowed.insert(item.permissionId);
    QList<int> filtered;
    for (int id : ids) {
        if (allowed.contains(id) && !filtered.contains(id))
            filtered.append(id);
    }
    std::sort(filtered.begin(), filtered.end());
    return filtered;
}

bool Service::saveRolePermissions(const QString &roleModuleKey, qint64 roleId,
                                  const QList<int> &ids, QString *error) const
{
    const QList<int> normalized = normalizeIds(ids);
    if (error)
        error->clear();
    if (!m_store) {
        if (error)
            *error = QStringLiteral("存储未初始化");
        return false;
    }
    QSet<int> allowed;
    for (const OmcPermission &item : permissions(roleModuleKey))
        allowed.insert(item.permissionId);
    for (int id : normalized) {
        if (!allowed.contains(id)) {
            if (error)
                *error = QStringLiteral("拒绝保存：权限 %1 不属于「%2」，不可授予该类型角色")
                             .arg(id).arg(allowedPermissionCategory(
                                 module(roleModuleKey) ? module(roleModuleKey)->rbacCategory : QString()));
            return false;
        }
    }
    if (OmcRemoteRepository *repo = remote(roleModuleKey)) {
        const OmcModuleDef *def = module(roleModuleKey);
        if (!def || !def->api.actions.contains(QStringLiteral("permissions"))) {
            if (error)
                *error = QStringLiteral("角色模块未配置 permissions 动作");
            return false;
        }
        QJsonArray array;
        for (int id : normalized)
            array.append(id);
        QJsonObject record;
        record.insert(QStringLiteral("id"), roleId);
        QJsonObject context;
        context.insert(QStringLiteral("permission_id_list"), array);
        if (!repo->executeAction(QStringLiteral("permissions"), record, context, error))
            return false;
        if (RecordViewModel *vm = m_store->viewModel(roleModuleKey))
            vm->reload();
        return true;
    }
    if (RecordViewModel *vm = m_store->viewModel(roleModuleKey)) {
        const std::optional<QJsonObject> existing = vm->recordById(roleId);
        QJsonObject payload = existing ? *existing : QJsonObject();
        payload.insert(QStringLiteral("permission_ids"), joinIds(normalized));
        return vm->updateRecord(roleId, payload);
    }
    if (error)
        *error = QStringLiteral("角色模块视图模型不可用");
    return false;
}

QList<RoleOption> Service::candidateRoles(const QString &roleModuleKey, QString *error) const
{
    QList<RoleOption> options;
    if (error)
        error->clear();
    if (!m_store || roleModuleKey.isEmpty()) {
        if (error)
            *error = QStringLiteral("候选角色模块未配置");
        return options;
    }
    const OmcModuleDef *roleModule = module(roleModuleKey);
    if (!roleModule || (roleModule->rbacCategory != QLatin1String("admin")
                        && roleModule->rbacCategory != QLatin1String("trader"))) {
        if (error)
            *error = QStringLiteral("候选角色模块未声明有效的 RBAC 类别");
        return options;
    }
    RecordQuery query;
    query.offset = 0;
    query.limit = 1000;
    QString fetchError;
    const RecordPage page = m_store->queryPage(roleModuleKey, query, &fetchError);
    if (!fetchError.isEmpty()) {
        if (error)
            *error = fetchError;
        return options;
    }
    for (const QJsonObject &row : page.rows) {
        RoleOption option;
        option.id = row.value(QStringLiteral("id")).toVariant().toLongLong();
        option.name = row.value(QStringLiteral("name")).toString().trimmed();
        option.info = row.value(QStringLiteral("info")).toString().trimmed();
        option.state = row.value(QStringLiteral("state")).toInt(1);
        option.permissionIds = row.value(QStringLiteral("permission_ids")).toString();
        if (option.id > 0)
            options.append(option);
    }
    return options;
}

QList<int> Service::boundRoleIds(const QString &userModuleKey, const OmcApiActionDef &rolesAction,
                                 qint64 userId, const QJsonObject &userRecord,
                                 QString *error) const
{
    if (error)
        error->clear();
    if (rolesAction.path.isEmpty() || rolesAction.queryUserKey.isEmpty()) {
        if (error)
            *error = QStringLiteral("用户角色查询接口未配置");
        return {};
    }
    if (!validateCategoryPair(userModuleKey, rolesAction.roleModule, error))
        return {};
    if (OmcRemoteRepository *repo = remote(userModuleKey)) {
        QString fetchError;
        const QList<int> ids = repo->fetchBoundRoleIds(userId, rolesAction.path,
                                                       rolesAction.queryUserKey, &fetchError);
        if (!fetchError.isEmpty()) {
            if (error)
                *error = fetchError;
            return {};
        }
        return normalizeIds(ids);
    }
    return parseIds(userRecord.value(QStringLiteral("role_ids")).toString());
}

bool Service::saveUserRoles(const QString &userModuleKey, const OmcApiActionDef &rolesAction,
                            const QJsonObject &userRecord, const QList<int> &roleIds,
                            QString *error) const
{
    const QList<int> normalized = normalizeIds(roleIds);
    if (error)
        error->clear();
    if (rolesAction.path.isEmpty() || rolesAction.roleModule.isEmpty()) {
        if (error)
            *error = QStringLiteral("用户角色授权接口或候选角色模块未配置");
        return false;
    }
    if (!validateCategoryPair(userModuleKey, rolesAction.roleModule, error))
        return false;
    if (!m_store) {
        if (error)
            *error = QStringLiteral("存储未初始化");
        return false;
    }
    if (OmcRemoteRepository *repo = remote(userModuleKey)) {
        QJsonArray array;
        for (int id : normalized)
            array.append(id);
        QJsonObject context;
        context.insert(QStringLiteral("role_id_list"), array);
        if (!repo->executeAction(QStringLiteral("roles"), userRecord, context, error))
            return false;
        if (RecordViewModel *vm = m_store->viewModel(userModuleKey))
            vm->reload();
        return true;
    }
    if (RecordViewModel *vm = m_store->viewModel(userModuleKey)) {
        const qint64 userId = userRecord.value(QStringLiteral("id")).toVariant().toLongLong();
        const std::optional<QJsonObject> existing = vm->recordById(userId);
        QJsonObject payload = existing ? *existing : userRecord;
        payload.insert(QStringLiteral("role_ids"), joinIds(normalized));
        return vm->updateRecord(userId, payload);
    }
    if (error)
        *error = QStringLiteral("用户模块视图模型不可用");
    return false;
}

} // namespace Rbac
