/**
* @file
* @brief RecordSearch：内存记录的关键词匹配（JSON / CSV 后端与统一语义共用）
* @author wuxw
*/

#pragma once

#include "model/record_schema.h"

#include <QJsonObject>

namespace RecordSearch {

/// 多关键词（空格分隔）AND 匹配；每个关键词在 searchFields 中任一字段包含即可
bool matches(const RecordSchema &schema, const QJsonObject &record, const QString &keyword);

} // namespace RecordSearch
