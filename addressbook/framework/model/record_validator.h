/**
* @file
* @brief RecordValidator：字段值归一化（类型转换/裁剪/范围）与通用校验规则
* @author wuxw
*/

#pragma once

#include "model/record_schema.h"

#include <QJsonObject>
#include <QJsonValue>
#include <QStringList>

/**
 * @brief 通用记录校验与归一化工具
 *
 * 表单校验与存储层校验共用同一套规则，保证「界面允许输入的值」与「可落盘的值」一致。
 * 所有记录统一用扁平的 QJsonObject 表示，日期 / 日期时间以 ISO 8601 字符串存储。
 */
class RecordValidator {
public:
    static QJsonValue normalizeValue(const Field &field, const QJsonValue &value);
    static QJsonObject normalizeRecord(const RecordSchema &schema, const QJsonObject &input);
    static bool validateField(const Field &field, const QJsonValue &value, QString *error = nullptr);
    static QStringList validateRecord(const RecordSchema &schema, const QJsonObject &record);
};
