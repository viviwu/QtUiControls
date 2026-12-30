/**
* @file
* @brief RecordViewModel 实现
* @author wuxw
*/

#include "viewmodel/record_view_model.h"

#include "model/record_lifecycle.h"

RecordViewModel::RecordViewModel(RecordRepository *repository, QObject *parent)
    : QObject(parent)
    , m_repository(repository)
    , m_model(new RecordTableModel(this))
{
    if (m_repository)
        m_model->setSchema(m_repository->schema());
}

std::optional<QJsonObject> RecordViewModel::currentRecord() const
{
    const int row = m_model->rowById(m_currentId);
    const QJsonObject *record = m_model->recordAt(row);
    if (!record)
        return std::nullopt;
    return *record;
}

std::optional<QJsonObject> RecordViewModel::recordById(qint64 id) const
{
    if (id <= 0)
        return std::nullopt;
    // 优先取当前页已加载的记录，避免远程模式下额外请求
    const int row = m_model->rowById(id);
    if (const QJsonObject *record = m_model->recordAt(row))
        return *record;
    if (!m_repository)
        return std::nullopt;
    QString error;
    return m_repository->findById(id, &error);
}

qint64 RecordViewModel::recordIdAtRow(int row) const
{
    const QJsonObject *record = m_model->recordAt(row);
    if (!record)
        return 0;
    return RecordLifecycle::primaryKeyOf(schema(), *record);
}

QString RecordViewModel::successMessage(const QString &verb, const QJsonObject &record) const
{
    return QStringLiteral("%1%2「%3」")
        .arg(verb, schema().labelOrDefault(), schema().displayValue(record));
}

bool RecordViewModel::reload()
{
    if (!m_repository)
        return false;

    const qint64 previous = m_currentId;
    QString error;
    const RecordPage page = m_repository->queryPage(m_query, &error);
    if (!error.isEmpty()) {
        emit operationFailed(QStringLiteral("读取数据失败：%1").arg(error));
        return false;
    }

    m_totalCount = page.totalCount;
    const QList<QJsonObject> &records = page.rows;

    if (m_currentId != 0) {
        bool stillVisible = false;
        for (const QJsonObject &record : records) {
            if (RecordLifecycle::primaryKeyOf(schema(), record) == m_currentId) {
                stillVisible = true;
                break;
            }
        }
        if (!stillVisible)
            m_currentId = 0;
    }

    m_model->setRecords(records);
    emit modelReloaded();
    if (previous != m_currentId)
        emit currentChanged(m_currentId);
    return true;
}

bool RecordViewModel::setQuery(const RecordQuery &query)
{
    RecordQuery normalized = query;
    normalized.keyword = normalized.keyword.trimmed();
    for (auto it = normalized.filters.begin(); it != normalized.filters.end();) {
        it.value() = it.value().trimmed();
        if (it.value().isEmpty())
            it = normalized.filters.erase(it);
        else
            ++it;
    }
    if (normalized == m_query)
        return true;

    const bool keywordChangedFlag = normalized.keyword != m_query.keyword;
    m_query = normalized;
    if (keywordChangedFlag)
        emit keywordChanged(m_query.keyword);
    return reload();
}

bool RecordViewModel::setKeyword(const QString &keyword)
{
    RecordQuery query = m_query;
    query.keyword = keyword.trimmed();
    query.offset = 0;
    return setQuery(query);
}

bool RecordViewModel::setFilters(const QHash<QString, QString> &filters)
{
    RecordQuery query = m_query;
    query.filters = filters;
    query.offset = 0;
    return setQuery(query);
}

void RecordViewModel::setCurrentRecord(qint64 id)
{
    if (id != 0 && m_model->rowById(id) < 0)
        return;
    if (id == m_currentId)
        return;
    m_currentId = id;
    emit currentChanged(m_currentId);
}

bool RecordViewModel::createRecord(const QJsonObject &values, qint64 *newId)
{
    if (!m_repository)
        return false;

    QString error;
    const std::optional<QJsonObject> inserted = m_repository->insert(values, &error);
    if (!inserted) {
        emit operationFailed(QStringLiteral("新增失败：%1").arg(error));
        return false;
    }

    const qint64 id = RecordLifecycle::primaryKeyOf(schema(), *inserted);
    if (newId)
        *newId = id;

    // 新建成功后清空关键字与分页偏移，确保新记录可见
    if (!m_query.keyword.isEmpty() || m_query.offset != 0) {
        m_query.keyword.clear();
        m_query.offset = 0;
        emit keywordChanged(m_query.keyword);
    }
    if (!reload())
        return false;

    if (id > 0 && m_model->rowById(id) >= 0) {
        m_currentId = id;
        emit currentChanged(m_currentId);
    }
    emit operationSucceeded(successMessage(QStringLiteral("已添加"), *inserted));
    return true;
}

bool RecordViewModel::updateRecord(qint64 id, const QJsonObject &values)
{
    if (!m_repository)
        return false;

    QJsonObject input = values;
    RecordLifecycle::setPrimaryKey(schema(), &input, id);

    QString error;
    const std::optional<QJsonObject> updated = m_repository->update(input, &error);
    if (!updated) {
        emit operationFailed(QStringLiteral("更新失败：%1").arg(error));
        return false;
    }

    const qint64 updatedId = RecordLifecycle::primaryKeyOf(schema(), *updated);
    if (!reload())
        return false;

    if (updatedId > 0 && m_model->rowById(updatedId) >= 0 && m_currentId != updatedId) {
        m_currentId = updatedId;
        emit currentChanged(m_currentId);
    } else if (m_currentId == updatedId) {
        // 同一记录被更新（例如被当前筛选条件过滤掉时 reload 已切换 current）：刷新表单时间戳
        emit currentChanged(m_currentId);
    }
    emit operationSucceeded(successMessage(QStringLiteral("已更新"), *updated));
    return true;
}

bool RecordViewModel::deleteRecord(qint64 id)
{
    if (!m_repository)
        return false;

    QString error;
    const std::optional<QJsonObject> existing = recordById(id);
    if (!existing) {
        emit operationFailed(QStringLiteral("删除失败：%1").arg(m_repository->location().isEmpty()
                                                                  ? QStringLiteral("记录不存在")
                                                                  : QStringLiteral("记录不存在或已被删除")));
        return false;
    }
    const QString display = schema().displayValue(*existing);

    if (!m_repository->remove(id, &error)) {
        emit operationFailed(QStringLiteral("删除失败：%1").arg(error));
        return false;
    }

    const qint64 previous = m_currentId;
    const int removedRow = m_model->rowById(id);
    if (!reload()) {
        emit operationSucceeded(QStringLiteral("已删除%1「%2」").arg(schema().labelOrDefault(), display));
        return true;
    }

    qint64 nextId = 0;
    if (previous != 0 && previous != id && m_model->rowById(previous) >= 0) {
        nextId = previous;
    } else if (m_model->rowCount() > 0) {
        const int targetRow = qBound(0, removedRow < 0 ? 0 : removedRow, m_model->rowCount() - 1);
        nextId = recordIdAtRow(targetRow);
    }
    if (nextId != m_currentId) {
        m_currentId = nextId;
        emit currentChanged(m_currentId);
    }
    emit operationSucceeded(QStringLiteral("已删除%1「%2」").arg(schema().labelOrDefault(), display));
    return true;
}
