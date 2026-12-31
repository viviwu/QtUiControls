/**
* @file
* @brief OmcStore 实现
* @author wuxw
*/

#include "app/omc_store.h"

#include "net/omc_api_client.h"
#include "net/omc_remote_repository.h"
#include "storage/record_repository.h"
#include "viewmodel/record_view_model.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>

OmcStore::OmcStore(const OmcConfig *config, const QString &dataDir, bool seed, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_dataDir(dataDir)
    , m_seed(seed)
{
}

OmcStore::~OmcStore()
{
    qDeleteAll(m_viewModels);
    qDeleteAll(m_repositories);
}

void OmcStore::setApiClient(OmcApiClient *client)
{
    m_client = client;
}

bool OmcStore::ensureOpen(const QString &moduleKey)
{
    if (m_repositories.contains(moduleKey))
        return true;
    const OmcModuleDef *def = m_config ? m_config->module(moduleKey) : nullptr;
    if (!def) {
        m_lastError = QStringLiteral("未定义的模块：%1").arg(moduleKey);
        m_errors.insert(moduleKey, m_lastError);
        return false;
    }

    if (m_client && def->api.enabled) {
        auto repository = std::make_unique<OmcRemoteRepository>(m_client, def->api);
        QString error;
        if (!repository->open(moduleKey, def->schema, &error)) {
            m_lastError = error.isEmpty() ? QStringLiteral("无法连接接口：%1").arg(def->api.listPath) : error;
            m_errors.insert(moduleKey, m_lastError);
            return false;
        }
        RecordRepository *raw = repository.release();
        m_repositories.insert(moduleKey, raw);
        auto *viewModel = new RecordViewModel(raw, this);
        m_viewModels.insert(moduleKey, viewModel);
        return true;
    }

    const QString location = QDir(m_dataDir).filePath(moduleKey + QStringLiteral(".json"));
    const bool fileExisted = QFileInfo::exists(location);

    std::unique_ptr<RecordRepository> repository = createRecordRepository(StorageBackend::Json);
    QString error;
    if (!repository || !repository->open(location, def->schema, &error)) {
        m_lastError = error.isEmpty() ? QStringLiteral("无法打开数据文件：%1").arg(location) : error;
        m_errors.insert(moduleKey, m_lastError);
        return false;
    }

    if (!fileExisted && m_seed && m_config->seedData.contains(moduleKey)) {
        const QJsonArray array = m_config->seedData.value(moduleKey).toArray();
        QList<QJsonObject> records;
        records.reserve(array.size());
        for (const QJsonValue &value : array) {
            if (value.isObject())
                records.append(value.toObject());
        }
        int inserted = 0;
        if (!repository->seedIfEmpty(records, &inserted, &error))
            qWarning("OMC 示例数据导入失败（%s）：%s", qPrintable(moduleKey), qPrintable(error));
    }

    RecordRepository *raw = repository.release();
    m_repositories.insert(moduleKey, raw);
    auto *viewModel = new RecordViewModel(raw, this);
    viewModel->reload();
    m_viewModels.insert(moduleKey, viewModel);
    return true;
}

RecordRepository *OmcStore::repository(const QString &moduleKey)
{
    if (!ensureOpen(moduleKey))
        return nullptr;
    return m_repositories.value(moduleKey);
}

RecordViewModel *OmcStore::viewModel(const QString &moduleKey)
{
    if (!ensureOpen(moduleKey))
        return nullptr;
    return m_viewModels.value(moduleKey);
}

int OmcStore::count(const QString &moduleKey)
{
    RecordRepository *repo = repository(moduleKey);
    if (!repo)
        return 0;
    QString error;
    const int value = repo->count(&error);
    return error.isEmpty() ? value : 0;
}

RecordPage OmcStore::queryPage(const QString &moduleKey, const RecordQuery &query)
{
    return queryPage(moduleKey, query, nullptr);
}

RecordPage OmcStore::queryPage(const QString &moduleKey, const RecordQuery &query, QString *error)
{
    RecordPage page;
    if (error)
        error->clear();
    RecordRepository *repo = repository(moduleKey);
    if (!repo) {
        if (error)
            *error = lastError().isEmpty() ? QStringLiteral("模块数据加载失败") : lastError();
        return page;
    }
    QString localError;
    page = repo->queryPage(query, &localError);
    if (!localError.isEmpty()) {
        m_lastError = localError;
        m_errors.insert(moduleKey, localError);
        if (error)
            *error = localError;
    }
    return page;
}

QList<QJsonObject> OmcStore::records(const QString &moduleKey)
{
    RecordRepository *repo = repository(moduleKey);
    if (!repo)
        return {};
    QString error;
    return repo->list(QString(), &error);
}
