/**
* @file
* @brief Field 字段元数据的解析与构造实现
* @author wuxw
*/

#include "model/field.h"

#include <QJsonArray>
#include <QJsonValue>

#include <cmath>

namespace {

FieldType parseFieldType(const QString &text)
{
    const QString value = text.trimmed().toLower();
    if (value == QLatin1String("int") || value == QLatin1String("integer"))
        return FieldType::Int;
    if (value == QLatin1String("double") || value == QLatin1String("float")
        || value == QLatin1String("number"))
        return FieldType::Double;
    if (value == QLatin1String("bool") || value == QLatin1String("boolean"))
        return FieldType::Bool;
    if (value == QLatin1String("date"))
        return FieldType::Date;
    if (value == QLatin1String("datetime"))
        return FieldType::DateTime;
    if (value == QLatin1String("enum"))
        return FieldType::Enum;
    if (value == QLatin1String("optionstr") || value == QLatin1String("option_str")
        || value == QLatin1String("option-string") || value == QLatin1String("option")
        || value == QLatin1String("options") || value == QLatin1String("select")
        || value == QLatin1String("stringenum") || value == QLatin1String("string_enum"))
        return FieldType::OptionStr;
    return FieldType::String;
}

AutoFill parseAutoFill(const QString &text)
{
    const QString value = text.trimmed().toLower();
    if (value == QLatin1String("primarykey") || value == QLatin1String("primary_key"))
        return AutoFill::PrimaryKey;
    if (value == QLatin1String("createdat") || value == QLatin1String("created_at"))
        return AutoFill::CreatedAt;
    if (value == QLatin1String("updatedat") || value == QLatin1String("updated_at"))
        return AutoFill::UpdatedAt;
    return AutoFill::None;
}

TableStyle parseTableStyle(const QString &text)
{
    const QString value = text.trimmed().toLower();
    if (value == QLatin1String("badge"))
        return TableStyle::Badge;
    if (value == QLatin1String("stars"))
        return TableStyle::Stars;
    if (value == QLatin1String("money"))
        return TableStyle::Money;
    if (value == QLatin1String("pnl"))
        return TableStyle::Pnl;
    if (value == QLatin1String("masked"))
        return TableStyle::Masked;
    return TableStyle::Default;
}

void setNumericBound(Field *field, const QJsonValue &value, bool isMinimum)
{
    if (!value.isDouble())
        return;
    QVariant bound;
    if (field->type == FieldType::Int)
        bound = value.toInt();
    else
        bound = value.toDouble();
    if (isMinimum)
        field->minValue = bound;
    else
        field->maxValue = bound;
}

} // namespace

Field Field::text(const QString &key, const QString &name)
{
    Field field;
    field.key = key;
    field.name = name;
    field.type = FieldType::String;
    return field;
}

Field Field::integer(const QString &key, const QString &name)
{
    Field field;
    field.key = key;
    field.name = name;
    field.type = FieldType::Int;
    return field;
}

Field Field::decimal(const QString &key, const QString &name)
{
    Field field;
    field.key = key;
    field.name = name;
    field.type = FieldType::Double;
    return field;
}

Field Field::boolean(const QString &key, const QString &name)
{
    Field field;
    field.key = key;
    field.name = name;
    field.type = FieldType::Bool;
    return field;
}

Field Field::date(const QString &key, const QString &name)
{
    Field field;
    field.key = key;
    field.name = name;
    field.type = FieldType::Date;
    return field;
}

Field Field::dateTime(const QString &key, const QString &name)
{
    Field field;
    field.key = key;
    field.name = name;
    field.type = FieldType::DateTime;
    return field;
}

Field Field::enumeration(const QString &key, const QString &name, const QList<EnumOption> &options)
{
    Field field;
    field.key = key;
    field.name = name;
    field.type = FieldType::Enum;
    field.enumOptions = options;
    return field;
}

Field Field::optionString(const QString &key, const QString &name, const QStringList &options)
{
    Field field;
    field.key = key;
    field.name = name;
    field.type = FieldType::OptionStr;
    field.options = options;
    return field;
}

