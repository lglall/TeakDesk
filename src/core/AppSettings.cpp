#include "AppSettings.h"

#include <QStandardPaths>

namespace {

constexpr auto kKeyThemeMode = "appearance/themeMode";
constexpr auto kKeyMaterial = "appearance/material";
constexpr auto kKeyLanguage = "i18n/language";

QString sanitizeThemeMode(const QString &value)
{
    if (value == QLatin1String("system") || value == QLatin1String("light") || value == QLatin1String("dark"))
        return value;
    return QStringLiteral("system");
}

QString sanitizeMaterial(const QString &value)
{
    if (value == QLatin1String("solid") || value == QLatin1String("transparent")
        || value == QLatin1String("frosted") || value == QLatin1String("liquidGlass")) {
        return value;
    }
    return QStringLiteral("solid");
}

QString sanitizeLanguage(const QString &value)
{
    if (value == QLatin1String("system") || value == QLatin1String("zh_CN") || value == QLatin1String("en"))
        return value;
    return QStringLiteral("system");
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
    m_themeMode = sanitizeThemeMode(m_settings.value(QLatin1String(kKeyThemeMode)).toString());
    m_material = sanitizeMaterial(m_settings.value(QLatin1String(kKeyMaterial)).toString());
    m_language = sanitizeLanguage(m_settings.value(QLatin1String(kKeyLanguage)).toString());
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
