/**
* @file
* @brief OmcFakeBackend 实现：用本地 JsonRecordRepository 模拟 OMS 接口响应
* @author wuxw
*/

#include "net/omc_fake_backend.h"

#include "app/omc_config.h"
#include "app/omc_store.h"
#include "model/field.h"
#include "storage/record_repository.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonValue>
#include <QList>
#include <QSaveFile>
#include <QSet>
#include <QStringList>

#include <algorithm>
#include <optional>

namespace {

QJsonObject successEnvelope(const QJsonArray &data, int total = -1, int itemCount = -1)
{
    QJsonObject envelope;
    envelope.insert(QStringLiteral("code"), 0);
    envelope.insert(QStringLiteral("err_msg"), QString());
    envelope.insert(QStringLiteral("data"), data);
    envelope.insert(QStringLiteral("item_cnt"), itemCount >= 0 ? itemCount : data.size());
    if (total >= 0)
        envelope.insert(QStringLiteral("all_cnt"), total);
    return envelope;
}

QJsonObject errorEnvelope(const QString &message, int code = -1)
{
    QJsonObject envelope;
    envelope.insert(QStringLiteral("code"), code);
    envelope.insert(QStringLiteral("err_msg"), message);
    envelope.insert(QStringLiteral("data"), QJsonArray());
    envelope.insert(QStringLiteral("item_cnt"), 0);
    return envelope;
}

qint64 recordId(const QJsonObject &record)
{
    return record.value(QStringLiteral("id")).toVariant().toLongLong();
}

QJsonArray idsFromCsv(const QString &text)
{
    QJsonArray ids;
    for (const QString &part : text.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        bool ok = false;
        const int id = part.trimmed().toInt(&ok);
        if (ok && id > 0)
            ids.append(id);
    }
    return ids;
}

QString csvFromIds(const QJsonArray &ids)
{
    QStringList parts;
    QSet<int> seen;
    for (const QJsonValue &value : ids) {
        const int id = value.toInt();
        if (id > 0 && !seen.contains(id)) {
            seen.insert(id);
            parts.append(QString::number(id));
        }
    }
    std::sort(parts.begin(), parts.end(), [](const QString &a, const QString &b) {
        return a.toInt() < b.toInt();
    });
    return parts.join(QLatin1Char(','));
}

QJsonArray roleBindingRows(const QJsonObject &record)
{
    QJsonArray rows;
    for (const QJsonValue &value : idsFromCsv(record.value(QStringLiteral("role_ids")).toString())) {
        QJsonObject row;
        row.insert(QStringLiteral("role_id"), value);
        rows.append(row);
    }
    return rows;
}

bool patchRecord(RecordRepository *repo, qint64 id, const QJsonObject &patch,
                 QJsonObject *updated, QString *error)
{
    if (!repo) {
        if (error)
            *error = QStringLiteral("本地仓储不可用");
        return false;
    }
    QString localError;
    const std::optional<QJsonObject> existing = repo->findById(id, &localError);
    if (!existing) {
        if (error)
            *error = localError.isEmpty() ? QStringLiteral("记录不存在") : localError;
        return false;
    }
    QJsonObject merged = *existing;
    for (auto it = patch.constBegin(); it != patch.constEnd(); ++it)
        merged.insert(it.key(), it.value());
    const std::optional<QJsonObject> result = repo->update(merged, &localError);
    if (!result) {
        if (error)
            *error = localError.isEmpty() ? QStringLiteral("更新记录失败") : localError;
        return false;
    }
    if (updated)
        *updated = *result;
    if (error)
        error->clear();
    return true;
}

QString moduleError(const OmcStore &store, const QString &moduleKey, const QString &fallback)
{
    const QString error = store.errorFor(moduleKey);
    return error.isEmpty() ? fallback : error;
}

} // namespace

OmcFakeBackend::OmcFakeBackend(const OmcConfig *config, const QString &dataDir, bool seed)
    : m_config(config)
    , m_localStore(std::make_unique<OmcStore>(config, dataDir, seed))
    , m_dataDir(dataDir)
    , m_seed(seed)
{
    // 管理员角色 / 个人交易员与交易员角色 / 机构交易员的本地主键都从 1 开始；
    // 给交易员角色与机构交易员分配独立号段，保证 /data/tradeuser_role 与
    // /data/role_permission 仅凭 role_id / trader_id 也能唯一映射到模块。
    prepareUniqueSeedIds(QStringLiteral("tradeuser_role"), 1000);
    prepareUniqueSeedIds(QStringLiteral("inst_trader"), 1000);
}

