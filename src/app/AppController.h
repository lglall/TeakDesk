#pragma once

#include <QObject>

class AppSettings;
class AutoStartManager;
class DeskSDK;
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
    ~AppController() override;

    void start();

private:
    AppSettings *m_settings = nullptr;
    AutoStartManager *m_autoStart = nullptr;
    DesktopLayout *m_desktopLayout = nullptr;
    ThemeManager *m_themeManager = nullptr;
    MaterialBackend *m_materialBackend = nullptr;
    LanguageManager *m_languageManager = nullptr;
    TrayController *m_tray = nullptr;
    DeskSDK *m_deskSdk = nullptr;
    WindowManager *m_windowManager = nullptr;
};
