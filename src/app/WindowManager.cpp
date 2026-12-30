#include "WindowManager.h"

#include "core/AppSettings.h"
#include "core/DesktopLayer.h"
#include "core/DesktopWatcher.h"
#include "core/Logging.h"
#include "core/MaterialBackend.h"
#include "core/Taskbar.h"
#include "core/ThemeManager.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJSEngine>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QScreen>
#include <QStandardPaths>
#include <QUrl>

WindowManager *WindowManager::s_instance = nullptr;

namespace {
using EffectiveMaterial = MaterialBackend::EffectiveMaterial;

// 两阶段切换材质时的合成器稳定时间：避免 QML 着色 alpha 与原生毛玻璃开关同时变化造成闪烁
constexpr int kMaterialSettleMs = 60;
// 停止拖动/缩放后的去抖时间：覆盖系统移动循环末尾的残余位置变化，避免特效过早恢复重绘
constexpr int kMoveSettleMs = 200;
} // namespace

WindowManager *WindowManager::create(QQmlEngine *engine, QJSEngine *jsEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(jsEngine)
    return s_instance;
}

WindowManager::WindowManager(QQmlEngine *engine, AppSettings *settings, ThemeManager *themeManager,
                             MaterialBackend *materialBackend, QObject *parent)
    : QObject(parent)
    , m_engine(engine)
    , m_settings(settings)
    , m_themeManager(themeManager)
    , m_materialBackend(materialBackend)
{
    s_instance = this;

    // 先确定有效材质，避免窗口首帧按默认材质创建后再切换
    m_materialBackend->setRequestedMaterial(m_settings->material());

    // 主窗口隐藏期间监听系统桌面空白区域双击，命中后恢复显示主窗口
    m_desktopWatcher = new DesktopWatcher(this);
    connect(m_desktopWatcher, &DesktopWatcher::desktopDoubleClicked, this,
            &WindowManager::showMain);

    setupMainWindow();
    if (m_mainWindow) {
        // 仅主窗口隐藏时需要系统级监听；显示后立即拆除鼠标钩子，避免常驻全局钩子
        connect(m_mainWindow, &QWindow::visibleChanged, this, [this]() {
            if (m_desktopWatcher)
                m_desktopWatcher->setEnabled(!mainVisible());
        });
        m_desktopWatcher->setEnabled(!mainVisible());
    }
    // 启动即把主窗口贴合主屏工作区，并跟随主屏切换/分辨率/任务栏变化（仅信号驱动，无轮询定时器）
    if (qGuiApp)
        connect(qGuiApp, &QGuiApplication::primaryScreenChanged, this,
                &WindowManager::watchPrimaryScreen);
    watchPrimaryScreen();

    // 材质/主题变化统一走 WindowManager，协调“原生模糊开关”与“QML 着色 alpha”的先后时序
    connect(m_settings, &AppSettings::materialChanged, this, &WindowManager::applyMaterial);
    connect(m_themeManager, &ThemeManager::effectiveThemeChanged, this, &WindowManager::applyTheme);
    m_materialSettleTimer.setSingleShot(true);
    m_materialSettleTimer.setInterval(kMaterialSettleMs);
    connect(&m_materialSettleTimer, &QTimer::timeout, this, &WindowManager::finishPendingMaterial);

    // 拖动/缩放防卡顿：保持原生毛玻璃开启（拖动期间仍有真实模糊），仅暂停特效；
    // 停止后 200 ms 去抖清除 windowMoving，恢复特效重绘
    m_moveSettleTimer.setSingleShot(true);
    m_moveSettleTimer.setInterval(kMoveSettleMs);
    connect(&m_moveSettleTimer, &QTimer::timeout, this, &WindowManager::completeWindowMove);

    applyMaterial();
}

WindowManager::~WindowManager()
{
    // 先停用系统监听并释放钩子，再销毁窗口
    delete m_desktopWatcher;
    m_desktopWatcher = nullptr;
    delete m_clockSettingsWindow;
    delete m_folderSettingsWindow;
    delete m_pluginMarketWindow;
    delete m_settingsWindow;
    delete m_mainWindow;
    s_instance = nullptr;
}

bool WindowManager::mainVisible() const
{
    return m_mainWindow && m_mainWindow->isVisible();
}

