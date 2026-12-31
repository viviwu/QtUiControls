/**
* @file
* @brief OmcRemoteRepository 实现
* @author wuxw
*/

#include "net/omc_remote_repository.h"

#include "model/field.h"
#include "net/omc_api_client.h"

#include <QDate>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QStringList>

#include <cmath>

namespace {

QString scalarText(const QJsonValue &value)
{
    if (value.isString())
        return value.toString();
    if (value.isDouble()) {
        const double number = value.toDouble();
        // 接口的 17 位时间戳（yyyyMMddHHmmsszzz，约 2.0e16）超过 double 的 2^53 精确整数范围，
        // 但仍远小于 qint64 上限：按整数输出完整数字，避免 'g' 格式退化成科学计数法导致时间解析失败
        if (std::floor(number) == number && number > -9.0e18 && number < 9.0e18)
            return QString::number(static_cast<qint64>(number));
        return QString::number(number, 'g', 17);
    }
    if (value.isBool())
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    if (value.isArray()) {
        QStringList parts;
        const QJsonArray array = value.toArray();
        for (const QJsonValue &item : array)
            parts.append(scalarText(item));
        return parts.join(QLatin1Char(','));
    }
    if (value.isObject())
        return QString::fromUtf8(QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact));
    return QString();
}

int toIntValue(const QJsonValue &value)
{
    if (value.isDouble())
        return static_cast<int>(std::llround(value.toDouble()));
    if (value.isString())
        return value.toString().trimmed().toInt();
    if (value.isBool())
        return value.toBool() ? 1 : 0;
    return 0;
}

double toDoubleValue(const QJsonValue &value)
{
    if (value.isDouble())
        return value.toDouble();
    if (value.isString())
        return value.toString().trimmed().toDouble();
    if (value.isBool())
        return value.toBool() ? 1.0 : 0.0;
    return 0.0;
}

bool toBoolValue(const QJsonValue &value)
{
    if (value.isBool())
        return value.toBool();
    if (value.isDouble())
        return value.toDouble() != 0.0;
    if (value.isString()) {
        const QString text = value.toString().trimmed().toLower();
        return text == QLatin1String("true") || text == QLatin1String("1")
            || text == QLatin1String("yes");
    }
    return false;
}

/// 数字时间戳（yyyyMMddHHmmss / yyyyMMddHHmmsszzz）或常见日期文本 → ISO 8601
QString toIsoDateTime(const QJsonValue &value)
{
    QString text = scalarText(value).trimmed();
    if (text.isEmpty())
        return text;

    static const QRegularExpression digitsOnly(QStringLiteral("^\\d{14,17}$"));
    if (digitsOnly.match(text).hasMatch()) {
        QDateTime dateTime = QDateTime::fromString(text.left(14), QStringLiteral("yyyyMMddHHmmss"));
        if (dateTime.isValid()) {
            if (text.length() >= 17)
                dateTime = dateTime.addMSecs(text.mid(14, 3).toInt());
            return dateTime.toString(Qt::ISODate);
        }
    }

    QDateTime dateTime = QDateTime::fromString(text, Qt::ISODate);
    if (!dateTime.isValid())
        dateTime = QDateTime::fromString(text, QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    if (!dateTime.isValid())
        dateTime = QDateTime::fromString(text, QStringLiteral("yyyyMMddHHmmss"));
    if (dateTime.isValid())
        return dateTime.toString(Qt::ISODate);
    return text;
}

QString toIsoDate(const QJsonValue &value)
{
    const QString text = scalarText(value).trimmed();
    if (text.isEmpty())
        return text;
    const QString iso = toIsoDateTime(value);
    if (iso.length() >= 10 && iso.at(4) == QLatin1Char('-'))
        return iso.left(10);
    const QDate date = QDate::fromString(text.left(8), QStringLiteral("yyyyMMdd"));
    return date.isValid() ? date.toString(Qt::ISODate) : text;
}

} // namespace

OmcRemoteRepository::OmcRemoteRepository(OmcApiClient *client, const OmcApiDef &api)
    : m_client(client)
    , m_api(api)
{
}

bool OmcRemoteRepository::openStorage(const QString &location, QString *error)
{
    if (!m_client) {
        setError(error, QStringLiteral("未初始化接口客户端"));
        return false;
    }
    if (m_api.listPath.isEmpty()) {
        setError(error, QStringLiteral("模块 %1 未配置接口路径").arg(location));
        return false;
    }
    m_moduleKey = location;
    return true;
}

