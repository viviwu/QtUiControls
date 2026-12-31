/**
* @file
* @brief RecordSchema 的配置解析与校验实现
* @author wuxw
*/

#include "model/record_schema.h"

#include "model/record_validator.h"

#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>

bool isSafeIdentifier(const QString &identifier)
{
    static const QRegularExpression re(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
    return re.match(identifier).hasMatch();
}

bool RecordSchema::fromJson(const QJsonObject &json, RecordSchema *schema, QString *error)
{
    if (!schema) {
        if (error)
            *error = QStringLiteral("RecordSchema 输出指针为空");
        return false;
    }

    RecordSchema parsed;
    parsed.name = json.value(QStringLiteral("name")).toString().trimmed();
    parsed.title = json.value(QStringLiteral("title")).toString().trimmed();
    parsed.windowTitle = json.value(QStringLiteral("windowTitle")).toString().trimmed();
    parsed.subtitle = json.value(QStringLiteral("subtitle")).toString().trimmed();
    parsed.recordLabel = json.value(QStringLiteral("recordLabel")).toString().trimmed();
    parsed.displayField = json.value(QStringLiteral("displayField")).toString().trimmed();
    parsed.searchPlaceholder = json.value(QStringLiteral("searchPlaceholder")).toString().trimmed();

    const QJsonArray searchArray = json.value(QStringLiteral("searchFields")).toArray();
    for (const QJsonValue &value : searchArray) {
        const QString key = value.toString().trimmed();
        if (!key.isEmpty())
            parsed.searchFields.append(key);
    }

    const QJsonArray filterArray = json.value(QStringLiteral("filterFields")).toArray();
    for (const QJsonValue &value : filterArray) {
        const QString key = value.toString().trimmed();
        if (!key.isEmpty())
            parsed.filterFields.append(key);
    }

    const QJsonArray orderArray = json.value(QStringLiteral("tableOrder")).toArray();
    for (const QJsonValue &value : orderArray) {
        const QString key = value.toString().trimmed();
        if (!key.isEmpty())
            parsed.tableOrder.append(key);
    }

    const QJsonArray formOrderArray = json.value(QStringLiteral("formOrder")).toArray();
    for (const QJsonValue &value : formOrderArray) {
        const QString key = value.toString().trimmed();
        if (!key.isEmpty())
            parsed.formOrder.append(key);
    }

    const QJsonObject labelsObject = json.value(QStringLiteral("fieldLabels")).toObject();
    for (auto it = labelsObject.constBegin(); it != labelsObject.constEnd(); ++it) {
        const QString label = it.value().toString().trimmed();
        if (!it.key().isEmpty() && !label.isEmpty())
            parsed.fieldLabels.insert(it.key(), label);
    }

    const QJsonArray fieldsArray = json.value(QStringLiteral("fields")).toArray();
    for (int i = 0; i < fieldsArray.size(); ++i) {
        const QJsonValue value = fieldsArray.at(i);
        if (!value.isObject()) {
            if (error)
                *error = QStringLiteral("fields[%1] 不是 JSON 对象").arg(i);
            return false;
        }
        Field field;
        QString fieldError;
        if (!Field::fromJson(value.toObject(), &field, &fieldError)) {
            if (error)
                *error = QStringLiteral("fields[%1] 配置错误：%2").arg(i).arg(fieldError);
            return false;
        }
        if (parsed.fieldIndex(field.key) >= 0) {
            if (error)
                *error = QStringLiteral("字段 key 重复：%1").arg(field.key);
            return false;
        }
        if (parsed.fieldLabels.contains(field.key))
            field.name = parsed.fieldLabels.value(field.key);
        parsed.fields.append(field);
    }

    if (parsed.title.isEmpty())
        parsed.title = parsed.name;
    if (parsed.windowTitle.isEmpty())
        parsed.windowTitle = parsed.titleOrName();
    if (parsed.recordLabel.isEmpty())
        parsed.recordLabel = QStringLiteral("记录");
    if (parsed.displayField.isEmpty()) {
        for (const Field &field : parsed.fields) {
            if (field.type == FieldType::String) {
                parsed.displayField = field.key;
                break;
            }
        }
    }

    QString validationError;
    if (!parsed.validate(&validationError)) {
        if (error)
            *error = validationError;
        return false;
    }

    *schema = parsed;
    return true;
}

bool RecordSchema::validate(QString *error) const
{
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };

    if (!isSafeIdentifier(name))
        return fail(QStringLiteral("模型 name 必须是合法标识符（字母/下划线开头，仅含字母、数字、下划线）：%1").arg(name));
    if (fields.isEmpty())
        return fail(QStringLiteral("模型 fields 不能为空"));

    int primaryKeyCount = 0;
    for (const Field &field : fields) {
        if (!isSafeIdentifier(field.key))
            return fail(QStringLiteral("字段 key 必须是合法标识符：%1").arg(field.key));
        if (field.autoFill == AutoFill::PrimaryKey) {
            ++primaryKeyCount;
            if (field.type != FieldType::Int)
                return fail(QStringLiteral("主键字段 %1 必须是 int 类型").arg(field.key));
        }
        if (field.isRequired && !field.isEditable && field.autoFill == AutoFill::None
            && field.type != FieldType::Bool && field.type != FieldType::Enum) {
            return fail(QStringLiteral("只读字段 %1 不能设置为 required（自动字段由存储层维护）").arg(field.key));
        }
        if (!field.regexPattern.isEmpty()) {
            const QRegularExpression re(field.regexPattern);
            if (!re.isValid())
                return fail(QStringLiteral("字段 %1 的 pattern 不是合法正则表达式").arg(field.key));
        }
        if (field.type == FieldType::Double && field.decimalPlaces < 0)
            return fail(QStringLiteral("字段 %1 的 decimals 不能为负数").arg(field.key));
        if (field.tableStyle == TableStyle::Stars && field.type != FieldType::Double)
            return fail(QStringLiteral("字段 %1 的 tableStyle=stars 仅适用于 double 类型").arg(field.key));
        if (field.type == FieldType::Enum) {
            if (field.enumOptions.isEmpty()) {
                return fail(QStringLiteral("数字枚举字段 %1 必须配置非空的 options 数组（"
                                           "[{\"value\": 0, \"label\": \"未知\"}, ...]）")
                                .arg(field.key));
            }
            QSet<int> seenValues;
            QSet<QString> seenLabels;
            for (const EnumOption &option : field.enumOptions) {
                if (option.label.trimmed().isEmpty())
                    return fail(QStringLiteral("数字枚举字段 %1 的选项 %2 缺少 label").arg(field.key).arg(option.value));
                if (seenValues.contains(option.value))
                    return fail(QStringLiteral("数字枚举字段 %1 的 options 存在重复的 value：%2")
                                    .arg(field.key)
                                    .arg(option.value));
                if (seenLabels.contains(option.label))
                    return fail(QStringLiteral("数字枚举字段 %1 的 options 存在重复的 label：%2")
                                    .arg(field.key, option.label));
                seenValues.insert(option.value);
                seenLabels.insert(option.label);
            }
            const bool hasDefault = field.defaultValue.isValid() && !field.defaultValue.isNull()
                && !field.defaultValue.toString().trimmed().isEmpty();
            int defaultValue = 0;
            if (hasDefault && !field.enumValueFor(field.defaultValue, &defaultValue)) {
                return fail(QStringLiteral("数字枚举字段 %1 的默认值「%2」不在 options 中")
                                .arg(field.key, field.defaultValue.toString()));
            }
        } else if (!field.enumOptions.isEmpty()) {
            return fail(QStringLiteral("字段 %1 只有 type=enum 才能配置枚举选项").arg(field.key));
        }
        if (field.type == FieldType::OptionStr) {
            if (field.options.isEmpty()) {
                return fail(QStringLiteral("字符串枚举字段 %1 必须配置非空的 options 字符串数组").arg(field.key));
            }
            QSet<QString> seen;
            for (const QString &option : field.options) {
                if (option.trimmed().isEmpty())
                    return fail(QStringLiteral("字符串枚举字段 %1 的 options 不能包含空选项").arg(field.key));
                if (seen.contains(option))
                    return fail(QStringLiteral("字符串枚举字段 %1 的 options 存在重复值：%2").arg(field.key, option));
                seen.insert(option);
            }
            const QString defaultValue = field.defaultValue.isValid()
                ? field.defaultValue.toString().trimmed()
                : QString();
            if (!defaultValue.isEmpty() && !field.options.contains(defaultValue))
                return fail(QStringLiteral("字符串枚举字段 %1 的默认值「%2」不在 options 中")
                                .arg(field.key, defaultValue));
        } else if (!field.options.isEmpty()) {
            return fail(QStringLiteral("字段 %1 只有 type=optionstr 才能配置字符串候选词").arg(field.key));
        }
    }

    if (primaryKeyCount != 1)
        return fail(QStringLiteral("必须且只能有一个 autoFill=primaryKey 的 int 主键字段（当前 %1 个）").arg(primaryKeyCount));

    if (!displayField.isEmpty()) {
        const Field *field = this->field(displayField);
        if (!field)
            return fail(QStringLiteral("displayField 指向不存在的字段：%1").arg(displayField));
        if (field->type != FieldType::String)
            return fail(QStringLiteral("displayField 必须指向 string 字段：%1").arg(displayField));
    }

    for (const QString &key : searchFields) {
        if (!this->field(key))
            return fail(QStringLiteral("searchFields 指向不存在的字段：%1").arg(key));
    }

    return true;
}

