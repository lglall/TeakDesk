#include "AppController.h"

#include "SingleInstanceGuard.h"
#include "TrayController.h"
#include "WindowManager.h"
#include "core/AppSettings.h"
#include "core/AutoStartManager.h"
#include "core/DesktopContextMenu.h"
#include "core/DesktopLayout.h"
#include "core/FileIconProvider.h"
#include "core/LanguageManager.h"
#include "core/Logging.h"
#include "core/MaterialBackend.h"
#include "core/ShellContextMenu.h"
#include "core/SystemNewTypes.h"
#include "core/ThemeManager.h"
#include "sdk/DeskSDK.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QQmlContext>
#include <QQmlEngine>
#include <QUrl>

namespace {

// WindowManager 构造时就会创建主窗口并加载 QML，图像 provider 与 deskSDK 根上下文必须在窗口加载前准备好
QQmlEngine *prepareEngine(QQmlEngine *engine, DeskSDK *sdk)
{
    if (engine) {
        // 文件/文件夹插件系统图标：image://fileicon/...；引擎接管 provider 生命周期
        engine->addImageProvider(QStringLiteral("fileicon"), new FileIconProvider);
        // 插件统一通过根上下文对象 deskSDK 访问宿主 C++ 能力，禁止直接访问宿主单例
        engine->rootContext()->setContextProperty(QStringLiteral("deskSDK"), sdk);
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
    , m_deskSdk(new DeskSDK(this, m_settings))
    , m_windowManager(new WindowManager(prepareEngine(engine, m_deskSdk), m_settings, m_themeManager,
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
    // 数据目录设置同时驱动桌面布局（拖出文件保存到 <dataDirectory>/desktop）与 deskSDK.sys.dataDir
    m_desktopLayout->setDataDirectory(m_settings->dataDirectory());
    connect(m_settings, &AppSettings::dataDirectoryChanged, m_desktopLayout, [this]() {
        m_desktopLayout->setDataDirectory(m_settings->dataDirectory());
    });
    // 文件夹列表条目双击：C++ 校验通过后由宿主以系统默认程序打开（文件→默认应用、子文件夹→文件管理器）
    connect(m_desktopLayout, &DesktopLayout::folderEntryOpenRequested, this,
            [](const QString &path) {
                if (!path.isEmpty())
                    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
            });
    // 文件/文件夹插件与列表条目系统右键菜单：菜单关闭后刷新列表，插件卡片菜单额外核对路径有效性并移除失效插件
    connect(m_desktopLayout, &DesktopLayout::pluginContextMenuRequested, this,
            [this](const QString &path, int row, int childIndex) {
                if (!ShellContextMenu::show(m_windowManager->mainWindow(), {path}))
                    qCWarning(lcApp) << "Failed to show plugin context menu:" << path;
                m_desktopLayout->finishPluginContextMenu(row, childIndex, path);
            });
    connect(m_desktopLayout, &DesktopLayout::folderEntriesContextMenuRequested, this,
            [this](const QStringList &paths) {
                if (!ShellContextMenu::show(m_windowManager->mainWindow(), paths))
                    qCWarning(lcApp) << "Failed to show folder entries context menu";
                m_desktopLayout->refreshFolderEntries();
            });
    // 主窗口空白区右键菜单：刷新仅刷新当前页文件夹列表；新建写入 <数据目录>/desktop 并添加插件；设置打开设置窗口
    connect(m_desktopLayout, &DesktopLayout::desktopContextMenuRequested, this,
            [this](qreal x, qreal y, qreal viewportWidth, qreal viewportHeight) {
                const DesktopContextMenuResult result = DesktopContextMenu::show(
                    m_windowManager->mainWindow(), SystemNewTypes::available());
                switch (result.action) {
                case DesktopContextMenuResult::Action::Refresh:
                    m_desktopLayout->refreshFolderEntries();
                    break;
                case DesktopContextMenuResult::Action::NewFolder:
                case DesktopContextMenuResult::Action::NewFile: {
                    const bool isFile =
                        result.action == DesktopContextMenuResult::Action::NewFile;
                    const QVariantMap created = m_desktopLayout->createDesktopEntry(
                        isFile ? result.extension : QString(),
                        isFile ? result.displayName : QString(), x, y, viewportWidth,
                        viewportHeight);
                    if (!created.value(QStringLiteral("ok")).toBool()) {
                        qCWarning(lcApp) << "Failed to create desktop entry:"
                                         << created.value(QStringLiteral("error")).toString();
                    }
                    break;
                }
                case DesktopContextMenuResult::Action::Settings:
                    m_windowManager->openSettings();
                    break;
                case DesktopContextMenuResult::Action::None:
                    break;
                }
            });
    connect(m_windowManager, &WindowManager::mainVisibleChanged, this, [this]() {
        m_tray->setMainVisible(m_windowManager->mainVisible());
    });
    // 第二实例启动时通过 SingleInstanceGuard 发来激活请求，显示主窗口
    connect(guard, &SingleInstanceGuard::activated, m_windowManager, &WindowManager::showMain);

    m_tray->setMainVisible(m_windowManager->mainVisible());
}

AppController::~AppController()
{
    // 退出时必须先销毁窗口管理器及其 QML 窗口，再让 QObject 基类按创建顺序销毁 DeskSDK；
    // 否则根上下文 deskSDK 先变空，插件绑定与 Component.onDestruction 会在退出阶段访问空对象报错
    delete m_windowManager;
    m_windowManager = nullptr;
}

void AppController::start()
{
    m_windowManager->showMain();
}
