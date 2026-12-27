#pragma once

#include <QObject>
#include <QtQml/qqmlregistration.h>

#include "DeskSdkDb.h"
#include "DeskSdkFile.h"
#include "DeskSdkNet.h"
#include "DeskSdkSys.h"

class AppSettings;
class QJSEngine;
class QQmlEngine;

/**
 * @file DeskSDK.h
 * @brief 插件 SDK 门面（QML 根上下文对象：`deskSDK`）。
 */

/**
 * @class DeskSDK
 * @brief TeakDesk 插件统一 C++ 能力入口（`deskSDK`）。
 *
 * 设计目标：
 * - 所有 QML 插件需要宿主 C++/系统能力时，统一通过根上下文对象 `deskSDK` 访问，禁止直接调用宿主单例或平台 API；
 * - 按能力划分为四个子模块，由门面统一创建、持有并随应用生命周期销毁：
 *   - `deskSDK.sys`：应用身份、平台标识、常用目录、环境变量读取、共享时间源（`currentDateTime` / `watchTime` / `unwatchTime`）与离线时区查询（`availableTimeZones` / `timeZoneNow`）；
 *   - `deskSDK.file`：受限小文件读写、目录列表、元信息与删除；
 *   - `deskSDK.net`：异步 HTTP(S) 请求、超时、响应体上限与取消；
 *   - `deskSDK.db`：按连接名管理的 SQLite 数据库查询与执行。
 *
 * 访问方式：
 * - 插件 QML 不需要额外 `import`，直接使用根上下文属性 `deskSDK`（由 `AppController` 在加载主窗口 QML 前注入）；
 * - `DeskSDK` 同时注册为 QML 单例类型（`import TeakDesk` 后类型名为 `DeskSDK`），由静态 `create()` 返回当前实例；
 * - 四个子模块以 `QML_ANONYMOUS` 注册，不作为可实例化类型暴露给 QML，只能通过 `deskSDK.sys/file/net/db` 获取；
 * - 本类构造函数要求显式传入 `parent`（不可默认构造），避免 QML 引擎绕过 `create()` 构造第二个实例。
 *
 * 结果与错误约定：
 * - 除 `sys` 的只读属性/`env()`/`watchTime()`/`unwatchTime()`/`availableTimeZones()`、`net.request()` 返回请求 id、`net.cancel()` 返回 bool、`db.isOpen()` 返回 bool 外，
 *   所有接口返回 `QVariantMap`（QML 普通对象），统一包含：
 *   - `ok` (bool)：操作是否成功；
 *   - `error` (string)：失败时的本地化错误文案；成功为空字符串；
 * - 接口不抛出 C++ 异常、不弹窗、不阻塞等待网络；错误由调用方检查 `ok` 处理。
 *
 * 线程、性能与生命周期：
 * - 所有模块均在 GUI 主线程使用，不支持跨线程调用；
 * - 除 `sys` 共享时间源在存在 `watchTime()` 订阅时懒创建的单个按时间边界对齐单次 `QTimer` 外，模块不创建计时器、不轮询，
 *   也不在构造时加载网络管理器或 SQLite 驱动；订阅清零后共享时间源计时器立即停止；
 * - `DeskSDK` 由 `AppController` 创建并持有；析构时先销毁子模块，子模块会中止未完成网络请求、关闭数据库连接并销毁时间源计时器；
 * - 天气等占位插件不调用 SDK；时钟插件仅订阅 `sys` 共享时间源并按需调用 `sys.timeZoneNow()`，时区目录仅设置页按需获取且不缓存，因此未添加时钟时 SDK 仅占用少量对象内存且无计时器活动。
 *
 * QML 示例：
 * @code{.qml}
 * // 读取应用数据目录并写入文件
 * var dir = deskSDK.sys.dataDir + "/demo"
 * var write = deskSDK.file.writeText(dir + "/state.txt", "hello")
 * if (!write.ok) console.warn(write.error)
 *
 * // 异步请求并监听结果
 * Connections {
 *     target: deskSDK.net
 *     function onFinished(requestId, response) { ... }
 * }
 * deskSDK.net.request({ url: "https://example.com/api", timeoutMs: 8000 })
 *
 * // SQLite 内存数据库
 * deskSDK.db.open("notes")
 * deskSDK.db.exec("notes", "CREATE TABLE t (id INTEGER PRIMARY KEY, text TEXT)")
 * var rows = deskSDK.db.query("notes", "SELECT * FROM t")
 * deskSDK.db.close("notes")
 * @endcode
 */