void WindowManager::showMain()
{
    if (!m_mainWindow)
        return;
    // 最小化后从任务栏恢复需先 showNormal；显示/恢复均不 raise/requestActivate，避免置前抢焦点
    if (m_mainWindow->visibility() == QWindow::Minimized)
        m_mainWindow->showNormal();
    fitMainWindowToPrimaryScreen();
    if (!m_mainWindow->isVisible())
        m_mainWindow->show();
}

void WindowManager::hideMain()
{
    if (m_mainWindow)
        m_mainWindow->hide();
}

void WindowManager::toggleMain()
{
    if (mainVisible())
        hideMain();
    else
        showMain();
}

void WindowManager::openSettings()
{
    showAuxiliaryWindow(m_settingsWindow, QStringLiteral("SettingsWindow"));
}

void WindowManager::settingsClosed(QObject *window)
{
    closeAuxiliaryWindow(window, m_settingsWindow);
}

void WindowManager::openPluginMarket()
{
    showAuxiliaryWindow(m_pluginMarketWindow, QStringLiteral("PluginMarketWindow"));
}

void WindowManager::pluginMarketClosed(QObject *window)
{
    closeAuxiliaryWindow(window, m_pluginMarketWindow);
}

void WindowManager::openFolderSettings(int row, int childIndex)
{
    // 单实例对话框；已打开时更新目标并触发 QML 重新回填该文件夹设置
    m_folderSettingsRow = row;
    m_folderSettingsChildIndex = childIndex;
    emit folderSettingsTargetChanged();
    showAuxiliaryWindow(m_folderSettingsWindow, QStringLiteral("FolderSettingsWindow"));
}

void WindowManager::folderSettingsClosed(QObject *window)
{
    const bool isTarget = window && m_folderSettingsWindow == window;
    closeAuxiliaryWindow(window, m_folderSettingsWindow);
    // 关闭后重置目标行/子项并通知 QML，恢复主窗口空白区切页（对话框打开期间切页被禁用）
    if (isTarget && (m_folderSettingsRow != -1 || m_folderSettingsChildIndex != -1)) {
        m_folderSettingsRow = -1;
        m_folderSettingsChildIndex = -1;
        emit folderSettingsTargetChanged();
    }
}

void WindowManager::openClockSettings()
{
    // 单实例时钟设置对话框；关闭即销毁以节省内存
    showAuxiliaryWindow(m_clockSettingsWindow, QStringLiteral("ClockSettingsWindow"));
}

void WindowManager::clockSettingsClosed(QObject *window)
{
    closeAuxiliaryWindow(window, m_clockSettingsWindow);
}

QString WindowManager::chooseFolder(const QString &startPath)
{
    // 原生目录选择器（Windows 直接走系统对话框，不引入 QtQuick.Dialogs 以节省内存）
    QString startDir = startPath.trimmed();
    if (startDir.startsWith(QStringLiteral("file:"), Qt::CaseInsensitive)) {
        const QUrl url(startDir);
        if (url.isLocalFile())
            startDir = url.toLocalFile();
    }
    if (startDir.isEmpty()) {
        startDir = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    } else {
        const QFileInfo info(startDir);
        startDir = info.exists() && info.isDir() ? info.absoluteFilePath()
                                                 : info.absolutePath();
    }
    return QFileDialog::getExistingDirectory(
        nullptr, tr("Choose folder"), startDir,
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
}

void WindowManager::chooseBackgroundImage()
{
    QString startDir;
    if (!m_settings->backgroundImage().isEmpty())
        startDir = QFileInfo(m_settings->backgroundImage()).absolutePath();
    else
        startDir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);

    const QString path = QFileDialog::getOpenFileName(
        nullptr, tr("Choose background image"), startDir,
        tr("Images (*.png *.jpg *.jpeg *.webp *.bmp);;All files (*)"));
    if (!path.isEmpty())
        m_settings->setBackgroundImage(path);
}

void WindowManager::chooseDataDirectory()
{
    // 复用原生目录选择器与现有校验流程；取消或选择空值不改变当前数据目录
    const QString chosen = chooseFolder(m_settings->dataDirectory());
    if (!chosen.isEmpty())
        m_settings->setDataDirectory(chosen);
}

