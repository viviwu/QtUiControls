/**
* @file
* @brief RecordLifecycle：新增 / 更新时统一处理主键、时间戳与只读字段
* @author wuxw
*/

#pragma once

#include "model/record_schema.h"

#include <QDateTime>
#include <QJsonObject>

/**
 * @brief 记录生命周期辅助
 *
 * 所有存储后端共用同一套自动填充逻辑，业务层无需关心主键和时间戳如何生成。
 */
namespace RecordLifecycle {

qint64 primaryKeyOf(const RecordSchema &schema, const QJsonObject &record);
void setPrimaryKey(const RecordSchema &schema, QJsonObject *record, qint64 id);
QString nowText(const QDateTime &now = QDateTime::currentDateTime());

/// 新增：主键使用 newId（SQLite 传 0 由数据库自增），CreatedAt / UpdatedAt 写 now
QJsonObject prepareInsert(const RecordSchema &schema, const QJsonObject &normalizedInput,
                          qint64 newId, const QDateTime &now);

/// 更新：主键与 CreatedAt 保留 existing，UpdatedAt 写 now，非自动的只读字段保留 existing
QJsonObject prepareUpdate(const RecordSchema &schema, const QJsonObject &existing,
                          const QJsonObject &normalizedInput, const QDateTime &now);

} // namespace RecordLifecycle
