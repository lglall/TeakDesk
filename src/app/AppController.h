#pragma once

#include <QObject>

class AppSettings;
class AutoStartManager;
class DesktopLayout;
class LanguageManager;
class MaterialBackend;
class QQmlEngine;
class SingleInstanceGuard;
class ThemeManager;
class TrayController;
class WindowManager;

class AppController : public QObject
{
    Q_OBJECT

public:
    AppController(QQmlEngine *engine, SingleInstanceGuard *guard, QObject *parent = nullptr);

    void start();

private:
    AppSettings *m_settings = nullptr;
    AutoStartManager *m_autoStart = nullptr;
    DesktopLayout *m_desktopLayout = nullptr;
    ThemeManager *m_themeManager = nullptr;
    MaterialBackend *m_materialBackend = nullptr;
    LanguageManager *m_languageManager = nullptr;
    TrayController *m_tray = nullptr;
    WindowManager *m_windowManager = nullptr;
};
