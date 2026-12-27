#include "AppSettings.h"

#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMetaType>
#include <QStandardPaths>

#include "TimeZoneCatalog.h"

namespace {

constexpr auto kKeyThemeMode = "appearance/themeMode";
constexpr auto kKeyMaterial = "appearance/material";
constexpr auto kKeyEffect = "appearance/effect";
constexpr auto kKeyLanguage = "i18n/language";
constexpr auto kKeyBackgroundImage = "appearance/backgroundImage";
constexpr auto kKeyAutoStart = "startup/autoStart";
constexpr auto kKeyDataDirectory = "storage/dataDirectory";
constexpr auto kKeyClockStyle = "clock/style";
constexpr auto kKeyClockTimeZones = "clock/timeZones";
constexpr auto kKeyClockTimeZoneNames = "clock/timeZoneNames";

QString sanitizeThemeMode(const QString &value)
{
    // 历史 themeMode=system 与未知值统一回退浅色
    if (value == QLatin1String("light") || value == QLatin1String("dark"))
        return value;
    return QStringLiteral("light");
}

QString sanitizeMaterial(const QString &value)
{
    if (value == QLatin1String("solid"))
        return value;
    // 历史配置值 acrylic 规范化为毛玻璃，避免升级后回退纯色
    if (value == QLatin1String("frosted") || value == QLatin1String("acrylic"))
        return QStringLiteral("frosted");
    return QStringLiteral("solid");
}

QString sanitizeEffect(const QString &value)
{
    if (value == QLatin1String("aurora") || value == QLatin1String("starlight"))
        return value;
    // 历史 shimmer（流光）已移除，与未知值一样回退 none
    return QStringLiteral("none");
}

QString sanitizeLanguage(const QString &value)
{
    if (value == QLatin1String("system") || value == QLatin1String("zh_CN") || value == QLatin1String("en"))
        return value;
    return QStringLiteral("system");
}

QString sanitizeBackgroundImage(const QString &value)
{
    // 历史配置可能保存 file:// URL，这里统一转成本地路径，QML 侧只消费背景图 URL
    const QString trimmed = value.trimmed();
    if (trimmed.startsWith(QLatin1String("file:"), Qt::CaseInsensitive))
        return QUrl(trimmed).toLocalFile();
    return trimmed;
}

QString sanitizeDataDirectory(const QString &value, const QString &fallback)
{
    // 允许持久化为 file:// URL；空值、相对路径与非本地 URL 回退默认数据目录，绝对路径用 cleanPath 规范化
    QString path = value.trimmed();
    if (path.startsWith(QLatin1String("file:"), Qt::CaseInsensitive)) {
        const QUrl url(path);
        path = url.isLocalFile() ? url.toLocalFile() : QString();
    }
    if (path.isEmpty() || QDir::isRelativePath(path))
        return fallback;
    return QDir::cleanPath(path);
}

QString sanitizeClockStyle(const QString &value)
{
    if (value == QLatin1String("digital") || value == QLatin1String("analog"))
        return value;
    return QStringLiteral("digital");
}

// 加载时把旧 IANA 城市/Etc/* 与非规范固定偏移迁移为目录内规范 ID，忽略无效项，去重保序；
// 清理后为空回退当前系统本地偏移对应的规范 ID
QStringList sanitizeClockTimeZones(const QStringList &values)
{
    QStringList result;
    for (const QString &raw : values) {
        const QString id = TimeZoneCatalog::toCatalogId(raw);
        if (id.isEmpty() || result.contains(id))
            continue;
        result.append(id);
    }
    if (result.isEmpty())
        result.append(TimeZoneCatalog::localOffsetId());
    return result;
}

// 读取时容忍非法 JSON/非对象/非字符串项，仅保留目录内且已选时区的 trim 非空名称；
// 旧时区键同步迁移到规范键，已有显式规范键时以显式键为准；结果顺序固定为显式键在前、迁移键在后
QVariantMap sanitizeClockTimeZoneNames(const QVariant &stored, const QStringList &selectedZones)
{
    // INI 中含逗号的 JSON 可能被 QSettings 解析为 QStringList，这里拼回原文再解析
    QString raw;
    if (stored.metaType().id() == QMetaType::QStringList)
        raw = stored.toStringList().join(QLatin1Char(','));
    else
        raw = stored.toString();

    QVariantMap result;
    if (raw.trimmed().isEmpty())
        return result;

    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject())
        return result;

