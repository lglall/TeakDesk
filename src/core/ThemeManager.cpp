#include "ThemeManager.h"

#include "AppSettings.h"

#include <QGuiApplication>
#include <QStyleHints>

namespace {

Qt::ColorScheme systemColorScheme()
{
    const QStyleHints *hints = QGuiApplication::styleHints();
    return hints ? hints->colorScheme() : Qt::ColorScheme::Unknown;
}

} // namespace

ThemeManager *ThemeManager::s_instance = nullptr;

ThemeManager *ThemeManager::create(QQmlEngine *engine, QJSEngine *jsEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(jsEngine)
    return s_instance;
}

QString ThemeManager::resolveTheme(const QString &mode, Qt::ColorScheme systemScheme)
{
    if (mode == QLatin1String("light"))
        return QStringLiteral("light");
    if (mode == QLatin1String("dark"))
        return QStringLiteral("dark");
    return systemScheme == Qt::ColorScheme::Dark ? QStringLiteral("dark") : QStringLiteral("light");
}

ThemeManager::ThemeManager(AppSettings *settings, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
{
    s_instance = this;
    m_effectiveTheme = resolveTheme(m_settings->themeMode(), systemColorScheme());

    connect(m_settings, &AppSettings::themeModeChanged, this, &ThemeManager::refresh);
    if (QStyleHints *hints = QGuiApplication::styleHints())
        connect(hints, &QStyleHints::colorSchemeChanged, this, &ThemeManager::refresh);
}

ThemeManager::~ThemeManager()
{
    if (s_instance == this)
        s_instance = nullptr;
}

QString ThemeManager::effectiveTheme() const
{
    return m_effectiveTheme;
}

void ThemeManager::refresh()
{
    const QString next = resolveTheme(m_settings->themeMode(), systemColorScheme());
    if (next == m_effectiveTheme)
        return;
    m_effectiveTheme = next;
    emit effectiveThemeChanged();
}
