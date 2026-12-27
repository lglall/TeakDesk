#pragma once

#include <QObject>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

/**
 * @file DeskSdkFile.h
 * @brief deskSDK 文件模块（QML 属性路径：`deskSDK.file`）。
 */

/**
 * @class DeskSdkFile
 * @brief 受限小文件与目录操作模块。
 *
 * 模块职责：
 * - 提供路径存在性/元信息查询、UTF-8 文本读写、目录列表、递归建目录与删除；
 * - 统一校验路径并限制单次读写的字节数与目录条目数，避免插件大文件/海量条目阻塞 GUI 主线程。
 *
 * 路径规则（所有方法一致）：
 * - 接受绝对本地路径（例如 `C:/Users/demo/a.txt`、`/tmp/a.txt`）或 `file://` URL；
 * - 相对路径、`~`、空串与 `http(s)://` 等非本地 scheme 返回 `{ok:false, error}`；
 * - 内部使用 `DeskSdkUtils::resolveLocalPath()` 统一解析。
 *
 * 返回值约定：
 * - 所有方法同步返回 `QVariantMap`（QML 普通对象），至少包含 `ok: bool` 与 `error: string`；
 * - 成功时 `ok=true`、`error=""`，并按方法附返回字段；失败时 `ok=false`、`error` 为本地化错误文案；
 * - 方法不抛异常、不弹窗、不记录日志。
 *
 * 线程与性能约束：
 * - 所有方法在 GUI 主线程同步执行，只适合小文件（读默认 ≤1 MiB、最大 ≤8 MiB；写 ≤8 MiB）与少量条目；
 * - `writeText` 使用 `QSaveFile` 原子写入，提交前失败不会破坏目标文件原有内容；
 * - 本模块不监听目录变化、不包含定时器或后台线程。
 *
 * QML 示例：
 * @code{.qml}
 * var res = deskSDK.file.writeText(deskSDK.sys.dataDir + "/demo/state.txt", "hello")
 * if (!res.ok) console.warn(res.error)
 * @endcode
 */
class DeskSdkFile : public QObject
{
    Q_OBJECT
    QML_ANONYMOUS

public:
    /**
     * @brief 构造文件模块。
     * @param parent 父对象；由 `DeskSDK` 以自身为父创建。
     */
    explicit DeskSdkFile(QObject *parent);

    /**
     * @brief 判断路径是否存在（符号链接跟随目标判断）。
     * @param path 绝对本地路径或 `file://` URL。
     * @return 结果映射：
     *         - `ok` (bool)：路径参数是否合法；
     *         - `error` (string)：参数非法时的本地化错误；
     *         - `exists` (bool)：路径是否存在（仅 `ok=true` 时有效；断链符号链接返回 false）。
     *
     * QML 示例：
     * @code{.qml}
     * var r = deskSDK.file.exists("/tmp/a.txt")
     * if (r.ok && r.exists) { /* ... *\/ }
     * @endcode
     */
    Q_INVOKABLE QVariantMap exists(const QString &path) const;

    /**
     * @brief 查询路径元信息（不读取文件内容）。
     * @param path 绝对本地路径或 `file://` URL。
     * @return 结果映射：
     *         - `ok` (bool)：路径参数是否合法；
     *         - `error` (string)：参数非法时的本地化错误；
     *         - `exists` (bool)：路径不存在时返回 `ok=true, exists=false`（不是错误）；
     *         - 路径存在时额外包含：`path`（规范化绝对路径）、`name`（文件名）、`suffix`（扩展名，无前导点）、
     *           `isFile` / `isDir` / `isSymlink` (bool)、`size` (number，字节数)、
     *           `lastModified` (string，ISO 8601 本地时间)、`readable` / `writable` (bool)。
     */
    Q_INVOKABLE QVariantMap stat(const QString &path) const;

    /**
     * @brief 以默认上限（1 MiB）读取 UTF-8 文本文件。
     * @param path 绝对本地路径或 `file://` URL。
     * @return 等价于 `readText(path, 1048576)`。
     */
    Q_INVOKABLE QVariantMap readText(const QString &path) const;

