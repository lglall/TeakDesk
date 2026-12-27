#include "TimeZoneCatalog.h"

#include <QDateTime>
#include <QTimeZone>

namespace {

// 严格解析 `UTC±HH:MM`：固定长度 9、两位数字、分钟仅 00/15/30/45、非零偏移、范围 -12:00..+14:00
bool parseSignedOffset(const QString &id, int *seconds)
{
    if (id.size() != 9 || !id.startsWith(QLatin1String("UTC")))
        return false;
    const QChar sign = id.at(3);
    if (sign != QLatin1Char('+') && sign != QLatin1Char('-'))
        return false;
    if (id.at(6) != QLatin1Char(':'))
        return false;

    const auto digitAt = [&id](int index, int *value) {
        const QChar ch = id.at(index);
        if (ch < QLatin1Char('0') || ch > QLatin1Char('9'))
            return false;
        *value = ch.unicode() - QLatin1Char('0').unicode();
        return true;
    };
    int hourTens = 0;
    int hourOnes = 0;
    int minuteTens = 0;
    int minuteOnes = 0;
    if (!digitAt(4, &hourTens) || !digitAt(5, &hourOnes) || !digitAt(7, &minuteTens)
        || !digitAt(8, &minuteOnes))
        return false;

    const int minutes = (hourTens * 10 + hourOnes) * 60 + minuteTens * 10 + minuteOnes;
    // 零偏移的唯一规范 ID 是 UTC，带符号的 00:00 一律不是规范 ID
    if (minutes == 0 || minutes % 15 != 0)
        return false;
    const int totalSeconds = sign == QLatin1Char('-') ? -minutes * 60 : minutes * 60;
    if (totalSeconds < TimeZoneCatalog::kMinOffsetSeconds || totalSeconds > TimeZoneCatalog::kMaxOffsetSeconds)
        return false;
    if (seconds)
        *seconds = totalSeconds;
    return true;
}

} // namespace

namespace TimeZoneCatalog {

QStringList allIds()
{
    static const QStringList ids = []() {
        QStringList result;
        result.reserve((kMaxOffsetSeconds - kMinOffsetSeconds) / kStepSeconds + 1);
        for (int offset = kMinOffsetSeconds; offset <= kMaxOffsetSeconds; offset += kStepSeconds)
            result.append(idForOffsetSeconds(offset));
        return result;
    }();
    return ids;
}

bool contains(const QString &id)
{
    if (id == QLatin1String("UTC"))
        return true;
    return parseSignedOffset(id, nullptr);
}

bool offsetSeconds(const QString &id, int *offsetSeconds)
{
    if (id == QLatin1String("UTC")) {
        if (offsetSeconds)
            *offsetSeconds = 0;
        return true;
    }
    return parseSignedOffset(id, offsetSeconds);
}

QString idForOffsetSeconds(int offsetSeconds)
{
    if (offsetSeconds == 0)
        return QStringLiteral("UTC");
    if (offsetSeconds % kStepSeconds != 0 || offsetSeconds < kMinOffsetSeconds
        || offsetSeconds > kMaxOffsetSeconds)
        return QString();
    const int absSeconds = qAbs(offsetSeconds);
    return QStringLiteral("UTC%1%2:%3")
        .arg(offsetSeconds > 0 ? QLatin1Char('+') : QLatin1Char('-'))
        .arg(absSeconds / 3600, 2, 10, QLatin1Char('0'))
        .arg((absSeconds % 3600) / 60, 2, 10, QLatin1Char('0'));
}

QString localOffsetId()
{
    const QTimeZone zone = QTimeZone::systemTimeZone();
    if (!zone.isValid())
        return QStringLiteral("UTC");
    const QString id = idForOffsetSeconds(zone.offsetFromUtc(QDateTime::currentDateTime()));
    // 系统偏移超出目录范围或非 15 分钟步长时回退 UTC，保证始终有可显示时区
    return id.isEmpty() ? QStringLiteral("UTC") : id;
}

QString toCatalogId(const QString &id)
{
    const QString trimmed = id.trimmed();
    // 空字符串会被 QTimeZone 解释为系统时区，必须先拦截，避免 INI 列表空项被迁移成本地偏移
    if (trimmed.isEmpty())
        return QString();
    if (contains(trimmed))
        return trimmed;

    // 城市、Etc/* 等旧 ID 按当前时刻 UTC 偏移映射为等价固定偏移
    const QTimeZone zone(trimmed.toUtf8());
    if (!zone.isValid())
        return QString();
    const QString mapped = idForOffsetSeconds(zone.offsetFromUtc(QDateTime::currentDateTime()));
    return mapped.isEmpty() ? QStringLiteral("UTC") : mapped;
}

} // namespace TimeZoneCatalog
