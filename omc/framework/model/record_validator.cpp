/**
* @file
* @brief RecordValidator 的归一化与校验实现
* @author wuxw
*/

#include "model/record_validator.h"

#include <QDate>
#include <QDateTime>
#include <QRegularExpression>

#include <cmath>

namespace {

QJsonValue fallbackValue(const Field &field)
{
    const QVariant &raw = field.defaultValue;
    switch (field.type) {
    case FieldType::String:
        return QJsonValue(raw.isValid() ? raw.toString().trimmed() : QString());
    case FieldType::Int:
        return QJsonValue(raw.isValid() ? raw.toInt() : 0);
    case FieldType::Double:
        return QJsonValue(raw.isValid() ? raw.toDouble() : 0.0);
    case FieldType::Bool:
        return QJsonValue(raw.isValid() ? raw.toBool() : false);
    case FieldType::Date: {
        const QDate date = raw.isValid() ? QDate::fromString(raw.toString().trimmed(), Qt::ISODate) : QDate();
        return QJsonValue(date.isValid() ? date.toString(Qt::ISODate) : QString());
    }
    case FieldType::DateTime: {
        const QDateTime dateTime = raw.isValid()
            ? QDateTime::fromString(raw.toString().trimmed(), Qt::ISODate)
            : QDateTime();
        return QJsonValue(dateTime.isValid() ? dateTime.toString(Qt::ISODate) : QString());
    }
    case FieldType::Enum:
        return QJsonValue(field.enumFallbackValue());
    case FieldType::OptionStr:
        return QJsonValue(field.optionFallback());
    }
    return QJsonValue();
}

bool valueIsMissing(const QJsonValue &value)
{
    return value.isUndefined() || value.isNull();
}

QString stringFromValue(const QJsonValue &value)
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
    return QString();
}

int toIntValue(const Field &field, const QJsonValue &value)
{
    const QJsonValue fallback = fallbackValue(field);
    int result = fallback.toInt();
    if (value.isDouble()) {
        result = static_cast<int>(std::llround(value.toDouble()));
    } else if (value.isString()) {
        bool ok = false;
        const int parsed = value.toString().trimmed().toInt(&ok);
        if (ok)
            result = parsed;
    } else if (value.isBool()) {
        result = value.toBool() ? 1 : 0;
    }

    if (field.hasMinValue())
        result = qMax(result, field.minValue.toInt());
    if (field.hasMaxValue())
        result = qMin(result, field.maxValue.toInt());
    return result;
}

double toDoubleValue(const Field &field, const QJsonValue &value)
{
    const QJsonValue fallback = fallbackValue(field);
    double result = fallback.toDouble();
    if (value.isDouble()) {
        result = value.toDouble();
    } else if (value.isString()) {
        bool ok = false;
        const double parsed = value.toString().trimmed().toDouble(&ok);
        if (ok)
            result = parsed;
    } else if (value.isBool()) {
        result = value.toBool() ? 1.0 : 0.0;
    }

    const int decimals = qBound(0, field.decimalPlaces, 9);
    const double factor = std::pow(10.0, decimals);
    if (factor > 0.0)
        result = std::round(result * factor) / factor;
    if (field.hasMinValue())
        result = qMax(result, field.minValue.toDouble());
    if (field.hasMaxValue())
        result = qMin(result, field.maxValue.toDouble());
    return result;
}

bool toBoolValue(const Field &field, const QJsonValue &value)
{
    const QJsonValue fallback = fallbackValue(field);
    if (value.isBool())
        return value.toBool();
    if (value.isDouble())
        return value.toDouble() != 0.0;
    if (value.isString()) {
        const QString text = value.toString().trimmed().toLower();
        if (text == QLatin1String("true") || text == QLatin1String("1") || text == QLatin1String("yes")
            || text == QLatin1String("y") || text == QLatin1String("on") || text == QStringLiteral("是")) {
            return true;
        }
        if (text == QLatin1String("false") || text == QLatin1String("0") || text == QLatin1String("no")
            || text == QLatin1String("n") || text == QLatin1String("off") || text == QStringLiteral("否")
            || text.isEmpty()) {
            return false;
        }
    }
    return fallback.toBool();
}

QString toDateValue(const Field &field, const QJsonValue &value)
{
    if (value.isString()) {
        const QString text = value.toString().trimmed();
        if (!text.isEmpty()) {
            const QDate date = QDate::fromString(text, Qt::ISODate);
            if (date.isValid())
                return date.toString(Qt::ISODate);
        }
    }
    return fallbackValue(field).toString();
}

QString toDateTimeValue(const Field &field, const QJsonValue &value)
{
    if (value.isString()) {
        const QString text = value.toString().trimmed();
        if (!text.isEmpty()) {
            const QDateTime dateTime = QDateTime::fromString(text, Qt::ISODate);
            if (dateTime.isValid())
                return dateTime.toString(Qt::ISODate);
        }
    }
    return fallbackValue(field).toString();
}

} // namespace