OmcFakeBackend::~OmcFakeBackend() = default;

void OmcFakeBackend::prepareUniqueSeedIds(const QString &moduleKey, int idOffset)
{
    if (!m_config || !m_seed || moduleKey.isEmpty())
        return;
    const OmcModuleDef *def = m_config->module(moduleKey);
    if (!def)
        return;
    const QString filePath = QDir(m_dataDir).filePath(moduleKey + QStringLiteral(".json"));
    if (QFileInfo::exists(filePath))
        return;
    const Field *pk = def->schema.primaryKeyField();
    if (!pk || !QDir().mkpath(m_dataDir))
        return;

    QJsonArray rows;
    int nextId = idOffset + 1;
    for (const QJsonValue &value : m_config->seedData.value(moduleKey).toArray()) {
        if (!value.isObject())
            continue;
        QJsonObject row = value.toObject();
        row.insert(pk->key, nextId++);
        rows.append(row);
    }
    if (rows.isEmpty())
        return;

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(QJsonDocument(rows).toJson(QJsonDocument::Indented));
    file.commit();
}

bool OmcFakeBackend::forcePatchRecord(const QString &moduleKey, qint64 id, const QJsonObject &patch,
                                     QString *error)
{
    RecordRepository *repo = repository(moduleKey);
    if (!repo) {
        if (error)
            *error = moduleError(*m_localStore, moduleKey, QStringLiteral("本地仓储不可用"));
        return false;
    }
    const QString path = repo->location();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("无法读取本地数据文件：%1").arg(path);
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    file.close();
    if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
        if (error)
            *error = QStringLiteral("本地数据文件解析失败：%1").arg(path);
        return false;
    }
    QJsonArray rows = document.array();
    bool found = false;
    for (int i = 0; i < rows.size(); ++i) {
        QJsonObject row = rows.at(i).toObject();
        if (recordId(row) != id)
            continue;
        // 绑定关系字段在编辑表单中不可见，但服务端接口允许维护；这里模拟服务端写入。
        for (auto it = patch.constBegin(); it != patch.constEnd(); ++it)
            row.insert(it.key(), it.value());
        rows.replace(i, row);
        found = true;
        break;
    }
    if (!found) {
        if (error)
            *error = QStringLiteral("本地记录不存在（编号 %1）").arg(id);
        return false;
    }
    QSaveFile save(path);
    if (!save.open(QIODevice::WriteOnly)) {
        if (error)
            *error = QStringLiteral("无法写入本地数据文件：%1").arg(path);
        return false;
    }
    save.write(QJsonDocument(rows).toJson(QJsonDocument::Indented));
    if (!save.commit()) {
        if (error)
            *error = QStringLiteral("写入本地数据文件失败：%1").arg(path);
        return false;
    }
    const RecordSchema schema = repo->schema();
    repo->close();
    if (!repo->open(path, schema, error))
        return false;
    if (error)
        error->clear();
    return true;
}

void OmcFakeBackend::resetSession()
{
    m_lastModuleByPath.clear();
    m_lastRoleModule.clear();
    m_lastTraderModule.clear();
}

QJsonObject OmcFakeBackend::handle(const QByteArray &method, const QString &path, const QJsonObject *body,
                                  const QMultiMap<QString, QString> &params)
{
    if (method == "POST" && path == QLatin1String("/login"))
        return handleLogin(body);
    if (method == "GET" && path == QLatin1String("/data/permission"))
        return handlePermissionCatalog();
    if (path == QLatin1String("/data/role_permission"))
        return handleRolePermission(method, body, params);
    if (path == QLatin1String("/data/adminuser_role"))
        return handleAdminUserRole(method, body, params);
    if (path == QLatin1String("/data/tradeuser_role"))
        return handleTradeUserRole(method, body, params);
    if (path == QLatin1String("/data/tradeuser_account"))
        return handleIndiTraderAccountLinks(method, body);
    if (path == QLatin1String("/data/pro_tradeuser_account"))
        return handleInstTraderAccountLinks(method, body, params);
    if (path == QLatin1String("/data/tradeuser_group"))
        return handleInstTraderVipLinks(method, body, params);
    if (method == "GET" && path == QLatin1String("/data/account") && params.contains(QStringLiteral("trader_id")))
        return handleIndiTraderAccounts(params);
    if (method == "GET")
        return handleList(path, params);
    if (method == "POST" || method == "PUT" || method == "DELETE")
        return handleWrite(method, path, body, params);
    return errorEnvelope(QStringLiteral("FAKE_DATA_MODE 不支持接口：%1 %2").arg(QString::fromLatin1(method), path));
}

