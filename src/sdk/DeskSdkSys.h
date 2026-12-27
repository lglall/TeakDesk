#pragma once

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

class QTimer;
class AppSettings;

/**
 * @file DeskSdkSys.h
 * @brief deskSDK 系统模块（QML 属性路径：`deskSDK.sys`）。
 */

/**
 * @class DeskSdkSys
 * @brief 系统信息、环境变量、共享时间源与离线时区查询模块。
 *
 * 模块职责：
 * - 向 QML 插件提供宿主应用身份（应用名、版本、平台）与常用目录（用户主目录、应用数据目录、临时目录）；
 * - 提供只读环境变量查询 `env()`；
 * - 提供共享时间源 `currentDateTime` 及 `watchTime()` / `unwatchTime()` 订阅接口，供时钟等插件在不使用 QML `Timer` 的前提下按时间更新显示；
 * - 提供离线时区能力 `availableTimeZones()` 与 `timeZoneNow()`（仅 `UTC` 与固定 `UTC±HH:MM` 目录，不枚举系统时区库，固定偏移无夏令时，无网络请求）。
 *
 * 使用与约束：
 * - 通过 `deskSDK.sys` 访问，不需要也不应直接实例化本类；
 * - 身份/临时目录属性为 `CONSTANT`，在进程生命周期内不变；`dataDir` 跟随应用设置 `storage/dataDirectory`，
 *   默认 `QStandardPaths::AppDataLocation`，设置变更时发出 `dataDirChanged()` 通知 QML 绑定刷新；
 *   `currentDateTime` 为动态属性，读取时始终返回当前本地时间，并在共享时间源触发时发出 `currentDateTimeChanged()` 通知 QML 绑定刷新；
 * - 模块不提供写环境变量、启动进程、读写系统注册表/plist 等高权限系统操作；
 * - **共享时间源是零轮询规则的唯一窄例外**：仅在存在 `watchTime()` 订阅时懒创建单个按时间边界对齐的单次 `QTimer`
 *   （`Qt::PreciseTimer`），每次触发后重新对齐下一周期；最后一个订阅退订后立即 `stop()`，未订阅时不创建计时器；
 * - 多个订阅共享同一个计时器，实际触发周期取所有已订阅间隔中的最小值（1000–60000 ms）；
 * - 所有方法运行在 GUI 主线程，除上述共享时间源外无异步任务、不缓存其它可变系统状态。
 *
 * QML 示例：
 * @code{.qml}
 * // 基础信息
 * Text {
 *     text: "TeakDesk " + deskSDK.sys.appVersion + " (" + deskSDK.sys.platform + ")"
 * }
 *
 * // 共享时间源：仅在可见时订阅，不可见/销毁时退订（插件 QML 尽量不使用 Timer）
 * // 退出阶段 deskSDK 可能为空，绑定与析构退订前统一判空
 * Item {
 *     property int timeWatchId: 0
 *     readonly property bool sdkReady: typeof deskSDK !== "undefined" && deskSDK !== null
 *     readonly property date now: sdkReady ? deskSDK.sys.currentDateTime : new Date(0)
 *     Component.onCompleted: timeWatchId = sdkReady ? deskSDK.sys.watchTime() : 0
 *     Component.onDestruction: if (timeWatchId !== 0 && sdkReady) deskSDK.sys.unwatchTime(timeWatchId)
 *     Text { text: Qt.formatTime(now, "HH:mm:ss") }
 * }
 * @endcode
 */
class DeskSdkSys : public QObject
{
    Q_OBJECT
    QML_ANONYMOUS

    /**
     * @property DeskSdkSys::appName
     * @brief 宿主应用名，来自 `QCoreApplication::applicationName()`（通常为 `"TeakDesk"`）。
     * @note 只读常量属性；若应用未设置应用名则可能为空字符串。
     */
    Q_PROPERTY(QString appName READ appName CONSTANT)

