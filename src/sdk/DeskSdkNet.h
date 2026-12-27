#pragma once

#include <QHash>
#include <QObject>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <memory>

class QNetworkAccessManager;

/**
 * @file DeskSdkNet.h
 * @brief deskSDK 网络模块（QML 属性路径：`deskSDK.net`）。
 */

/**
 * @class DeskSdkNet
 * @brief 异步 HTTP(S) 请求模块。
 *
 * 模块职责：
 * - 提供统一的异步 HTTP(S) 请求入口 `request()`，结果通过 `finished(requestId, response)` 信号回报；
 * - 支持自定义方法/请求头/请求体、传输超时、响应体大小上限与请求取消。
 *
 * 行为约定：
 * - 仅允许 `http://` 与 `https://` URL，且必须包含非空 host；`file://` 等其它 scheme 拒绝；
 * - 仅允许 `GET` / `POST` / `PUT` / `PATCH` / `DELETE` / `HEAD` 方法（大小写不敏感，默认 `GET`）；
 * - `request()` 立即返回唯一请求 id（形如 `"req-1"`），不阻塞 GUI 线程；参数校验失败也返回 id，
 *   并在事件循环下一轮异步发出 `finished` 错误结果，保证调用方总能收到恰好一次结果；
 * - `finished` 对每个请求恰好发出一次；响应 map 包含 `ok` / `status` / `headers` / `body` / `error`：
 *   - `headers` 键统一小写，重复响应头以 `", "` 合并；
 *   - `body` 按 UTF-8 解码为字符串（二进制响应可能失真）；
 *   - `ok` 仅当无传输错误、未超出响应体上限、未被取消且 HTTP 状态为 200–399 时为 true；
 *   - HTTP 4xx/5xx 仍返回 `status`/`headers`/`body`，但 `ok=false` 且 `error` 非空。
 *
 * 资源与生命周期：
 * - 内部 `QNetworkAccessManager` 首次收到合法请求时才创建；不调用网络接口时不产生任何网络对象；
 * - 超时使用 `QNetworkRequest::setTransferTimeout()`，不创建轮询 `Timer`；
 * - 收到超过 `maxResponseBytes` 的数据立即 `abort()` 中止请求；
 * - 析构时中止并断开所有未完成请求，不再发出信号。
 *
 * QML 示例：
 * @code{.qml}
 * Connections {
 *     target: deskSDK.net
 *     function onFinished(requestId, response) {
 *         if (response.ok) console.log(response.status, response.body)
 *         else console.warn(response.error)
 *     }
 * }
 * var id = deskSDK.net.request({
 *     url: "https://example.com/api",
 *     method: "GET",
 *     timeoutMs: 8000,
 *     maxResponseBytes: 262144
 * })
 * @endcode
 */
class DeskSdkNet : public QObject
{
    Q_OBJECT
    QML_ANONYMOUS

public:
    /**
     * @brief 构造网络模块（不创建 `QNetworkAccessManager`）。
     * @param parent 父对象；由 `DeskSDK` 以自身为父创建。
     */
    explicit DeskSdkNet(QObject *parent);
    ~DeskSdkNet() override;

    /**
     * @brief 发起异步 HTTP(S) 请求。
     * @param options 请求选项对象，支持以下键：
     *        - `url` (string，必填)：`http://` 或 `https://` URL，host 不能为空；
     *        - `method` (string，可选)：`GET`/`POST`/`PUT`/`PATCH`/`DELETE`/`HEAD`，默认 `GET`；
     *        - `headers` (object，可选)：请求头键值映射；键/值转 UTF-8 发送，禁止包含 CR/LF；
     *        - `body` (string，可选)：请求体 UTF-8 文本；`GET` 与 `HEAD` 不允许非空 body；
     *        - `timeoutMs` (int，可选)：传输超时毫秒，默认 15000，夹取 100–120000；
     *        - `maxResponseBytes` (int，可选)：响应体上限字节，默认 4194304（4 MiB），
     *          夹取 1024–16777216（16 MiB）。
     * @return 请求 id（`"req-N"`）。无论校验成功与否都会返回非空 id，后续通过 `finished` 信号获取结果。
     */
    Q_INVOKABLE QString request(const QVariantMap &options);

    /**
     * @brief 取消指定请求。
     * @param requestId `request()` 返回的请求 id。
     * @return 找到并触发取消返回 true；请求不存在或已完成返回 false。
     * @note 取消后该请求仍会通过 `finished` 发出一次结果（`ok=false`，`error` 为取消文案）。
     */
    Q_INVOKABLE bool cancel(const QString &requestId);

    /**
     * @brief 取消全部进行中的请求。
     * @note 每个被取消的请求都会通过 `finished` 发出一次取消结果；无进行中请求时无操作。
     */
    Q_INVOKABLE void cancelAll();

signals:
    /**
     * @brief 请求完成信号。
     * @param requestId 对应的请求 id（与 `request()` 返回值一致）。
     * @param response 结果对象：`ok` (bool)、`status` (int，HTTP 状态码，无响应时为 0)、
     *                 `headers` (object，小写键)、`body` (string，UTF-8 文本)、`error` (string，成功为空)。
     */
    void finished(const QString &requestId, const QVariantMap &response);

private:
    struct PendingRequest;

    /// 延迟创建网络管理器；仅在解析到合法请求参数后调用
    QNetworkAccessManager *ensureManager();
    /// 构造参数校验失败时的异步错误回报，避免同步重入调用方回调
    void scheduleError(const QString &requestId, const QString &error);
    /// 汇总响应、释放回复对象并发出 `finished`
    void finishRequest(const std::shared_ptr<PendingRequest> &pending);

    QNetworkAccessManager *m_manager = nullptr;
    QHash<QString, std::shared_ptr<PendingRequest>> m_pending;
    quint64 m_nextRequestId = 0;
};