QJsonObject OmcFakeBackend::handleLogin(const QJsonObject *body)
{
    const QString username = body ? body->value(QStringLiteral("username")).toString() : QString();
    const QString password = body ? body->value(QStringLiteral("password")).toString() : QString();
    const OmcUser *user = m_config ? m_config->authenticate(username, password) : nullptr;
    if (!user)
        return errorEnvelope(QStringLiteral("账号或密码错误"), -3);

    QJsonArray permissions;
    if (user->role.contains(QStringLiteral("管理员"))) {
        permissions.append(10000);
        permissions.append(10001);
    } else {
        permissions.append(10001);
    }
    QJsonObject info;
    info.insert(QStringLiteral("username"), user->username);
    info.insert(QStringLiteral("name"), user->name);
    info.insert(QStringLiteral("user_permissions"), permissions);
    QJsonArray data;
    data.append(info);
    return successEnvelope(data, data.size(), data.size());
}

QJsonObject OmcFakeBackend::handleList(const QString &path, const QMultiMap<QString, QString> &params)
{
    const OmcModuleDef *def = moduleForList(path, params);
    if (!def)
        return errorEnvelope(QStringLiteral("FAKE_DATA_MODE 未映射查询接口：%1").arg(path));

    m_lastModuleByPath.insert(path, def->key);
    if (def->key == QLatin1String("indi_trader") || def->key == QLatin1String("inst_trader"))
        m_lastTraderModule = def->key;
    if (def->key == QLatin1String("adminuser_role") || def->key == QLatin1String("tradeuser_role"))
        m_lastRoleModule = def->key;

    RecordRepository *repo = repository(def->key);
    if (!repo)
        return errorEnvelope(moduleError(*m_localStore, def->key, QStringLiteral("本地仓储不可用")));

    RecordQuery query;
    query.dateField = def->api.dateRange ? def->api.dateField : QString();
    query.limit = -1;
    for (auto it = params.constBegin(); it != params.constEnd(); ++it) {
        const QString &key = it.key();
        const QString &value = it.value();
        if (key == QLatin1String("offset"))
            query.offset = value.toInt();
        else if (key == QLatin1String("limit"))
            query.limit = value.toInt();
        else if (key == QLatin1String("begin_date"))
            query.beginDate = value;
        else if (key == QLatin1String("end_date"))
            query.endDate = value;
        else if (key == QLatin1String("special_update"))
            continue;
        else if (def->api.fixedQuery.contains(key) && def->api.fixedQuery.value(key) == value)
            continue;
        else if (def->key == QLatin1String("sec_info") && key == QLatin1String("stock_code"))
            query.filters.insert(QStringLiteral("security_code"), value);
        else
            query.filters.insert(key, value);
    }
    if (query.hasFilters()) {
        query.offset = 0;
        query.limit = -1;
    }

    QString error;
    RecordPage page = repo->queryPage(query, &error);
    if (!error.isEmpty())
        return errorEnvelope(error);

    // 让关联数量与本地仓储中的实际子记录/绑定关系保持一致
    QList<QJsonObject> rows = page.rows;
    if (def->key == QLatin1String("indi_trader")) {
        if (RecordRepository *accounts = repository(QStringLiteral("indi_acct"))) {
            const QList<QJsonObject> allAccounts = accounts->list();
            for (QJsonObject &row : rows) {
                int count = 0;
                for (const QJsonObject &account : allAccounts) {
                    if (account.value(QStringLiteral("trader_username")).toString()
                        == row.value(QStringLiteral("username")).toString())
                        ++count;
                }
                row.insert(QStringLiteral("acc_count"), count);
            }
        }
    } else if (def->key == QLatin1String("product")) {
        if (RecordRepository *accounts = repository(QStringLiteral("product_acct"))) {
            const QList<QJsonObject> allAccounts = accounts->list();
            for (QJsonObject &row : rows) {
                int count = 0;
                for (const QJsonObject &account : allAccounts) {
                    if (account.value(QStringLiteral("cust_id")).toVariant().toLongLong() == recordId(row))
                        ++count;
                }
                row.insert(QStringLiteral("acc_count"), count);
            }
        }
    } else if (def->key == QLatin1String("institution")) {
        const QList<QJsonObject> products = repository(QStringLiteral("product"))
            ? repository(QStringLiteral("product"))->list() : QList<QJsonObject>();
        const QList<QJsonObject> traders = repository(QStringLiteral("inst_trader"))
            ? repository(QStringLiteral("inst_trader"))->list() : QList<QJsonObject>();
        for (QJsonObject &row : rows) {
            const QString name = row.value(QStringLiteral("full_name")).toString();
            int productCount = 0;
            int traderCount = 0;
            for (const QJsonObject &product : products) {
                if (product.value(QStringLiteral("institution_id")).toString() == name)
                    ++productCount;
            }
            for (const QJsonObject &trader : traders) {
                if (trader.value(QStringLiteral("institution_id")).toString() == name)
                    ++traderCount;
            }
            row.insert(QStringLiteral("cust_count"), productCount);
            row.insert(QStringLiteral("tradeuser_count"), traderCount);
        }
    }

    QJsonArray data;
    for (const QJsonObject &row : rows)
        data.append(row);
    return successEnvelope(data, page.totalCount, data.size());
}

