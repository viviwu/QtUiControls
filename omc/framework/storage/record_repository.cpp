/**
* @file
* @brief RecordRepository 公共流程实现与存储后端工厂
* @author wuxw
*/

#include "storage/record_repository.h"

#include "model/record_lifecycle.h"
#include "model/record_validator.h"
#include "storage/csv_record_repository.h"
#include "storage/json_record_repository.h"
#include "storage/sqlite_record_repository.h"

#include <QDate>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>

#include <cmath>

QString storageBackendName(StorageBackend backend)
{
    switch (backend) {
    case StorageBackend::Sqlite:
        return QStringLiteral("sqlite");
    case StorageBackend::Json:
        return QStringLiteral("json");
    case StorageBackend::Csv:
        return QStringLiteral("csv");
    }
    return QStringLiteral("sqlite");
}

bool storageBackendFromString(const QString &text, StorageBackend *backend)
{
    if (!backend)
        return false;
    const QString value = text.trimmed().toLower();
    if (value == QLatin1String("sqlite") || value == QLatin1String("sqlite3")
        || value == QLatin1String("db")) {
        *backend = StorageBackend::Sqlite;
        return true;
    }
    if (value == QLatin1String("json")) {
        *backend = StorageBackend::Json;
        return true;
    }
    if (value == QLatin1String("csv")) {
        *backend = StorageBackend::Csv;
        return true;
    }
    return false;
}

bool RecordRepository::setError(QString *error, const QString &message)
{
    if (error)
        *error = message;
    return false;
}

bool RecordRepository::requireOpen(QString *error) const
{
    if (m_open)
        return true;
    return setError(error, QStringLiteral("数据存储尚未打开"));
}

bool RecordRepository::open(const QString &location, const RecordSchema &schema, QString *error)
{
    close();

    QString schemaError;
    if (!schema.validate(&schemaError))
        return setError(error, QStringLiteral("模型配置无效：%1").arg(schemaError));
    if (location.trimmed().isEmpty())
        return setError(error, QStringLiteral("数据存储位置不能为空"));

    m_schema = schema;
    m_location = location;
    if (!openStorage(location, error)) {
        m_schema = RecordSchema();
        m_location.clear();
        m_open = false;
        return false;
    }
    m_open = true;
    if (error)
        error->clear();
    return true;
}

void RecordRepository::close()
{
    if (!m_open)
        return;
    closeStorage();
    m_open = false;
}

QJsonObject RecordRepository::normalize(const QJsonObject &record) const
{
    return RecordValidator::normalizeRecord(m_schema, record);
}

QString RecordRepository::notFoundMessage(qint64 id) const
{
    return QStringLiteral("%1不存在（编号 %2）").arg(m_schema.labelOrDefault()).arg(id);
}

QList<QJsonObject> RecordRepository::list(const QString &keyword, QString *error) const
{
    if (!requireOpen(error))
        return {};
    QString backendError;
    const QList<QJsonObject> records = query(keyword.trimmed(), &backendError);
    if (!backendError.isEmpty()) {
        setError(error, backendError);
        return {};
    }
    QList<QJsonObject> result;
    result.reserve(records.size());
    for (const QJsonObject &record : records)
        result.append(normalize(record));
    if (error)
        error->clear();
    return result;
}

namespace {

QString valueText(const QJsonValue &value)
{
    if (value.isString())
        return value.toString();
    if (value.isDouble()) {
        const double number = value.toDouble();
        if (std::floor(number) == number && std::fabs(number) < 9.0e15)
            return QString::number(static_cast<qint64>(number));
        return QString::number(number, 'g', 15);
    }
    if (value.isBool())
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    if (value.isArray()) {
        QStringList parts;
        const QJsonArray array = value.toArray();
        for (const QJsonValue &item : array)
            parts.append(valueText(item));
        return parts.join(QLatin1Char(','));
    }
    return QString();
}

} // namespace

