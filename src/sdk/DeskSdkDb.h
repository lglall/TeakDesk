#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

/**
 * @file DeskSdkDb.h
 * @brief deskSDK 数据库模块（QML 属性路径：`deskSDK.db`）。
 */

/**
 * @class DeskSdkDb
 * @brief 基于 SQLite（`QSQLITE`）的轻量数据库模块。
 *
 * 模块职责：
 * - 以“连接名”管理多个 SQLite 连接（`:memory:` 或本地文件数据库）；
 * - 提供参数化查询 `query()` 与写入/DDL 执行 `exec()`，结果转换为 QML 友好的键值对象。
 *
 * 连接规则：
 * - 连接名 `name` 必填，仅允许字母、数字、下划线 `_`、连字符 `-`，长度 1–64；
 * - 内部实际连接名为 `teakdesk-sdk-<name>`，与宿主连接隔离；
 * - `path` 为 `":memory:"`（内存库，连接关闭即丢失）或绝对本地路径 / `file://` URL；
 *   文件不存在时由 SQLite 创建，父目录不存在时自动递归创建；相对路径与非本地 scheme 拒绝；
 * - 对同名连接重复 `open()` 会先关闭旧连接再按新路径打开；`close()` 对未打开连接幂等返回成功；
 * - 所有连接在模块析构时关闭；连接只能在 GUI 主线程使用（SQLite 单线程访问）。
 *
 * SQL 与参数约定：
 * - 每次 `query` / `exec` 只执行一条 SQL 语句；多语句请拆分为多次调用；
 * - `params` 为位置参数数组，按顺序绑定到 SQL 中的 `?` 占位符（使用 `QVariantList`）；
 * - 事务通过连续 `exec("BEGIN")` / `exec("COMMIT")` / `exec("ROLLBACK")` 管理；
 * - 所有方法同步执行并返回 `QVariantMap`，不含 `ok` / `error` 的对象统一为 `{ok, error, ...}`；
 *   错误包含底层 `QSqlError::text()`，不抛异常、不弹窗。
 *
 * 值映射（`query` 返回行内字段）：
 * - SQLite 整数 / 浮点 / 文本 / NULL → QML number / string / null（或 undefined）；
 * - BLOB（`QByteArray`）→ Base64 字符串；
 * - 日期时间（`QDateTime` / `QDate` / `QTime`）→ ISO 8601 字符串；
 * - 超过 JS 安全整数范围（±(2^53-1)）的 64 位整数会损失精度；
 * - 行对象以列名为键，若有重复列名后者覆盖前者；结果集不设行数上限，请使用 `LIMIT` 控制数据量。
 *
 * QML 示例：
 * @code{.qml}
 * var db = deskSDK.db
 * if (db.open("notes", deskSDK.sys.dataDir + "/notes.db").ok) {
 *     db.exec("notes", "CREATE TABLE IF NOT EXISTS t (id INTEGER PRIMARY KEY, text TEXT)")
 *     var ins = db.exec("notes", "INSERT INTO t (text) VALUES (?)", ["hello"])
 *     var rows = db.query("notes", "SELECT id, text FROM t WHERE id = ?", [ins.lastInsertId])
 * }
 * @endcode
 */
class DeskSdkDb : public QObject
{
    Q_OBJECT
    QML_ANONYMOUS

public:
    /**
     * @brief 构造数据库模块（不打开任何连接、不加载 SQLite 驱动）。
     * @param parent 父对象；由 `DeskSDK` 以自身为父创建。
     */
    explicit DeskSdkDb(QObject *parent);
    ~DeskSdkDb() override;

    /**
     * @brief 打开内存数据库连接（等价于 `open(name, ":memory:")`）。
     * @param name 连接名（`[A-Za-z0-9_-]{1,64}`）。
     * @return 结果映射：`{ok, error, path}`，成功时 `path` 为 `":memory:"`。
     */
    Q_INVOKABLE QVariantMap open(const QString &name);