    /**
     * @property DeskSdkSys::appVersion
     * @brief 宿主应用版本号，来自 `QCoreApplication::applicationVersion()`（如 `"0.1.0"`）。
     * @note 只读常量属性；版本未设置时可能为空字符串。
     */
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)

    /**
     * @property DeskSdkSys::platform
     * @brief 当前运行平台标识，取值为 `"windows"`、`"macos"`、`"linux"` 或 `"unknown"`。
     * @note 编译期确定，用于插件按平台分支展示，不包含 CPU 架构信息。
     */
    Q_PROPERTY(QString platform READ platform CONSTANT)

    /**
     * @property DeskSdkSys::homeDir
     * @brief 当前用户主目录的本地绝对路径（`QDir::homePath()`）。
     * @note 例如 `C:/Users/demo` 或 `/home/demo`；路径分隔符已由 Qt 规范化为 `/`。
     */
    Q_PROPERTY(QString homeDir READ homeDir CONSTANT)

    /**
     * @property DeskSdkSys::dataDir
     * @brief 应用数据目录的本地绝对路径（来自应用设置 `storage/dataDirectory`，默认 `QStandardPaths::AppDataLocation`）。
     * @note 插件持久化自身配置/数据时建议在此目录下自行创建子目录，例如 `dataDir + "/my-plugin"`；
     *       目录可能尚未存在，写入前使用 `deskSDK.file.mkdir()` 或 `writeText(..., createDirectories=true)`。
     *       用户在设置窗口修改数据目录后属性会发出 `dataDirChanged()`，绑定到该属性的 QML 表达式自动刷新；
     *       系统可能返回空字符串（异常环境），调用方应检查非空。
     */
    Q_PROPERTY(QString dataDir READ dataDir NOTIFY dataDirChanged)

    /**
     * @property DeskSdkSys::tempDir
     * @brief 系统临时目录的本地绝对路径（`QDir::tempPath()`）。
     * @note 临时文件可能被系统清理，不应用于持久化重要数据。
     */
    Q_PROPERTY(QString tempDir READ tempDir CONSTANT)

    /**
     * @property DeskSdkSys::currentDateTime
     * @brief 当前本地日期时间（`QDateTime`，QML 中呈现为 `Date`）。
     *
     * 每次读取都返回调用时刻的 `QDateTime::currentDateTime()`，不缓存旧值；在共享时间源存在订阅且到达调度边界时，
     * 模块发出 `currentDateTimeChanged()`，依赖该属性的 QML 绑定随之重新计算。
     * @note 未调用 `watchTime()` 时属性仍可读取，但不会主动发出变化通知；需要随秒刷新的插件必须通过 `watchTime()`
     *       订阅，并在内容不可见、窗口隐藏/最小化/折叠或组件销毁时调用 `unwatchTime()` 退订。
     * @see watchTime(), unwatchTime()
     */
    Q_PROPERTY(QDateTime currentDateTime READ currentDateTime NOTIFY currentDateTimeChanged)

