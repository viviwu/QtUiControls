/**
* @file
* @brief CsvRecordRepository：以 UTF-8 CSV 文件保存记录的存储后端
* @author wuxw
*/

#pragma once

#include "storage/record_repository.h"

/**
 * @brief CSV 文件存储后端
 *
 * 首行为字段 key，其后每行一条记录；表头由配置决定，配置新增字段后旧文件读取时补默认值，
 * 下次保存时写出新表头与新列。
 */
class CsvRecordRepository : public RecordRepository {
public:
    CsvRecordRepository() = default;
    ~CsvRecordRepository() override;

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
    bool saveToFile(QString *error) const;
    int indexOfId(qint64 id) const;

    QString m_path;
    QList<QJsonObject> m_records;
};
