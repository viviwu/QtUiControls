/**
* @file
* @brief RecordRepository：存储后端抽象基类（模板方法统一处理校验、自动填充与错误语义）
* @author wuxw
*/

#pragma once

#include "model/record_schema.h"

#include <QJsonObject>
#include <QList>
#include <QString>

#include <memory>
#include <optional>

enum class StorageBackend {
    Sqlite,
    Json,
    Csv
};

QString storageBackendName(StorageBackend backend);
bool storageBackendFromString(const QString &text, StorageBackend *backend);

/**
 * @brief 通用记录仓储接口
 *
 * 公共流程（打开校验、归一化、字段校验、主键/时间戳自动填充、按 ID 回读）在基类完成；
 * 具体后端只需实现 query / fetch / insertRecord / updateRecord / deleteRecord / countRecords。
 * 新增存储后端时继承本类并实现受保护虚函数即可复用全部上层逻辑。
 */
class RecordRepository {
public:
    virtual ~RecordRepository() = default;

    bool open(const QString &location, const RecordSchema &schema, QString *error = nullptr);
    void close();
    bool isOpen() const { return m_open; }
    QString location() const { return m_location; }
    const RecordSchema &schema() const { return m_schema; }

    QList<QJsonObject> list(const QString &keyword = QString(), QString *error = nullptr) const;
    std::optional<QJsonObject> findById(qint64 id, QString *error = nullptr) const;
    std::optional<QJsonObject> insert(const QJsonObject &input, QString *error = nullptr);
    std::optional<QJsonObject> update(const QJsonObject &input, QString *error = nullptr);
    bool remove(qint64 id, QString *error = nullptr);
    int count(QString *error = nullptr) const;

    bool seedIfEmpty(const QList<QJsonObject> &records, int *insertedCount = nullptr,
                     QString *error = nullptr);
    bool seedFromJsonFile(const QString &path, int *insertedCount = nullptr,
                          QString *error = nullptr);

protected:
    virtual bool openStorage(const QString &location, QString *error) = 0;
    virtual void closeStorage() = 0;
    virtual QList<QJsonObject> query(const QString &keyword, QString *error) const = 0;
    virtual std::optional<QJsonObject> fetch(qint64 id, QString *error) const = 0;
    /// 插入已归一化并完成自动填充的记录（主键为 0 时由后端分配），返回新主键
    virtual std::optional<qint64> insertRecord(const QJsonObject &record, QString *error) = 0;
    virtual bool updateRecord(const QJsonObject &record, QString *error) = 0;
    virtual bool deleteRecord(qint64 id, QString *error) = 0;
    virtual int countRecords(QString *error) const = 0;

    QJsonObject normalize(const QJsonObject &record) const;
    QString notFoundMessage(qint64 id) const;
    static bool setError(QString *error, const QString &message);

private:
    bool requireOpen(QString *error) const;

    RecordSchema m_schema;
    QString m_location;
    bool m_open = false;
};

std::unique_ptr<RecordRepository> createRecordRepository(StorageBackend backend);
