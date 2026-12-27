#include "DeskSdkNet.h"

#include "DeskSdkUtils.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QStringList>
#include <QUrl>

/**
 * @brief 单个进行中网络请求的内部状态。
 *
 * 由 `m_pending` 与各信号 lambda 共享持有（`std::shared_ptr`），
 * 保证请求生命周期内状态有效，并在完成后自动释放。
 */
struct DeskSdkNet::PendingRequest
{
    /// 底层网络回复对象；取消或析构时可能为空
    QPointer<QNetworkReply> reply;
    /// 已累计读取的响应体字节
    QByteArray body;
    /// 响应体大小上限（字节）
    int maxResponseBytes = DeskSdkLimits::kDefaultMaxResponseBytes;
    /// 是否因超过响应体上限而中止
    bool exceeded = false;
    /// 是否由调用方主动取消
    bool cancelled = false;
    /// 是否已发出 finished 信号，确保每个请求只回报一次
    bool finishedEmitted = false;
    /// 请求唯一 id
    QString requestId;
};

DeskSdkNet::DeskSdkNet(QObject *parent)
    : QObject(parent)
{
}

DeskSdkNet::~DeskSdkNet()
{
    // 析构时断开所有回调并中止未完成回复，避免对象销毁后尾随信号
    for (auto it = m_pending.begin(); it != m_pending.end(); ++it) {
        const auto &pending = it.value();
        if (pending->reply) {
            pending->reply->disconnect(this);
            pending->reply->abort();
        }
    }
    m_pending.clear();

    if (m_manager) {
        m_manager->disconnect(this);
        delete m_manager;
        m_manager = nullptr;
    }
}

QNetworkAccessManager *DeskSdkNet::ensureManager()
{
    // 懒创建：默认占位插件不调用网络接口时，不加载网络管理器与 TLS 相关资源
    if (!m_manager)
        m_manager = new QNetworkAccessManager(this);
    return m_manager;
}

void DeskSdkNet::scheduleError(const QString &requestId, const QString &error)
{
    QVariantMap response = DeskSdkUtils::makeError(error);
    response.insert(QStringLiteral("status"), 0);
    response.insert(QStringLiteral("headers"), QVariantMap());
    response.insert(QStringLiteral("body"), QString());

    // 异步投递，保证 finished 不会在 request() 返回前同步触发
    QMetaObject::invokeMethod(
        this,
        [this, requestId, response]() {
            emit finished(requestId, response);
        },
        Qt::QueuedConnection);
}

QString DeskSdkNet::request(const QVariantMap &options)
{
    const QString requestId = QStringLiteral("req-%1").arg(++m_nextRequestId);

    // 1. 校验 URL：仅允许 http/https 且 host 非空
    const QVariant urlValue = options.value(QStringLiteral("url"));
    const QUrl url = urlValue.typeId() == QMetaType::QUrl ? urlValue.toUrl() : QUrl(urlValue.toString());
    if (!url.isValid() || url.host().isEmpty()) {
        scheduleError(requestId, tr("Invalid request URL."));
        return requestId;
    }
    const QString scheme = url.scheme().toLower();
    if (scheme != QLatin1String("http") && scheme != QLatin1String("https")) {
        scheduleError(requestId, tr("Only http and https URLs are supported."));
        return requestId;
    }

    // 2. 校验方法
    QString method = options.value(QStringLiteral("method"), QStringLiteral("GET")).toString().trimmed().toUpper();
    if (method.isEmpty())
        method = QStringLiteral("GET");
    const bool methodAllowed = method == QLatin1String("GET") || method == QLatin1String("POST")
                               || method == QLatin1String("PUT") || method == QLatin1String("PATCH")
                               || method == QLatin1String("DELETE") || method == QLatin1String("HEAD");
    if (!methodAllowed) {
        scheduleError(requestId, tr("Unsupported HTTP method: %1").arg(method));
        return requestId;
    }

    // 3. 校验请求体：GET/HEAD 不允许携带非空 body
    const QByteArray bodyBytes = options.value(QStringLiteral("body")).toString().toUtf8();
    if ((method == QLatin1String("GET") || method == QLatin1String("HEAD")) && !bodyBytes.isEmpty()) {
        scheduleError(requestId, tr("A request body is not allowed for %1 requests.").arg(method));
        return requestId;
    }

    // 4. 组装请求头，拒绝 CR/LF 防止请求头注入
    QNetworkRequest networkRequest(url);
    const QVariantMap headerMap = options.value(QStringLiteral("headers")).toMap();
    for (auto it = headerMap.constBegin(); it != headerMap.constEnd(); ++it) {
        const QString key = it.key();
        const QString value = it.value().toString();
        if (key.isEmpty() || key.contains(QLatin1Char('\r')) || key.contains(QLatin1Char('\n'))
            || value.contains(QLatin1Char('\r')) || value.contains(QLatin1Char('\n'))) {
            scheduleError(requestId, tr("Invalid request header: %1").arg(key));
            return requestId;
        }
        networkRequest.setRawHeader(key.toUtf8(), value.toUtf8());
    }

    // 5. 超时与响应体上限夹取到安全范围
    const int timeoutMs = DeskSdkUtils::clampInt(
        options.value(QStringLiteral("timeoutMs"), DeskSdkLimits::kDefaultTimeoutMs).toInt(),
        DeskSdkLimits::kMinTimeoutMs,
        DeskSdkLimits::kMaxTimeoutMs);
    const int maxResponseBytes = DeskSdkUtils::clampInt(
        options.value(QStringLiteral("maxResponseBytes"), DeskSdkLimits::kDefaultMaxResponseBytes).toInt(),
        DeskSdkLimits::kMinMaxResponseBytes,
        DeskSdkLimits::kMaxMaxResponseBytes);

    // 传输超时由 Qt 内部计时处理，不使用额外轮询 Timer
    networkRequest.setTransferTimeout(timeoutMs);

    QNetworkAccessManager *manager = ensureManager();
    auto pending = std::make_shared<PendingRequest>();
    pending->maxResponseBytes = maxResponseBytes;
    pending->requestId = requestId;

    QNetworkReply *reply = nullptr;
    if (method == QLatin1String("GET")) {
        reply = manager->get(networkRequest);
    } else if (method == QLatin1String("HEAD")) {
        reply = manager->head(networkRequest);
    } else if (method == QLatin1String("POST")) {
        reply = manager->post(networkRequest, bodyBytes);
    } else {
        reply = manager->sendCustomRequest(networkRequest, method.toUtf8(), bodyBytes);
    }
    if (!reply) {
        scheduleError(requestId, tr("Failed to start network request."));
        return requestId;
    }

    pending->reply = reply;
    m_pending.insert(requestId, pending);

    // 边收边读并累计，避免把无上限响应全部读入内存
    connect(reply, &QNetworkReply::readyRead, this, [pending]() {
        QNetworkReply *currentReply = pending->reply.data();
        if (!currentReply || pending->exceeded)
            return;
        const QByteArray chunk = currentReply->readAll();
        if (pending->body.size() + chunk.size() > pending->maxResponseBytes) {
            pending->exceeded = true;
            currentReply->abort();
            return;
        }
        pending->body.append(chunk);
    });

    connect(reply, &QNetworkReply::finished, this, [this, pending]() {
        finishRequest(pending);
    });

    return requestId;
}