    /**
     * @brief 读取 UTF-8 文本文件。
     * @param path 绝对本地路径或 `file://` URL，且必须指向普通文件。
     * @param maxBytes 允许读取的最大字节数；夹取到 1–8388608（8 MiB），小于 1 按 1 处理。
     * @return 结果映射：
     *         - `ok` / `error`；
     *         - `text` (string)：按 UTF-8 解码的文本（非法字节序列按替换字符处理）；
     *         - `size` (number)：实际读取的字节数；
     *         - `path` (string)：规范化后的绝对路径。
     *         文件不存在、不是普通文件、打开失败或字节数超过上限时返回 `{ok:false, error}`。
     */
    Q_INVOKABLE QVariantMap readText(const QString &path, int maxBytes) const;

    /**
     * @brief 以默认行为（自动创建父目录）原子写入 UTF-8 文本。
     * @param path 绝对本地路径或 `file://` URL。
     * @param text 待写入的 UTF-8 文本。
     * @return 等价于 `writeText(path, text, true)`。
     */
    Q_INVOKABLE QVariantMap writeText(const QString &path, const QString &text) const;

    /**
     * @brief 原子写入 UTF-8 文本文件（`QSaveFile`）。
     * @param path 绝对本地路径或 `file://` URL；不能是已存在目录。
     * @param text 待写入的文本；UTF-8 编码后不得超过 8 MiB（8388608 字节）。
     * @param createDirectories 为 true 时自动递归创建父目录；为 false 时父目录不存在则失败。
     * @return 结果映射：
     *         - `ok` / `error`；
     *         - `bytesWritten` (number)：实际写入的 UTF-8 字节数；
     *         - `path` (string)：规范化后的绝对路径。
     *         写入失败会放弃提交，目标文件保持原有内容（若原本存在）。
     */
    Q_INVOKABLE QVariantMap writeText(const QString &path, const QString &text, bool createDirectories) const;

    /**
     * @brief 以默认上限（1000 项）列出目录直接子项。
     * @param path 绝对本地路径或 `file://` URL，且必须为已存在目录。
     * @return 等价于 `list(path, 1000)`。
     */
    Q_INVOKABLE QVariantMap list(const QString &path) const;

    /**
     * @brief 列出目录直接子项（不递归、不读取文件内容）。
     *
     * 列表包含隐藏项，不包含 `.` 与 `..`；排序为目录优先，其次按名称忽略大小写升序。
     *
     * @param path 绝对本地路径或 `file://` URL，且必须为已存在目录。
     * @param maxEntries 最大返回条目数；夹取到 1–5000，小于 1 按 1 处理。
     * @return 结果映射：
     *         - `ok` / `error`；
     *         - `path` (string)：规范化后的目录绝对路径；
     *         - `entries` (array)：条目对象数组，每项含
     *           `name` (string)、`path` (string，绝对路径)、`isDir` / `isFile` (bool)、
     *           `size` (number，字节数)、`lastModified` (string，ISO 8601 本地时间)；
     *         - `count` (number)：本次实际返回条目数；
     *         - `truncated` (bool)：目录实际条目数超过 `maxEntries` 时为 true。
     *         路径不存在或不是目录时返回 `{ok:false, error}`。
     */
    Q_INVOKABLE QVariantMap list(const QString &path, int maxEntries) const;

    /**
     * @brief 递归创建目录。
     * @param path 绝对本地路径或 `file://` URL。
     * @return 结果映射：
     *         - `ok` / `error`；
     *         - `created` (bool)：本次是否新建了目录；目录已存在时为 false（仍返回 `ok=true`）；
     *         - `path` (string)：规范化后的绝对路径。
     *         路径已存在且为普通文件，或创建失败时返回 `{ok:false, error}`。
     */
    Q_INVOKABLE QVariantMap mkdir(const QString &path) const;

    /**
     * @brief 删除文件、符号链接或空目录（非递归）。
     * @param path 绝对本地路径或 `file://` URL。
     * @return 等价于 `remove(path, false)`。
     */
    Q_INVOKABLE QVariantMap remove(const QString &path) const;

    /**
     * @brief 删除文件、符号链接或目录。
     *
     * 安全约束：
     * - 拒绝文件系统根目录（如 `/`、`C:/`），避免误删整盘；
     * - 符号链接只删除链接本身，不递归删除链接指向的目标；
     * - `recursive=false` 时目录必须为空，否则失败；`recursive=true` 时递归删除目录内容。
     *
     * @param path 绝对本地路径或 `file://` URL。
     * @param recursive 是否递归删除非空目录。
     * @return 结果映射：`{ok, error}`；路径不存在、非空目录非递归或删除失败时 `ok=false`。
     */
    Q_INVOKABLE QVariantMap remove(const QString &path, bool recursive) const;
};
