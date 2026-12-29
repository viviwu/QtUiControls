/**
* @file
* @brief CsvCodec 实现
* @author wuxw
*/

#include "storage/csv_codec.h"

namespace {

QString encodeField(const QString &field)
{
    const bool needsQuote = field.contains(QLatin1Char(',')) || field.contains(QLatin1Char('"'))
        || field.contains(QLatin1Char('\n')) || field.contains(QLatin1Char('\r'))
        || (!field.isEmpty() && (field.startsWith(QLatin1Char(' ')) || field.endsWith(QLatin1Char(' '))));
    if (!needsQuote)
        return field;
    QString escaped = field;
    escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

} // namespace

QString CsvCodec::encode(const QList<QStringList> &rows)
{
    QString output;
    for (const QStringList &row : rows) {
        QStringList encoded;
        encoded.reserve(row.size());
        for (const QString &field : row)
            encoded.append(encodeField(field));
        output += encoded.join(QLatin1Char(','));
        output += QLatin1Char('\n');
    }
    return output;
}

bool CsvCodec::decode(const QString &text, QList<QStringList> *rows, QString *error)
{
    if (!rows) {
        if (error)
            *error = QStringLiteral("CSV 输出指针为空");
        return false;
    }
    rows->clear();

    QString input = text;
    if (input.startsWith(QChar(0xFEFF)))
        input.remove(0, 1);

    QStringList currentRow;
    QString field;
    bool inQuotes = false;

    auto finishRow = [&]() {
        currentRow.append(field);
        field.clear();
        if (!(currentRow.size() == 1 && currentRow.first().isEmpty()))
            rows->append(currentRow);
        currentRow.clear();
    };

    for (int i = 0; i < input.size(); ++i) {
        const QChar ch = input.at(i);
        if (inQuotes) {
            if (ch == QLatin1Char('"')) {
                if (i + 1 < input.size() && input.at(i + 1) == QLatin1Char('"')) {
                    field.append(QLatin1Char('"'));
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                field.append(ch);
            }
            continue;
        }

        if (ch == QLatin1Char('"')) {
            if (field.isEmpty())
                inQuotes = true;
            else
                field.append(ch);
        } else if (ch == QLatin1Char(',')) {
            currentRow.append(field);
            field.clear();
        } else if (ch == QLatin1Char('\r') || ch == QLatin1Char('\n')) {
            if (ch == QLatin1Char('\r') && i + 1 < input.size() && input.at(i + 1) == QLatin1Char('\n'))
                ++i;
            finishRow();
        } else {
            field.append(ch);
        }
    }

    if (inQuotes) {
        if (error)
            *error = QStringLiteral("CSV 解析失败：存在未闭合的引号");
        rows->clear();
        return false;
    }
    if (!field.isEmpty() || !currentRow.isEmpty())
        finishRow();

    if (error)
        error->clear();
    return true;
}