QJsonObject OmcFakeBackend::handleWrite(const QByteArray &method, const QString &path, const QJsonObject *body,
                                       const QMultiMap<QString, QString> &params)
{
    const OmcModuleDef *def = moduleForWrite(method, path, body);
    if (!def)
        return errorEnvelope(QStringLiteral("FAKE_DATA_MODE 未映射写接口：%1 %2")
                                 .arg(QString::fromLatin1(method), path));
    RecordRepository *repo = repository(def->key);
    if (!repo)
        return errorEnvelope(moduleError(*m_localStore, def->key, QStringLiteral("本地仓储不可用")));

    QString error;
    if (method == "POST") {
        const std::optional<QJsonObject> inserted = repo->insert(body ? *body : QJsonObject(), &error);
        if (!inserted)
            return errorEnvelope(error.isEmpty() ? QStringLiteral("新增失败") : error);
        QJsonArray data;
        data.append(*inserted);
        QJsonObject envelope = successEnvelope(data, 1, 1);
        envelope.insert(QStringLiteral("insert_id"), recordId(*inserted));
        m_lastModuleByPath.insert(path, def->key);
        return envelope;
    }
    if (method == "PUT") {
        if (!body)
            return errorEnvelope(QStringLiteral("更新请求缺少请求体"));
        const qint64 id = body->value(QStringLiteral("id")).toVariant().toLongLong();
        if (id <= 0)
            return errorEnvelope(QStringLiteral("更新请求缺少记录编号"));
        QJsonObject updated;
        if (!patchRecord(repo, id, *body, &updated, &error))
            return errorEnvelope(error);
        QJsonArray data;
        data.append(updated);
        m_lastModuleByPath.insert(path, def->key);
        return successEnvelope(data, 1, 1);
    }

    const Field *pk = repo->schema().primaryKeyField();
    const QString idKey = pk ? pk->key : QStringLiteral("id");
    const qint64 id = params.value(idKey).toLongLong();
    if (id <= 0)
        return errorEnvelope(QStringLiteral("删除请求缺少记录编号"));
    if (!repo->remove(id, &error))
        return errorEnvelope(error.isEmpty() ? QStringLiteral("删除失败") : error);
    m_lastModuleByPath.insert(path, def->key);
    return successEnvelope(QJsonArray(), 0, 0);
}

QJsonObject OmcFakeBackend::handlePermissionCatalog() const
{
    QJsonArray data;
    int fallbackId = 1;
    for (auto it = m_config->permissions.constBegin(); it != m_config->permissions.constEnd(); ++it) {
        for (const OmcPermission &permission : it.value()) {
            QJsonObject row;
            row.insert(QStringLiteral("id"), permission.id > 0 ? permission.id : fallbackId);
            row.insert(QStringLiteral("category"), permission.category);
            row.insert(QStringLiteral("name"), permission.name);
            row.insert(QStringLiteral("info"), permission.info);
            row.insert(QStringLiteral("permission_id"), permission.permissionId);
            row.insert(QStringLiteral("state"), permission.state);
            data.append(row);
            ++fallbackId;
        }
    }
    return successEnvelope(data, data.size(), data.size());
}