QJsonValue RecordValidator::normalizeValue(const Field &field, const QJsonValue &value)
{
    const QJsonValue input = valueIsMissing(value) ? fallbackValue(field) : value;
    switch (field.type) {
    case FieldType::String:
        if (input.isString())
            return input.toString().trimmed();
        if (input.isDouble() || input.isBool())
            return stringFromValue(input);
        return fallbackValue(field);
    case FieldType::Int:
        return toIntValue(field, input);
    case FieldType::Double:
        return toDoubleValue(field, input);
    case FieldType::Bool:
        return toBoolValue(field, input);
    case FieldType::Date:
        return toDateValue(field, input);
    case FieldType::DateTime:
        return toDateTimeValue(field, input);
    case FieldType::Enum: {
        // 数字枚举：缺失 / 空串回退默认值；合法数字或 label 映射为 int；
        // 无法识别的非法值保留可解析数字（或回退默认值），由 validateField 报错
        if (valueIsMissing(input) || (input.isString() && input.toString().trimmed().isEmpty()))
            return QJsonValue(field.enumFallbackValue());
        int enumValue = 0;
        if (field.enumValueFor(input.toVariant(), &enumValue))
            return QJsonValue(enumValue);
        if (input.isDouble())
            return QJsonValue(static_cast<int>(std::llround(input.toDouble())));
        if (input.isString()) {
            bool ok = false;
            const int parsed = input.toString().trimmed().toInt(&ok);
            if (ok)
                return QJsonValue(parsed);
        }
        return QJsonValue(field.enumFallbackValue());
    }
    case FieldType::OptionStr: {
        // 空串表示未选择，回退到默认值；未知候选词原样保留，交由 validateField 报错
        const QString text = input.isString() ? input.toString().trimmed()
                                              : stringFromValue(input).trimmed();
        return QJsonValue(text.isEmpty() ? field.optionFallback() : text);
    }
    }
    return QJsonValue();
}

QJsonObject RecordValidator::normalizeRecord(const RecordSchema &schema, const QJsonObject &input)
{
    QJsonObject normalized;
    for (const Field &field : schema.fields)
        normalized.insert(field.key, normalizeValue(field, input.value(field.key)));
    return normalized;
}

bool RecordValidator::validateField(const Field &field, const QJsonValue &value, QString *error)
{
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };

    // 数字枚举：非空输入必须能映射到合法枚举值（数字或 label），否则报错而不是静默改写
    if (field.type == FieldType::Enum && !valueIsMissing(value)) {
        const QString raw = value.isString() ? value.toString().trimmed() : stringFromValue(value).trimmed();
        if (!raw.isEmpty()) {
            int enumValue = 0;
            if (!field.enumValueFor(value.toVariant(), &enumValue)) {
                return fail(QStringLiteral("%1不是有效的%2选项（可选：%3）")
                                .arg(raw, field.name, field.enumOptionsText()));
            }
        }
    }

    // 字符串枚举：非空且不在候选词内直接报错（避免被归一化静默回退）
    if (field.type == FieldType::OptionStr && !valueIsMissing(value)) {
        const QString raw = value.isString() ? value.toString().trimmed()
                                             : stringFromValue(value).trimmed();
        if (!raw.isEmpty() && !field.hasOption(raw)) {
            return fail(QStringLiteral("%1不是有效的%2选项（可选：%3）")
                            .arg(raw, field.name, field.options.join(QStringLiteral(" / "))));
        }
    }

    const QJsonValue normalized = normalizeValue(field, value);

    if (field.isEditable && field.isRequired) {
        switch (field.type) {
        case FieldType::String:
            if (normalized.toString().isEmpty())
                return fail(QStringLiteral("请填写%1").arg(field.name));
            break;
        case FieldType::Date:
        case FieldType::DateTime:
            if (normalized.toString().isEmpty())
                return fail(QStringLiteral("请选择%1").arg(field.name));
            break;
        case FieldType::OptionStr:
            if (normalized.toString().isEmpty())
                return fail(QStringLiteral("请选择%1").arg(field.name));
            break;
        default:
            // 数字枚举始终有合法值，必填校验不适用
            break;
        }
    }

    if (field.type == FieldType::String && !field.regexPattern.isEmpty()) {
        const QString text = normalized.toString();
        if (!text.isEmpty()) {
            const QRegularExpression re(field.regexPattern);
            if (re.isValid() && !re.match(text).hasMatch()) {
                return fail(field.patternHint.isEmpty()
                                ? QStringLiteral("%1格式不正确").arg(field.name)
                                : field.patternHint);
            }
        }
    }

    if (error)
        error->clear();
    return true;
}

QStringList RecordValidator::validateRecord(const RecordSchema &schema, const QJsonObject &record)
{
    QStringList errors;
    for (const Field &field : schema.fields) {
        QString message;
        if (!validateField(field, record.value(field.key), &message))
            errors.append(message);
    }
    return errors;
}
