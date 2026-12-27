#include "DeskSdkDb.h"

#include "DeskSdkUtils.h"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStringList>
#include <QTime>

namespace {

/// 将 SQL 值转换为 QML 友好的类型：BLOB 转 Base64，日期时间转 ISO 8601，其余原样返回
QVariant toQmlValue(const QVariant &value)
{
    if (!value.isValid() || value.isNull())
        return QVariant();

    switch (value.typeId()) {
    case QMetaType::QByteArray:
        return QString::fromLatin1(value.toByteArray().toBase64());
    case QMetaType::QDateTime:
        return value.toDateTime().toString(Qt::ISODate);
    case QMetaType::QDate:
        return value.toDate().toString(Qt::ISODate);
    case QMetaType::QTime:
        return value.toTime().toString(Qt::ISODate);
    default:
        return value;
    }
}

/// 按位置序号依次绑定参数，避免命名占位符与 `?` 混用造成未绑定参数
void bindParams(QSqlQuery &query, const QVariantList &params)
{
    for (int i = 0; i < params.size(); ++i)
        query.bindValue(i, params.at(i));
}

} // namespace

DeskSdkDb::DeskSdkDb(QObject *parent)
    : QObject(parent)
{
}

DeskSdkDb::~DeskSdkDb()
{
    // 析构时确保所有 QSqlDatabase 句柄已释放后再移除连接，否则 Qt 会告警连接仍在使用
    const QStringList names = m_open.values();
    for (const QString &name : names)
        closeConnection(name);
    m_open.clear();
}

bool DeskSdkDb::validateName(const QString &name, QString *connectionName, QString *error) const
{
    if (name.isEmpty()) {
        if (error)
            *error = tr("Database connection name is required.");
        return false;
    }
    if (name.size() > 64) {
        if (error)
            *error = tr("Database connection name is too long (maximum 64 characters).");
        return false;
    }
    // 仅允许 ASCII 字母、数字、下划线、连字符，避免非法字符影响 Qt 连接表键
    for (const QChar ch : name) {
        const ushort code = ch.unicode();
        const bool allowed = (code >= 'a' && code <= 'z') || (code >= 'A' && code <= 'Z')
                             || (code >= '0' && code <= '9') || code == '_' || code == '-';
        if (!allowed) {
            if (error) {
                *error = tr("Invalid database connection name: %1 "
                            "(only letters, digits, '_' and '-' are allowed).")
                             .arg(name);
            }
            return false;
        }
    }
    if (connectionName)
        *connectionName = QStringLiteral("teakdesk-sdk-") + name;
    return true;
}

void DeskSdkDb::closeConnection(const QString &name)
{
    const QString connectionName = QStringLiteral("teakdesk-sdk-") + name;
    {
        // 句柄必须在 removeDatabase 前析构，否则 Qt 警告连接仍被引用
        QSqlDatabase db = QSqlDatabase::database(connectionName, false);
        if (db.isOpen())
            db.close();
    }
    QSqlDatabase::removeDatabase(connectionName);
    m_open.remove(name);
}

bool DeskSdkDb::resolveOpenConnection(const QString &name, QString *connectionName, QString *error) const
{
    if (!validateName(name, connectionName, error))
        return false;
    if (!m_open.contains(name)) {
        if (error)
            *error = tr("Database connection is not open: %1").arg(name);
        return false;
    }
    return true;
}

QVariantMap DeskSdkDb::open(const QString &name)
{
    return open(name, QStringLiteral(":memory:"));
}

QVariantMap DeskSdkDb::open(const QString &name, const QString &path)
{
    QString connectionName;
    QString error;
    if (!validateName(name, &connectionName, &error))
        return DeskSdkUtils::makeError(error);

    // 1. 解析数据库路径：":memory:" 或绝对本地路径 / file:// URL
    QString resolvedPath;
    if (path.trimmed() == QLatin1String(":memory:")) {
        resolvedPath = QStringLiteral(":memory:");
    } else {
        if (!DeskSdkUtils::resolveLocalPath(path, &resolvedPath, &error))
            return DeskSdkUtils::makeError(error);

        const QFileInfo info(resolvedPath);
        if (info.exists() && info.isDir()) {
            return DeskSdkUtils::makeError(
                tr("Database path is a directory: %1").arg(resolvedPath));
        }
        // SQLite 不会创建不存在的父目录，打开前先确保父目录存在
        const QString parentPath = info.absolutePath();
        if (!parentPath.isEmpty() && !QDir(parentPath).exists()) {
            if (!QDir().mkpath(parentPath)) {
                return DeskSdkUtils::makeError(
                    tr("Failed to create database directory: %1").arg(parentPath));
            }
        }
    }

    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        return DeskSdkUtils::makeError(
            tr("SQLite database driver (QSQLITE) is not available."));
    }

    // 2. 同名连接已打开时先关闭旧连接再重开
    if (m_open.contains(name))
        closeConnection(name);

    bool opened = false;
    QString openError;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        db.setDatabaseName(resolvedPath);
        opened = db.open();
        if (!opened)
            openError = db.lastError().text();
    }

    if (!opened) {
        // 打开失败时清理连接表，避免留下无效连接占用同名键
        QSqlDatabase::removeDatabase(connectionName);
        return DeskSdkUtils::makeError(tr("Failed to open database: %1").arg(openError));
    }

    m_open.insert(name);

    QVariantMap result = DeskSdkUtils::makeOk();
    result.insert(QStringLiteral("path"), resolvedPath);
    return result;
}