QJsonObject OmcFakeBackend::handleRolePermission(const QByteArray &method, const QJsonObject *body,
                                                const QMultiMap<QString, QString> &params)
{
    qint64 roleId = 0;
    if (method == "GET")
        roleId = params.value(QStringLiteral("role_id")).toLongLong();
    else if (body)
        roleId = body->value(QStringLiteral("role_id")).toVariant().toLongLong();
    if (roleId <= 0)
        return errorEnvelope(QStringLiteral("角色权限接口缺少 role_id"));

    const OmcModuleDef *def = activeRoleModule(roleId);
    RecordRepository *repo = def ? repository(def->key) : nullptr;
    if (!repo)
        return errorEnvelope(QStringLiteral("角色权限接口找不到对应角色 %1").arg(roleId));

    if (method == "GET") {
        QString error;
        const std::optional<QJsonObject> role = repo->findById(roleId, &error);
        if (!role)
            return errorEnvelope(error);
        QJsonObject row;
        row.insert(QStringLiteral("role_id"), roleId);
        row.insert(QStringLiteral("permission_id"),
                   idsFromCsv(role->value(QStringLiteral("permission_ids")).toString()));
        QJsonArray data;
        data.append(row);
        return successEnvelope(data, 1, 1);
    }
    if (method == "PUT") {
        const QJsonArray ids = body ? body->value(QStringLiteral("permission_id_list")).toArray() : QJsonArray();
        QJsonObject patch;
        patch.insert(QStringLiteral("permission_ids"), csvFromIds(ids));
        QString error;
        if (!patchRecord(repo, roleId, patch, nullptr, &error))
            return errorEnvelope(error);
        return successEnvelope(QJsonArray(), 1, 1);
    }
    return errorEnvelope(QStringLiteral("角色权限接口不支持方法：%1").arg(QString::fromLatin1(method)));
}

QJsonObject OmcFakeBackend::handleAdminUserRole(const QByteArray &method, const QJsonObject *body,
                                               const QMultiMap<QString, QString> &params)
{
    RecordRepository *repo = repository(QStringLiteral("operator"));
    if (!repo)
        return errorEnvelope(QStringLiteral("管理员仓储不可用"));
    qint64 userId = 0;
    if (method == "GET")
        userId = params.value(QStringLiteral("adminuser_id")).toLongLong();
    else if (body)
        userId = body->value(QStringLiteral("admin_user_id")).toVariant().toLongLong();
    if (userId <= 0)
        return errorEnvelope(QStringLiteral("管理员角色接口缺少用户编号"));

    QString error;
    if (method == "GET") {
        const std::optional<QJsonObject> user = repo->findById(userId, &error);
        if (!user)
            return errorEnvelope(error);
        const QJsonArray rows = roleBindingRows(*user);
        return successEnvelope(rows, rows.size(), rows.size());
    }
    if (method == "PUT") {
        const QJsonArray ids = body ? body->value(QStringLiteral("role_id_list")).toArray() : QJsonArray();
        QJsonObject patch;
        patch.insert(QStringLiteral("role_ids"), csvFromIds(ids));
        if (!patchRecord(repo, userId, patch, nullptr, &error))
            return errorEnvelope(error);
        return successEnvelope(QJsonArray(), 1, 1);
    }
    return errorEnvelope(QStringLiteral("管理员角色接口不支持方法：%1").arg(QString::fromLatin1(method)));
}

QJsonObject OmcFakeBackend::handleTradeUserRole(const QByteArray &method, const QJsonObject *body,
                                               const QMultiMap<QString, QString> &params)
{
    qint64 userId = 0;
    if (method == "GET")
        userId = params.value(QStringLiteral("trader_id")).toLongLong();
    else if (body)
        userId = body->value(QStringLiteral("trader_id")).toVariant().toLongLong();
    if (userId <= 0)
        return errorEnvelope(QStringLiteral("交易员角色接口缺少交易员编号"));
    const OmcModuleDef *def = activeTraderModule(userId);
    RecordRepository *repo = def ? repository(def->key) : nullptr;
    if (!repo)
        return errorEnvelope(QStringLiteral("交易员角色接口找不到对应交易员 %1").arg(userId));

    QString error;
    if (method == "GET") {
        const std::optional<QJsonObject> user = repo->findById(userId, &error);
        if (!user)
            return errorEnvelope(error);
        const QJsonArray rows = roleBindingRows(*user);
        return successEnvelope(rows, rows.size(), rows.size());
    }
    if (method == "PUT") {
        const QJsonArray ids = body ? body->value(QStringLiteral("role_id_list")).toArray() : QJsonArray();
        QJsonObject patch;
        patch.insert(QStringLiteral("role_ids"), csvFromIds(ids));
        if (!patchRecord(repo, userId, patch, nullptr, &error))
            return errorEnvelope(error);
        return successEnvelope(QJsonArray(), 1, 1);
    }
    return errorEnvelope(QStringLiteral("交易员角色接口不支持方法：%1").arg(QString::fromLatin1(method)));
}

