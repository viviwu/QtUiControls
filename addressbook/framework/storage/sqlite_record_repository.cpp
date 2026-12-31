/**
* @file
* @brief SqliteRecordRepository 实现
* @author wuxw
*/

#include "storage/sqlite_record_repository.h"

#include "model/record_lifecycle.h"

#include <QDateTime>
#include <QRegularExpression>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {

QString quoteIdentifier(const QString &identifier)
{
    return QLatin1Char('"') + identifier + QLatin1Char('"');
}

QString columnAffinity(FieldType type)
{
    switch (type) {
    case FieldType::Int:
    case FieldType::Bool:
    case FieldType::Enum:
        return QStringLiteral("INTEGER");
    case FieldType::Double:
        return QStringLiteral("REAL");
    case FieldType::String:
    case FieldType::Date:
    case FieldType::DateTime:
    case FieldType::OptionStr:
        break;
    }
    return QStringLiteral("TEXT");
}

QString escapeLikePattern(const QString &token)
{
    QString escaped = token;
    escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
    escaped.replace(QLatin1Char('%'), QStringLiteral("\\%"));
    escaped.replace(QLatin1Char('_'), QStringLiteral("\\_"));
    return QLatin1Char('%') + escaped + QLatin1Char('%');
}

QJsonObject recordFromQuery(const QSqlQuery &query, const RecordSchema &schema)
{
    QJsonObject record;
    for (int i = 0; i < schema.fields.size(); ++i) {
        const Field &field = schema.fields.at(i);
        const QVariant value = query.value(i);
        record.insert(field.key, value.isNull() ? QJsonValue() : QJsonValue::fromVariant(value));
    }
    return record;
}

void bindFieldValue(QSqlQuery &query, const Field &field, const QJsonValue &value)
{
    const QString placeholder = QLatin1Char(':') + field.key;
    switch (field.type) {
    case FieldType::Int:
    case FieldType::Enum:
        query.bindValue(placeholder, value.toInt());
        break;
    case FieldType::Double:
        query.bindValue(placeholder, value.toDouble());
        break;
    case FieldType::Bool:
        query.bindValue(placeholder, value.toBool() ? 1 : 0);
        break;
    case FieldType::String:
    case FieldType::Date:
    case FieldType::DateTime:
    case FieldType::OptionStr:
        query.bindValue(placeholder, value.toString());
        break;
    }
}

} // namespace

SqliteRecordRepository::~SqliteRecordRepository()
{
    close();
}

bool SqliteRecordRepository::openStorage(const QString &location, QString *error)
{
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        return setError(error, QStringLiteral("Qt SQLite 驱动（QSQLITE）不可用，无法使用 SQLite 存储"));
    }

    m_connectionName = QStringLiteral("recordframework_")
        + QUuid::createUuid().toString(QUuid::WithoutBraces);

    QString openError;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
        db.setDatabaseName(location);
        if (!db.open()) {
            openError = db.lastError().text();
            db = QSqlDatabase();
        }
    }
    if (!openError.isEmpty()) {
        closeStorage();
        return setError(error, QStringLiteral("无法打开 SQLite 数据库 %1：%2").arg(location, openError));
    }

    if (!ensureTable(error)) {
        closeStorage();
        return false;
    }
    return true;
}

void SqliteRecordRepository::closeStorage()
{
    if (m_connectionName.isEmpty())
        return;
    {
        QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
        if (db.isOpen())
            db.close();
    }
    QSqlDatabase::removeDatabase(m_connectionName);
    m_connectionName.clear();
}

bool SqliteRecordRepository::ensureTable(QString *error)
{
    const RecordSchema &model = schema();
    const QString table = quoteIdentifier(model.name);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);

    QStringList definitions;
    for (const Field &field : model.fields) {
        if (field.autoFill == AutoFill::PrimaryKey)
            definitions.append(quoteIdentifier(field.key) + QStringLiteral(" INTEGER PRIMARY KEY AUTOINCREMENT"));
        else
            definitions.append(quoteIdentifier(field.key) + QLatin1Char(' ') + columnAffinity(field.type));
    }

    QSqlQuery createQuery(db);
    const QString createSql = QStringLiteral("CREATE TABLE IF NOT EXISTS %1 (%2)")
                                  .arg(table, definitions.join(QStringLiteral(", ")));
    if (!createQuery.exec(createSql)) {
        return setError(error, QStringLiteral("初始化数据表失败：%1").arg(createQuery.lastError().text()));
    }

    QSet<QString> existingColumns;
    QSqlQuery infoQuery(db);
    if (!infoQuery.exec(QStringLiteral("PRAGMA table_info(%1)").arg(table))) {
        return setError(error, QStringLiteral("读取表结构失败：%1").arg(infoQuery.lastError().text()));
    }
    while (infoQuery.next())
        existingColumns.insert(infoQuery.value(1).toString());

    const Field *pk = model.primaryKeyField();
    if (pk && !existingColumns.contains(pk->key)) {
        return setError(error, QStringLiteral("数据表 %1 缺少主键列 %2，无法自动迁移").arg(model.name, pk->key));
    }

    // 配置新增字段时自动补列；旧记录该列为 NULL，读取时由 RecordValidator 填充默认值
    for (const Field &field : model.fields) {
        if (existingColumns.contains(field.key))
            continue;
        QSqlQuery alterQuery(db);
        const QString alterSql = QStringLiteral("ALTER TABLE %1 ADD COLUMN %2 %3")
                                     .arg(table, quoteIdentifier(field.key), columnAffinity(field.type));
        if (!alterQuery.exec(alterSql)) {
            return setError(error, QStringLiteral("自动添加列 %1 失败：%2")
                                       .arg(field.key, alterQuery.lastError().text()));
        }
    }
    return true;
}