    /**
     * @brief 打开 SQLite 数据库连接。
     * @param name 连接名（`[A-Za-z0-9_-]{1,64}`）；同名已打开时先关闭再重开。
     * @param path `":memory:"`，或绝对本地路径 / `file://` URL；文件不存在则创建，父目录自动创建。
     * @return 结果映射：`{ok, error, path}`；路径非法、父目录创建失败、SQLite 驱动不可用或打开失败时
     *         `ok=false` 且 `error` 非空，不保留半开连接。
     */
    Q_INVOKABLE QVariantMap open(const QString &name, const QString &path);

    /**
     * @brief 关闭指定连接。
     * @param name 连接名。
     * @return 结果映射：`{ok, error}`；连接未打开时幂等返回 `ok=true`；连接名非法时 `ok=false`。
     * @note 关闭后该连接上的内存数据库内容丢失；文件数据库数据已落盘。
     */
    Q_INVOKABLE QVariantMap close(const QString &name);

    /**
     * @brief 查询连接当前是否已打开。
     * @param name 连接名。
     * @return 连接名合法且对应 SQLite 连接处于打开状态返回 true，否则 false。
     */
    Q_INVOKABLE bool isOpen(const QString &name) const;

    /**
     * @brief 无参数查询（等价于 `query(name, sql, [])`）。
     * @param name 连接名。
     * @param sql 单条 SQL 查询语句。
     * @return 结果映射：`{ok, error, columns, rows, rowCount}`。
     */
    Q_INVOKABLE QVariantMap query(const QString &name, const QString &sql) const;

    /**
     * @brief 执行参数化查询并返回结果集。
     * @param name 连接名，必须已由 `open()` 打开。
     * @param sql 单条 SQL 语句（如 `SELECT`、`PRAGMA`）；空语句返回错误。
     * @param params 位置参数列表，依次绑定到 SQL 中的 `?` 占位符；无参数传 `[]`。
     * @return 结果映射：
     *         - `ok` (bool) / `error` (string)；
     *         - `columns` (array)：结果列名数组（无结果列时为空数组）；
     *         - `rows` (array)：行对象数组，每项为 `{列名: 值}`；
     *         - `rowCount` (number)：返回行数。
     *         连接未打开、准备语句失败或执行失败时返回 `{ok:false, error}`。
     */
    Q_INVOKABLE QVariantMap query(const QString &name, const QString &sql, const QVariantList &params) const;

    /**
     * @brief 无参数执行写入/DDL 语句（等价于 `exec(name, sql, [])`）。
     * @param name 连接名。
     * @param sql 单条 SQL 语句（INSERT/UPDATE/DELETE/DDL 等）。
     * @return 结果映射：`{ok, error, changes, lastInsertId}`。
     */
    Q_INVOKABLE QVariantMap exec(const QString &name, const QString &sql) const;

    /**
     * @brief 执行参数化写入/DDL 语句。
     * @param name 连接名，必须已由 `open()` 打开。
     * @param sql 单条 SQL 语句；空语句返回错误。
     * @param params 位置参数列表，依次绑定到 SQL 中的 `?` 占位符；无参数传 `[]`。
     * @return 结果映射：
     *         - `ok` (bool) / `error` (string)；
     *         - `changes` (number)：受影响行数（`QSqlQuery::numRowsAffected()`）；
     *         - `lastInsertId`：最近插入行 id（整数），不适用时为空值。
     *         连接未打开、准备语句失败或执行失败时返回 `{ok:false, error}`。
     */
    Q_INVOKABLE QVariantMap exec(const QString &name, const QString &sql, const QVariantList &params) const;

private:
    /// 校验连接名格式；合法时输出内部连接名 `teakdesk-sdk-<name>`
    bool validateName(const QString &name, QString *connectionName, QString *error) const;
    /// 关闭并从 Qt 连接表中移除指定内部连接（要求所有 QSqlDatabase 句柄已离开作用域）
    void closeConnection(const QString &name);
    /// 校验连接已打开并返回内部连接名；失败时写入本地化错误
    bool resolveOpenConnection(const QString &name, QString *connectionName, QString *error) const;

    /// 已成功打开的连接名集合（不含前缀）
    QSet<QString> m_open;
};
