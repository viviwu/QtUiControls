/**
* @file
* @brief JsonRecordRepository 实现
* @author wuxw
*/

#include "storage/json_record_repository.h"

#include "model/record_lifecycle.h"
#include "model/record_search.h"
#include "model/record_validator.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>

#include <algorithm>

JsonRecordRepository::~JsonRecordRepository()
{
    close();
}

bool JsonRecordRepository::openStorage(const QString &location, QString *error)
{
    m_path = location;
    m_records.clear();

    const QFileInfo info(location);
    const QDir parentDir = info.absoluteDir();
    if (!parentDir.exists() && !parentDir.mkpath(QStringLiteral("."))) {
        return setError(error, QStringLiteral("无法创建数据目录：%1").arg(parentDir.absolutePath()));
    }

    QFile file(location);
    if (!file.exists()) {
        if (error)
            error->clear();
        return true;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        return setError(error, QStringLiteral("无法读取 JSON 数据文件 %1：%2").arg(location, file.errorString()));
    }

    const QByteArray bytes = file.readAll();
    if (bytes.trimmed().isEmpty()) {
        if (error)
            error->clear();
        return true;
    }

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        return setError(error, QStringLiteral("JSON 数据文件 %1 解析失败（偏移 %2）：%3")
                                   .arg(location)
                                   .arg(parseError.offset)
                                   .arg(parseError.errorString()));
    }

    QJsonArray array;
    if (doc.isArray()) {
        array = doc.array();
    } else if (doc.isObject()) {
        array = doc.object().value(QStringLiteral("records")).toArray();
    } else {
        return setError(error, QStringLiteral("JSON 数据文件 %1 的根节点必须是数组").arg(location));
    }

    QList<QJsonObject> loaded;
    qint64 maxId = 0;
    for (const QJsonValue &value : array) {
        if (!value.isObject())
            continue;
        const QJsonObject record = normalize(value.toObject());
        maxId = qMax(maxId, RecordLifecycle::primaryKeyOf(schema(), record));
        loaded.append(record);
    }
    for (QJsonObject &record : loaded) {
        if (RecordLifecycle::primaryKeyOf(schema(), record) <= 0)
            RecordLifecycle::setPrimaryKey(schema(), &record, ++maxId);
    }
    std::sort(loaded.begin(), loaded.end(), [this](const QJsonObject &a, const QJsonObject &b) {
        return RecordLifecycle::primaryKeyOf(schema(), a) < RecordLifecycle::primaryKeyOf(schema(), b);
    });
    m_records = loaded;

    if (error)
        error->clear();
    return true;
}

void JsonRecordRepository::closeStorage()
{
    m_records.clear();
    m_path.clear();
}

int JsonRecordRepository::indexOfId(qint64 id) const
{
    for (int i = 0; i < m_records.size(); ++i) {
        if (RecordLifecycle::primaryKeyOf(schema(), m_records.at(i)) == id)
            return i;
    }
    return -1;
}

bool JsonRecordRepository::saveToFile(QString *error) const
{
    QJsonArray array;
    for (const QJsonObject &record : m_records)
        array.append(record);

    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly)) {
        return setError(error, QStringLiteral("无法写入 JSON 数据文件 %1：%2").arg(m_path, file.errorString()));
    }
    const QByteArray payload = QJsonDocument(array).toJson(QJsonDocument::Indented);
    if (file.write(payload) != payload.size()) {
        file.cancelWriting();
        return setError(error, QStringLiteral("写入 JSON 数据文件 %1 失败：%2").arg(m_path, file.errorString()));
    }
    if (!file.commit()) {
        return setError(error, QStringLiteral("保存 JSON 数据文件 %1 失败：%2").arg(m_path, file.errorString()));
    }
    if (error)
        error->clear();
    return true;
}

QList<QJsonObject> JsonRecordRepository::query(const QString &keyword, QString *error) const
{
    QList<QJsonObject> result;
    for (const QJsonObject &record : m_records) {
        if (RecordSearch::matches(schema(), record, keyword))
            result.append(record);
    }
    if (error)
        error->clear();
    return result;
}

std::optional<QJsonObject> JsonRecordRepository::fetch(qint64 id, QString *error) const
{
    const int index = indexOfId(id);
    if (index < 0) {
        setError(error, notFoundMessage(id));
        return std::nullopt;
    }
    if (error)
        error->clear();
    return m_records.at(index);
}

std::optional<qint64> JsonRecordRepository::insertRecord(const QJsonObject &record, QString *error)
{
    qint64 maxId = 0;
    for (const QJsonObject &item : m_records)
        maxId = qMax(maxId, RecordLifecycle::primaryKeyOf(schema(), item));
    const qint64 newId = maxId + 1;

    QJsonObject stored = record;
    RecordLifecycle::setPrimaryKey(schema(), &stored, newId);
    m_records.append(stored);
    if (!saveToFile(error)) {
        m_records.removeLast();
        return std::nullopt;
    }
    return newId;
}

bool JsonRecordRepository::updateRecord(const QJsonObject &record, QString *error)
{
    const qint64 id = RecordLifecycle::primaryKeyOf(schema(), record);
    const int index = indexOfId(id);
    if (index < 0) {
        setError(error, notFoundMessage(id));
        return false;
    }
    const QJsonObject previous = m_records.at(index);
    m_records[index] = record;
    if (!saveToFile(error)) {
        m_records[index] = previous;
        return false;
    }
    return true;
}

bool JsonRecordRepository::deleteRecord(qint64 id, QString *error)
{
    const int index = indexOfId(id);
    if (index < 0) {
        setError(error, notFoundMessage(id));
        return false;
    }
    const QJsonObject previous = m_records.takeAt(index);
    if (!saveToFile(error)) {
        m_records.insert(index, previous);
        return false;
    }
    return true;
}

int JsonRecordRepository::countRecords(QString *error) const
{
    if (error)
        error->clear();
    return m_records.size();
}

bool JsonRecordRepository::seedRecords(const QList<QJsonObject> &records, int *insertedCount, QString *error)
{
    if (insertedCount)
        *insertedCount = 0;
    if (!isOpen())
        return setError(error, QStringLiteral("数据存储尚未打开"));

    qint64 maxId = 0;
    for (const QJsonObject &item : m_records)
        maxId = qMax(maxId, RecordLifecycle::primaryKeyOf(schema(), item));

    const QDateTime now = QDateTime::currentDateTime();
    QList<QJsonObject> staged;
    staged.reserve(records.size());
    for (int i = 0; i < records.size(); ++i) {
        const QStringList validationErrors = RecordValidator::validateRecord(schema(), records.at(i));
        if (!validationErrors.isEmpty()) {
            return setError(error, QStringLiteral("写入第 %1 条示例数据失败：%2")
                                       .arg(i + 1)
                                       .arg(validationErrors.join(QStringLiteral("；"))));
        }
        QJsonObject prepared = RecordLifecycle::prepareInsert(schema(), normalize(records.at(i)), 0, now);
        RecordLifecycle::setPrimaryKey(schema(), &prepared, ++maxId);
        staged.append(prepared);
    }

    m_records.append(staged);
    if (!saveToFile(error)) {
        m_records.resize(m_records.size() - staged.size());
        return false;
    }
    if (insertedCount)
        *insertedCount = staged.size();
    if (error)
        error->clear();
    return true;
}