    const QJsonObject object = doc.object();
    // 第一遍只收规范键，确保显式规范键优先于同偏移的旧时区键
    for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
        const QString id = it.key();
        if (!TimeZoneCatalog::contains(id) || !selectedZones.contains(id) || !it.value().isString())
            continue;
        const QString name = it.value().toString().trimmed();
        if (name.isEmpty())
            continue;
        result.insert(id, name);
    }
    // 第二遍迁移旧键（IANA 城市/Etc/*/非规范偏移），不覆盖已有显式规范键
    for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
        const QString key = it.key();
        if (TimeZoneCatalog::contains(key) || !it.value().isString())
            continue;
        const QString canonical = TimeZoneCatalog::toCatalogId(key);
        if (canonical.isEmpty() || !selectedZones.contains(canonical) || result.contains(canonical))
            continue;
        const QString name = it.value().toString().trimmed();
        if (name.isEmpty())
            continue;
        result.insert(canonical, name);
    }
    return result;
}

} // namespace

AppSettings *AppSettings::s_instance = nullptr;

AppSettings *AppSettings::create(QQmlEngine *engine, QJSEngine *jsEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(jsEngine)
    return s_instance;
}

QString AppSettings::defaultFilePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
           + QStringLiteral("/settings.ini");
}

QString AppSettings::defaultDataDirectory()
{
    // 异常环境可能返回空路径；有值时统一 cleanPath，保证与 DesktopLayout/DeskSdkSys 回退完全一致
    const QString location = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return location.isEmpty() ? QString() : QDir::cleanPath(location);
}

AppSettings::AppSettings(const QString &filePath, QObject *parent)
    : QObject(parent)
    , m_settings(filePath, QSettings::IniFormat)
{
    s_instance = this;
    // 启动时一次性读取并规范化所有设置键；autoStart 兼容字符串 "true"/"1"
    m_themeMode = sanitizeThemeMode(m_settings.value(QLatin1String(kKeyThemeMode)).toString());
    m_material = sanitizeMaterial(m_settings.value(QLatin1String(kKeyMaterial)).toString());
    m_effect = sanitizeEffect(m_settings.value(QLatin1String(kKeyEffect)).toString());
    m_language = sanitizeLanguage(m_settings.value(QLatin1String(kKeyLanguage)).toString());
    m_backgroundImage = sanitizeBackgroundImage(m_settings.value(QLatin1String(kKeyBackgroundImage)).toString());

    const QString autoStartValue =
        m_settings.value(QLatin1String(kKeyAutoStart), QStringLiteral("false")).toString().trimmed().toLower();
    m_autoStart = autoStartValue == QLatin1String("true") || autoStartValue == QLatin1String("1");

    m_dataDirectory = sanitizeDataDirectory(
        m_settings.value(QLatin1String(kKeyDataDirectory)).toString(), defaultDataDirectory());

    m_clockStyle = sanitizeClockStyle(m_settings.value(QLatin1String(kKeyClockStyle)).toString());
    // INI 中带逗号的值会被 QSettings 解析为 QStringList，而 setValue(QString) 写回的值读作 QString
    const QVariant storedZonesValue = m_settings.value(QLatin1String(kKeyClockTimeZones));
    const QStringList storedZones =
        storedZonesValue.metaType().id() == QMetaType::QStringList
            ? storedZonesValue.toStringList()
            : storedZonesValue.toString().split(QLatin1Char(','), Qt::SkipEmptyParts);
    m_clockTimeZones = sanitizeClockTimeZones(storedZones);
    m_clockTimeZoneNames = sanitizeClockTimeZoneNames(
        m_settings.value(QLatin1String(kKeyClockTimeZoneNames)), m_clockTimeZones);
}

AppSettings::~AppSettings()
{
    if (s_instance == this)
        s_instance = nullptr;
}

QString AppSettings::themeMode() const
{
    return m_themeMode;
}

void AppSettings::setThemeMode(const QString &themeMode)
{
    const QString next = sanitizeThemeMode(themeMode);
    if (next == m_themeMode)
        return;
    m_themeMode = next;
    m_settings.setValue(QLatin1String(kKeyThemeMode), m_themeMode);
    m_settings.sync();
    emit themeModeChanged();
}

QString AppSettings::material() const
{
    return m_material;
}

void AppSettings::setMaterial(const QString &material)
{
    const QString next = sanitizeMaterial(material);
    if (next == m_material)
        return;
    m_material = next;
    m_settings.setValue(QLatin1String(kKeyMaterial), m_material);
    m_settings.sync();
    emit materialChanged();
}

QString AppSettings::effect() const
{
    return m_effect;
}

void AppSettings::setEffect(const QString &effect)
{
    const QString next = sanitizeEffect(effect);
    if (next == m_effect)
        return;
    m_effect = next;
    m_settings.setValue(QLatin1String(kKeyEffect), m_effect);
    m_settings.sync();
    emit effectChanged();
}

QString AppSettings::language() const
{
    return m_language;
}

void AppSettings::setLanguage(const QString &language)
{
    const QString next = sanitizeLanguage(language);
    if (next == m_language)
        return;
    m_language = next;
    m_settings.setValue(QLatin1String(kKeyLanguage), m_language);
    m_settings.sync();
    emit languageChanged();
}