void WindowManager::beginWindowMove(QObject *windowObject)
{
    QWindow *window = qobject_cast<QWindow *>(windowObject);
    if (!window || (window != m_mainWindow && window != m_settingsWindow
                    && window != m_pluginMarketWindow && window != m_folderSettingsWindow
                    && window != m_clockSettingsWindow))
        return;

    // 系统移动/缩放循环为模态；若上一窗口尚在收尾，直接完成其状态清理
    if (m_movingWindow && m_movingWindow != window)
        completeWindowMove();
    m_moveSettleTimer.stop();
    m_movingWindow = window;

    // 仅置 windowMoving 暂停特效；原生毛玻璃保持开启，拖动/缩放期间仍有真实模糊
    window->setProperty("windowMoving", true);
}

void WindowManager::endWindowMove(QObject *windowObject)
{
    QWindow *window = qobject_cast<QWindow *>(windowObject);
    if (!window || m_movingWindow != window)
        return;
    m_moveSettleTimer.start();
}

void WindowManager::noteWindowMoved(QWindow *window)
{
    // 非阻塞平台移动期间通过 x/y 变化持续续期；Windows 阻塞循环返回后的余波也走这里
    if (m_movingWindow != window)
        return;
    m_moveSettleTimer.start();
}

void WindowManager::completeWindowMove()
{
    m_moveSettleTimer.stop();
    if (!m_movingWindow)
        return;
    m_movingWindow->setProperty("windowMoving", false);
    m_movingWindow = nullptr;
}

void WindowManager::watchPrimaryScreen()
{
    // 主屏变化时切换信号订阅并立即重新贴合；Qt 屏幕信号在对象销毁时自动断开
    QScreen *screen = QGuiApplication::primaryScreen();
    if (m_primaryScreen != screen) {
        if (m_primaryScreen)
            disconnect(m_primaryScreen, nullptr, this, nullptr);
        m_primaryScreen = screen;
        if (m_primaryScreen) {
            connect(m_primaryScreen, &QScreen::availableGeometryChanged, this,
                    &WindowManager::fitMainWindowToPrimaryScreen);
            connect(m_primaryScreen, &QScreen::geometryChanged, this,
                    &WindowManager::fitMainWindowToPrimaryScreen);
        }
    }
    fitMainWindowToPrimaryScreen();
}

void WindowManager::fitMainWindowToPrimaryScreen()
{
    if (!m_mainWindow)
        return;
    QScreen *screen = m_primaryScreen ? m_primaryScreen.data() : QGuiApplication::primaryScreen();
    if (!screen)
        return;
    const QRect target = screen->availableGeometry();
    if (target.isValid() && m_mainWindow->geometry() != target)
        m_mainWindow->setGeometry(target);
}

void WindowManager::applyNativeToWindows(MaterialBackend::EffectiveMaterial material, const QString &theme)
{
    if (m_mainWindow)
        m_materialBackend->applyToWindow(m_mainWindow, theme, material);
    if (m_settingsWindow)
        m_materialBackend->applyToWindow(m_settingsWindow, theme, material);
    if (m_pluginMarketWindow)
        m_materialBackend->applyToWindow(m_pluginMarketWindow, theme, material);
    if (m_folderSettingsWindow)
        m_materialBackend->applyToWindow(m_folderSettingsWindow, theme, material);
    if (m_clockSettingsWindow)
        m_materialBackend->applyToWindow(m_clockSettingsWindow, theme, material);
}

void WindowManager::applyMaterial()
{
    const QString requested = m_settings->material();
    const EffectiveMaterial current = m_materialBackend->effectiveMaterial();
    const EffectiveMaterial target =
        MaterialBackend::resolveMaterial(requested, m_materialBackend->capabilities());
    const QString theme = m_themeManager->effectiveTheme();

    // 新的材质切换请求会覆盖尚未落定的两阶段过渡
    if (m_materialSettleTimer.isActive()) {
        m_materialSettleTimer.stop();
        m_pendingMaterial.clear();
    }

    if (target == current) {
        applyNativeToWindows(target, theme);
        return;
    }

    const bool currentNative = current == EffectiveMaterial::Frosted;
    const bool targetNative = target == EffectiveMaterial::Frosted;

    if (targetNative && !currentNative) {
        // 纯色 → 毛玻璃：先开启原生模糊，QML 保持不透明覆盖，稳定后再切换 QML 着色 alpha
        applyNativeToWindows(target, theme);
        m_pendingMaterial = requested;
        m_pendingCommitDisplay = true;
        m_materialSettleTimer.start();
        return;
    }

    if (!targetNative && currentNative) {
        // 毛玻璃 → 纯色：先让 QML 恢复不透明覆盖，稳定后再关闭原生模糊
        m_materialBackend->setRequestedMaterial(requested);
        m_pendingMaterial = requested;
        m_pendingCommitDisplay = false;
        m_materialSettleTimer.start();
        return;
    }

    // 两端均为非原生材质（纯色 ↔ Linux 降级毛玻璃），仅更新 QML 着色即可
    m_materialBackend->setRequestedMaterial(requested);
    applyNativeToWindows(target, theme);
}