QVariantMap DeskSdkDb::close(const QString &name)
{
    QString connectionName;
    QString error;
    if (!validateName(name, &connectionName, &error))
        return DeskSdkUtils::makeError(error);

    // 未打开视为幂等成功，方便 QML 在清理流程中无条件调用
    if (m_open.contains(name))
        closeConnection(name);
    return DeskSdkUtils::makeOk();
}

bool DeskSdkDb::isOpen(const QString &name) const
{
    QString connectionName;
    if (!validateName(name, &connectionName, nullptr))
        return false;
    if (!m_open.contains(name))
        return false;
    const QSqlDatabase db = QSqlDatabase::database(connectionName, false);
    return db.isOpen();
}

QVariantMap DeskSdkDb::query(const QString &name, const QString &sql) const
{
    return query(name, sql, QVariantList());
}

QVariantMap DeskSdkDb::query(const QString &name, const QString &sql, const QVariantList &params) const
{
    QString connectionName;
    QString error;
    if (!resolveOpenConnection(name, &connectionName, &error))
        return DeskSdkUtils::makeError(error);

    if (sql.trimmed().isEmpty())
        return DeskSdkUtils::makeError(tr("SQL statement is empty."));

    QSqlDatabase db = QSqlDatabase::database(connectionName, false);
    if (!db.isOpen())
        return DeskSdkUtils::makeError(tr("Database connection is not open: %1").arg(name));

    QSqlQuery query(db);
    // 结果集只向前遍历，减少 SQLite 驱动缓存
    query.setForwardOnly(true);

    if (!query.prepare(sql)) {
        return DeskSdkUtils::makeError(
            tr("Failed to prepare SQL query: %1").arg(query.lastError().text()));
    }
    bindParams(query, params);

    if (!query.exec()) {
        return DeskSdkUtils::makeError(
            tr("Failed to execute SQL query: %1").arg(query.lastError().text()));
    }

    // 先取列名（即使无结果行也返回列信息），再逐行转换为键值对象
    const QSqlRecord record = query.record();
    QVariantList columns;
    columns.reserve(record.count());
    for (int i = 0; i < record.count(); ++i)
        columns.append(record.fieldName(i));

    QVariantList rows;
    while (query.next()) {
        QVariantMap row;
        for (int i = 0; i < columns.size(); ++i)
            row.insert(columns.at(i).toString(), toQmlValue(query.value(i)));
        rows.append(row);
    }

    QVariantMap result = DeskSdkUtils::makeOk();
    result.insert(QStringLiteral("columns"), columns);
    result.insert(QStringLiteral("rows"), rows);
    result.insert(QStringLiteral("rowCount"), rows.size());
    return result;
}

QVariantMap DeskSdkDb::exec(const QString &name, const QString &sql) const
{
    return exec(name, sql, QVariantList());
}

QVariantMap DeskSdkDb::exec(const QString &name, const QString &sql, const QVariantList &params) const
{
    QString connectionName;
    QString error;
    if (!resolveOpenConnection(name, &connectionName, &error))
        return DeskSdkUtils::makeError(error);

    if (sql.trimmed().isEmpty())
        return DeskSdkUtils::makeError(tr("SQL statement is empty."));

    QSqlDatabase db = QSqlDatabase::database(connectionName, false);
    if (!db.isOpen())
        return DeskSdkUtils::makeError(tr("Database connection is not open: %1").arg(name));

    QSqlQuery query(db);
    if (!query.prepare(sql)) {
        return DeskSdkUtils::makeError(
            tr("Failed to prepare SQL statement: %1").arg(query.lastError().text()));
    }
    bindParams(query, params);

    if (!query.exec()) {
        return DeskSdkUtils::makeError(
            tr("Failed to execute SQL statement: %1").arg(query.lastError().text()));
    }

    QVariantMap result = DeskSdkUtils::makeOk();
    result.insert(QStringLiteral("changes"), query.numRowsAffected());
    const QVariant lastId = query.lastInsertId();
    result.insert(QStringLiteral("lastInsertId"), lastId.isValid() ? toQmlValue(lastId) : QVariant());
    return result;
}