void OmcRemoteRepository::closeStorage()
{
    m_moduleKey.clear();
}

QString OmcRemoteRepository::describe(const OmcApiResponse &response) const
{
    const QString message = response.message();
    return message.isEmpty() ? QStringLiteral("接口调用失败") : message;
}

OmcApiResponse OmcRemoteRepository::send(const QString &method, const QString &path,
                                         const QJsonObject *body,
                                         const QMultiMap<QString, QString> &params) const
{
    if (!m_client)
        return OmcApiResponse();
    if (method == QLatin1String("GET"))
        return m_client->get(path, params);
    if (method == QLatin1String("POST"))
        return m_client->post(path, body ? *body : QJsonObject(), params);
    if (method == QLatin1String("PUT"))
        return m_client->put(path, body ? *body : QJsonObject(), params);
    if (method == QLatin1String("DELETE"))
        return m_client->remove(path, params);

    OmcApiResponse response;
    response.errMsg = QStringLiteral("不支持的请求方法：%1").arg(method);
    return response;
}

QMultiMap<QString, QString> OmcRemoteRepository::buildParams(const RecordQuery &query, bool paging) const
{
    QMultiMap<QString, QString> params;
    for (auto it = m_api.fixedQuery.constBegin(); it != m_api.fixedQuery.constEnd(); ++it)
        params.insert(it.key(), it.value());

    if (m_api.dateRange) {
        const QString begin = query.beginDate.isEmpty() ? QStringLiteral("20230101") : query.beginDate;
        const QString end = query.endDate.isEmpty() ? QDate::currentDate().toString(QStringLiteral("yyyyMMdd"))
                                                    : query.endDate;
        params.insert(QStringLiteral("begin_date"), begin);
        params.insert(QStringLiteral("end_date"), end);
    }

    for (auto it = query.filters.constBegin(); it != query.filters.constEnd(); ++it) {
        const QString value = it.value().trimmed();
        if (!value.isEmpty())
            params.insert(it.key(), value);
    }

    if (paging && !query.hasFilters()) {
        // 与旧客户端一致：带字段条件时由服务端一次返回全部匹配记录，不带 offset/limit
        params.insert(QStringLiteral("offset"), QString::number(qMax(0, query.offset)));
        const int limit = query.limit > 0 ? query.limit : 10000;
        params.insert(QStringLiteral("limit"), QString::number(limit));
    }
    return params;
}

QJsonObject OmcRemoteRepository::normalizeApiRecord(const QJsonObject &raw) const
{
    QJsonObject record;
    const RecordSchema &recordSchema = schema();
    for (const Field &field : recordSchema.fields) {
        if (!raw.contains(field.key))
            continue;
        const QJsonValue value = raw.value(field.key);
        if (field.tableStyle == TableStyle::Masked) {
            // 密码类敏感字段不回传、不落表，仅以掩码占位
            record.insert(field.key, QString());
            continue;
        }
        switch (field.type) {
        case FieldType::String:
        case FieldType::OptionStr:
            record.insert(field.key, scalarText(value));
            break;
        case FieldType::Int:
        case FieldType::Enum:
            record.insert(field.key, toIntValue(value));
            break;
        case FieldType::Double:
            record.insert(field.key, toDoubleValue(value));
            break;
        case FieldType::Bool:
            record.insert(field.key, toBoolValue(value));
            break;
        case FieldType::Date:
            record.insert(field.key, toIsoDate(value));
            break;
        case FieldType::DateTime:
            record.insert(field.key, toIsoDateTime(value));
            break;
        }
    }
    return record;
}

RecordPage OmcRemoteRepository::queryPage(const RecordQuery &query, QString *error) const
{
    RecordPage page;
    if (!m_client || m_api.listPath.isEmpty()) {
        setError(error, QStringLiteral("模块未配置接口路径"));
        return page;
    }
    if (m_api.requireFilter && !query.hasFilters()) {
        // 接口要求必须带条件字段（如 /data/sec_info 需要 stock_code）：未填条件时不发请求
        if (error)
            error->clear();
        return page;
    }

    const OmcApiResponse response = m_client->get(m_api.listPath, buildParams(query, true));
    if (!response.ok()) {
        setError(error, describe(response));
        return page;
    }

    const QJsonArray rows = response.data;
    page.rows.reserve(rows.size());
    for (const QJsonValue &value : rows) {
        if (value.isObject())
            page.rows.append(normalizeApiRecord(value.toObject()));
    }

    // 旧客户端以 item_cnt 作为总数；新版接口在分页查询时同时返回 all_cnt（总条数）与 item_cnt（本页条数），
    // 这里优先使用 all_cnt，缺失时退回 item_cnt
    if (query.hasFilters())
        page.totalCount = page.rows.size();
    else if (response.allCnt >= 0)
        page.totalCount = qMax(response.allCnt, static_cast<int>(page.rows.size()));
    else
        page.totalCount = response.itemCnt;
    if (error)
        error->clear();
    return page;
}

