/**
* @file
* @brief RecordLifecycle 实现
* @author wuxw
*/

#include "model/record_lifecycle.h"

namespace RecordLifecycle {

qint64 primaryKeyOf(const RecordSchema &schema, const QJsonObject &record)
{
    const Field *pk = schema.primaryKeyField();
    if (!pk)
        return 0;
    return record.value(pk->key).toVariant().toLongLong();
}

void setPrimaryKey(const RecordSchema &schema, QJsonObject *record, qint64 id)
{
    const Field *pk = schema.primaryKeyField();
    if (pk && record)
        record->insert(pk->key, QJsonValue(id));
}

QString nowText(const QDateTime &now)
{
    return now.toString(Qt::ISODate);
}

QJsonObject prepareInsert(const RecordSchema &schema, const QJsonObject &normalizedInput,
                          qint64 newId, const QDateTime &now)
{
    QJsonObject record = normalizedInput;
    const QString nowIso = nowText(now);
    for (const Field &field : schema.fields) {
        switch (field.autoFill) {
        case AutoFill::PrimaryKey:
            record.insert(field.key, QJsonValue(newId));
            break;
        case AutoFill::CreatedAt:
        case AutoFill::UpdatedAt:
            record.insert(field.key, QJsonValue(nowIso));
            break;
        case AutoFill::None:
            record.insert(field.key, normalizedInput.value(field.key));
            break;
        }
    }
    return record;
}

QJsonObject prepareUpdate(const RecordSchema &schema, const QJsonObject &existing,
                          const QJsonObject &normalizedInput, const QDateTime &now)
{
    QJsonObject record = normalizedInput;
    const QString nowIso = nowText(now);
    for (const Field &field : schema.fields) {
        switch (field.autoFill) {
        case AutoFill::PrimaryKey:
            record.insert(field.key, existing.value(field.key));
            break;
        case AutoFill::CreatedAt:
            record.insert(field.key, existing.value(field.key));
            break;
        case AutoFill::UpdatedAt:
            record.insert(field.key, QJsonValue(nowIso));
            break;
        case AutoFill::None:
            if (!field.isEditable)
                record.insert(field.key, existing.value(field.key));
            else
                record.insert(field.key, normalizedInput.value(field.key));
            break;
        }
    }
    return record;
}

} // namespace RecordLifecycle