void WindowManager::applyTheme()
{
    // 主题变化会立即触发原生重绘，若仍在两阶段过渡中先完成过渡，避免中间态残留
    if (m_materialSettleTimer.isActive())
        finishPendingMaterial();
    applyNativeToWindows(m_materialBackend->effectiveMaterial(), m_themeManager->effectiveTheme());
}

void WindowManager::finishPendingMaterial()
{
    if (m_pendingMaterial.isEmpty())
        return;
    const QString requested = m_pendingMaterial;
    const bool commitDisplay = m_pendingCommitDisplay;
    m_pendingMaterial.clear();
    m_pendingCommitDisplay = false;

    const QString theme = m_themeManager->effectiveTheme();
    if (commitDisplay) {
        m_materialBackend->setRequestedMaterial(requested);
        applyNativeToWindows(m_materialBackend->effectiveMaterial(), theme);
    } else {
        const EffectiveMaterial target =
            MaterialBackend::resolveMaterial(requested, m_materialBackend->capabilities());
        applyNativeToWindows(target, theme);
    }
}

void WindowManager::setupMainWindow()
{
    m_mainWindow = createWindow(QStringLiteral("MainWindow"));
    if (!m_mainWindow)
        return;
    // Windows 下移除主窗口任务栏/Alt+Tab 图标，需在窗口首次显示前设置
    Taskbar::hideIcon(m_mainWindow);
    // 设为桌面层窗口：始终位于普通应用窗口之下且不受系统"显示桌面"影响
    DesktopLayer::apply(m_mainWindow);
    connect(m_mainWindow, &QWindow::visibleChanged, this, &WindowManager::mainVisibleChanged);
}

void WindowManager::showAuxiliaryWindow(QPointer<QWindow> &target, const QString &qmlType)
{
    // 设置/市场窗口关闭即销毁以节省内存；再次打开时按需重新创建并补应用当前材质
    if (!target) {
        target = createWindow(qmlType);
        if (!target)
            return;
        m_materialBackend->applyToWindow(target, m_themeManager->effectiveTheme(),
                                         m_materialBackend->effectiveMaterial());
    }
    target->show();
    target->raise();
    target->requestActivate();
}

void WindowManager::closeAuxiliaryWindow(QObject *window, QPointer<QWindow> &target)
{
    if (!window || window != target.data())
        return;
    if (window == m_movingWindow)
        completeWindowMove();
    // 先解绑原生材质（如 macOS 的 NSVisualEffectView），关闭后延迟销毁并回收 QML 组件缓存
    m_materialBackend->detachWindow(qobject_cast<QWindow *>(window));
    target = nullptr;
    connect(window, &QObject::destroyed, this, [this]() {
        m_engine->trimComponentCache();
        m_engine->collectGarbage();
    });
    window->deleteLater();
}

QWindow *WindowManager::createWindow(const QString &qmlType)
{
    QQmlComponent component(m_engine);
    component.loadFromModule(QStringLiteral("TeakDesk"), qmlType);
    if (component.isError()) {
        qCWarning(lcApp) << "Failed to load QML window" << qmlType << component.errorString();
        return nullptr;
    }

    QObject *object = component.create();
    auto *window = qobject_cast<QWindow *>(object);
    if (!window) {
        qCWarning(lcApp) << "Root object is not a Window:" << qmlType;
        delete object;
    } else if (auto *quickWindow = qobject_cast<QQuickWindow *>(window)) {
        // 关闭窗口即销毁，不保留图形/场景图缓存以降低常驻内存
        quickWindow->setPersistentGraphics(false);
        quickWindow->setPersistentSceneGraph(false);
        // 非阻塞平台移动期间依靠位置变化为移动状态续期
        connect(window, &QWindow::xChanged, this, [this, window]() { noteWindowMoved(window); });
        connect(window, &QWindow::yChanged, this, [this, window]() { noteWindowMoved(window); });
    }
    return window;
}