public:
    /**
     * @brief 构造系统模块。
     * @param parent 父对象；由 `DeskSDK` 以自身为父创建，确保生命周期一致。
     * @param settings 可选的应用设置对象（由宿主 `AppController` 持有且生命周期长于本模块）；
     *                 非空时 `dataDir` 读取 `settings->dataDirectory()` 并跟随 `dataDirectoryChanged` 发出通知，
     *                 为空时回退 `QStandardPaths::AppDataLocation`。
     * @note 构造时不创建共享时间源计时器、不创建任何额外对象。
     */
    explicit DeskSdkSys(QObject *parent, AppSettings *settings = nullptr);

    /**
     * @brief 读取宿主应用名。
     * @return `QCoreApplication::applicationName()` 的返回值，未设置时为空字符串。
     */
    QString appName() const;

    /**
     * @brief 读取宿主应用版本号。
     * @return `QCoreApplication::applicationVersion()` 的返回值，未设置时为空字符串。
     */
    QString appVersion() const;

    /**
     * @brief 读取当前平台标识。
     * @return `"windows"` / `"macos"` / `"linux"` / `"unknown"` 之一。
     */
    QString platform() const;

    /**
     * @brief 读取用户主目录。
     * @return 主目录绝对路径（Qt 使用 `/` 分隔）。
     */
    QString homeDir() const;

    /**
     * @brief 读取应用数据目录（`dataDir` 属性的 getter）。
     * @return 已注入 `AppSettings` 时为 `settings->dataDirectory()`（默认 `QStandardPaths::AppDataLocation`，
     *         用户可在设置窗口修改）；未注入设置对象时为 `QStandardPaths::AppDataLocation`；异常环境可能为空或相对。
     */
    QString dataDir() const;

    /**
     * @brief 读取系统临时目录。
     * @return `QDir::tempPath()` 对应的绝对路径。
     */
    QString tempDir() const;

    /**
     * @brief 读取当前本地日期时间（`currentDateTime` 属性的 getter）。
     * @return 调用时刻的 `QDateTime::currentDateTime()`。
     */
    QDateTime currentDateTime() const;

    /**
     * @brief 读取环境变量（无默认值重载）。
     * @param name 环境变量名；空字符串返回空字符串。
     * @return 环境变量值；未设置时返回空字符串（若已设置但为空，同样返回空字符串）。
     * @note 等价于 `env(name, "")`。
     */
    Q_INVOKABLE QString env(const QString &name) const;

    /**
     * @brief 读取环境变量，未设置时返回默认值。
     * @param name 环境变量名；空字符串恒返回 `defaultValue`。
     * @param defaultValue 环境变量不存在时返回的默认字符串。
     * @return 环境变量对应的字符串值，或 `defaultValue`。
     *
     * QML 示例：
     * @code{.qml}
     * var proxy = deskSDK.sys.env("HTTP_PROXY", "http://127.0.0.1:8080")
     * @endcode
     */
    Q_INVOKABLE QString env(const QString &name, const QString &defaultValue) const;

    /**
     * @brief 订阅共享时间源（默认 1000 ms 间隔重载）。
     * @return 正整数订阅 id（从 1 递增，进程生命周期内不复用），用于后续 `unwatchTime()` 退订。
     * @note 等价于 `watchTime(1000)`；多个插件/实例可同时订阅，共享同一计时器。
     */
    Q_INVOKABLE int watchTime();

    /**
     * @brief 订阅共享时间源，按指定间隔推送 `currentDateTimeChanged()`。
     * @param intervalMs 期望触发间隔（毫秒），夹取到 1000–60000；非法/越界值按夹取结果处理。
     * @return 正整数订阅 id；与其它订阅 id 互不相同。
     *
     * 调度语义：
     * - 首次存在订阅时懒创建单个按时间边界对齐的单次 `QTimer`（`Qt::PreciseTimer`）：首次触发延迟到下一个 interval 边界
     *   （`delay = interval - (now % interval)`，恰好落在边界时取完整 interval），触发时先发出 `currentDateTimeChanged()`
     *   再按触发时刻重新对齐下一周期；
     * - 多个订阅共享同一计时器，实际周期取所有订阅间隔中的最小值；新增/移除订阅或改变间隔会重新对齐调度；
     * - 订阅不会创建多线程或修改系统时间；插件必须成对调用 `unwatchTime()`（`Component.onDestruction`、内容不可见时退订）。
     *
     * QML 示例：
     * @code{.qml}
     * property int watchId: 0
     * readonly property bool sdkReady: typeof deskSDK !== "undefined" && deskSDK !== null
     * readonly property date now: sdkReady ? deskSDK.sys.currentDateTime : new Date(0)
     * Component.onCompleted: watchId = sdkReady ? deskSDK.sys.watchTime() : 0
     * Component.onDestruction: if (watchId !== 0 && sdkReady) deskSDK.sys.unwatchTime(watchId)
     * @endcode
     */
    Q_INVOKABLE int watchTime(int intervalMs);

    /**
     * @brief 取消共享时间源订阅。
     * @param watchId `watchTime()` 返回的订阅 id。
     * @return 找到并成功移除订阅返回 `true`；id 无效或已退订返回 `false`。
     * @note 最后一个订阅被移除后立即停止计时器（不销毁对象，再次订阅会重新启动）；重复退订幂等安全。
     */
    Q_INVOKABLE bool unwatchTime(int watchId);

    /**
     * @brief 获取离线时区目录（无网络请求，不缓存）。
     * @return `QVariantList`，固定 105 项，每项为 `QVariantMap`：`{ id: string, isSystem: bool }`。
     *
     * 字段说明：
     * - `id`：规范时区 ID，仅为 `UTC` 或固定偏移 `UTC±HH:MM`（如 `UTC+08:00`、`UTC+08:45`、`UTC-08:00`），
     *   覆盖 `-12:00` 到 `+14:00` 每 15 分钟一档，零偏移规范 ID 为 `UTC`；不含城市与 `Etc/*`；可直接传给 `timeZoneNow()`；
     * - `isSystem`：是否为当前系统本地 UTC 偏移对应的规范 ID（全目录仅一项为 `true`）。
     *
     * 数据来自共享 `TimeZoneCatalog`，按 UTC 偏移严格升序（`UTC-12:00` … `UTC-00:15`、`UTC`、`UTC+00:15` … `UTC+14:00`）；
     * 固定偏移无夏令时。结果不缓存、不后台扫描；建议仅在设置窗口等需要目录时按需调用一次。
     */
    Q_INVOKABLE QVariantList availableTimeZones() const;

    /**
     * @brief 获取指定时区的当前时间快照（离线，纯计算，无网络请求）。
     * @param timeZoneId 规范时区 ID（`UTC` 或 `UTC±HH:MM`）；空字符串（或仅空白）表示系统当前本地 UTC 偏移对应的固定偏移 ID。
     * @return `QVariantMap` 时间快照或错误结果：
     *
     * 成功字段：
     * - `ok` (bool)：`true`；
     * - `error` (string)：空字符串；
     * - `timeZoneId` (string)：实际使用的规范时区 ID（空串入参时解析为本地固定偏移 ID）；
     * - `offsetSeconds` (int)：该时区固定偏移秒数（固定偏移无夏令时，东区为正）；
     * - `isSystem` (bool)：是否等于系统本地固定偏移规范 ID；
     * - `year` (int)、`month` (int，1–12)、`day` (int)、`hour` (int，0–23)、`minute` (int)、`second` (int)；
     * - `weekday` (int，0–6，0=Sunday，与 JavaScript `Date.getDay()` 一致)。
     *
     * 失败字段：`{ ok: false, error: "<本地化错误文案>" }`（显式传入目录外/城市/`Etc/*`/非规范 ID（如 `UTC+00:00`、`UTC+8:00`、
     * `UTC+08:10`、`UTC+14:15`）或无效 ID 时返回；错误文案随应用语言翻译）。
     * @note QML 把 `QDateTime` 转为 JS `Date` 时始终按本地时区显示，因此需要按其它时区展示时，必须使用本方法返回的
     *       年月日时分秒/星期字段渲染，而不是直接格式化 `currentDateTime`。
     */
    Q_INVOKABLE QVariantMap timeZoneNow(const QString &timeZoneId) const;

