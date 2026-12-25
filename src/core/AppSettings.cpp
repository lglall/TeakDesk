#include "AppSettings.h"

#include <QStandardPaths>

namespace {

constexpr auto kKeyThemeMode = "appearance/themeMode";
constexpr auto kKeyMaterial = "appearance/material";
constexpr auto kKeyEffect = "appearance/effect";
constexpr auto kKeyLanguage = "i18n/language";
constexpr auto kKeyBackgroundImage = "appearance/backgroundImage";
constexpr auto kKeyAutoStart = "startup/autoStart";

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