QList<QJsonObject> SqliteRecordRepository::query(const QString &keyword, QString *error) const
{
    const RecordSchema &model = schema();
    const QString table = quoteIdentifier(model.name);
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);

    QStringList columns;
    for (const Field &field : model.fields)
        columns.append(quoteIdentifier(field.key));
    QString sql = QStringLiteral("SELECT %1 FROM %2").arg(columns.join(QStringLiteral(", ")), table);

    const QStringList tokens = keyword.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    const QStringList searchFields = model.searchFieldKeys();
    QStringList tokenClauses;
    for (int t = 0; t < tokens.size(); ++t) {
        QStringList parts;
        for (const QString &key : searchFields) {
            parts.append(QStringLiteral("CAST(%1 AS TEXT) LIKE :k%2 ESCAPE '\\'")
                             .arg(quoteIdentifier(key))
                             .arg(t));
        }
        if (!parts.isEmpty())
            tokenClauses.append(QLatin1Char('(') + parts.join(QStringLiteral(" OR ")) + QLatin1Char(')'));
    }
    if (!tokenClauses.isEmpty())
        sql += QStringLiteral(" WHERE ") + tokenClauses.join(QStringLiteral(" AND "));
    sql += QStringLiteral(" ORDER BY %1 ASC").arg(quoteIdentifier(model.primaryKey()));

    QSqlQuery sqlQuery(db);
    if (!sqlQuery.prepare(sql)) {
        setError(error, QStringLiteral("查询语句准备失败：%1").arg(sqlQuery.lastError().text()));
        return {};
    }
    for (int t = 0; t < tokens.size(); ++t)
        sqlQuery.bindValue(QStringLiteral(":k%1").arg(t), escapeLikePattern(tokens.at(t)));
    if (!sqlQuery.exec()) {
        setError(error, QStringLiteral("查询%1失败：%2").arg(model.labelOrDefault(), sqlQuery.lastError().text()));
        return {};
    }

    QList<QJsonObject> records;
    while (sqlQuery.next())
        records.append(recordFromQuery(sqlQuery, model));
    if (error)
        error->clear();
    return records;
}

std::optional<QJsonObject> SqliteRecordRepository::fetch(qint64 id, QString *error) const
{
    const RecordSchema &model = schema();
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QStringList columns;
    for (const Field &field : model.fields)
        columns.append(quoteIdentifier(field.key));

    const QString sql = QStringLiteral("SELECT %1 FROM %2 WHERE %3 = :id")
                            .arg(columns.join(QStringLiteral(", ")),
                                 quoteIdentifier(model.name),
                                 quoteIdentifier(model.primaryKey()));
    QSqlQuery sqlQuery(db);
    sqlQuery.prepare(sql);
    sqlQuery.bindValue(QStringLiteral(":id"), id);
    if (!sqlQuery.exec()) {
        setError(error, QStringLiteral("读取%1失败：%2").arg(model.labelOrDefault(), sqlQuery.lastError().text()));
        return std::nullopt;
    }
    if (!sqlQuery.next()) {
        setError(error, notFoundMessage(id));
        return std::nullopt;
    }
    if (error)
        error->clear();
    return recordFromQuery(sqlQuery, model);
}

