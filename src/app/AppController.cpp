#include "AppController.h"

#include "SingleInstanceGuard.h"
#include "TrayController.h"
#include "WindowManager.h"

#include <QCoreApplication>
#include <QQmlEngine>

AppController::AppController(QQmlEngine *engine, SingleInstanceGuard *guard, QObject *parent)
    : QObject(parent)
    , m_tray(new TrayController(this))
    , m_windowManager(new WindowManager(engine, this))
{
    connect(m_tray, &TrayController::settingsRequested, m_windowManager, &WindowManager::openSettings);
    connect(m_tray, &TrayController::toggleMainRequested, m_windowManager, &WindowManager::toggleMain);
    connect(m_tray, &TrayController::quitRequested, QCoreApplication::instance(), &QCoreApplication::quit);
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
