/**
* @file
* @brief CsvRecordRepository 实现
* @author wuxw
*/

#include "storage/csv_record_repository.h"

#include "model/record_lifecycle.h"
#include "model/record_search.h"
#include "storage/csv_codec.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

#include <algorithm>

namespace {

QString csvFieldText(const Field &field, const QJsonValue &value)
{
    switch (field.type) {
    case FieldType::Int:
    case FieldType::Enum:
        return QString::number(value.toInt());
    case FieldType::Double:
        return QString::number(value.toDouble(), 'g', 15);
    case FieldType::Bool:
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    case FieldType::String:
    case FieldType::Date:
    case FieldType::DateTime:
    case FieldType::OptionStr:
        break;
    }
    return value.toString();
}

} // namespace

CsvRecordRepository::~CsvRecordRepository()
{
    close();
}

bool CsvRecordRepository::openStorage(const QString &location, QString *error)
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
        return setError(error, QStringLiteral("无法读取 CSV 数据文件 %1：%2").arg(location, file.errorString()));
    }

    const QByteArray bytes = file.readAll();
    if (bytes.trimmed().isEmpty()) {
        if (error)
            error->clear();
        return true;
    }

    QList<QStringList> rows;
    QString csvError;
    if (!CsvCodec::decode(QString::fromUtf8(bytes), &rows, &csvError)) {
        return setError(error, QStringLiteral("CSV 数据文件 %1 %2").arg(location, csvError));
    }
    if (rows.isEmpty()) {
        if (error)
            error->clear();
        return true;
    }

    QStringList header = rows.takeFirst();
    for (QString &key : header)
        key = key.trimmed();

    const RecordSchema &model = schema();
    QList<QJsonObject> loaded;
    qint64 maxId = 0;
    for (const QStringList &row : rows) {
        QJsonObject raw;
        const int count = qMin(header.size(), row.size());
        for (int i = 0; i < count; ++i) {
            const QString key = header.at(i);
            if (!key.isEmpty() && model.field(key))
                raw.insert(key, row.at(i));
        }
        if (raw.isEmpty())
            continue;
        const QJsonObject record = normalize(raw);
        maxId = qMax(maxId, RecordLifecycle::primaryKeyOf(model, record));
        loaded.append(record);
    }
    for (QJsonObject &record : loaded) {
        if (RecordLifecycle::primaryKeyOf(model, record) <= 0)
            RecordLifecycle::setPrimaryKey(model, &record, ++maxId);
    }
    std::sort(loaded.begin(), loaded.end(), [&model](const QJsonObject &a, const QJsonObject &b) {
        return RecordLifecycle::primaryKeyOf(model, a) < RecordLifecycle::primaryKeyOf(model, b);
    });
    m_records = loaded;

    if (error)
        error->clear();
    return true;
}

void CsvRecordRepository::closeStorage()
{
    m_records.clear();
    m_path.clear();
}

int CsvRecordRepository::indexOfId(qint64 id) const
{
    for (int i = 0; i < m_records.size(); ++i) {
        if (RecordLifecycle::primaryKeyOf(schema(), m_records.at(i)) == id)
            return i;
    }
    return -1;
}

bool CsvRecordRepository::saveToFile(QString *error) const
{
    const RecordSchema &model = schema();
    QList<QStringList> rows;

    QStringList header;
    for (const Field &field : model.fields)
        header.append(field.key);
    rows.append(header);

    for (const QJsonObject &record : m_records) {
        QStringList row;
        for (const Field &field : model.fields)
            row.append(csvFieldText(field, record.value(field.key)));
        rows.append(row);
    }

    const QByteArray payload = QByteArray("\xEF\xBB\xBF") + CsvCodec::encode(rows).toUtf8();
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly)) {
        return setError(error, QStringLiteral("无法写入 CSV 数据文件 %1：%2").arg(m_path, file.errorString()));
    }
    if (file.write(payload) != payload.size()) {
        file.cancelWriting();
        return setError(error, QStringLiteral("写入 CSV 数据文件 %1 失败：%2").arg(m_path, file.errorString()));
    }
    if (!file.commit()) {
        return setError(error, QStringLiteral("保存 CSV 数据文件 %1 失败：%2").arg(m_path, file.errorString()));
    }
    if (error)
        error->clear();
    return true;
}

QList<QJsonObject> CsvRecordRepository::query(const QString &keyword, QString *error) const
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

std::optional<QJsonObject> CsvRecordRepository::fetch(qint64 id, QString *error) const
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

std::optional<qint64> CsvRecordRepository::insertRecord(const QJsonObject &record, QString *error)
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

bool CsvRecordRepository::updateRecord(const QJsonObject &record, QString *error)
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

bool CsvRecordRepository::deleteRecord(qint64 id, QString *error)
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

int CsvRecordRepository::countRecords(QString *error) const
{
    if (error)
        error->clear();
    return m_records.size();
}
