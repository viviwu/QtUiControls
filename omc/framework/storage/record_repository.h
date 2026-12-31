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
 * @brief 分页查询条件（关键字 / 字段等值过滤 / 日期范围 / 分页）
 *
 * 本地仓储在内存中完成过滤与分页；远程仓储（如 OMS HTTP）把字段映射成接口参数，
 * 由服务端完成过滤与分页。语义约定：
 *  - filters 非空时忽略 offset/limit，返回全部匹配记录（与 OMS 接口行为一致）；
 *  - limit <= 0 表示不分页取全部。
 */
struct RecordQuery {
    QString keyword;
    QHash<QString, QString> filters; ///< 字段 key → 文本值（等值 / 包含匹配）
    QString beginDate;               ///< 起始日期 yyyyMMdd，空表示不限
    QString endDate;                 ///< 结束日期 yyyyMMdd，空表示不限
    QString dateField;               ///< 本地过滤使用的日期字段（远程查询忽略）
    int offset = 0;
    int limit = -1;

    bool hasFilters() const
    {
        for (auto it = filters.constBegin(); it != filters.constEnd(); ++it) {
            if (!it.value().trimmed().isEmpty())
                return true;
        }
        return false;
    }

    bool operator==(const RecordQuery &other) const
    {
        return keyword == other.keyword && filters == other.filters && beginDate == other.beginDate
            && endDate == other.endDate && dateField == other.dateField && offset == other.offset
            && limit == other.limit;
    }
    bool operator!=(const RecordQuery &other) const { return !(*this == other); }
};

/// 分页查询结果：当前页记录 + 满足条件的总条数
struct RecordPage {
    QList<QJsonObject> rows;
    int totalCount = 0;
};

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
    /// 分页查询：本地仓储默认在内存中过滤 + 分页，远程仓储可重写为服务端分页
    virtual RecordPage queryPage(const RecordQuery &query, QString *error = nullptr) const;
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
    /// 批量写入样例数据；本地文件后端可一次落盘，避免逐条写文件
    virtual bool seedRecords(const QList<QJsonObject> &records, int *insertedCount, QString *error);

    QJsonObject normalize(const QJsonObject &record) const;
    QString notFoundMessage(qint64 id) const;
    static bool setError(QString *error, const QString &message);
    /// 写入后是否按主键回读完整记录。远程后端返回 false，直接用提交内容构造结果，避免整表拉取
    virtual bool readBackAfterWrite() const { return true; }

private:
    bool requireOpen(QString *error) const;

    RecordSchema m_schema;
    QString m_location;
    bool m_open = false;
};

std::unique_ptr<RecordRepository> createRecordRepository(StorageBackend backend);