const Field *RecordSchema::field(const QString &key) const
{
    for (const Field &item : fields) {
        if (item.key == key)
            return &item;
    }
    return nullptr;
}

int RecordSchema::fieldIndex(const QString &key) const
{
    for (int i = 0; i < fields.size(); ++i) {
        if (fields.at(i).key == key)
            return i;
    }
    return -1;
}

QList<Field> RecordSchema::tableFields() const
{
    QList<Field> result;
    if (!tableOrder.isEmpty()) {
        for (const QString &key : tableOrder) {
            const int index = fieldIndex(key);
            if (index >= 0)
                result.append(fields.at(index));
        }
        return result;
    }
    for (const Field &item : fields) {
        if (item.isTableVisible)
            result.append(item);
    }
    return result;
}

QList<Field> RecordSchema::formFields(bool create) const
{
    QList<Field> result;
    if (!formOrder.isEmpty()) {
        QList<Field> remaining;
        for (const Field &item : fields) {
            if (create ? item.isCreateVisible : item.isEditVisible)
                remaining.append(item);
        }
        for (const QString &key : formOrder) {
            for (int i = 0; i < remaining.size(); ++i) {
                if (remaining.at(i).key == key) {
                    result.append(remaining.takeAt(i));
                    break;
                }
            }
        }
        result.append(remaining);
        return result;
    }
    for (const Field &item : fields) {
        if (create ? item.isCreateVisible : item.isEditVisible)
            result.append(item);
    }
    return result;
}