QJsonObject OmcFakeBackend::handleIndiTraderAccounts(const QMultiMap<QString, QString> &params)
{
    const qint64 traderId = params.value(QStringLiteral("trader_id")).toLongLong();
    RecordRepository *traderRepo = repository(QStringLiteral("indi_trader"));
    RecordRepository *accountRepo = repository(QStringLiteral("indi_acct"));
    if (!traderRepo || !accountRepo)
        return errorEnvelope(QStringLiteral("个人交易员 / 个人资金账号仓储不可用"));
    QString error;
    const std::optional<QJsonObject> trader = traderRepo->findById(traderId, &error);
    if (!trader)
        return errorEnvelope(error.isEmpty() ? QStringLiteral("个人交易员不存在") : error);
    const QString username = trader->value(QStringLiteral("username")).toString();
    QJsonArray data;
    for (const QJsonObject &account : accountRepo->list()) {
        if (account.value(QStringLiteral("trader_username")).toString() == username)
            data.append(account);
    }
    return successEnvelope(data, data.size(), data.size());
}

QJsonObject OmcFakeBackend::handleIndiTraderAccountLinks(const QByteArray &method, const QJsonObject *body)
{
    if (method != "PUT")
        return errorEnvelope(QStringLiteral("个人交易员资金账号绑定接口不支持方法：%1")
                                 .arg(QString::fromLatin1(method)));
    if (!body)
        return errorEnvelope(QStringLiteral("绑定请求缺少请求体"));
    const qint64 traderId = body->value(QStringLiteral("trader_id")).toVariant().toLongLong();
    RecordRepository *traderRepo = repository(QStringLiteral("indi_trader"));
    RecordRepository *accountRepo = repository(QStringLiteral("indi_acct"));
    if (!traderRepo || !accountRepo)
        return errorEnvelope(QStringLiteral("个人交易员 / 个人资金账号仓储不可用"));
    QString error;
    const std::optional<QJsonObject> trader = traderRepo->findById(traderId, &error);
    if (!trader)
        return errorEnvelope(error.isEmpty() ? QStringLiteral("个人交易员不存在") : error);
    const QString username = trader->value(QStringLiteral("username")).toString();
    const QString name = trader->value(QStringLiteral("name")).toString();

    QSet<qint64> keep;
    for (const QJsonValue &value : body->value(QStringLiteral("account_id_list")).toArray())
        keep.insert(value.toVariant().toLongLong());

    const QList<QJsonObject> accounts = accountRepo->list();
    for (const QJsonObject &account : accounts) {
        const qint64 id = recordId(account);
        const bool currentlyBound = account.value(QStringLiteral("trader_username")).toString() == username;
        const bool shouldBind = keep.contains(id);
        if (shouldBind == currentlyBound)
            continue;
        QJsonObject patch;
        patch.insert(QStringLiteral("trader_id"), shouldBind ? traderId : 0);
        patch.insert(QStringLiteral("trader_username"), shouldBind ? username : QString());
        patch.insert(QStringLiteral("trader_name"), shouldBind ? name : QString());
        if (!forcePatchRecord(QStringLiteral("indi_acct"), id, patch, &error))
            return errorEnvelope(error);
    }
    return successEnvelope(QJsonArray(), 1, 1);
}

