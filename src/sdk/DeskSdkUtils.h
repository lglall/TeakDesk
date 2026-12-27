#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QString>
#include <QUrl>
#include <QVariantMap>

/**
 * @file DeskSdkUtils.h
 * @brief deskSDK 内部共享工具与公共限制常量。
 *
 * 本文件仅用于 `src/sdk/` 内部复用：统一构造结果映射、解析并校验本地路径、
 * 夹取数值参数与维护 SDK 公共上限。不直接暴露给 QML 插件，避免插件依赖内部辅助函数。
 * 所有函数均为头文件内联纯函数，不持有状态、不分配 QObject，可在 GUI 主线程安全调用。
 */
namespace DeskSdkLimits {

/// 文本读取默认上限（字节）：1 MiB。
inline constexpr int kDefaultReadBytes = 1024 * 1024;
/// 文本读取最大上限（字节）：8 MiB，防止插件一次读入大文件阻塞界面。
inline constexpr int kMaxReadBytes = 8 * 1024 * 1024;
/// 文本写入最大上限（UTF-8 字节）：8 MiB，与读取上限保持一致。
inline constexpr int kMaxWriteBytes = 8 * 1024 * 1024;
/// 目录列表默认返回条目数。
inline constexpr int kDefaultListEntries = 1000;
/// 目录列表最大返回条目数。
inline constexpr int kMaxListEntries = 5000;

/// HTTP 请求默认传输超时（毫秒）。
inline constexpr int kDefaultTimeoutMs = 15000;
/// HTTP 请求最小传输超时（毫秒）。
inline constexpr int kMinTimeoutMs = 100;
/// HTTP 请求最大传输超时（毫秒）。
inline constexpr int kMaxTimeoutMs = 120000;
/// HTTP 响应体默认上限（字节）：4 MiB。
inline constexpr int kDefaultMaxResponseBytes = 4 * 1024 * 1024;
/// HTTP 响应体最小上限（字节）：1 KiB。
inline constexpr int kMinMaxResponseBytes = 1024;
/// HTTP 响应体最大上限（字节）：16 MiB，防止恶意/异常响应占满内存。
inline constexpr int kMaxMaxResponseBytes = 16 * 1024 * 1024;

/// 共享时间源默认订阅间隔（毫秒）：1 秒。
inline constexpr int kDefaultWatchIntervalMs = 1000;
/// 共享时间源最小订阅间隔（毫秒）：1 秒，避免插件以高频订阅造成不必要重绘。
inline constexpr int kMinWatchIntervalMs = 1000;
/// 共享时间源最大订阅间隔（毫秒）：60 秒。
inline constexpr int kMaxWatchIntervalMs = 60000;

} // namespace DeskSdkLimits

/**
 * @brief deskSDK 内部共享辅助函数命名空间。
 */
namespace DeskSdkUtils {

/**
 * @brief 构造成功结果。
 * @return 含 `ok=true`、`error=""` 的结果映射；调用方可继续插入方法特有字段。
 */
inline QVariantMap makeOk()
{
    return QVariantMap{
        {QStringLiteral("ok"), true},
        {QStringLiteral("error"), QString()},
    };
}

/**
 * @brief 构造失败结果。
 * @param error 已本地化的错误文案（由调用方 `tr()` 或 `QCoreApplication::translate()` 生成）。
 * @return 含 `ok=false`、`error` 的结果映射。
 */
inline QVariantMap makeError(const QString &error)
{
    return QVariantMap{
        {QStringLiteral("ok"), false},
        {QStringLiteral("error"), error},
    };
}

/**
 * @brief 将 QML 传入的路径参数规范化为本地绝对路径。
 *
 * 规则（File 与 Db 模块共用，避免两处重复实现）：
 * - 首尾空白会被裁剪，空串拒绝；
 * - 以 `file:` 开头按 URL 解析，必须合法且 `isLocalFile()` 为真；
 * - 其它输入若带非单字符 scheme（如 `http://`、`qrc://`）拒绝，Windows 盘符 `C:` 视为本地路径；
 * - 结果必须是绝对路径（不接受相对路径与 `~`），并使用 `QDir::cleanPath()` 规范化分隔符。
 *
 * @param input QML 传入的原始路径字符串。
 * @param resolvedPath 输出参数：成功时写入规范化后的本地绝对路径。
 * @param errorMessage 输出参数：失败时写入已本地化的错误原因。
 * @return 解析成功返回 true；参数非法返回 false。
 */
inline bool resolveLocalPath(const QString &input, QString *resolvedPath, QString *errorMessage)
{
    const QString trimmed = input.trimmed();
    if (trimmed.isEmpty()) {
        *errorMessage = QCoreApplication::translate("DeskSDK", "Path must not be empty.");
        return false;
    }

    QString localPath;
    if (trimmed.startsWith(QLatin1String("file:"), Qt::CaseInsensitive)) {
        const QUrl url(trimmed);
        if (!url.isValid() || !url.isLocalFile()) {
            *errorMessage = QCoreApplication::translate("DeskSDK", "Invalid file URL.");
            return false;
        }
        localPath = url.toLocalFile();
    } else {
        // 区分 Windows 盘符（单字符 scheme，如 C:）与真正的 URL scheme（http、qrc 等）
        const QUrl maybeUrl(trimmed);
        if (maybeUrl.isValid() && maybeUrl.scheme().size() > 1) {
            *errorMessage =
                QCoreApplication::translate("DeskSDK", "Only local paths and file:// URLs are supported.");
            return false;
        }
        localPath = trimmed;
    }

    if (localPath.isEmpty() || !QDir::isAbsolutePath(localPath)) {
        *errorMessage = QCoreApplication::translate("DeskSDK", "Path must be absolute.");
        return false;
    }

    *resolvedPath = QDir::cleanPath(localPath);
    return true;
}

/**
 * @brief 将整数夹取到闭区间 [minimum, maximum]。
 * @param value 待夹取的原始值。
 * @param minimum 允许的最小值。
 * @param maximum 允许的最大值。
 * @return 夹取后的值；若 `minimum > maximum` 则返回 `minimum` 保证不越界。
 */
inline int clampInt(int value, int minimum, int maximum)
{
    if (maximum < minimum)
        return minimum;
    if (value < minimum)
        return minimum;
    if (value > maximum)
        return maximum;
    return value;
}

} // namespace DeskSdkUtils