QStringList RecordSchema::searchFieldKeys() const
{
    if (!searchFields.isEmpty())
        return searchFields;
    QStringList keys;
    for (const Field &item : fields) {
        if (item.type == FieldType::String || item.type == FieldType::OptionStr)
            keys.append(item.key);
    }
    return keys;
}

QString RecordSchema::primaryKey() const
{
    const Field *item = primaryKeyField();
    return item ? item->key : QString();
}

const Field *RecordSchema::primaryKeyField() const
{
    return autoFillField(AutoFill::PrimaryKey);
}

const Field *RecordSchema::autoFillField(AutoFill autoFill) const
{
    for (const Field &item : fields) {
        if (item.autoFill == autoFill)
            return &item;
    }
    return nullptr;
}

QJsonObject RecordSchema::defaultRecord() const
{
    QJsonObject record;
    for (const Field &item : fields)
        record.insert(item.key, RecordValidator::normalizeValue(item, QJsonValue()));
    return record;
}

QString RecordSchema::displayValue(const QJsonObject &record) const
{
    if (!displayField.isEmpty()) {
        const QString value = record.value(displayField).toVariant().toString().trimmed();
        if (!value.isEmpty())
            return value;
    }
    const Field *pk = primaryKeyField();
    if (pk) {
        const QString id = record.value(pk->key).toVariant().toString();
        if (!id.isEmpty() && id != QLatin1String("0"))
            return QStringLiteral("#%1").arg(id);
    }
    return labelOrDefault();
}
