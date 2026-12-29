/**
* @file
* @brief RecordConfig：加载配置文件（模型定义 + 默认存储后端 + 示例数据路径）
* @author wuxw
*/

#pragma once

#include "model/record_schema.h"
#include "storage/record_repository.h"

#include <QString>

/**
 * @brief 应用配置
 *
 * 配置文件 = 模型定义（name/title/fields...） + storage 节点（backend/file/seedFile）。
 */
struct RecordConfig {
    RecordSchema schema;
    StorageBackend defaultBackend = StorageBackend::Sqlite;
    QString storageFile;
    QString seedFile;
    QString configPath;
    QString configDir;

    static bool loadFromFile(const QString &path, RecordConfig *config, QString *error = nullptr);
};