RecordPage RecordRepository::queryPage(const RecordQuery &query, QString *error) const
{
    RecordPage page;
    if (!requireOpen(error))
        return page;

    QString backendError;
    const QList<QJsonObject> records = this->query(query.keyword.trimmed(), &backendError);
    if (!backendError.isEmpty()) {
        setError(error, backendError);
        return page;
    }

    const QDate begin = QDate::fromString(query.beginDate, QStringLiteral("yyyyMMdd"));
    const QDate end = QDate::fromString(query.endDate, QStringLiteral("yyyyMMdd"));

    QList<QJsonObject> filtered;
    filtered.reserve(records.size());
    for (const QJsonObject &raw : records) {
        const QJsonObject record = normalize(raw);
        bool match = true;

        for (auto it = query.filters.constBegin(); it != query.filters.constEnd() && match; ++it) {
            const QString expected = it.value().trimmed();
            if (expected.isEmpty())
                continue;
            const Field *field = m_schema.field(it.key());
            const QString actual = valueText(record.value(it.key()));
            const bool numeric = field
                && (field->type == FieldType::Int || field->type == FieldType::Double
                    || field->type == FieldType::Enum || field->type == FieldType::Bool);
            if (numeric) {
                bool okActual = false;
                bool okExpected = false;
                const double actualNumber = actual.toDouble(&okActual);
                const double expectedNumber = expected.toDouble(&okExpected);
                match = okActual && okExpected ? qFuzzyCompare(actualNumber + 1.0, expectedNumber + 1.0)
                                               : actual == expected;
            } else {
                match = actual.contains(expected, Qt::CaseInsensitive);
            }
        }

        if (match && !query.dateField.isEmpty() && (begin.isValid() || end.isValid())) {
            const QString text = valueText(record.value(query.dateField));
            const QDate date = QDate::fromString(text.left(10), Qt::ISODate);
            if (!date.isValid())
                match = false;
            else if (begin.isValid() && date < begin)
                match = false;
            else if (end.isValid() && date > end)
                match = false;
        }

        if (match)
            filtered.append(record);
    }

    page.totalCount = filtered.size();
    if (query.hasFilters() || query.limit <= 0) {
        // 与 OMS 接口一致：带字段条件时不分页，一次返回全部匹配记录
        page.rows = filtered;
    } else {
        const int start = qBound(0, query.offset, filtered.size());
        page.rows = filtered.mid(start, query.limit);
    }
    if (error)
        error->clear();
    return page;
}

std::optional<QJsonObject> RecordRepository::findById(qint64 id, QString *error) const
{
    if (!requireOpen(error))
        return std::nullopt;
    if (id <= 0) {
        setError(error, notFoundMessage(id));
        return std::nullopt;
    }
    QString backendError;
    const std::optional<QJsonObject> record = fetch(id, &backendError);
    if (!record) {
        setError(error, backendError.isEmpty() ? notFoundMessage(id) : backendError);
        return std::nullopt;
    }
    if (error)
        error->clear();
    return normalize(*record);
}

std::optional<QJsonObject> RecordRepository::insert(const QJsonObject &input, QString *error)
{
    if (!requireOpen(error))
        return std::nullopt;

    // 先校验原始输入再归一化：避免非法枚举值在归一化阶段被静默回退为默认值
    const QStringList validationErrors = RecordValidator::validateRecord(m_schema, input);
    if (!validationErrors.isEmpty()) {
        setError(error, validationErrors.join(QStringLiteral("；")));
        return std::nullopt;
    }
    const QJsonObject normalized = RecordValidator::normalizeRecord(m_schema, input);

    const QJsonObject prepared = RecordLifecycle::prepareInsert(
        m_schema, normalized, 0, QDateTime::currentDateTime());
    QString backendError;
    const std::optional<qint64> newId = insertRecord(prepared, &backendError);
    if (!newId || *newId <= 0) {
        setError(error, backendError.isEmpty() ? QStringLiteral("写入%1失败").arg(m_schema.labelOrDefault())
                                               : backendError);
        return std::nullopt;
    }
    if (!readBackAfterWrite()) {
        QJsonObject result = prepared;
        RecordLifecycle::setPrimaryKey(m_schema, &result, *newId);
        if (error)
            error->clear();
        return normalize(result);
    }
    return findById(*newId, error);
}

