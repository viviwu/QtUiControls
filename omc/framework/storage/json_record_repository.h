/**
* @file
* @brief JsonRecordRepository：以 JSON 数组文件保存记录的存储后端
* @author wuxw
*/

#pragma once

#include "storage/record_repository.h"

/**
 * @brief JSON 文件存储后端
 *
 * 文件内容为记录对象数组；配置新增字段后，旧记录读取时自动补默认值，下次写入时落盘新字段。
 */
class JsonRecordRepository : public RecordRepository {
public:
    JsonRecordRepository() = default;
    ~JsonRecordRepository() override;

protected:
    bool openStorage(const QString &location, QString *error) override;
    void closeStorage() override;
    QList<QJsonObject> query(const QString &keyword, QString *error) const override;
    std::optional<QJsonObject> fetch(qint64 id, QString *error) const override;
    std::optional<qint64> insertRecord(const QJsonObject &record, QString *error) override;
    bool updateRecord(const QJsonObject &record, QString *error) override;
    bool deleteRecord(qint64 id, QString *error) override;
    int countRecords(QString *error) const override;
    bool seedRecords(const QList<QJsonObject> &records, int *insertedCount, QString *error) override;

private:
    bool saveToFile(QString *error) const;
    int indexOfId(qint64 id) const;

    QString m_path;
    QList<QJsonObject> m_records;
};