bool Field::fromJson(const QJsonObject &json, Field *field, QString *error)
{
    if (!field) {
        if (error)
            *error = QStringLiteral("Field 输出指针为空");
        return false;
    }

    Field parsed;
    parsed.key = json.value(QStringLiteral("key")).toString().trimmed();
    parsed.name = json.value(QStringLiteral("name")).toString().trimmed();
    if (parsed.key.isEmpty()) {
        if (error)
            *error = QStringLiteral("字段缺少 key");
        return false;
    }
    if (parsed.name.isEmpty())
        parsed.name = parsed.key;

    parsed.type = parseFieldType(json.value(QStringLiteral("type")).toString(QStringLiteral("string")));
    if (json.contains(QStringLiteral("default")))
        parsed.defaultValue = json.value(QStringLiteral("default")).toVariant();
    if (json.contains(QStringLiteral("editable")))
        parsed.isEditable = json.value(QStringLiteral("editable")).toBool(true);
    if (json.contains(QStringLiteral("required")))
        parsed.isRequired = json.value(QStringLiteral("required")).toBool(false);
    if (json.contains(QStringLiteral("inTable")))
        parsed.isTableVisible = json.value(QStringLiteral("inTable")).toBool(true);
    if (json.contains(QStringLiteral("multiline")))
        parsed.isMultiline = json.value(QStringLiteral("multiline")).toBool(false);

    parsed.autoFill = parseAutoFill(json.value(QStringLiteral("autoFill")).toString());
    if (parsed.autoFill != AutoFill::None)
        parsed.isEditable = false;
    // 表单可见性默认跟随 editable：可编辑字段同时出现在新建/编辑表单，只读字段默认不出现；
    // 需要展示只读字段时显式写 inCreate / inEdit（可见但不可输入）
    parsed.isCreateVisible = json.contains(QStringLiteral("inCreate"))
        ? json.value(QStringLiteral("inCreate")).toBool(true)
        : parsed.isEditable;
    parsed.isEditVisible = json.contains(QStringLiteral("inEdit"))
        ? json.value(QStringLiteral("inEdit")).toBool(true)
        : parsed.isEditable;
    parsed.tableStyle = parseTableStyle(json.value(QStringLiteral("tableStyle")).toString());
    parsed.placeholderText = json.value(QStringLiteral("placeholder")).toString();
    setNumericBound(&parsed, json.value(QStringLiteral("min")), true);
    setNumericBound(&parsed, json.value(QStringLiteral("max")), false);
    if (json.contains(QStringLiteral("step")))
        parsed.stepValue = json.value(QStringLiteral("step")).toDouble(1.0);
    if (json.contains(QStringLiteral("decimals")))
        parsed.decimalPlaces = json.value(QStringLiteral("decimals")).toInt(2);
    if (json.contains(QStringLiteral("width")))
        parsed.tableWidth = qMax(0, json.value(QStringLiteral("width")).toInt(0));
    parsed.suffixText = json.value(QStringLiteral("suffix")).toString();
    parsed.regexPattern = json.value(QStringLiteral("pattern")).toString();
    parsed.patternHint = json.value(QStringLiteral("patternHint")).toString();
    if (json.contains(QStringLiteral("trueText")))
        parsed.trueText = json.value(QStringLiteral("trueText")).toString(QStringLiteral("是"));
    if (json.contains(QStringLiteral("falseText")))
        parsed.falseText = json.value(QStringLiteral("falseText")).toString(QStringLiteral("否"));
    if (json.contains(QStringLiteral("options"))) {
        const QJsonValue optionsValue = json.value(QStringLiteral("options"));
        if (parsed.type == FieldType::Enum) {
            if (!optionsValue.isArray()) {
                if (error) {
                    *error = QStringLiteral("字段 %1 是数字枚举（enum），options 必须是 "
                                            "[{\"value\": 0, \"label\": \"未知\"}, ...] 数组")
                                 .arg(parsed.key);
                }
                return false;
            }
            const QJsonArray optionsArray = optionsValue.toArray();
            for (int i = 0; i < optionsArray.size(); ++i) {
                const QJsonValue item = optionsArray.at(i);
                if (!item.isObject()) {
                    if (error) {
                        *error = QStringLiteral("数字枚举字段 %1 的 options[%2] 必须是含 value 与 label 的对象")
                                     .arg(parsed.key)
                                     .arg(i);
                    }
                    return false;
                }
                const QJsonObject optionObject = item.toObject();
                const QJsonValue valueItem = optionObject.value(QStringLiteral("value"));
                if (!valueItem.isDouble()) {
                    if (error) {
                        *error = QStringLiteral("数字枚举字段 %1 的 options[%2] 缺少整数 value")
                                     .arg(parsed.key)
                                     .arg(i);
                    }
                    return false;
                }
                EnumOption option;
                option.value = valueItem.toInt();
                option.label = optionObject.value(QStringLiteral("label")).toString().trimmed();
                if (option.label.isEmpty())
                    option.label = QString::number(option.value);
                option.tone = optionObject.value(QStringLiteral("tone")).toString().trimmed().toLower();
                parsed.enumOptions.append(option);
            }
        } else if (parsed.type == FieldType::OptionStr) {
            if (!optionsValue.isArray()) {
                if (error) {
                    *error = QStringLiteral("字段 %1 是字符串枚举（optionstr），options 必须是字符串数组")
                                 .arg(parsed.key);
                }
                return false;
            }
            const QJsonArray optionsArray = optionsValue.toArray();
            for (const QJsonValue &option : optionsArray) {
                if (!option.isString()) {
                    if (error) {
                        *error = QStringLiteral("字符串枚举字段 %1 的 options 必须是字符串数组，不能包含非字符串项")
                                     .arg(parsed.key);
                    }
                    return false;
                }
                const QString text = option.toString().trimmed();
                if (!text.isEmpty())
                    parsed.options.append(text);
            }
        } else {
            if (error) {
                *error = QStringLiteral("字段 %1 的类型 %2 不支持 options（仅 enum / optionstr 支持）")
                             .arg(parsed.key, fieldTypeName(parsed.type));
            }
            return false;
        }
    }

    *field = parsed;
    return true;
}