QString AppSettings::backgroundImage() const
{
    return m_backgroundImage;
}

void AppSettings::setBackgroundImage(const QString &backgroundImage)
{
    const QString next = sanitizeBackgroundImage(backgroundImage);
    if (next == m_backgroundImage)
        return;
    m_backgroundImage = next;
    m_settings.setValue(QLatin1String(kKeyBackgroundImage), m_backgroundImage);
    m_settings.sync();
    emit backgroundImageChanged();
}

QUrl AppSettings::backgroundImageUrl() const
{
    if (m_backgroundImage.isEmpty())
        return QUrl();
    return QUrl::fromLocalFile(m_backgroundImage);
}

bool AppSettings::autoStart() const
{
    return m_autoStart;
}

void AppSettings::setAutoStart(bool autoStart)
{
    if (autoStart == m_autoStart)
        return;
    m_autoStart = autoStart;
    m_settings.setValue(QLatin1String(kKeyAutoStart), m_autoStart);
    m_settings.sync();
    emit autoStartChanged();
}

QString AppSettings::dataDirectory() const
{
    return m_dataDirectory;
}

void AppSettings::setDataDirectory(const QString &dataDirectory)
{
    const QString next = sanitizeDataDirectory(dataDirectory, defaultDataDirectory());
    if (next == m_dataDirectory)
        return;
    m_dataDirectory = next;
    m_settings.setValue(QLatin1String(kKeyDataDirectory), m_dataDirectory);
    m_settings.sync();
    emit dataDirectoryChanged();
}

QString AppSettings::defaultDataDirectoryValue() const
{
    return defaultDataDirectory();
}

QString AppSettings::clockStyle() const
{
    return m_clockStyle;
}

void AppSettings::setClockStyle(const QString &clockStyle)
{
    const QString next = sanitizeClockStyle(clockStyle);
    if (next == m_clockStyle)
        return;
    m_clockStyle = next;
    m_settings.setValue(QLatin1String(kKeyClockStyle), m_clockStyle);
    m_settings.sync();
    emit clockStyleChanged();
}

QStringList AppSettings::clockTimeZones() const
{
    return m_clockTimeZones;
}

bool AppSettings::setClockTimeZoneSelected(const QString &timeZoneId, bool selected)
{
    const QString id = timeZoneId.trimmed();
    // 仅接受目录内规范 ID（UTC / UTC±HH:MM），城市、Etc/* 与非规范写法均拒绝
    if (!TimeZoneCatalog::contains(id))
        return false;

    QStringList next = m_clockTimeZones;
    if (selected) {
        if (next.contains(id))
            return false;
        next.append(id);
    } else {
        if (!next.contains(id) || next.size() <= 1)
            return false;
        next.removeAll(id);
    }

    m_clockTimeZones = next;
    // 取消勾选时同步清理该时区的自定义名称，避免残留孤儿映射
    bool namesChanged = false;
    if (!selected && m_clockTimeZoneNames.contains(id)) {
        m_clockTimeZoneNames.remove(id);
        namesChanged = true;
    }
    m_settings.setValue(QLatin1String(kKeyClockTimeZones), m_clockTimeZones.join(QLatin1Char(',')));
    if (namesChanged)
        persistClockTimeZoneNames();
    else
        m_settings.sync();
    emit clockTimeZonesChanged();
    if (namesChanged)
        emit clockTimeZoneNamesChanged();
    return true;
}

QVariantMap AppSettings::clockTimeZoneNames() const
{
    return m_clockTimeZoneNames;
}

bool AppSettings::setClockTimeZoneName(const QString &timeZoneId, const QString &name)
{
    const QString id = timeZoneId.trimmed();
    if (!TimeZoneCatalog::contains(id) || !m_clockTimeZones.contains(id))
        return false;

    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        if (!m_clockTimeZoneNames.contains(id))
            return false;
        m_clockTimeZoneNames.remove(id);
    } else {
        if (m_clockTimeZoneNames.value(id).toString() == trimmed)
            return false;
        m_clockTimeZoneNames.insert(id, trimmed);
    }

    persistClockTimeZoneNames();
    emit clockTimeZoneNamesChanged();
    return true;
}

void AppSettings::persistClockTimeZoneNames()
{
    if (m_clockTimeZoneNames.isEmpty()) {
        m_settings.remove(QLatin1String(kKeyClockTimeZoneNames));
    } else {
        QJsonObject object;
        for (auto it = m_clockTimeZoneNames.constBegin(); it != m_clockTimeZoneNames.constEnd(); ++it)
            object.insert(it.key(), it.value().toString());
        m_settings.setValue(QLatin1String(kKeyClockTimeZoneNames),
                            QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact)));
    }
    m_settings.sync();
}
