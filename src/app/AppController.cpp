#include "AppController.h"

#include "SingleInstanceGuard.h"
#include "TrayController.h"
#include "WindowManager.h"
#include "core/AppSettings.h"
#include "core/AutoStartManager.h"
#include "core/DesktopLayout.h"
#include "core/LanguageManager.h"
#include "core/MaterialBackend.h"
#include "core/ThemeManager.h"

#include <QCoreApplication>
#include <QQmlEngine>

AppController::AppController(QQmlEngine *engine, SingleInstanceGuard *guard, QObject *parent)
    : QObject(parent)
    , m_settings(new AppSettings(AppSettings::defaultFilePath(), this))
    , m_autoStart(new AutoStartManager(m_settings, this))
    , m_desktopLayout(new DesktopLayout(DesktopLayout::defaultFilePath(),
                                        DesktopLayout::defaultPluginDirectory(), this))
    , m_themeManager(new ThemeManager(m_settings, this))
    , m_materialBackend(MaterialBackend::instantiate(this))
    , m_languageManager(new LanguageManager(m_settings, engine, this))
    , m_tray(new TrayController(this))
    , m_windowManager(new WindowManager(engine, m_settings, m_themeManager, m_materialBackend, this))
{
    connect(m_tray, &TrayController::settingsRequested, m_windowManager, &WindowManager::openSettings);
    connect(m_tray, &TrayController::pluginMarketRequested, m_windowManager,
            &WindowManager::openPluginMarket);
    connect(m_tray, &TrayController::toggleMainRequested, m_windowManager, &WindowManager::toggleMain);
    connect(m_tray, &TrayController::quitRequested, QCoreApplication::instance(), &QCoreApplication::quit);
    connect(m_languageManager, &LanguageManager::languageChanged, m_tray, &TrayController::retranslate);
    connect(m_languageManager, &LanguageManager::languageChanged, m_desktopLayout,
            &DesktopLayout::retranslate);
    connect(m_windowManager, &WindowManager::mainVisibleChanged, this, [this]() {
        m_tray->setMainVisible(m_windowManager->mainVisible());
    });
    connect(guard, &SingleInstanceGuard::activated, m_windowManager, &WindowManager::showMain);

    m_tray->setMainVisible(m_windowManager->mainVisible());
}

void AppController::start()
{
    m_windowManager->showMain();
}