Field &Field::withDefault(const QVariant &value)
{
    defaultValue = value;
    return *this;
}

Field &Field::required(bool value)
{
    isRequired = value;
    return *this;
}

Field &Field::editable(bool value)
{
    isEditable = value;
    return *this;
}

Field &Field::readOnly(bool value)
{
    isEditable = !value;
    return *this;
}

Field &Field::inTable(bool value)
{
    isTableVisible = value;
    return *this;
}

Field &Field::inCreate(bool value)
{
    isCreateVisible = value;
    return *this;
}

Field &Field::inEdit(bool value)
{
    isEditVisible = value;
    return *this;
}

Field &Field::multiline(bool value)
{
    isMultiline = value;
    return *this;
}

Field &Field::placeholder(const QString &text)
{
    placeholderText = text;
    return *this;
}

Field &Field::range(int min, int max)
{
    minValue = min;
    maxValue = max;
    return *this;
}

Field &Field::range(double min, double max)
{
    minValue = min;
    maxValue = max;
    return *this;
}

Field &Field::step(double value)
{
    stepValue = value;
    return *this;
}

Field &Field::decimals(int value)
{
    decimalPlaces = value;
    return *this;
}

Field &Field::width(int pixels)
{
    tableWidth = qMax(0, pixels);
    return *this;
}

Field &Field::suffix(const QString &text)
{
    suffixText = text;
    return *this;
}

Field &Field::pattern(const QString &regex, const QString &hint)
{
    regexPattern = regex;
    patternHint = hint;
    return *this;
}

Field &Field::autoFillWith(AutoFill value)
{
    autoFill = value;
    if (value != AutoFill::None) {
        // 自动生成字段（主键 / 创建时间 / 更新时间）默认只读且不进入新建、编辑表单
        isEditable = false;
        isCreateVisible = false;
        isEditVisible = false;
    }
    return *this;
}