QJsonObject OmcFakeBackend::handleInstTraderAccountLinks(const QByteArray &method, const QJsonObject *body,
                                                         const QMultiMap<QString, QString> &params)
{
    RecordRepository *accountRepo = repository(QStringLiteral("product_acct"));
    if (!accountRepo)
        return errorEnvelope(QStringLiteral("产品资金账号仓储不可用"));

    if (method == "GET") {
        const qint64 traderId = params.value(QStringLiteral("trader_id")).toLongLong();
        QJsonArray data;
        for (const QJsonObject &account : accountRepo->list()) {
            QJsonObject row = account;
            const bool bound = row.value(QStringLiteral("trader_id")).toVariant().toLongLong() == traderId
                && traderId > 0;
            row.insert(QStringLiteral("is_binding"), bound ? 1 : 0);
            data.append(row);
        }
        return successEnvelope(data, data.size(), data.size());
    }
    if (method == "PUT") {
        if (!body)
            return errorEnvelope(QStringLiteral("绑定请求缺少请求体"));
        const qint64 traderId = body->value(QStringLiteral("trader_id")).toVariant().toLongLong();
        QSet<qint64> keep;
        for (const QJsonValue &value : body->value(QStringLiteral("account_id_list")).toArray())
            keep.insert(value.toVariant().toLongLong());
        QString error;
        const QList<QJsonObject> accounts = accountRepo->list();
        for (const QJsonObject &account : accounts) {
            const qint64 id = recordId(account);
            const qint64 current = account.value(QStringLiteral("trader_id")).toVariant().toLongLong();
            const bool shouldBind = keep.contains(id);
            if (shouldBind) {
                if (current == traderId)
                    continue;
                QJsonObject patch;
                patch.insert(QStringLiteral("trader_id"), traderId);
                if (!forcePatchRecord(QStringLiteral("product_acct"), id, patch, &error))
                    return errorEnvelope(error);
            } else if (current == traderId) {
                QJsonObject patch;
                patch.insert(QStringLiteral("trader_id"), 0);
                if (!forcePatchRecord(QStringLiteral("product_acct"), id, patch, &error))
                    return errorEnvelope(error);
            }
        }
        return successEnvelope(QJsonArray(), 1, 1);
    }
    return errorEnvelope(QStringLiteral("机构交易员资金账号绑定接口不支持方法：%1")
                             .arg(QString::fromLatin1(method)));
}

QJsonObject OmcFakeBackend::handleInstTraderVipLinks(const QByteArray &method, const QJsonObject *body,
                                                     const QMultiMap<QString, QString> &params)
{
    RecordRepository *traderRepo = repository(QStringLiteral("inst_trader"));
    if (!traderRepo)
        return errorEnvelope(QStringLiteral("机构交易员仓储不可用"));

    if (method == "GET") {
        const qint64 traderId = params.value(QStringLiteral("trader_id")).toLongLong();
        QJsonArray data;
        for (const QJsonObject &trader : traderRepo->list()) {
            if (recordId(trader) == traderId)
                continue;
            QJsonObject row = trader;
            const bool bound = row.value(QStringLiteral("leader_id")).toVariant().toLongLong() == traderId
                && traderId > 0;
            row.insert(QStringLiteral("is_binding"), bound ? 1 : 0);
            data.append(row);
        }
        return successEnvelope(data, data.size(), data.size());
    }
    if (method == "PUT") {
        if (!body)
            return errorEnvelope(QStringLiteral("绑定请求缺少请求体"));
        const qint64 traderId = body->value(QStringLiteral("trader_id")).toVariant().toLongLong();
        QSet<qint64> keep;
        for (const QJsonValue &value : body->value(QStringLiteral("leader_trade_id_list")).toArray())
            keep.insert(value.toVariant().toLongLong());
        QString error;
        const QList<QJsonObject> traders = traderRepo->list();
        for (const QJsonObject &trader : traders) {
            const qint64 id = recordId(trader);
            if (id == traderId)
                continue;
            const qint64 current = trader.value(QStringLiteral("leader_id")).toVariant().toLongLong();
            const bool shouldBind = keep.contains(id);
            if (shouldBind) {
                if (current == traderId)
                    continue;
                QJsonObject patch;
                patch.insert(QStringLiteral("leader_id"), traderId);
                if (!forcePatchRecord(QStringLiteral("inst_trader"), id, patch, &error))
                    return errorEnvelope(error);
            } else if (current == traderId) {
                QJsonObject patch;
                patch.insert(QStringLiteral("leader_id"), 0);
                if (!forcePatchRecord(QStringLiteral("inst_trader"), id, patch, &error))
                    return errorEnvelope(error);
            }
        }
        return successEnvelope(QJsonArray(), 1, 1);
    }
    return errorEnvelope(QStringLiteral("机构交易员大V绑定接口不支持方法：%1")
                             .arg(QString::fromLatin1(method)));
}

const OmcModuleDef *OmcFakeBackend::moduleForList(const QString &path,
                                                 const QMultiMap<QString, QString> &params) const
{
    if (!m_config)
        return nullptr;
    const OmcModuleDef *best = nullptr;
    int bestScore = -1;
    for (const OmcModuleDef &def : m_config->modules) {
        if (!def.api.enabled || def.api.listPath != path)
            continue;
        bool matches = true;
        for (auto it = def.api.fixedQuery.constBegin(); it != def.api.fixedQuery.constEnd(); ++it) {
            if (params.value(it.key()) != it.value()) {
                matches = false;
                break;
            }
        }
        if (!matches)
            continue;
        const int score = def.api.fixedQuery.size();
        if (score > bestScore) {
            best = &def;
            bestScore = score;
        }
    }
    if (best)
        return best;
    if (const OmcModuleDef *hint = m_config->module(m_lastModuleByPath.value(path))) {
        if (hint->api.listPath == path)
            return hint;
    }
    return nullptr;
}

