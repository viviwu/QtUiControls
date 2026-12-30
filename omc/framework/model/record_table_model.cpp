/**
* @file
* @brief RecordTableModel 实现
* @author wuxw
*/

#include "model/record_table_model.h"

#include <QLocale>

#include "model/record_lifecycle.h"

#include <QDate>
#include <QDateTime>
#include <QFont>

RecordTableModel::RecordTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

void RecordTableModel::setSchema(const RecordSchema &schema)
{
    beginResetModel();
    m_schema = schema;
    m_columns = schema.tableFields();
    endResetModel();
}

void RecordTableModel::setRecords(const QList<QJsonObject> &records)
{
    beginResetModel();
    m_records = records;
    endResetModel();
}

const QJsonObject *RecordTableModel::recordAt(int row) const
{
    if (row < 0 || row >= m_records.size())
        return nullptr;
    return &m_records.at(row);
}

int RecordTableModel::rowById(qint64 id) const
{
    for (int i = 0; i < m_records.size(); ++i) {
        if (RecordLifecycle::primaryKeyOf(m_schema, m_records.at(i)) == id)
            return i;
    }
    return -1;
}

int RecordTableModel::columnByKey(const QString &key) const
{
    for (int i = 0; i < m_columns.size(); ++i) {
        if (m_columns.at(i).key == key)
            return i;
    }
    return -1;
}

int RecordTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_records.size();
}

int RecordTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_columns.size();
}

QVariant RecordTableModel::rawValue(const Field &field, const QJsonValue &value)
{
    switch (field.type) {
    case FieldType::String:
        return value.toString();
    case FieldType::Int:
        return value.toInt();
    case FieldType::Double:
        return value.toDouble();
    case FieldType::Bool:
        return value.toBool();
    case FieldType::Date:
        return QDate::fromString(value.toString(), Qt::ISODate);
    case FieldType::DateTime:
        return QDateTime::fromString(value.toString(), Qt::ISODate);
    case FieldType::Enum:
        return value.toInt();
    case FieldType::OptionStr:
        return value.toString();
    }
    return QVariant();
}

QString RecordTableModel::displayText(const Field &field, const QJsonValue &value)
{
    switch (field.type) {
    case FieldType::String:
        if (field.tableStyle == TableStyle::Masked)
            return QStringLiteral("••••••");
        return value.toString();
    case FieldType::Int:
        return QString::number(value.toInt());
    case FieldType::Double: {
        const double number = value.toDouble();
        const int decimals = qBound(0, field.decimalPlaces, 9);
        if (field.tableStyle == TableStyle::Money)
            return QLocale(QLocale::Chinese, QLocale::China).toString(number, 'f', decimals);
        if (field.tableStyle == TableStyle::Pnl) {
            const QString text = QLocale(QLocale::Chinese, QLocale::China)
                                     .toString(qAbs(number), 'f', decimals);
            return (number > 0.0 ? QStringLiteral("+") : (number < 0.0 ? QStringLiteral("-") : QString()))
                + text;
        }
        return QString::number(number, 'f', decimals);
    }
    case FieldType::Bool:
        return value.toBool() ? field.trueText : field.falseText;
    case FieldType::Date: {
        const QDate date = QDate::fromString(value.toString(), Qt::ISODate);
        return date.isValid() ? date.toString(QStringLiteral("yyyy-MM-dd")) : QString();
    }
    case FieldType::DateTime: {
        const QDateTime dateTime = QDateTime::fromString(value.toString(), Qt::ISODate);
        return dateTime.isValid() ? dateTime.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")) : QString();
    }
    case FieldType::Enum:
        return field.enumLabel(value.toInt());
    case FieldType::OptionStr:
        return value.toString();
    }
    return QString();
}

QVariant RecordTableModel::sortValue(const Field &field, const QJsonValue &value)
{
    switch (field.type) {
    case FieldType::String:
        return value.toString();
    case FieldType::Int:
        return value.toInt();
    case FieldType::Double:
        return value.toDouble();
    case FieldType::Bool:
        return value.toBool() ? 1 : 0;
    case FieldType::Date:
    case FieldType::DateTime:
        // ISO 8601 字符串的字典序与时间先后一致
        return value.toString();
    case FieldType::Enum:
        // 数字枚举按存储的数字排序（而不是按 label 文本）
        return value.toInt();
    case FieldType::OptionStr:
        return value.toString();
    }
    return QVariant();
}

QVariant RecordTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_records.size()
        || index.column() < 0 || index.column() >= m_columns.size()) {
        return QVariant();
    }

    const Field &field = m_columns.at(index.column());
    const QJsonObject &record = m_records.at(index.row());
    const QJsonValue value = record.value(field.key);

    switch (role) {
    case Qt::DisplayRole:
        return displayText(field, value);
    case Qt::ToolTipRole:
        if (field.type == FieldType::String) {
            const QString text = value.toString();
            return text.isEmpty() ? QVariant() : QVariant(text);
        }
        return QVariant();
    case Qt::TextAlignmentRole:
        if (field.tableStyle == TableStyle::Money || field.tableStyle == TableStyle::Pnl)
            return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
        if (field.type == FieldType::String)
            return static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter);
        return static_cast<int>(Qt::AlignHCenter | Qt::AlignVCenter);
    case Qt::FontRole:
        if (!m_schema.displayField.isEmpty() && field.key == m_schema.displayField) {
            QFont font;
            font.setBold(true);
            return font;
        }
        return QVariant();
    case SortRole:
        return sortValue(field, value);
    case RecordIdRole:
        return RecordLifecycle::primaryKeyOf(m_schema, record);
    case FieldKeyRole:
        return field.key;
    case FieldTypeRole:
        return static_cast<int>(field.type);
    case RawValueRole:
        return rawValue(field, value);
    default:
        break;
    }
    return QVariant();
}

QVariant RecordTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Vertical) {
        if (role == Qt::DisplayRole)
            return QString::number(section + 1);
        if (role == Qt::TextAlignmentRole)
            return static_cast<int>(Qt::AlignCenter);
        return QVariant();
    }

    if (section < 0 || section >= m_columns.size())
        return QVariant();
    const Field &field = m_columns.at(section);
    if (role == Qt::DisplayRole)
        return field.name;
    if (role == Qt::TextAlignmentRole) {
        if (field.tableStyle == TableStyle::Money || field.tableStyle == TableStyle::Pnl)
            return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
        if (field.type == FieldType::String)
            return static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter);
        return static_cast<int>(Qt::AlignHCenter | Qt::AlignVCenter);
    }
    return QVariant();
}

Qt::ItemFlags RecordTableModel::flags(const QModelIndex &index) const
{
    if (!index.isValid())
        return Qt::NoItemFlags;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}