signals:
    /**
     * @brief 共享时间源到达调度边界时发出。
     *
     * 发出前 `currentDateTime()` 已返回新的当前时间，绑定 `deskSDK.sys.currentDateTime` 或监听本信号的 QML 会自动刷新。
     * 仅存在至少一个 `watchTime()` 订阅时发出；订阅清零或计时器停止后不再发出。
     */
    void currentDateTimeChanged();

    /**
     * @brief 应用数据目录设置变更时发出。
     *
     * 用户通过设置窗口修改 `storage/dataDirectory` 后发出；监听 `dataDir` 的 QML 绑定会自动重新求值。
     * 未注入 `AppSettings` 时不会发出。
     */
    void dataDirChanged();

private:
    /**
     * @brief 按当前订阅集合重新对齐共享时间源计时器。
     *
     * 无订阅时停止已有计时器；有订阅时懒创建计时器（若尚未创建）并以最短间隔对齐到下一个时间边界。
     * 内部仅在新增/移除订阅与计时器触发后调用。
     */
    void scheduleTimeTimer();

    /**
     * @brief 计算距离下一个 interval 边界的延迟毫秒数。
     * @param intervalMs 已夹取的订阅间隔（1000–60000）。
     * @return 1..intervalMs 之间的延迟；恰好处于边界时返回完整 intervalMs，避免零延迟自旋。
     */
    static int delayToNextBoundary(int intervalMs);

    /// 共享时间源计时器；仅在首次存在订阅时懒创建，以本对象为父自动销毁
    QTimer *m_timeTimer = nullptr;
    /// 时间源订阅表：key 为订阅 id，value 为已夹取的间隔毫秒数
    QHash<int, int> m_timeWatchers;
    /// 下一个可用订阅 id（从 1 开始递增）
    int m_nextTimeWatchId = 1;
    /// 宿主应用设置对象（可选，由 AppController 持有且生命周期长于本模块）；用于读取可配置 dataDir
    AppSettings *m_settings = nullptr;
};