QList<QJsonObject> OmcRemoteRepository::query(const QString &keyword, QString *error) const
{
    Q_UNUSED(keyword);
    RecordQuery query;
    query.limit = -1;
    return queryPage(query, error).rows;
}

QList<QJsonObject> OmcRemoteRepository::fetchAllRows(QString *error) const
{
    RecordQuery query;
    query.limit = -1;
    return queryPage(query, error).rows;
}

std::optional<QJsonObject> OmcRemoteRepository::fetch(qint64 id, QString *error) const
{
    if (id <= 0) {
        setError(error, notFoundMessage(id));
        return std::nullopt;
    }
    QString listError;
    const QList<QJsonObject> rows = fetchAllRows(&listError);
    if (!listError.isEmpty()) {
        setError(error, listError);
        return std::nullopt;
    }
    const Field *pk = schema().primaryKeyField();
    const QString idKey = pk ? pk->key : QStringLiteral("id");
    for (const QJsonObject &row : rows) {
        if (row.value(idKey).toVariant().toLongLong() == id)
            return row;
    }
    setError(error, notFoundMessage(id));
    return std::nullopt;
}

QJsonObject OmcRemoteRepository::buildWriteBody(const QJsonObject &record, bool forCreate) const
{
    QJsonObject body;
    const RecordSchema &recordSchema = schema();

    if (forCreate && !m_api.createDefaults.isEmpty()) {
        QJsonObject context = record;
        context.insert(QStringLiteral("id"), record.value(QStringLiteral("id")).toVariant().toLongLong());
        body = buildActionBody(m_api.createDefaults, context);
    }

    for (const Field &field : recordSchema.fields) {
        if (field.autoFill == AutoFill::PrimaryKey) {
            if (forCreate)
                continue;
        }
        if (field.autoFill == AutoFill::CreatedAt || field.autoFill == AutoFill::UpdatedAt)
            continue;
        if (!forCreate && field.key == QLatin1String("is_init_pass"))
            continue; // 与旧客户端一致：更新时不回传初始密码标记

        const QJsonValue value = record.value(field.key);
        if (value.isUndefined() || value.isNull())
            continue;

        if (field.tableStyle == TableStyle::Masked) {
            const QString text = value.toString();
            if (text.isEmpty() || text == QStringLiteral("••••••"))
                continue; // 空密码不提交，避免覆盖已有密码
        }
        if (!forCreate && field.key == QLatin1String("password") && value.toString().isEmpty())
            continue;

        if (forCreate && body.contains(field.key)) {
            // createDefaults 已填充该字段：用户填写了非空值则覆盖模板默认值
            const QJsonValue defaultValue = body.value(field.key);
            const bool emptyValue = value.isString() ? value.toString().trimmed().isEmpty()
                                                     : (value.isDouble() && value.toDouble() == 0.0);
            if (!emptyValue || !defaultValue.isString() || defaultValue.toString().isEmpty())
                body.insert(field.key, value);
            continue;
        }
        body.insert(field.key, value);
    }

    if (!forCreate) {
        const Field *pk = recordSchema.primaryKeyField();
        const QString idKey = pk ? pk->key : QStringLiteral("id");
        body.insert(idKey, record.value(idKey).toVariant().toLongLong());
    }
    return body;
}

