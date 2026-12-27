#include "DeskSdkSys.h"

#include <QCoreApplication>
#include <QDir>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTimeZone>
#include <QTimer>

#include "DeskSdkUtils.h"
#include "AppSettings.h"
#include "TimeZoneCatalog.h"

DeskSdkSys::DeskSdkSys(QObject *parent, AppSettings *settings)
    : QObject(parent)
    , m_settings(settings)
{
    // dataDir 跟随用户设置；仅在设置对象存在时连接变更通知（测试未注入时保持默认目录）
    if (m_settings)
        connect(m_settings, &AppSettings::dataDirectoryChanged, this, &DeskSdkSys::dataDirChanged);
}

QString DeskSdkSys::appName() const
{
    return QCoreApplication::applicationName();
}

QString DeskSdkSys::appVersion() const
{
    return QCoreApplication::applicationVersion();
}

QString DeskSdkSys::platform() const
{
    // 使用 Qt 编译期平台宏，不调用任何平台原生 API
#if defined(Q_OS_WIN)
    return QStringLiteral("windows");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("macos");
#elif defined(Q_OS_LINUX)
    return QStringLiteral("linux");
#else
    return QStringLiteral("unknown");
#endif
}

QString DeskSdkSys::homeDir() const
{
    return QDir::homePath();
}

QString DeskSdkSys::dataDir() const
{
    // 优先使用设置窗口配置的数据目录；空值回退系统 AppDataLocation，并复用 AppSettings 的规范化逻辑
    if (m_settings && !m_settings->dataDirectory().isEmpty())
        return m_settings->dataDirectory();
    return AppSettings::defaultDataDirectory();
}

QString DeskSdkSys::tempDir() const
{
    return QDir::tempPath();
}

QDateTime DeskSdkSys::currentDateTime() const
{
    return QDateTime::currentDateTime();
}

QString DeskSdkSys::env(const QString &name) const
{
    return env(name, QString());
}

QString DeskSdkSys::env(const QString &name, const QString &defaultValue) const
{
    if (name.isEmpty())
        return defaultValue;
    // QProcessEnvironment 在 Windows 上按大小写不敏感读取，跨平台行为一致
    return QProcessEnvironment::systemEnvironment().value(name, defaultValue);
}

int DeskSdkSys::watchTime()
{
    return watchTime(DeskSdkLimits::kDefaultWatchIntervalMs);
}

int DeskSdkSys::watchTime(int intervalMs)
{
    const int interval =
        DeskSdkUtils::clampInt(intervalMs, DeskSdkLimits::kMinWatchIntervalMs, DeskSdkLimits::kMaxWatchIntervalMs);
    const int watchId = m_nextTimeWatchId++;
    m_timeWatchers.insert(watchId, interval);
    // 新增订阅可能缩短实际周期（取最短间隔），需要重新对齐调度
    scheduleTimeTimer();
    return watchId;
}

bool DeskSdkSys::unwatchTime(int watchId)
{
    if (!m_timeWatchers.remove(watchId))
        return false;
    if (m_timeWatchers.isEmpty()) {
        // 无订阅即停止，避免空载时残留计时器活动
        if (m_timeTimer)
            m_timeTimer->stop();
    } else {
        scheduleTimeTimer();
    }
    return true;
}

void DeskSdkSys::scheduleTimeTimer()
{
    if (m_timeWatchers.isEmpty()) {
        if (m_timeTimer)
            m_timeTimer->stop();
        return;
    }

    int interval = DeskSdkLimits::kMaxWatchIntervalMs;
    for (auto it = m_timeWatchers.cbegin(); it != m_timeWatchers.cend(); ++it)
        interval = qMin(interval, it.value());

    if (!m_timeTimer) {
        // 仅存在订阅时才懒创建；单次触发 + 每次重新对齐边界，避免固定周期漂移与状态轮询
        m_timeTimer = new QTimer(this);
        m_timeTimer->setSingleShot(true);
        m_timeTimer->setTimerType(Qt::PreciseTimer);
        connect(m_timeTimer, &QTimer::timeout, this, [this]() {
            emit currentDateTimeChanged();
            scheduleTimeTimer();
        });
    }
    m_timeTimer->start(delayToNextBoundary(interval));
}

int DeskSdkSys::delayToNextBoundary(int intervalMs)
{
    const int interval =
        DeskSdkUtils::clampInt(intervalMs, DeskSdkLimits::kMinWatchIntervalMs, DeskSdkLimits::kMaxWatchIntervalMs);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 remainder = now % interval;
    // 恰好落在边界时等待完整周期，防止 0 ms 延迟导致密集触发
    const qint64 delay = remainder == 0 ? interval : interval - remainder;
    return static_cast<int>(delay);
}

QVariantList DeskSdkSys::availableTimeZones() const
{
    // 目录由共享 TimeZoneCatalog 集中维护：仅 UTC 与固定偏移 105 项，按偏移升序，不枚举系统时区库
    const QString localId = TimeZoneCatalog::localOffsetId();
    const QStringList ids = TimeZoneCatalog::allIds();
    QVariantList result;
    result.reserve(ids.size());
    for (const QString &id : ids) {
        QVariantMap item;
        item.insert(QStringLiteral("id"), id);
        item.insert(QStringLiteral("isSystem"), id == localId);
        result.append(item);
    }
    return result;
}

QVariantMap DeskSdkSys::timeZoneNow(const QString &timeZoneId) const
{
    const QString trimmed = timeZoneId.trimmed();
    const QString localId = TimeZoneCatalog::localOffsetId();
    QString id = localId;
    if (!trimmed.isEmpty()) {
        // 显式 ID 仅接受目录内规范 UTC/UTC 偏移；城市、Etc/* 与非规范写法一律报错，不做隐式迁移
        if (!TimeZoneCatalog::contains(trimmed))
            return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), tr("Unknown time zone.")}};
        id = trimmed;
    }

    QTimeZone zone(id.toUtf8());
    if (!zone.isValid()) {
        if (!trimmed.isEmpty())
            return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), tr("Unknown time zone.")}};
        // 极端情况下本地固定偏移不可用：回退 UTC 保证快照仍可显示
        id = QStringLiteral("UTC");
        zone = QTimeZone::utc();
    }

    const QDateTime now = QDateTime::currentDateTime().toTimeZone(zone);
    const QDate date = now.date();
    const QTime time = now.time();

    QVariantMap result;
    result.insert(QStringLiteral("ok"), true);
    result.insert(QStringLiteral("error"), QString());
    result.insert(QStringLiteral("timeZoneId"), id);
    // 固定偏移无夏令时，offsetSeconds 即该时区的固定偏移；isSystem 仅当等于本地固定偏移 ID
    result.insert(QStringLiteral("offsetSeconds"), now.offsetFromUtc());
    result.insert(QStringLiteral("isSystem"), id == localId);
    result.insert(QStringLiteral("year"), date.year());
    result.insert(QStringLiteral("month"), date.month());
    result.insert(QStringLiteral("day"), date.day());
    result.insert(QStringLiteral("hour"), time.hour());
    result.insert(QStringLiteral("minute"), time.minute());
    result.insert(QStringLiteral("second"), time.second());
    // QDate::dayOfWeek() 为 1=Monday..7=Sunday，取模后与 JS getDay() 的 0=Sunday..6=Saturday 对齐
    result.insert(QStringLiteral("weekday"), date.dayOfWeek() % 7);
    return result;
}
