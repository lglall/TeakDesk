// 覆盖 deskSDK 门面与 sys / file / net / db 四个模块的核心契约、资源上限与错误路径
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QHostAddress>
#include <QSet>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QUrl>
#include <QtTest>

#include "AppSettings.h"
#include "sdk/DeskSDK.h"

namespace {

/// 测试用极简 HTTP 服务器：记录请求并在首个可读事件后写出预设响应，或保持挂起用于测试取消
struct LocalHttpServer
{
    QTcpServer server;
    QByteArray response;
    QByteArray requestData;
    bool hang = false;
    bool replied = false;

    LocalHttpServer()
    {
        QObject::connect(&server, &QTcpServer::newConnection, &server, [this]() {
            while (QTcpSocket *socket = server.nextPendingConnection()) {
                QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket]() {
                    requestData.append(socket->readAll());
                    if (hang || replied)
                        return;
                    replied = true;
                    socket->write(response);
                    socket->flush();
                    socket->disconnectFromHost();
                });
                QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
    }

    bool listen() { return server.listen(QHostAddress::LocalHost, 0); }

    QUrl url(const QString &path = QStringLiteral("/")) const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1%2").arg(server.serverPort()).arg(path));
    }
};

/// 按输入路径解析后检查错误结果是否带有非空本地化错误
void verifyErrorResult(const QVariantMap &result)
{
    QCOMPARE(result.value(QStringLiteral("ok")).toBool(), false);
    QVERIFY(!result.value(QStringLiteral("error")).toString().isEmpty());
}

/// 独立按系统当前 UTC 偏移计算本地固定偏移规范 ID（不依赖 TimeZoneCatalog，避免同源错误）
QString expectedLocalFixedId()
{
    const QTimeZone zone = QTimeZone::systemTimeZone();
    if (!zone.isValid())
        return QStringLiteral("UTC");
    const int offset = zone.offsetFromUtc(QDateTime::currentDateTime());
    if (offset == 0 || offset % 900 != 0 || offset < -12 * 3600 || offset > 14 * 3600)
        return QStringLiteral("UTC");
    const int absSeconds = qAbs(offset);
    return QStringLiteral("UTC%1%2:%3")
        .arg(offset > 0 ? QLatin1Char('+') : QLatin1Char('-'))
        .arg(absSeconds / 3600, 2, 10, QLatin1Char('0'))
        .arg((absSeconds % 3600) / 60, 2, 10, QLatin1Char('0'));
}

/// 按目录规范格式解析固定偏移秒数（`UTC` 返回 0）；非规范写法返回 false
bool parseCatalogOffset(const QString &id, int *seconds)
{
    if (id == QLatin1String("UTC")) {
        *seconds = 0;
        return true;
    }
    if (id.size() != 9 || !id.startsWith(QLatin1String("UTC")) || id.at(6) != QLatin1Char(':'))
        return false;
    const QChar sign = id.at(3);
    if (sign != QLatin1Char('+') && sign != QLatin1Char('-'))
        return false;
    const int digitIndices[] = {4, 5, 7, 8};
    for (int index : digitIndices) {
        const QChar ch = id.at(index);
        if (ch < QLatin1Char('0') || ch > QLatin1Char('9'))
            return false;
    }
    const int minutes = (id.mid(4, 2).toInt() * 60) + id.mid(7, 2).toInt();
    if (minutes == 0 || minutes % 15 != 0)
        return false;
    *seconds = sign == QLatin1Char('-') ? -minutes * 60 : minutes * 60;
    return true;
}

} // namespace