std::optional<QJsonObject> RecordRepository::update(const QJsonObject &input, QString *error)
{
    if (!requireOpen(error))
        return std::nullopt;

    const qint64 id = RecordLifecycle::primaryKeyOf(m_schema, input);
    if (id <= 0) {
        setError(error, QStringLiteral("缺少有效的%1主键").arg(m_schema.labelOrDefault()));
        return std::nullopt;
    }

    std::optional<QJsonObject> existing;
    if (readBackAfterWrite()) {
        QString fetchError;
        existing = findById(id, &fetchError);
        if (!existing) {
            setError(error, fetchError.isEmpty() ? notFoundMessage(id) : fetchError);
            return std::nullopt;
        }
    } else {
        // 远程后端：不整表回读，直接以提交内容作为既有记录参与合并（只读时间戳不会写回接口）
        existing = normalize(input);
    }

    const QStringList validationErrors = RecordValidator::validateRecord(m_schema, input);
    if (!validationErrors.isEmpty()) {
        setError(error, validationErrors.join(QStringLiteral("；")));
        return std::nullopt;
    }
    const QJsonObject normalized = RecordValidator::normalizeRecord(m_schema, input);

    const QJsonObject prepared = RecordLifecycle::prepareUpdate(
        m_schema, *existing, normalized, QDateTime::currentDateTime());
    QString backendError;
    if (!updateRecord(prepared, &backendError)) {
        setError(error, backendError.isEmpty() ? notFoundMessage(id) : backendError);
        return std::nullopt;
    }
    if (!readBackAfterWrite()) {
        if (error)
            error->clear();
        return normalize(prepared);
    }
    return findById(id, error);
}

bool RecordRepository::remove(qint64 id, QString *error)
{
    if (!requireOpen(error))
        return false;
    if (id <= 0)
        return setError(error, notFoundMessage(id));
    QString backendError;
    if (!deleteRecord(id, &backendError))
        return setError(error, backendError.isEmpty() ? notFoundMessage(id) : backendError);
    if (error)
        error->clear();
    return true;
}

int RecordRepository::count(QString *error) const
{
    if (!requireOpen(error))
        return 0;
    QString backendError;
    const int total = countRecords(&backendError);
    if (!backendError.isEmpty()) {
        setError(error, backendError);
        return 0;
    }
    if (error)
        error->clear();
    return total;
}

bool RecordRepository::seedIfEmpty(const QList<QJsonObject> &records, int *insertedCount,
                                   QString *error)
{
    if (insertedCount)
        *insertedCount = 0;
    if (!requireOpen(error))
        return false;

    QString backendError;
    const int existing = count(&backendError);
    if (!backendError.isEmpty()) {
        setError(error, backendError);
        return false;
    }
    if (existing > 0)
        return true;

    return seedRecords(records, insertedCount, error);
}

bool RecordRepository::seedRecords(const QList<QJsonObject> &records, int *insertedCount, QString *error)
{
    int inserted = 0;
    for (int i = 0; i < records.size(); ++i) {
        QString insertError;
        if (!insert(records.at(i), &insertError)) {
            setError(error, QStringLiteral("写入第 %1 条示例数据失败：%2").arg(i + 1).arg(insertError));
            if (insertedCount)
                *insertedCount = inserted;
            return false;
        }
        ++inserted;
    }
    if (insertedCount)
        *insertedCount = inserted;
    return true;
}

bool RecordRepository::seedFromJsonFile(const QString &path, int *insertedCount, QString *error)
{
    if (insertedCount)
        *insertedCount = 0;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return setError(error, QStringLiteral("无法读取示例数据文件 %1：%2").arg(path, file.errorString()));
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        return setError(error, QStringLiteral("示例数据文件 %1 解析失败：%2").arg(path, parseError.errorString()));
    }

    QJsonArray array;
    if (doc.isArray()) {
        array = doc.array();
    } else if (doc.isObject()) {
        array = doc.object().value(QStringLiteral("records")).toArray();
    }
    QList<QJsonObject> records;
    for (const QJsonValue &value : array) {
        if (value.isObject())
            records.append(value.toObject());
    }
    return seedIfEmpty(records, insertedCount, error);
}

std::unique_ptr<RecordRepository> createRecordRepository(StorageBackend backend)
{
    switch (backend) {
    case StorageBackend::Sqlite:
        return std::make_unique<SqliteRecordRepository>();
    case StorageBackend::Json:
        return std::make_unique<JsonRecordRepository>();
    case StorageBackend::Csv:
        return std::make_unique<CsvRecordRepository>();
    }
    return nullptr;
}
