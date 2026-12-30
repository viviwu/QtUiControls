/**
* @file
* @brief RecordSearch 实现
* @author wuxw
*/

#include "model/record_search.h"

#include <QRegularExpression>

namespace RecordSearch {

bool matches(const RecordSchema &schema, const QJsonObject &record, const QString &keyword)
{
    const QString trimmed = keyword.trimmed();
    if (trimmed.isEmpty())
        return true;

    const QStringList tokens = trimmed.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    const QStringList fields = schema.searchFieldKeys();
    for (const QString &token : tokens) {
        bool matched = false;
        for (const QString &key : fields) {
            const QString text = record.value(key).toVariant().toString();
            if (text.contains(token, Qt::CaseInsensitive)) {
                matched = true;
                break;
            }
        }
        if (!matched)
            return false;
    }
    return true;
}

} // namespace RecordSearch