bool DeskSdkNet::cancel(const QString &requestId)
{
    const auto it = m_pending.constFind(requestId);
    if (it == m_pending.constEnd())
        return false;

    const auto &pending = it.value();
    pending->cancelled = true;
    if (pending->reply)
        pending->reply->abort();
    return true;
}

void DeskSdkNet::cancelAll()
{
    // 先拷贝 id 列表：abort 可能同步触发 finished 导致 m_pending 被修改
    const QStringList ids = m_pending.keys();
    for (const QString &id : ids)
        cancel(id);
}

void DeskSdkNet::finishRequest(const std::shared_ptr<PendingRequest> &pending)
{
    if (pending->finishedEmitted)
        return;
    pending->finishedEmitted = true;
    m_pending.remove(pending->requestId);

    QNetworkReply *reply = pending->reply.data();
    if (!reply) {
        QVariantMap response = DeskSdkUtils::makeError(tr("Network request failed."));
        response.insert(QStringLiteral("status"), 0);
        response.insert(QStringLiteral("headers"), QVariantMap());
        response.insert(QStringLiteral("body"), QString());
        emit finished(pending->requestId, response);
        return;
    }

    // 收尾读取：正常路径 readyRead 已取完，此处兜底处理剩余缓冲并再次检查上限
    if (!pending->exceeded && reply->bytesAvailable() > 0) {
        const QByteArray chunk = reply->readAll();
        if (pending->body.size() + chunk.size() > pending->maxResponseBytes)
            pending->exceeded = true;
        else
            pending->body.append(chunk);
    }

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

    QVariantMap headers;
    const QList<QNetworkReply::RawHeaderPair> pairs = reply->rawHeaderPairs();
    for (const auto &pair : pairs) {
        const QString key = QString::fromLatin1(pair.first).toLower();
        const QString value = QString::fromUtf8(pair.second);
        if (headers.contains(key))
            headers[key] = headers.value(key).toString() + QStringLiteral(", ") + value;
        else
            headers.insert(key, value);
    }

    bool ok = false;
    QString error;
    if (pending->exceeded) {
        error = tr("Response body exceeds the %1 byte limit.").arg(pending->maxResponseBytes);
    } else if (pending->cancelled) {
        error = tr("Request cancelled.");
    } else if (reply->error() != QNetworkReply::NoError) {
        error = reply->errorString();
    } else if (status < 200 || status >= 400) {
        error = tr("HTTP request failed with status %1.").arg(status);
    } else {
        ok = true;
    }

    QVariantMap response;
    response.insert(QStringLiteral("ok"), ok);
    response.insert(QStringLiteral("status"), status);
    response.insert(QStringLiteral("headers"), headers);
    response.insert(QStringLiteral("body"), QString::fromUtf8(pending->body));
    response.insert(QStringLiteral("error"), error);

    reply->deleteLater();
    emit finished(pending->requestId, response);
}
