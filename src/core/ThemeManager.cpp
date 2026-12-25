#include "ThemeManager.h"

#include "AppSettings.h"

ThemeManager *ThemeManager::s_instance = nullptr;

ThemeManager *ThemeManager::create(QQmlEngine *engine, QJSEngine *jsEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(jsEngine)
    return s_instance;
}

QString ThemeManager::resolveTheme(const QString &mode)
{
    // 仅支持显式 light/dark，其余值统一回退 light
    return mode == QLatin1String("dark") ? QStringLiteral("dark") : QStringLiteral("light");
}

ThemeManager::ThemeManager(AppSettings *settings, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
{
    s_instance = this;
    m_effectiveTheme = resolveTheme(m_settings->themeMode());

    connect(m_settings, &AppSettings::themeModeChanged, this, &ThemeManager::refresh);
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
    const QString next = resolveTheme(m_settings->themeMode());
    if (next == m_effectiveTheme)
        return;
    m_effectiveTheme = next;
    emit effectiveThemeChanged();
}