class TestSdk : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QCoreApplication::setApplicationName(QStringLiteral("TeakDeskTest"));
        QCoreApplication::setApplicationVersion(QStringLiteral("9.9.9"));
    }

    void facadeAndSys()
    {
        DeskSDK sdk(nullptr);
        QVERIFY(sdk.sys() != nullptr);
        QVERIFY(sdk.file() != nullptr);
        QVERIFY(sdk.net() != nullptr);
        QVERIFY(sdk.db() != nullptr);

        // 四个子模块必须由 SDK 持有，保证与门面同生命周期
        QCOMPARE(sdk.sys()->parent(), &sdk);
        QCOMPARE(sdk.file()->parent(), &sdk);
        QCOMPARE(sdk.net()->parent(), &sdk);
        QCOMPARE(sdk.db()->parent(), &sdk);

        QCOMPARE(sdk.sys()->appName(), QStringLiteral("TeakDeskTest"));
        QCOMPARE(sdk.sys()->appVersion(), QStringLiteral("9.9.9"));
        QVERIFY(QStringList({QStringLiteral("windows"), QStringLiteral("macos"),
                             QStringLiteral("linux"), QStringLiteral("unknown")})
                    .contains(sdk.sys()->platform()));
        QVERIFY(!sdk.sys()->homeDir().isEmpty());
        QVERIFY(!sdk.sys()->dataDir().isEmpty());
        QVERIFY(!sdk.sys()->tempDir().isEmpty());

        qputenv("TEAKDESK_SDK_TEST_ENV", "sdk-value");
        QCOMPARE(sdk.sys()->env(QStringLiteral("TEAKDESK_SDK_TEST_ENV")), QStringLiteral("sdk-value"));
        QCOMPARE(sdk.sys()->env(QStringLiteral("TEAKDESK_SDK_TEST_ENV"), QStringLiteral("fallback")),
                 QStringLiteral("sdk-value"));
        QCOMPARE(sdk.sys()->env(QStringLiteral("TEAKDESK_SDK_MISSING_ENV"), QStringLiteral("fallback")),
                 QStringLiteral("fallback"));
        QCOMPARE(sdk.sys()->env(QStringLiteral("TEAKDESK_SDK_MISSING_ENV")), QString());
        QCOMPARE(sdk.sys()->env(QString(), QStringLiteral("empty-name")), QStringLiteral("empty-name"));
        qunsetenv("TEAKDESK_SDK_TEST_ENV");
    }

    void sysDataDirectoryFollowsSettings()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AppSettings settings(dir.filePath(QStringLiteral("settings.ini")));
        DeskSDK sdk(nullptr, &settings);
        QCOMPARE(sdk.sys()->dataDir(), settings.dataDirectory());
        QSignalSpy spy(sdk.sys(), &DeskSdkSys::dataDirChanged);

        const QString custom = QDir(dir.filePath(QStringLiteral("custom-data"))).absolutePath();
        settings.setDataDirectory(custom);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(sdk.sys()->dataDir(), QDir::cleanPath(custom));

        // 空值回退默认 AppDataLocation 并同步通知
        settings.setDataDirectory(QString());
        QCOMPARE(spy.count(), 2);
        QCOMPARE(sdk.sys()->dataDir(), AppSettings::defaultDataDirectory());
    }

    void sysTime()
    {
        DeskSDK sdk(nullptr);
        DeskSdkSys *sys = sdk.sys();

        // currentDateTime 始终返回调用时刻附近的本地时间
        const QDateTime before = QDateTime::currentDateTime();
        const QDateTime value = sys->currentDateTime();
        const QDateTime after = QDateTime::currentDateTime();
        QVERIFY(value.isValid());
        QVERIFY(before.msecsTo(value) <= 1000);
        QVERIFY(value.msecsTo(after) <= 1000);

        QSignalSpy spy(sys, &DeskSdkSys::currentDateTimeChanged);

        // 默认订阅与带间隔订阅共享同一时间源，越界/非法间隔夹取到允许范围
        const int first = sys->watchTime();
        const int second = sys->watchTime(0);
        const int third = sys->watchTime(5);
        QVERIFY(first > 0);
        QVERIFY(second > 0 && second != first);
        QVERIFY(third > 0 && third != second);

        // 订阅有效期间应至少按秒边界触发两次
        QTRY_VERIFY_WITH_TIMEOUT(spy.count() >= 2, 3500);

        // 退订返回语义：首次成功，重复退订与无效 id 返回 false
        QVERIFY(sys->unwatchTime(first));
        QVERIFY(!sys->unwatchTime(first));
        QVERIFY(!sys->unwatchTime(0));
        QVERIFY(sys->unwatchTime(second));
        QVERIFY(sys->unwatchTime(third));

        // 最后一个订阅退订后时间源停止，不再发出变化通知
        const int countAfterUnwatch = spy.count();
        QTest::qWait(1200);
        QCOMPARE(spy.count(), countAfterUnwatch);

        // 再次订阅可从停止状态恢复并继续触发
        const int resumed = sys->watchTime();
        QVERIFY(resumed > 0);
        QTRY_VERIFY_WITH_TIMEOUT(spy.count() > countAfterUnwatch, 2500);
        QVERIFY(sys->unwatchTime(resumed));
    }

    void sysTimeZones()
    {
        DeskSDK sdk(nullptr);
        DeskSdkSys *sys = sdk.sys();

        const QString localId = expectedLocalFixedId();
        QVERIFY(QTimeZone(localId.toUtf8()).isValid());

        // 1. 时区目录：固定 105 项、仅 UTC 与固定 UTC±HH:MM、字段仅有 id/isSystem、
        //    偏移从 -12:00 起每 15 分钟递增至 +14:00、无城市与 Etc/*
        const QVariantList zones = sys->availableTimeZones();
        QCOMPARE(zones.size(), 105);
        QSet<QString> seenIds;
        QString systemEntryId;
        int expectedOffset = -12 * 3600;
        bool hasUtc = false;
        for (int index = 0; index < zones.size(); ++index) {
            const QVariantMap zone = zones.at(index).toMap();
            const QString id = zone.value(QStringLiteral("id")).toString();
            const bool isSystem = zone.value(QStringLiteral("isSystem")).toBool();
            QCOMPARE(zone.size(), 2);
            QVERIFY(zone.contains(QStringLiteral("isSystem")));
            QVERIFY(!id.contains(QLatin1Char('/')));
            int offset = 0;
            QVERIFY2(parseCatalogOffset(id, &offset), qPrintable(id));
            QCOMPARE(offset, expectedOffset);
            expectedOffset += 15 * 60;
            QVERIFY(QTimeZone(id.toUtf8()).isValid());
            QVERIFY(!seenIds.contains(id));
            seenIds.insert(id);
            if (id == QLatin1String("UTC"))
                hasUtc = true;
            if (isSystem) {
                QVERIFY(systemEntryId.isEmpty());
                systemEntryId = id;
            }
        }
        QVERIFY(hasUtc);
        QCOMPARE(zones.first().toMap().value(QStringLiteral("id")).toString(), QStringLiteral("UTC-12:00"));
        QCOMPARE(zones.last().toMap().value(QStringLiteral("id")).toString(), QStringLiteral("UTC+14:00"));
        QCOMPARE(systemEntryId, localId);

        // 2. 空串 / 纯空白 = 系统当前本地固定偏移 ID，字段范围有效
        const QVariantMap local = sys->timeZoneNow(QString());
        QVERIFY(local.value(QStringLiteral("ok")).toBool());
        QVERIFY(!local.contains(QStringLiteral("city")));
        QCOMPARE(local.value(QStringLiteral("error")).toString(), QString());
        QCOMPARE(local.value(QStringLiteral("timeZoneId")).toString(), localId);
        QVERIFY(local.value(QStringLiteral("isSystem")).toBool());
        QVERIFY(local.value(QStringLiteral("year")).toInt() >= 2000);
        const int month = local.value(QStringLiteral("month")).toInt();
        const int day = local.value(QStringLiteral("day")).toInt();
        const int hour = local.value(QStringLiteral("hour")).toInt();
        const int minute = local.value(QStringLiteral("minute")).toInt();
        const int second = local.value(QStringLiteral("second")).toInt();
        const int weekday = local.value(QStringLiteral("weekday")).toInt();
        QVERIFY(month >= 1 && month <= 12);
        QVERIFY(day >= 1 && day <= 31);
        QVERIFY(hour >= 0 && hour <= 23);
        QVERIFY(minute >= 0 && minute <= 59);
        QVERIFY(second >= 0 && second <= 59);
        QVERIFY(weekday >= 0 && weekday <= 6);
        QCOMPARE(sys->timeZoneNow(QStringLiteral("   ")).value(QStringLiteral("timeZoneId")).toString(), localId);

        // 3. UTC 固定 0 偏移、不含城市字段、星期按 0=Sunday 映射；显式 ID 允许首尾空白
        const QVariantMap utc = sys->timeZoneNow(QStringLiteral(" UTC "));
        QVERIFY(utc.value(QStringLiteral("ok")).toBool());
        QCOMPARE(utc.value(QStringLiteral("timeZoneId")).toString(), QStringLiteral("UTC"));
        QVERIFY(!utc.contains(QStringLiteral("city")));
        QCOMPARE(utc.value(QStringLiteral("offsetSeconds")).toInt(), 0);
        const QDate utcDate(utc.value(QStringLiteral("year")).toInt(),
                            utc.value(QStringLiteral("month")).toInt(),
                            utc.value(QStringLiteral("day")).toInt());
        QVERIFY(utcDate.isValid());
        QCOMPARE(utc.value(QStringLiteral("weekday")).toInt(), utcDate.dayOfWeek() % 7);

        // 4. 固定偏移快照：偏移恒等于固定值（无夏令时），isSystem 仅本地偏移项为 true
        struct OffsetCase {
            QString id;
            int offsetSeconds;
        };
        const QList<OffsetCase> cases = {
            {QStringLiteral("UTC"), 0},
            {QStringLiteral("UTC+08:00"), 8 * 3600},
            {QStringLiteral("UTC+08:45"), 8 * 3600 + 45 * 60},
            {QStringLiteral("UTC-08:00"), -8 * 3600},
        };
        for (const OffsetCase &item : cases) {
            const QVariantMap snapshot = sys->timeZoneNow(item.id);
            QVERIFY2(snapshot.value(QStringLiteral("ok")).toBool(), qPrintable(item.id));
            QCOMPARE(snapshot.value(QStringLiteral("timeZoneId")).toString(), item.id);
            QVERIFY(!snapshot.contains(QStringLiteral("city")));
            QCOMPARE(snapshot.value(QStringLiteral("offsetSeconds")).toInt(), item.offsetSeconds);
            QCOMPARE(snapshot.value(QStringLiteral("isSystem")).toBool(), item.id == localId);
            const QTimeZone zone(item.id.toUtf8());
            QVERIFY(zone.isValid());
            QCOMPARE(snapshot.value(QStringLiteral("offsetSeconds")).toInt(),
                     zone.offsetFromUtc(QDateTime::currentDateTime()));
        }

        // 5. 目录外/城市/Etc/*/非规范写法/无效 ID 均返回 ok=false 且带非空错误信息
        const QStringList rejectedIds = {
            QStringLiteral("Not/AZone"),
            QStringLiteral("Asia/Shanghai"),
            QStringLiteral("Etc/GMT-8"),
            QStringLiteral("UTC+00:00"),
            QStringLiteral("UTC+8:00"),
            QStringLiteral("UTC+08:10"),
            QStringLiteral("UTC+14:15"),
            QStringLiteral("UTC-12:15"),
        };
        for (const QString &id : rejectedIds)
            verifyErrorResult(sys->timeZoneNow(id));
    }

    void file()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        DeskSDK sdk(nullptr);
        DeskSdkFile *files = sdk.file();
        const QString nestedDir = tempDir.path() + QStringLiteral("/nested");
        const QString filePath = nestedDir + QStringLiteral("/a.txt");

        // 写入时自动创建父目录
        const QVariantMap writeResult = files->writeText(filePath, QStringLiteral("hello world"));
        QVERIFY(writeResult.value(QStringLiteral("ok")).toBool());
        QCOMPARE(writeResult.value(QStringLiteral("bytesWritten")).toInt(), 11);
        QCOMPARE(writeResult.value(QStringLiteral("error")).toString(), QString());
        QVERIFY(QFileInfo::exists(filePath));

        // 绝对路径与 file:// URL 读取结果一致
        const QVariantMap readResult = files->readText(filePath);
        QVERIFY(readResult.value(QStringLiteral("ok")).toBool());
        QCOMPARE(readResult.value(QStringLiteral("text")).toString(), QStringLiteral("hello world"));
        QCOMPARE(readResult.value(QStringLiteral("size")).toInt(), 11);
        const QString fileUrl = QUrl::fromLocalFile(filePath).toString();
        const QVariantMap urlReadResult = files->readText(fileUrl);
        QVERIFY(urlReadResult.value(QStringLiteral("ok")).toBool());
        QCOMPARE(urlReadResult.value(QStringLiteral("text")).toString(), QStringLiteral("hello world"));

        // exists / stat
        const QVariantMap existsResult = files->exists(filePath);
        QVERIFY(existsResult.value(QStringLiteral("ok")).toBool());
        QVERIFY(existsResult.value(QStringLiteral("exists")).toBool());
        const QVariantMap statResult = files->stat(filePath);
        QVERIFY(statResult.value(QStringLiteral("ok")).toBool());
        QVERIFY(statResult.value(QStringLiteral("exists")).toBool());
        QVERIFY(statResult.value(QStringLiteral("isFile")).toBool());
        QCOMPARE(statResult.value(QStringLiteral("name")).toString(), QStringLiteral("a.txt"));
        QCOMPARE(statResult.value(QStringLiteral("suffix")).toString(), QStringLiteral("txt"));
        QCOMPARE(statResult.value(QStringLiteral("size")).toLongLong(), 11);
        const QVariantMap missingStat = files->stat(nestedDir + QStringLiteral("/missing.txt"));
        QVERIFY(missingStat.value(QStringLiteral("ok")).toBool());
        QCOMPARE(missingStat.value(QStringLiteral("exists")).toBool(), false);

        // list：目录优先、目录项与文件项、截断与上限夹取
        QVERIFY(files->mkdir(nestedDir + QStringLiteral("/sub")).value(QStringLiteral("ok")).toBool());
        QVERIFY(files->writeText(nestedDir + QStringLiteral("/b.txt"), QStringLiteral("b"))
                    .value(QStringLiteral("ok"))
                    .toBool());
        const QVariantMap listResult = files->list(nestedDir);
        QVERIFY(listResult.value(QStringLiteral("ok")).toBool());
        QCOMPARE(listResult.value(QStringLiteral("count")).toInt(), 3);
        QCOMPARE(listResult.value(QStringLiteral("truncated")).toBool(), false);
        const QVariantList entries = listResult.value(QStringLiteral("entries")).toList();
        QCOMPARE(entries.size(), 3);
        QVERIFY(entries.first().toMap().value(QStringLiteral("isDir")).toBool());
        QCOMPARE(entries.first().toMap().value(QStringLiteral("name")).toString(), QStringLiteral("sub"));
        const QVariantMap truncated = files->list(nestedDir, 2);
        QVERIFY(truncated.value(QStringLiteral("ok")).toBool());
        QCOMPARE(truncated.value(QStringLiteral("count")).toInt(), 2);
        QCOMPARE(truncated.value(QStringLiteral("truncated")).toBool(), true);
        const QVariantMap clamped = files->list(nestedDir, 0);
        QCOMPARE(clamped.value(QStringLiteral("count")).toInt(), 1);

        // mkdir 幂等
        const QVariantMap mkdirAgain = files->mkdir(nestedDir);
        QVERIFY(mkdirAgain.value(QStringLiteral("ok")).toBool());
        QCOMPARE(mkdirAgain.value(QStringLiteral("created")).toBool(), false);

        // 读取超限
        verifyErrorResult(files->readText(filePath, 4));
        verifyErrorResult(files->readText(nestedDir));
        verifyErrorResult(files->writeText(nestedDir, QStringLiteral("cannot overwrite directory")));

        // 删除：非空目录非递归失败，递归成功；文件删除幂等失败在二次调用体现
        const QString removeDir = nestedDir + QStringLiteral("/sub");
        QVERIFY(files->writeText(removeDir + QStringLiteral("/inner.txt"), QStringLiteral("x"))
                    .value(QStringLiteral("ok"))
                    .toBool());
        verifyErrorResult(files->remove(removeDir));
        const QVariantMap recursiveRemove = files->remove(removeDir, true);
        QVERIFY(recursiveRemove.value(QStringLiteral("ok")).toBool());
        QVERIFY(!QFileInfo::exists(removeDir));
        QVERIFY(files->remove(filePath).value(QStringLiteral("ok")).toBool());
        verifyErrorResult(files->remove(filePath));

        // 非法路径与文件系统根目录保护
        verifyErrorResult(files->exists(QStringLiteral("relative/path.txt")));
        verifyErrorResult(files->readText(QStringLiteral("https://example.com/a.txt")));
        verifyErrorResult(files->remove(QDir::rootPath()));
    }

    void net()
    {
        DeskSDK sdk(nullptr);
        DeskSdkNet *net = sdk.net();

        // 1. 正常 GET 响应：状态码、小写响应头、正文与 ok
        {
            LocalHttpServer server;
            QVERIFY(server.listen());
            server.response = QByteArrayLiteral(
                "HTTP/1.1 200 OK\r\n"
                "Content-Type: text/plain\r\n"
                "X-Custom: Alpha\r\n"
                "Content-Length: 5\r\n"
                "Connection: close\r\n"
                "\r\n"
                "hello");

            QSignalSpy spy(net, &DeskSdkNet::finished);
            const QString requestId = net->request({
                {QStringLiteral("url"), server.url(QStringLiteral("/hello"))},
                {QStringLiteral("method"), QStringLiteral("GET")},
                {QStringLiteral("timeoutMs"), 5000},
            });
            QVERIFY(!requestId.isEmpty());
            QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 5000);
            const QVariantMap response = spy.at(0).at(1).toMap();
            QCOMPARE(spy.at(0).at(0).toString(), requestId);
            QCOMPARE(response.value(QStringLiteral("ok")).toBool(), true);
            QCOMPARE(response.value(QStringLiteral("status")).toInt(), 200);
            QCOMPARE(response.value(QStringLiteral("body")).toString(), QStringLiteral("hello"));
            const QVariantMap headers = response.value(QStringLiteral("headers")).toMap();
            QCOMPARE(headers.value(QStringLiteral("content-type")).toString(), QStringLiteral("text/plain"));
            QCOMPARE(headers.value(QStringLiteral("x-custom")).toString(), QStringLiteral("Alpha"));
        }

        // 2. 非法 URL：返回请求 id，但通过异步 finished 回报错误，不阻塞调用方
        {
            QSignalSpy spy(net, &DeskSdkNet::finished);
            const QString requestId = net->request({{QStringLiteral("url"), QStringLiteral("ftp://example.com/a")}});
            QVERIFY(!requestId.isEmpty());
            QCOMPARE(spy.count(), 0);
            QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 3000);
            const QVariantMap response = spy.at(0).at(1).toMap();
            verifyErrorResult(response);
            QCOMPARE(response.value(QStringLiteral("status")).toInt(), 0);
        }

        // 3. 响应体超过 maxResponseBytes 时中止并报错
        {
            LocalHttpServer server;
            QVERIFY(server.listen());
            const QByteArray bigBody(5000, 'a');
            server.response = QByteArrayLiteral("HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: 5000\r\nConnection: close\r\n\r\n")
                              + bigBody;

            QSignalSpy spy(net, &DeskSdkNet::finished);
            net->request({
                {QStringLiteral("url"), server.url()},
                {QStringLiteral("maxResponseBytes"), 1024},
                {QStringLiteral("timeoutMs"), 5000},
            });
            QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 5000);
            verifyErrorResult(spy.at(0).at(1).toMap());
        }

        // 4. 取消进行中的请求：finished 恰好回报一次取消错误
        {
            LocalHttpServer server;
            QVERIFY(server.listen());
            server.hang = true;

            QSignalSpy spy(net, &DeskSdkNet::finished);
            const QString requestId = net->request({
                {QStringLiteral("url"), server.url(QStringLiteral("/slow"))},
                {QStringLiteral("timeoutMs"), 5000},
            });
            QTRY_VERIFY_WITH_TIMEOUT(server.requestData.contains("GET"), 3000);
            QVERIFY(net->cancel(requestId));
            QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 3000);
            const QVariantMap response = spy.at(0).at(1).toMap();
            verifyErrorResult(response);
            QVERIFY(!net->cancel(requestId));
        }

        QVERIFY(!net->cancel(QStringLiteral("req-not-exist")));
        net->cancelAll();
    }

    void db()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());

        DeskSDK sdk(nullptr);
        DeskSdkDb *db = sdk.db();

        // 1. 内存库：建表、参数化插入、参数化查询
        const QVariantMap openResult = db->open(QStringLiteral("mem"));
        QVERIFY(openResult.value(QStringLiteral("ok")).toBool());
        QCOMPARE(openResult.value(QStringLiteral("path")).toString(), QStringLiteral(":memory:"));
        QVERIFY(db->isOpen(QStringLiteral("mem")));

        const QVariantMap createResult = db->exec(
            QStringLiteral("mem"),
            QStringLiteral("CREATE TABLE t (id INTEGER PRIMARY KEY AUTOINCREMENT, text TEXT, n INTEGER)"));
        QVERIFY(createResult.value(QStringLiteral("ok")).toBool());

        const QVariantMap insertResult = db->exec(
            QStringLiteral("mem"),
            QStringLiteral("INSERT INTO t (text, n) VALUES (?, ?)"),
            QVariantList({QStringLiteral("hello"), 42}));
        QVERIFY(insertResult.value(QStringLiteral("ok")).toBool());
        QCOMPARE(insertResult.value(QStringLiteral("changes")).toInt(), 1);
        const qlonglong insertedId = insertResult.value(QStringLiteral("lastInsertId")).toLongLong();
        QCOMPARE(insertedId, 1);

        const QVariantMap queryResult = db->query(
            QStringLiteral("mem"),
            QStringLiteral("SELECT id, text, n FROM t WHERE id = ?"),
            QVariantList({insertedId}));
        QVERIFY(queryResult.value(QStringLiteral("ok")).toBool());
        QCOMPARE(queryResult.value(QStringLiteral("rowCount")).toInt(), 1);
        const QVariantList columns = queryResult.value(QStringLiteral("columns")).toList();
        QCOMPARE(columns.size(), 3);
        QCOMPARE(columns.at(0).toString(), QStringLiteral("id"));
        const QVariantMap row = queryResult.value(QStringLiteral("rows")).toList().first().toMap();
        QCOMPARE(row.value(QStringLiteral("id")).toLongLong(), 1);
        QCOMPARE(row.value(QStringLiteral("text")).toString(), QStringLiteral("hello"));
        QCOMPARE(row.value(QStringLiteral("n")).toInt(), 42);

        // 无参数重载与错误 SQL / 空 SQL / 未打开连接
        QVERIFY(db->exec(QStringLiteral("mem"), QStringLiteral("INSERT INTO t (text, n) VALUES ('world', 7)"))
                    .value(QStringLiteral("ok"))
                    .toBool());
        const QVariantMap allRows = db->query(QStringLiteral("mem"), QStringLiteral("SELECT id FROM t ORDER BY id"));
        QVERIFY(allRows.value(QStringLiteral("ok")).toBool());
        QCOMPARE(allRows.value(QStringLiteral("rowCount")).toInt(), 2);
        verifyErrorResult(db->query(QStringLiteral("mem"), QStringLiteral("SELEC broken")));
        verifyErrorResult(db->exec(QStringLiteral("mem"), QStringLiteral("SELEC broken")));
        verifyErrorResult(db->query(QStringLiteral("mem"), QStringLiteral("   ")));
        verifyErrorResult(db->query(QStringLiteral("missing"), QStringLiteral("SELECT 1")));

        // close 幂等，关闭后查询失败
        QVERIFY(db->close(QStringLiteral("mem")).value(QStringLiteral("ok")).toBool());
        QVERIFY(db->close(QStringLiteral("mem")).value(QStringLiteral("ok")).toBool());
        QVERIFY(!db->isOpen(QStringLiteral("mem")));
        verifyErrorResult(db->query(QStringLiteral("mem"), QStringLiteral("SELECT 1")));

        // 2. 非法连接名、非法路径
        verifyErrorResult(db->open(QStringLiteral("bad name!")));
        verifyErrorResult(db->open(QString(), QStringLiteral(":memory:")));
        verifyErrorResult(db->open(QStringLiteral("rel"), QStringLiteral("relative/test.db")));
        verifyErrorResult(db->open(QStringLiteral("dir"), tempDir.path()));
        verifyErrorResult(db->close(QStringLiteral("bad name!")));

        // 3. 文件数据库：自动建父目录、关闭重开后数据仍在
        const QString dbPath = tempDir.path() + QStringLiteral("/sub/dir/data.db");
        const QVariantMap fileOpen = db->open(QStringLiteral("file"), dbPath);
        QVERIFY(fileOpen.value(QStringLiteral("ok")).toBool());
        QVERIFY(QFileInfo::exists(dbPath));
        QVERIFY(db->exec(QStringLiteral("file"),
                         QStringLiteral("CREATE TABLE kv (k TEXT PRIMARY KEY, v TEXT)"))
                    .value(QStringLiteral("ok"))
                    .toBool());
        QVERIFY(db->exec(QStringLiteral("file"),
                         QStringLiteral("INSERT INTO kv (k, v) VALUES (?, ?)"),
                         QVariantList({QStringLiteral("key"), QStringLiteral("value")}))
                    .value(QStringLiteral("ok"))
                    .toBool());
        QVERIFY(db->close(QStringLiteral("file")).value(QStringLiteral("ok")).toBool());

        const QVariantMap reopen = db->open(QStringLiteral("file"), dbPath);
        QVERIFY(reopen.value(QStringLiteral("ok")).toBool());
        const QVariantMap persisted = db->query(
            QStringLiteral("file"),
            QStringLiteral("SELECT v FROM kv WHERE k = ?"),
            QVariantList({QStringLiteral("key")}));
        QVERIFY(persisted.value(QStringLiteral("ok")).toBool());
        QCOMPARE(persisted.value(QStringLiteral("rowCount")).toInt(), 1);
        QCOMPARE(persisted.value(QStringLiteral("rows")).toList().first().toMap().value(QStringLiteral("v")).toString(),
                 QStringLiteral("value"));

        // 4. 同名连接重开：旧内存库内容被新文件库替换
        QVERIFY(db->open(QStringLiteral("file")).value(QStringLiteral("ok")).toBool());
        verifyErrorResult(db->query(QStringLiteral("file"), QStringLiteral("SELECT * FROM kv")));
        QVERIFY(db->close(QStringLiteral("file")).value(QStringLiteral("ok")).toBool());
        QVERIFY(!db->isOpen(QStringLiteral("file")));
    }
};

QTEST_GUILESS_MAIN(TestSdk)
#include "tst_sdk.moc"
