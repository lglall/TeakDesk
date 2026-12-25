#include "AppController.h"

#include "SingleInstanceGuard.h"
#include "TrayController.h"
#include "WindowManager.h"
#include "core/AppSettings.h"
#include "core/AutoStartManager.h"
#include "core/DesktopLayout.h"
#include "core/FileIconProvider.h"
#include "core/LanguageManager.h"
#include "core/MaterialBackend.h"
#include "core/ThemeManager.h"

#include <QCoreApplication>
#include <QQmlEngine>

namespace {

// WindowManager 构造时就会创建主窗口并加载 QML，图像 provider 必须在窗口加载前注册
QQmlEngine *engineWithImageProviders(QQmlEngine *engine)
{
    if (engine) {
        // 文件/文件夹插件系统图标：image://fileicon/...；引擎接管 provider 生命周期
        engine->addImageProvider(QStringLiteral("fileicon"), new FileIconProvider);
    }
    return engine;
}

} // namespace

AppController::AppController(QQmlEngine *engine, SingleInstanceGuard *guard, QObject *parent)
    : QObject(parent)
    , m_settings(new AppSettings(AppSettings::defaultFilePath(), this))
    , m_autoStart(new AutoStartManager(m_settings, this))
    , m_desktopLayout(new DesktopLayout(DesktopLayout::defaultFilePath(),
                                        DesktopLayout::defaultTemplateDirectory(),
                                        DesktopLayout::defaultUserPluginDirectory(), this))
    , m_themeManager(new ThemeManager(m_settings, this))
    , m_materialBackend(MaterialBackend::instantiate(this))
    , m_languageManager(new LanguageManager(m_settings, engine, this))
    , m_tray(new TrayController(this))
    , m_windowManager(new WindowManager(engineWithImageProviders(engine), m_settings, m_themeManager,
                                        m_materialBackend, this))
{
    // 托盘菜单 → 窗口管理器的动作转发
    connect(m_tray, &TrayController::settingsRequested, m_windowManager, &WindowManager::openSettings);
    connect(m_tray, &TrayController::pluginMarketRequested, m_windowManager,
            &WindowManager::openPluginMarket);
    connect(m_tray, &TrayController::toggleMainRequested, m_windowManager, &WindowManager::toggleMain);
    connect(m_tray, &TrayController::quitRequested, QCoreApplication::instance(), &QCoreApplication::quit);
    connect(m_languageManager, &LanguageManager::languageChanged, m_tray, &TrayController::retranslate);
    // 桌面布局中的插件名称/市场文案依赖语言，切换语言时同步刷新模型与可用插件列表
    connect(m_languageManager, &LanguageManager::languageChanged, m_desktopLayout,
            &DesktopLayout::retranslate);
    connect(m_windowManager, &WindowManager::mainVisibleChanged, this, [this]() {
        m_tray->setMainVisible(m_windowManager->mainVisible());
    });
    // 第二实例启动时通过 SingleInstanceGuard 发来激活请求，显示主窗口
    connect(guard, &SingleInstanceGuard::activated, m_windowManager, &WindowManager::showMain);

    m_tray->setMainVisible(m_windowManager->mainVisible());
}

void AppController::start()
{
    m_windowManager->showMain();
}
