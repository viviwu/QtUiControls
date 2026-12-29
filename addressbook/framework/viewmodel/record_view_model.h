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
    QString keyword() const { return m_keyword; }
    qint64 currentId() const { return m_currentId; }
    int visibleCount() const { return m_model->rowCount(); }
    int totalCount() const { return m_totalCount; }

    std::optional<QJsonObject> currentRecord() const;
    std::optional<QJsonObject> recordById(qint64 id) const;
    qint64 recordIdAtRow(int row) const;

public slots:
    bool reload();
    bool setKeyword(const QString &keyword);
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
    QString m_keyword;
    qint64 m_currentId = 0;
    int m_totalCount = 0;
};
