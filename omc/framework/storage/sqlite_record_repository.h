/**
* @file
* @brief SqliteRecordRepository：基于 Qt SQL / SQLite 的记录仓储（按配置自动建表、加列）
* @author wuxw
*/

#pragma once

#include "storage/record_repository.h"

/**
 * @brief SQLite 存储后端
 *
 * 表结构与列由 RecordSchema 自动生成；配置文件新增字段后，再次打开数据库会自动
 * ALTER TABLE 补齐缺失列，旧记录读取时以字段默认值填充。
 */
class SqliteRecordRepository : public RecordRepository {
public:
    SqliteRecordRepository() = default;
    ~SqliteRecordRepository() override;

protected:
    bool openStorage(const QString &location, QString *error) override;
    void closeStorage() override;
    QList<QJsonObject> query(const QString &keyword, QString *error) const override;
    std::optional<QJsonObject> fetch(qint64 id, QString *error) const override;
    std::optional<qint64> insertRecord(const QJsonObject &record, QString *error) override;
    bool updateRecord(const QJsonObject &record, QString *error) override;
    bool deleteRecord(qint64 id, QString *error) override;
    int countRecords(QString *error) const override;

private:
    bool ensureTable(QString *error);
    QString m_connectionName;
};