const OmcModuleDef *OmcFakeBackend::moduleForWrite(const QByteArray &method, const QString &path,
                                                  const QJsonObject *body) const
{
    if (!m_config)
        return nullptr;
    const QString methodText = QString::fromLatin1(method);
    auto candidatesFor = [&]() {
        QList<const OmcModuleDef *> result;
        for (const OmcModuleDef &def : m_config->modules) {
            if (!def.api.enabled)
                continue;
            const QString target = methodText == QLatin1String("POST") ? def.api.createPath
                : methodText == QLatin1String("PUT") ? def.api.updatePath
                                                      : def.api.deletePath;
            if (target == path)
                result.append(&def);
        }
        return result;
    };
    const QList<const OmcModuleDef *> candidates = candidatesFor();
    if (candidates.isEmpty())
        return nullptr;

    auto containsCandidate = [&](const OmcModuleDef *def) {
        return def && candidates.contains(def);
    };

    if (path == QLatin1String("/data/account")) {
        if (body && body->contains(QStringLiteral("cust_id"))) {
            const int custId = body->value(QStringLiteral("cust_id")).toInt();
            const OmcModuleDef *byCust = m_config->module(custId == 0 ? QStringLiteral("legacy_acct")
                                                        : custId == -1 ? QStringLiteral("indi_acct")
                                                                       : QStringLiteral("product_acct"));
            if (containsCandidate(byCust))
                return byCust;
        }
    }
    if (body) {
        const qint64 id = body->value(QStringLiteral("id")).toVariant().toLongLong();
        if (id > 0) {
            const OmcModuleDef *match = nullptr;
            int matchCount = 0;
            for (const OmcModuleDef *def : candidates) {
                RecordRepository *repo = repository(def->key);
                if (repo && repo->findById(id)) {
                    ++matchCount;
                    match = def;
                    if (matchCount > 1)
                        break;
                }
            }
            if (matchCount == 1)
                return match;
        }
    }
    if (const OmcModuleDef *hint = m_config->module(m_lastModuleByPath.value(path))) {
        if (containsCandidate(hint))
            return hint;
    }
    if (path == QLatin1String("/data/account")) {
        if (const OmcModuleDef *product = m_config->module(QStringLiteral("product_acct"))) {
            if (containsCandidate(product))
                return product;
        }
    }
    return candidates.first();
}

const OmcModuleDef *OmcFakeBackend::activeRoleModule(qint64 roleId) const
{
    if (!m_config)
        return nullptr;
    auto exists = [&](const QString &key) {
        const OmcModuleDef *def = m_config->module(key);
        RecordRepository *repo = repository(key);
        return def && repo && repo->findById(roleId).has_value();
    };
    if (!m_lastRoleModule.isEmpty() && exists(m_lastRoleModule))
        return m_config->module(m_lastRoleModule);
    const bool inAdmin = exists(QStringLiteral("adminuser_role"));
    const bool inTrade = exists(QStringLiteral("tradeuser_role"));
    if (inAdmin && !inTrade)
        return m_config->module(QStringLiteral("adminuser_role"));
    if (inTrade && !inAdmin)
        return m_config->module(QStringLiteral("tradeuser_role"));
    return m_config->module(QStringLiteral("adminuser_role"));
}

const OmcModuleDef *OmcFakeBackend::activeTraderModule(qint64 traderId) const
{
    if (!m_config)
        return nullptr;
    auto exists = [&](const QString &key) {
        RecordRepository *repo = repository(key);
        return repo && repo->findById(traderId).has_value();
    };
    if (!m_lastTraderModule.isEmpty() && exists(m_lastTraderModule))
        return m_config->module(m_lastTraderModule);
    const bool inIndi = exists(QStringLiteral("indi_trader"));
    const bool inInst = exists(QStringLiteral("inst_trader"));
    if (inIndi && !inInst)
        return m_config->module(QStringLiteral("indi_trader"));
    if (inInst && !inIndi)
        return m_config->module(QStringLiteral("inst_trader"));
    return m_config->module(QStringLiteral("indi_trader"));
}

RecordRepository *OmcFakeBackend::repository(const QString &moduleKey) const
{
    return m_localStore ? m_localStore->repository(moduleKey) : nullptr;
}
