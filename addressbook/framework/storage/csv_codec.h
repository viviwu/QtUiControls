/**
* @file
* @brief CsvCodec：RFC 4180 风格 CSV 编解码（支持引号、逗号、换行与转义引号）
* @author wuxw
*/

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace CsvCodec {

QString encode(const QList<QStringList> &rows);
bool decode(const QString &text, QList<QStringList> *rows, QString *error = nullptr);

} // namespace CsvCodec
