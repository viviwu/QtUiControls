/**
* @file
* @brief RecordViewModel：记录列表 / 搜索 / 选中 / 增删改的通用 ViewModel（不依赖具体控件）
* @author wuxw
*/

#pragma once

#include "model/record_schema.h"
#include "model/record_table_model.h"
#include "storage/record_repository.h"

#include <QJsonObject>
#include <QObject>
#include <QString>

#include <optional>

/**
 * @brief 通用记录 ViewModel
 *
 * 只依赖 RecordRepository 与 RecordTableModel，不引用任何 QWidget；
 * 业务名称（联系人 / 联系人详情等）全部来自 RecordSchema。
 */
class RecordViewModel : public QObject {
    Q_OBJECT
public:
    explicit RecordViewModel(RecordRepository *repository, QObject *parent = nullptr);

    RecordTableModel *tableModel() const { return m_model; }
    const RecordSchema &schema() const { return m_repository->schema(); }
    QString keyword() const { return m_query.keyword; }
    qint64 currentId() const { return m_currentId; }
    int visibleCount() const { return m_model->rowCount(); }
    int totalCount() const { return m_totalCount; }

    /// 当前查询条件（关键字 / 字段过滤 / 日期范围 / 分页）
    const RecordQuery &query() const { return m_query; }
    QHash<QString, QString> filters() const { return m_query.filters; }
    QString filterValue(const QString &key) const { return m_query.filters.value(key); }
    QString beginDate() const { return m_query.beginDate; }
    QString endDate() const { return m_query.endDate; }
    int offset() const { return m_query.offset; }
    int pageSize() const { return m_query.limit; }
    bool isFiltered() const { return m_query.hasFilters(); }

    std::optional<QJsonObject> currentRecord() const;
    std::optional<QJsonObject> recordById(qint64 id) const;
    qint64 recordIdAtRow(int row) const;

public slots:
    bool reload();
    /// 整体替换查询条件并重新加载（条件未变化时不重复请求）
    bool setQuery(const RecordQuery &query);
    bool setKeyword(const QString &keyword);
    /// 仅更新字段过滤条件（不改分页大小，offset 归零）
    bool setFilters(const QHash<QString, QString> &filters);
    void setCurrentRecord(qint64 id);
    bool createRecord(const QJsonObject &values, qint64 *newId = nullptr);
    bool updateRecord(qint64 id, const QJsonObject &values);
    bool deleteRecord(qint64 id);

signals:
    void modelReloaded();
    void currentChanged(qint64 id);
    void keywordChanged(const QString &keyword);
    void operationSucceeded(const QString &message);
    void operationFailed(const QString &message);

private:
    QString successMessage(const QString &verb, const QJsonObject &record) const;

    RecordRepository *m_repository = nullptr;
    RecordTableModel *m_model = nullptr;
    RecordQuery m_query;
    qint64 m_currentId = 0;
    int m_totalCount = 0;
};
