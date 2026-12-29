/**
* @file
* @brief RecordConfig 实现
* @author wuxw
*/

#include "app/record_config.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

bool RecordConfig::loadFromFile(const QString &path, RecordConfig *config, QString *error)
{
    auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return false;
    };
    if (!config)
        return fail(QStringLiteral("RecordConfig 输出指针为空"));

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return fail(QStringLiteral("无法读取配置文件 %1：%2").arg(path, file.errorString()));
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        return fail(QStringLiteral("配置文件 %1 解析失败（偏移 %2）：%3")
                        .arg(path)
                        .arg(parseError.offset)
                        .arg(parseError.errorString()));
    }
    if (!doc.isObject())
        return fail(QStringLiteral("配置文件 %1 的根节点必须是 JSON 对象").arg(path));
    const QJsonObject root = doc.object();

    RecordConfig parsed;
    parsed.configPath = QFileInfo(path).absoluteFilePath();
    parsed.configDir = QFileInfo(parsed.configPath).absolutePath();

    QString schemaError;
    if (!RecordSchema::fromJson(root, &parsed.schema, &schemaError))
        return fail(QStringLiteral("模型配置无效：%1").arg(schemaError));

    const QJsonObject storage = root.value(QStringLiteral("storage")).toObject();
    const QString backendText = storage.value(QStringLiteral("backend")).toString(QStringLiteral("sqlite"));
    if (!storageBackendFromString(backendText, &parsed.defaultBackend)) {
        return fail(QStringLiteral("storage.backend 不支持：%1（可选 sqlite / json / csv）").arg(backendText));
    }
    parsed.storageFile = storage.value(QStringLiteral("file")).toString().trimmed();
    if (parsed.storageFile.isEmpty()) {
        const QString extension = parsed.defaultBackend == StorageBackend::Sqlite
            ? QStringLiteral(".db")
            : (parsed.defaultBackend == StorageBackend::Json ? QStringLiteral(".json") : QStringLiteral(".csv"));
        parsed.storageFile = parsed.schema.name + extension;
    }
    const QString seed = storage.value(QStringLiteral("seedFile")).toString().trimmed();
    if (!seed.isEmpty()) {
        parsed.seedFile = QFileInfo(seed).isAbsolute() ? seed : QDir(parsed.configDir).filePath(seed);
    }

    *config = parsed;
    if (error)
        error->clear();
    return true;
}