Field &Field::tableStyleAs(TableStyle value)
{
    tableStyle = value;
    return *this;
}

Field &Field::badgeText(const QString &trueLabel, const QString &falseLabel)
{
    trueText = trueLabel;
    falseText = falseLabel;
    return *this;
}

Field &Field::withOptions(const QStringList &values)
{
    options.clear();
    for (const QString &value : values) {
        const QString text = value.trimmed();
        if (!text.isEmpty() && !options.contains(text))
            options.append(text);
    }
    return *this;
}

Field &Field::withEnumOptions(const QList<EnumOption> &values)
{
    enumOptions = values;
    return *this;
}

bool Field::enumValueFor(const QVariant &raw, int *value) const
{
    if (!raw.isValid() || raw.isNull())
        return false;

    const QString text = raw.toString().trimmed();
    if (text.isEmpty())
        return false;

    int parsed = 0;
    bool numeric = false;
    switch (raw.typeId()) {
    case QMetaType::Int:
    case QMetaType::UInt:
    case QMetaType::Long:
    case QMetaType::ULong:
    case QMetaType::LongLong:
    case QMetaType::ULongLong:
        parsed = raw.toInt();
        numeric = true;
        break;
    case QMetaType::Double:
    case QMetaType::Float: {
        const double number = raw.toDouble();
        if (std::floor(number) == number && std::fabs(number) < 9.0e15) {
            parsed = static_cast<int>(number);
            numeric = true;
        }
        break;
    }
    default:
        break;
    }
    if (!numeric) {
        bool ok = false;
        parsed = text.toInt(&ok);
        numeric = ok;
    }
    if (numeric && hasEnumValue(parsed)) {
        if (value)
            *value = parsed;
        return true;
    }

    // 兼容用 label 表达（便于手写配置或旧数据迁移）
    for (const EnumOption &option : enumOptions) {
        if (option.label == text) {
            if (value)
                *value = option.value;
            return true;
        }
    }
    return false;
}

int Field::enumFallbackValue() const
{
    int value = 0;
    if (enumValueFor(defaultValue, &value))
        return value;
    return enumOptions.isEmpty() ? 0 : enumOptions.first().value;
}

QString Field::enumOptionsText() const
{
    QStringList parts;
    for (const EnumOption &option : enumOptions)
        parts.append(QStringLiteral("%1=%2").arg(option.value).arg(option.label));
    return parts.join(QStringLiteral(" / "));
}

QString fieldTypeName(FieldType type)
{
    switch (type) {
    case FieldType::String:
        return QStringLiteral("string");
    case FieldType::Int:
        return QStringLiteral("int");
    case FieldType::Double:
        return QStringLiteral("double");
    case FieldType::Bool:
        return QStringLiteral("bool");
    case FieldType::Date:
        return QStringLiteral("date");
    case FieldType::DateTime:
        return QStringLiteral("datetime");
    case FieldType::Enum:
        return QStringLiteral("enum");
    case FieldType::OptionStr:
        return QStringLiteral("optionstr");
    }
    return QStringLiteral("string");
}

QString autoFillName(AutoFill autoFill)
{
    switch (autoFill) {
    case AutoFill::PrimaryKey:
        return QStringLiteral("primaryKey");
    case AutoFill::CreatedAt:
        return QStringLiteral("createdAt");
    case AutoFill::UpdatedAt:
        return QStringLiteral("updatedAt");
    case AutoFill::None:
        break;
    }
    return QStringLiteral("none");
}

QString tableStyleName(TableStyle style)
{
    switch (style) {
    case TableStyle::Badge:
        return QStringLiteral("badge");
    case TableStyle::Stars:
        return QStringLiteral("stars");
    case TableStyle::Money:
        return QStringLiteral("money");
    case TableStyle::Pnl:
        return QStringLiteral("pnl");
    case TableStyle::Masked:
        return QStringLiteral("masked");
    case TableStyle::Default:
        break;
    }
    return QStringLiteral("default");
}
