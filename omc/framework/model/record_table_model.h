/**
* @file
* @brief RecordTableModel：按 RecordSchema 展示记录表格的通用 QAbstractTableModel
* @author wuxw
*/

#pragma once

#include "model/record_schema.h"

#include <QAbstractTableModel>
#include <QJsonObject>
#include <QList>

/**
 * @brief 通用记录表格模型
 *
 * 列由 schema.tableFields() 决定，单元格显示、对齐、排序键均由字段类型自动推导。
 * 自定义角色供代理排序与自定义 Delegate 使用。
 */
class RecordTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Roles {
        SortRole = Qt::UserRole + 1, ///< 按字段类型返回排序键
        RecordIdRole,                ///< 主键值（qint64）
        FieldKeyRole,                ///< 字段 key
        FieldTypeRole,               ///< FieldType 整数值
        RawValueRole                 ///< 原始类型值（QString/int/double/bool/QDate/QDateTime）
    };

    explicit RecordTableModel(QObject *parent = nullptr);

    void setSchema(const RecordSchema &schema);
    const RecordSchema &schema() const { return m_schema; }
    QList<Field> columns() const { return m_columns; }
    void setRecords(const QList<QJsonObject> &records);
    const QList<QJsonObject> &records() const { return m_records; }

    const QJsonObject *recordAt(int row) const;
    int rowById(qint64 id) const;
    int columnByKey(const QString &key) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

private:
    static QVariant rawValue(const Field &field, const QJsonValue &value);
    static QString displayText(const Field &field, const QJsonValue &value);
    static QVariant sortValue(const Field &field, const QJsonValue &value);

    RecordSchema m_schema;
    QList<Field> m_columns;
    QList<QJsonObject> m_records;
};
