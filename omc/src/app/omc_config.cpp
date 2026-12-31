/**
* @file
* @brief OmcConfig 实现：解析 omc.json 与 omc.seed.json
* @author wuxw
*/

#include "app/omc_config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>

namespace {

QString readTextFile(const QString &path, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("无法读取配置文件：%1").arg(path);
        return QString();
    }
    return QString::fromUtf8(file.readAll());
}

} // namespace

bool OmcConfig::loadFromFile(const QString &path, OmcConfig *config, QString *error)
{
    if (!config) {
        if (error)
            *error = QStringLiteral("OmcConfig 输出指针为空");
        return false;
    }

    const QString text = readTextFile(path, error);
    if (text.isEmpty())
        return false;

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(text.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error)
            *error = QStringLiteral("配置解析失败：%1（偏移 %2）").arg(parseError.errorString()).arg(parseError.offset);
        return false;
    }

    const QJsonObject root = document.object();
    OmcConfig parsed;
    parsed.configPath = QFileInfo(path).absoluteFilePath();
    parsed.configDir = QFileInfo(parsed.configPath).absolutePath();
    parsed.appName = root.value(QStringLiteral("appName")).toString(parsed.appName);
    parsed.appTitle = root.value(QStringLiteral("appTitle")).toString(parsed.appTitle);
    parsed.appSubtitle = root.value(QStringLiteral("appSubtitle")).toString();
    parsed.version = root.value(QStringLiteral("version")).toString();

    const QJsonArray groups = root.value(QStringLiteral("groups")).toArray();
    for (const QJsonValue &value : groups) {
        const QJsonObject object = value.toObject();
        OmcGroupDef group;
        group.name = object.value(QStringLiteral("name")).toString().trimmed();
        const QJsonArray moduleKeys = object.value(QStringLiteral("modules")).toArray();
        for (const QJsonValue &key : moduleKeys)
            group.modules.append(key.toString().trimmed());
        if (!group.name.isEmpty())
            parsed.groups.append(group);
    }

    const QJsonArray sites = root.value(QStringLiteral("sites")).toArray();
    for (const QJsonValue &value : sites) {
        const QJsonObject object = value.toObject();
        OmcSite site;
        site.name = object.value(QStringLiteral("name")).toString().trimmed();
        site.ip = object.value(QStringLiteral("ip")).toString().trimmed();
        if (!site.ip.isEmpty())
            parsed.sites.append(site);
    }

    const QJsonArray users = root.value(QStringLiteral("users")).toArray();
    for (const QJsonValue &value : users) {
        const QJsonObject object = value.toObject();
        OmcUser user;
        user.username = object.value(QStringLiteral("username")).toString().trimmed();
        user.password = object.value(QStringLiteral("password")).toString();
        user.name = object.value(QStringLiteral("name")).toString().trimmed();
        user.role = object.value(QStringLiteral("role")).toString().trimmed();
        if (!user.username.isEmpty())
            parsed.users.append(user);
    }

    const QJsonObject permissions = root.value(QStringLiteral("permissions")).toObject();
    for (auto it = permissions.constBegin(); it != permissions.constEnd(); ++it) {
        QList<OmcPermission> list;
        const QJsonArray items = it.value().toArray();
        for (const QJsonValue &value : items) {
            const QJsonObject object = value.toObject();
            OmcPermission permission;
            permission.id = object.value(QStringLiteral("id")).toInt();
            permission.category = object.value(QStringLiteral("category")).toString().trimmed();
            permission.name = object.value(QStringLiteral("name")).toString().trimmed();
            permission.info = object.value(QStringLiteral("info")).toString().trimmed();
            permission.permissionId = object.value(QStringLiteral("permission_id")).toInt();
            permission.state = object.value(QStringLiteral("state")).toInt(1);
            if (permission.permissionId > 0)
                list.append(permission);
        }
        parsed.permissions.insert(it.key(), list);
    }

    const QJsonObject modules = root.value(QStringLiteral("modules")).toObject();
    QStringList moduleKeys = modules.keys();
    // 保持 omc.json 中模块的定义顺序（QJsonObject 按键排序，这里按分组顺序优先排列）
    QStringList orderedKeys;
    for (const OmcGroupDef &group : parsed.groups) {
        for (const QString &key : group.modules) {
            if (modules.contains(key) && !orderedKeys.contains(key))
                orderedKeys.append(key);
        }
    }
    for (const QString &key : moduleKeys) {
        if (!orderedKeys.contains(key))
            orderedKeys.append(key);
    }

    for (const QString &key : orderedKeys) {
        const QJsonObject object = modules.value(key).toObject();
        OmcModuleDef def;
        def.key = key;
        def.group = object.value(QStringLiteral("group")).toString().trimmed();
        def.icon = object.value(QStringLiteral("icon")).toString().trimmed();
        def.rbacCategory = object.value(QStringLiteral("rbacCategory")).toString().trimmed();
        def.canCreate = object.value(QStringLiteral("canCreate")).toBool(true);
        def.canEdit = object.value(QStringLiteral("canEdit")).toBool(true);
        def.canDelete = object.value(QStringLiteral("canDelete")).toBool(true);
        def.refreshLast = object.value(QStringLiteral("refreshLast")).toBool(false);
        const QJsonArray actions = object.value(QStringLiteral("actions")).toArray();
        for (const QJsonValue &action : actions) {
            const QString id = action.toString().trimmed();
            if (!id.isEmpty())
                def.actions.append(id);
        }

        const QJsonObject childObject = object.value(QStringLiteral("child")).toObject();
        if (!childObject.isEmpty()) {
            def.child.module = childObject.value(QStringLiteral("module")).toString().trimmed();
            def.child.foreignKey = childObject.value(QStringLiteral("foreignKey")).toString().trimmed();
            def.child.countField = childObject.value(QStringLiteral("countField")).toString().trimmed();
            def.child.label = childObject.value(QStringLiteral("label")).toString().trimmed();
            const QJsonObject inheritObject = childObject.value(QStringLiteral("inherit")).toObject();
            for (auto it = inheritObject.constBegin(); it != inheritObject.constEnd(); ++it) {
                const QString parentKey = it.value().toString().trimmed();
                if (!it.key().trimmed().isEmpty() && !parentKey.isEmpty())
                    def.child.inherit.insert(it.key().trimmed(), parentKey);
            }
            const QJsonArray immutable = childObject.value(QStringLiteral("immutableInEdit")).toArray();
            for (const QJsonValue &value : immutable) {
                const QString key = value.toString().trimmed();
                if (!key.isEmpty())
                    def.child.immutableInEdit.append(key);
            }
        }

        // 模块与 OMS HTTP 接口的映射
        const QJsonObject apiObject = object.value(QStringLiteral("api")).toObject();
        if (!apiObject.isEmpty()) {
            OmcApiDef api;
            api.enabled = apiObject.value(QStringLiteral("enabled")).toBool(true);
            api.listPath = apiObject.value(QStringLiteral("list")).toString().trimmed();
            api.createPath = apiObject.value(QStringLiteral("create")).toString().trimmed();
            api.updatePath = apiObject.value(QStringLiteral("update")).toString().trimmed();
            api.deletePath = apiObject.value(QStringLiteral("delete")).toString().trimmed();
            if (api.createPath.isEmpty())
                api.createPath = api.listPath;
            if (api.updatePath.isEmpty())
                api.updatePath = api.listPath;
            if (api.deletePath.isEmpty())
                api.deletePath = api.listPath;
            api.createMethod = apiObject.value(QStringLiteral("createMethod")).toString(api.createMethod).toUpper();
            api.updateMethod = apiObject.value(QStringLiteral("updateMethod")).toString(api.updateMethod).toUpper();
            api.deleteMethod = apiObject.value(QStringLiteral("deleteMethod")).toString(api.deleteMethod).toUpper();
            api.updateSpecial = apiObject.value(QStringLiteral("updateSpecial")).toString().trimmed();
            api.dateRange = apiObject.value(QStringLiteral("dateRange")).toBool(false);
            api.dateField = apiObject.value(QStringLiteral("dateField")).toString().trimmed();
            api.requireFilter = apiObject.value(QStringLiteral("requireFilter")).toBool(false);
            const QJsonArray queryFields = apiObject.value(QStringLiteral("queryFields")).toArray();
            for (const QJsonValue &field : queryFields) {
                const QString key = field.toString().trimmed();
                if (!key.isEmpty())
                    api.queryFields.append(key);
            }
            const QJsonObject fixedQuery = apiObject.value(QStringLiteral("fixedQuery")).toObject();
            for (auto it = fixedQuery.constBegin(); it != fixedQuery.constEnd(); ++it) {
                const QString value = it.value().isDouble()
                    ? QString::number(static_cast<qint64>(it.value().toDouble()))
                    : it.value().toString();
                if (!value.isEmpty())
                    api.fixedQuery.insert(it.key(), value);
            }
            api.createDefaults = apiObject.value(QStringLiteral("createDefaults")).toObject();
            const QJsonObject actionObjects = apiObject.value(QStringLiteral("actions")).toObject();
            for (auto it = actionObjects.constBegin(); it != actionObjects.constEnd(); ++it) {
                const QJsonObject actionObject = it.value().toObject();
                OmcApiActionDef action;
                action.method = actionObject.value(QStringLiteral("method")).toString(action.method).toUpper();
                action.path = actionObject.value(QStringLiteral("path")).toString(api.listPath).trimmed();
                action.specialUpdate = actionObject.value(QStringLiteral("specialUpdate")).toString().trimmed();
                action.body = actionObject.value(QStringLiteral("body")).toObject();
                action.roleModule = actionObject.value(QStringLiteral("roleModule")).toString().trimmed();
                action.userKey = actionObject.value(QStringLiteral("userKey")).toString().trimmed();
                action.queryUserKey = actionObject.value(QStringLiteral("queryUserKey")).toString().trimmed();
                action.label = actionObject.value(QStringLiteral("label")).toString().trimmed();
                const QJsonObject whenObject = actionObject.value(QStringLiteral("when")).toObject();
                if (!whenObject.isEmpty()) {
                    action.whenField = whenObject.value(QStringLiteral("field")).toString().trimmed();
                    action.whenNegate = whenObject.value(QStringLiteral("negate")).toBool(false);
                    const QJsonArray prefixes = whenObject.value(QStringLiteral("prefixes")).toArray();
                    for (const QJsonValue &prefix : prefixes) {
                        const QString text = prefix.toString();
                        if (!text.isEmpty())
                            action.whenPrefixes.append(text);
                    }
                }
                if (!action.path.isEmpty())
                    api.actions.insert(it.key(), action);
            }
            def.api = api;
        }

        const QJsonArray links = object.value(QStringLiteral("links")).toArray();
        for (const QJsonValue &value : links) {
            const QJsonObject linkObject = value.toObject();
            OmcLinkDef link;
            link.id = linkObject.value(QStringLiteral("id")).toString().trimmed();
            link.action = linkObject.value(QStringLiteral("action")).toString().trimmed();
            link.module = linkObject.value(QStringLiteral("module")).toString().trimmed();
            link.foreignKey = linkObject.value(QStringLiteral("foreignKey")).toString().trimmed();
            link.parentField = linkObject.value(QStringLiteral("parentField")).toString().trimmed();
            link.parentIdKey = linkObject.value(QStringLiteral("parentIdKey")).toString().trimmed();
            link.countField = linkObject.value(QStringLiteral("countField")).toString().trimmed();
            link.idField = linkObject.value(QStringLiteral("idField")).toString(QStringLiteral("id")).trimmed();
            link.boundField = linkObject.value(QStringLiteral("boundField")).toString().trimmed();
            const QJsonArray columns = linkObject.value(QStringLiteral("columns")).toArray();
            for (const QJsonValue &column : columns) {
                const QString key = column.toString().trimmed();
                if (!key.isEmpty())
                    link.columns.append(key);
            }
            const QJsonArray clearFields = linkObject.value(QStringLiteral("clearFields")).toArray();
            for (const QJsonValue &field : clearFields) {
                const QString key = field.toString().trimmed();
                if (!key.isEmpty())
                    link.clearFields.append(key);
            }
            const QJsonObject inheritObject = linkObject.value(QStringLiteral("inherit")).toObject();
            for (auto it = inheritObject.constBegin(); it != inheritObject.constEnd(); ++it) {
                const QString parentKey = it.value().toString().trimmed();
                if (!it.key().trimmed().isEmpty() && !parentKey.isEmpty())
                    link.inherit.insert(it.key().trimmed(), parentKey);
            }
            const QJsonArray immutable = linkObject.value(QStringLiteral("immutableInEdit")).toArray();
            for (const QJsonValue &field : immutable) {
                const QString key = field.toString().trimmed();
                if (!key.isEmpty())
                    link.immutableInEdit.append(key);
            }
            link.emptyHint = linkObject.value(QStringLiteral("emptyHint")).toString().trimmed();
            link.title = linkObject.value(QStringLiteral("title")).toString().trimmed();
            link.create = linkObject.value(QStringLiteral("create")).toBool(false);
            link.bind = linkObject.value(QStringLiteral("bind")).toBool(false);
            link.unbindOnly = linkObject.value(QStringLiteral("unbindOnly")).toBool(false);
            link.queryPath = linkObject.value(QStringLiteral("queryPath")).toString().trimmed();
            link.updatePath = linkObject.value(QStringLiteral("updatePath")).toString().trimmed();
            link.updateSpecial = linkObject.value(QStringLiteral("updateSpecial")).toString().trimmed();
            link.queryKey = linkObject.value(QStringLiteral("queryKey")).toString().trimmed();
            link.updateKey = linkObject.value(QStringLiteral("updateKey")).toString().trimmed();
            link.listKey = linkObject.value(QStringLiteral("listKey")).toString().trimmed();
            if (!link.module.isEmpty() && (!link.action.isEmpty() || !link.countField.isEmpty()))
                def.links.append(link);
        }

        QJsonObject schemaObject = object.value(QStringLiteral("schema")).toObject();
        if (schemaObject.isEmpty()) {
            if (error)
                *error = QStringLiteral("模块 %1 缺少 schema 配置").arg(key);
            return false;
        }
        schemaObject.insert(QStringLiteral("name"), key);
        QString schemaError;
        if (!RecordSchema::fromJson(schemaObject, &def.schema, &schemaError)) {
            if (error)
                *error = QStringLiteral("模块 %1 的 schema 配置错误：%2").arg(key, schemaError);
            return false;
        }
        if (def.icon.isEmpty())
            def.icon = def.schema.title.left(1);
        parsed.moduleIndex.insert(key, parsed.modules.size());
        parsed.modules.append(def);
    }

    // 校验分组引用的模块均存在
    for (OmcGroupDef &group : parsed.groups) {
        QStringList valid;
        for (const QString &key : group.modules) {
            if (parsed.moduleIndex.contains(key))
                valid.append(key);
            else
                qWarning("omc.json: 分组「%s」引用了未定义的模块 %s", qPrintable(group.name), qPrintable(key));
        }
        group.modules = valid;
    }

    // 读取示例数据（与配置文件同目录，默认 omc.seed.json）
    const QString seedName = root.value(QStringLiteral("seedFile")).toString(QStringLiteral("omc.seed.json"));
    const QString seedPath = QDir(parsed.configDir).filePath(seedName);
    if (QFileInfo::exists(seedPath)) {
        QString seedError;
        const QString seedText = readTextFile(seedPath, &seedError);
        QJsonParseError seedParseError;
        const QJsonDocument seedDoc = QJsonDocument::fromJson(seedText.toUtf8(), &seedParseError);
        if (seedParseError.error == QJsonParseError::NoError && seedDoc.isObject())
            parsed.seedData = seedDoc.object();
        else
            qWarning("omc.seed.json 解析失败：%s", qPrintable(seedParseError.errorString()));
    }

    *config = parsed;
    return true;
}

const OmcModuleDef *OmcConfig::module(const QString &key) const
{
    const auto it = moduleIndex.constFind(key);
    if (it == moduleIndex.constEnd())
        return nullptr;
    return &modules.at(it.value());
}

const OmcUser *OmcConfig::authenticate(const QString &username, const QString &password) const
{
    for (const OmcUser &user : users) {
        if (user.username == username && user.password == password)
            return &user;
    }
    return nullptr;
}

QString OmcConfig::siteLabel(const OmcSite &site) const
{
    return QStringLiteral("%1 · %2").arg(site.name, site.ip);
}