QJsonValue OmcRemoteRepository::substitute(const QJsonValue &value, const QJsonObject &context) const
{
    if (value.isString()) {
        const QString text = value.toString();
        static const QRegularExpression whole(QStringLiteral("^\\$\\{?(\\w+)\\}?$"));
        const QRegularExpressionMatch wholeMatch = whole.match(text);
        if (wholeMatch.hasMatch() && context.contains(wholeMatch.captured(1)))
            return context.value(wholeMatch.captured(1));

        static const QRegularExpression placeholder(QStringLiteral("\\$\\{?(\\w+)\\}?"));
        QString result = text;
        QRegularExpressionMatchIterator it = placeholder.globalMatch(text);
        // 从后往前替换，避免位置偏移
        QList<QRegularExpressionMatch> matches;
        while (it.hasNext())
            matches.append(it.next());
        for (int i = matches.size() - 1; i >= 0; --i) {
            const QRegularExpressionMatch match = matches.at(i);
            const QString key = match.captured(1);
            if (!context.contains(key))
                continue;
            result.replace(match.capturedStart(), match.capturedLength(), scalarText(context.value(key)));
        }
        return result;
    }
    if (value.isObject()) {
        QJsonObject object;
        const QJsonObject source = value.toObject();
        for (auto it = source.constBegin(); it != source.constEnd(); ++it)
            object.insert(it.key(), substitute(it.value(), context));
        return object;
    }
    if (value.isArray()) {
        QJsonArray array;
        const QJsonArray source = value.toArray();
        for (const QJsonValue &item : source)
            array.append(substitute(item, context));
        return array;
    }
    return value;
}

QJsonObject OmcRemoteRepository::buildActionBody(const QJsonObject &templ, const QJsonObject &context) const
{
    QJsonObject body;
    for (auto it = templ.constBegin(); it != templ.constEnd(); ++it)
        body.insert(it.key(), substitute(it.value(), context));
    return body;
}

std::optional<qint64> OmcRemoteRepository::insertRecord(const QJsonObject &record, QString *error)
{
    const QJsonObject body = buildWriteBody(record, true);
    QMultiMap<QString, QString> params;
    if (!m_api.updateSpecial.isEmpty() && m_api.createMethod != QLatin1String("POST"))
        params.insert(QStringLiteral("special_update"), m_api.updateSpecial);
    const OmcApiResponse response = send(m_api.createMethod, m_api.createPath, &body, params);
    if (!response.ok()) {
        setError(error, describe(response));
        return std::nullopt;
    }
    qint64 id = response.raw.value(QStringLiteral("insert_id")).toVariant().toLongLong();
    if (id <= 0 && !response.data.isEmpty()) {
        const QJsonObject first = response.data.first().toObject();
        id = first.value(QStringLiteral("id")).toVariant().toLongLong();
    }
    if (id <= 0) {
        setError(error, QStringLiteral("服务端未返回新增记录编号"));
        return std::nullopt;
    }
    return id;
}

bool OmcRemoteRepository::updateRecord(const QJsonObject &record, QString *error)
{
    const QJsonObject body = buildWriteBody(record, false);
    QMultiMap<QString, QString> params;
    if (!m_api.updateSpecial.isEmpty())
        params.insert(QStringLiteral("special_update"), m_api.updateSpecial);
    const OmcApiResponse response = send(m_api.updateMethod, m_api.updatePath, &body, params);
    if (!response.ok()) {
        setError(error, describe(response));
        return false;
    }
    if (error)
        error->clear();
    return true;
}

bool OmcRemoteRepository::deleteRecord(qint64 id, QString *error)
{
    QMultiMap<QString, QString> params;
    const Field *pk = schema().primaryKeyField();
    const QString idKey = pk ? pk->key : QStringLiteral("id");
    params.insert(idKey, QString::number(id));
    const OmcApiResponse response = send(m_api.deleteMethod, m_api.deletePath, nullptr, params);
    if (!response.ok()) {
        setError(error, describe(response));
        return false;
    }
    if (error)
        error->clear();
    return true;
}

int OmcRemoteRepository::countRecords(QString *error) const
{
    if (m_api.requireFilter) {
        if (error)
            error->clear();
        return 0;
    }
    RecordQuery query;
    query.offset = 0;
    query.limit = 1;
    const OmcApiResponse response = m_client
        ? m_client->get(m_api.listPath, buildParams(query, true))
        : OmcApiResponse();
    if (!response.ok()) {
        setError(error, describe(response));
        return 0;
    }
    return response.allCnt >= 0 ? response.allCnt : response.itemCnt;
}