std::optional<qint64> SqliteRecordRepository::insertRecord(const QJsonObject &record, QString *error)
{
    const RecordSchema &model = schema();
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);

    QStringList columns;
    QStringList placeholders;
    QList<const Field *> boundFields;
    for (const Field &field : model.fields) {
        if (field.autoFill == AutoFill::PrimaryKey)
            continue;
        columns.append(quoteIdentifier(field.key));
        placeholders.append(QLatin1Char(':') + field.key);
        boundFields.append(&field);
    }

    QString sql;
    if (columns.isEmpty()) {
        sql = QStringLiteral("INSERT INTO %1 DEFAULT VALUES").arg(quoteIdentifier(model.name));
    } else {
        sql = QStringLiteral("INSERT INTO %1 (%2) VALUES (%3)")
                  .arg(quoteIdentifier(model.name), columns.join(QStringLiteral(", ")),
                       placeholders.join(QStringLiteral(", ")));
    }

    QSqlQuery sqlQuery(db);
    if (!sqlQuery.prepare(sql)) {
        setError(error, QStringLiteral("新增%1失败：%2").arg(model.labelOrDefault(), sqlQuery.lastError().text()));
        return std::nullopt;
    }
    for (const Field *field : boundFields)
        bindFieldValue(sqlQuery, *field, record.value(field->key));
    if (!sqlQuery.exec()) {
        setError(error, QStringLiteral("新增%1失败：%2").arg(model.labelOrDefault(), sqlQuery.lastError().text()));
        return std::nullopt;
    }

    const qint64 newId = sqlQuery.lastInsertId().toLongLong();
    if (newId <= 0) {
        setError(error, QStringLiteral("新增%1后未能获取主键").arg(model.labelOrDefault()));
        return std::nullopt;
    }
    if (error)
        error->clear();
    return newId;
}

bool SqliteRecordRepository::updateRecord(const QJsonObject &record, QString *error)
{
    const RecordSchema &model = schema();
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);

    QStringList assignments;
    QList<const Field *> boundFields;
    for (const Field &field : model.fields) {
        if (field.autoFill == AutoFill::PrimaryKey)
            continue;
        assignments.append(quoteIdentifier(field.key) + QStringLiteral(" = :") + field.key);
        boundFields.append(&field);
    }
    if (assignments.isEmpty()) {
        if (error)
            error->clear();
        return true;
    }

    const Field *pk = model.primaryKeyField();
    const QString sql = QStringLiteral("UPDATE %1 SET %2 WHERE %3 = :__pk")
                            .arg(quoteIdentifier(model.name), assignments.join(QStringLiteral(", ")),
                                 quoteIdentifier(pk->key));
    QSqlQuery sqlQuery(db);
    if (!sqlQuery.prepare(sql)) {
        setError(error, QStringLiteral("更新%1失败：%2").arg(model.labelOrDefault(), sqlQuery.lastError().text()));
        return false;
    }
    for (const Field *field : boundFields)
        bindFieldValue(sqlQuery, *field, record.value(field->key));
    const qint64 id = RecordLifecycle::primaryKeyOf(model, record);
    sqlQuery.bindValue(QStringLiteral(":__pk"), id);
    if (!sqlQuery.exec()) {
        setError(error, QStringLiteral("更新%1失败：%2").arg(model.labelOrDefault(), sqlQuery.lastError().text()));
        return false;
    }
    if (sqlQuery.numRowsAffected() <= 0) {
        setError(error, notFoundMessage(id));
        return false;
    }
    if (error)
        error->clear();
    return true;
}

bool SqliteRecordRepository::deleteRecord(qint64 id, QString *error)
{
    const RecordSchema &model = schema();
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    const QString sql = QStringLiteral("DELETE FROM %1 WHERE %2 = :id")
                            .arg(quoteIdentifier(model.name), quoteIdentifier(model.primaryKey()));
    QSqlQuery sqlQuery(db);
    sqlQuery.prepare(sql);
    sqlQuery.bindValue(QStringLiteral(":id"), id);
    if (!sqlQuery.exec()) {
        setError(error, QStringLiteral("删除%1失败：%2").arg(model.labelOrDefault(), sqlQuery.lastError().text()));
        return false;
    }
    if (sqlQuery.numRowsAffected() <= 0) {
        setError(error, notFoundMessage(id));
        return false;
    }
    if (error)
        error->clear();
    return true;
}

int SqliteRecordRepository::countRecords(QString *error) const
{
    const RecordSchema &model = schema();
    QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    QSqlQuery sqlQuery(db);
    if (!sqlQuery.exec(QStringLiteral("SELECT COUNT(*) FROM %1").arg(quoteIdentifier(model.name)))) {
        setError(error, QStringLiteral("统计%1数量失败：%2").arg(model.labelOrDefault(), sqlQuery.lastError().text()));
        return 0;
    }
    int total = 0;
    if (sqlQuery.next())
        total = sqlQuery.value(0).toInt();
    if (error)
        error->clear();
    return total;
}