class DeskSDK : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    /**
     * @property DeskSDK::sys
     * @brief 系统信息、环境变量与共享时间源模块（只读常量属性），类型为 `DeskSdkSys`。
     * @note 子对象由 `DeskSDK` 持有，生命周期与 `DeskSDK` 一致；属性本身在运行期不变。
     */
    Q_PROPERTY(DeskSdkSys *sys READ sys CONSTANT)

    /**
     * @property DeskSDK::file
     * @brief 文件与目录操作模块（只读常量属性），类型为 `DeskSdkFile`。
     * @note 子对象由 `DeskSDK` 持有，生命周期与 `DeskSDK` 一致；属性本身在运行期不变。
     */
    Q_PROPERTY(DeskSdkFile *file READ file CONSTANT)

    /**
     * @property DeskSDK::net
     * @brief 异步 HTTP(S) 请求模块（只读常量属性），类型为 `DeskSdkNet`。
     * @note 子对象由 `DeskSDK` 持有，生命周期与 `DeskSDK` 一致；属性本身在运行期不变。
     */
    Q_PROPERTY(DeskSdkNet *net READ net CONSTANT)

    /**
     * @property DeskSDK::db
     * @brief SQLite 数据库模块（只读常量属性），类型为 `DeskSdkDb`。
     * @note 子对象由 `DeskSDK` 持有，生命周期与 `DeskSDK` 一致；属性本身在运行期不变。
     */
    Q_PROPERTY(DeskSdkDb *db READ db CONSTANT)

public:
    /**
     * @brief 构造 SDK 门面并创建四个子模块。
     * @param parent 父对象，必须显式传入（禁止默认构造，避免 QML 绕过 `create()` 产生第二实例）。
     * @param settings 可选的应用设置对象；非空时 `sys.dataDir` 读取其 `dataDirectory` 并跟随设置变更，
     *                 为空时回退 `QStandardPaths::AppDataLocation`（测试或无宿主场景）。
     * @note 构造过程只分配四个子模块对象，不访问文件系统、网络或数据库；`settings` 生命周期须长于本对象。
     */
    explicit DeskSDK(QObject *parent, AppSettings *settings = nullptr);

    /**
     * @brief 析构 SDK 门面。
     * @note 子模块以本对象为父对象自动销毁：网络模块会中止未完成请求，数据库模块会关闭全部连接。
     */
    ~DeskSDK() override;

    /**
     * @brief QML 单例工厂方法。
     * @param engine 发起请求的 QML 引擎（未使用）。
     * @param jsEngine JS 引擎（未使用）。
     * @return 当前进程唯一的 `DeskSDK` 实例（由 `AppController` 创建）；未创建时返回 nullptr。
     * @note 本方法仅保证返回既有实例，不负责创建或转移所有权。
     */
    static DeskSDK *create(QQmlEngine *engine, QJSEngine *jsEngine = nullptr);

    /**
     * @brief 获取系统模块。
     * @return `DeskSdkSys` 子对象指针，始终非空。
     */
    DeskSdkSys *sys() const;

    /**
     * @brief 获取文件模块。
     * @return `DeskSdkFile` 子对象指针，始终非空。
     */
    DeskSdkFile *file() const;

    /**
     * @brief 获取网络模块。
     * @return `DeskSdkNet` 子对象指针，始终非空。
     */
    DeskSdkNet *net() const;

    /**
     * @brief 获取数据库模块。
     * @return `DeskSdkDb` 子对象指针，始终非空。
     */
    DeskSdkDb *db() const;

private:
    DeskSdkSys *m_sys = nullptr;
    DeskSdkFile *m_file = nullptr;
    DeskSdkNet *m_net = nullptr;
    DeskSdkDb *m_db = nullptr;

    /// 当前进程唯一的 SDK 实例，供 QML 单例 `create()` 返回
    static DeskSDK *s_instance;
};