bool OmcRemoteRepository::executeAction(const QString &actionId, const QJsonObject &record,
                                        const QJsonObject &context, QString *error,
                                        QJsonObject *response)
{
    const auto it = m_api.actions.constFind(actionId);
    if (it == m_api.actions.constEnd()) {
        setError(error, QStringLiteral("当前模块未配置操作：%1").arg(actionId));
        return false;
    }
    const OmcApiActionDef &action = it.value();

    QJsonObject merged = record;
    const Field *pk = schema().primaryKeyField();
    const QString idKey = pk ? pk->key : QStringLiteral("id");
    merged.insert(QStringLiteral("id"), record.value(idKey).toVariant().toLongLong());
    for (auto ctx = context.constBegin(); ctx != context.constEnd(); ++ctx)
        merged.insert(ctx.key(), ctx.value());

    const QJsonObject body = buildActionBody(action.body, merged);
    QMultiMap<QString, QString> params;
    if (!action.specialUpdate.isEmpty())
        params.insert(QStringLiteral("special_update"), action.specialUpdate);

    const bool withBody = action.method == QLatin1String("POST") || action.method == QLatin1String("PUT");
    const OmcApiResponse result = send(action.method, action.path, withBody ? &body : nullptr, params);
    if (!result.ok()) {
        setError(error, describe(result));
        return false;
    }
    if (response)
        *response = result.raw;
    if (error)
        error->clear();
    return true;
}

QList<int> OmcRemoteRepository::fetchRolePermissionIds(qint64 roleId, QString *error) const
{
    QList<int> ids;
    if (!m_client) {
        setError(error, QStringLiteral("未初始化接口客户端"));
        return ids;
    }
    QMultiMap<QString, QString> params;
    params.insert(QStringLiteral("role_id"), QString::number(roleId));
    const OmcApiResponse response = m_client->get(QStringLiteral("/data/role_permission"), params);
    if (!response.ok()) {
        setError(error, describe(response));
        return ids;
    }
    for (const QJsonValue &row : response.data) {
        const QJsonObject object = row.toObject();
        const QJsonValue value = object.value(QStringLiteral("permission_id"));
        if (value.isArray()) {
            const QJsonArray array = value.toArray();
            for (const QJsonValue &item : array)
                ids.append(item.toInt());
        } else if (!value.isUndefined() && !value.isNull()) {
            ids.append(value.toInt());
        }
    }
    if (error)
        error->clear();
    return ids;
}

bool OmcRemoteRepository::fetchAllPermissions(QList<OmcPermission> *out, QString *error) const
{
    if (!m_client) {
        setError(error, QStringLiteral("未初始化接口客户端"));
        return false;
    }
    const OmcApiResponse response = m_client->get(QStringLiteral("/data/permission"));
    if (!response.ok()) {
        setError(error, describe(response));
        return false;
    }
    QList<OmcPermission> parsed;
    for (const QJsonValue &row : response.data) {
        const QJsonObject object = row.toObject();
        OmcPermission permission;
        permission.id = object.value(QStringLiteral("id")).toInt();
        permission.category = object.value(QStringLiteral("category")).toString().trimmed();
        permission.name = object.value(QStringLiteral("name")).toString().trimmed();
        permission.info = object.value(QStringLiteral("info")).toString().trimmed();
        permission.permissionId = object.value(QStringLiteral("permission_id")).toInt();
        permission.state = object.value(QStringLiteral("state")).toInt(1);
        if (permission.permissionId > 0 && permission.state != 0)
            parsed.append(permission);
    }
    if (parsed.isEmpty()) {
        setError(error, QStringLiteral("/data/permission 未返回有效权限项"));
        return false;
    }
    if (out)
        *out = parsed;
    if (error)
        error->clear();
    return true;
}

QList<int> OmcRemoteRepository::fetchBoundRoleIds(qint64 userId, const QString &path,
                                                  const QString &queryKey, QString *error) const
{
    QList<int> ids;
    if (!m_client || path.isEmpty() || queryKey.isEmpty()) {
        setError(error, QStringLiteral("用户角色查询接口未配置"));
        return ids;
    }
    QMultiMap<QString, QString> params;
    params.insert(queryKey, QString::number(userId));
    const OmcApiResponse response = m_client->get(path, params);
    if (!response.ok()) {
        setError(error, describe(response));
        return ids;
    }
    for (const QJsonValue &row : response.data) {
        const QJsonObject object = row.toObject();
        const QJsonValue value = object.value(QStringLiteral("role_id"));
        if (value.isArray()) {
            for (const QJsonValue &item : value.toArray())
                ids.append(item.toInt());
        } else if (!value.isUndefined() && !value.isNull()) {
            ids.append(value.toInt());
        }
    }
    if (error)
        error->clear();
    return ids;
}
