#include "WindowManager.h"

#include "core/AppSettings.h"
#include "core/Logging.h"
#include "core/MaterialBackend.h"
#include "core/ThemeManager.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QJSEngine>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QStandardPaths>

WindowManager *WindowManager::s_instance = nullptr;

namespace {
using EffectiveMaterial = MaterialBackend::EffectiveMaterial;

// 两阶段切换材质时的合成器稳定时间：避免 QML 着色 alpha 与原生亚克力开关同时变化造成闪烁
constexpr int kMaterialSettleMs = 60;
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

    m_mainWindow = createWindow(QStringLiteral("MainWindow"));
    if (m_mainWindow)
        connect(m_mainWindow, &QWindow::visibleChanged, this, &WindowManager::mainVisibleChanged);

    connect(m_settings, &AppSettings::materialChanged, this, &WindowManager::applyMaterial);
    connect(m_themeManager, &ThemeManager::effectiveThemeChanged, this, &WindowManager::applyTheme);
    m_materialSettleTimer.setSingleShot(true);
    m_materialSettleTimer.setInterval(kMaterialSettleMs);
    connect(&m_materialSettleTimer, &QTimer::timeout, this, &WindowManager::finishPendingMaterial);

    applyMaterial();
}

WindowManager::~WindowManager()
{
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
    if (m_mainWindow->visibility() == QWindow::Minimized)
        m_mainWindow->showNormal();
    else
        m_mainWindow->show();
    m_mainWindow->raise();
    m_mainWindow->requestActivate();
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

void WindowManager::minimizeMain()
{
    if (m_mainWindow)
        m_mainWindow->showMinimized();
}

void WindowManager::openSettings()
{
    if (!m_settingsWindow) {
        m_settingsWindow = createWindow(QStringLiteral("SettingsWindow"));
        if (!m_settingsWindow)
            return;
        m_materialBackend->applyToWindow(m_settingsWindow, m_themeManager->effectiveTheme(),
                                         m_materialBackend->effectiveMaterial());
    }
    m_settingsWindow->show();
    m_settingsWindow->raise();
    m_settingsWindow->requestActivate();
}

void WindowManager::settingsClosed(QObject *window)
{
    if (!window || window != m_settingsWindow)
        return;
    m_materialBackend->detachWindow(qobject_cast<QWindow *>(window));
    m_settingsWindow = nullptr;
    connect(window, &QObject::destroyed, this, [this]() {
        m_engine->trimComponentCache();
        m_engine->collectGarbage();
    });
    window->deleteLater();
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

void WindowManager::applyNativeToWindows(MaterialBackend::EffectiveMaterial material, const QString &theme)
{
    if (m_mainWindow)
        m_materialBackend->applyToWindow(m_mainWindow, theme, material);
    if (m_settingsWindow)
        m_materialBackend->applyToWindow(m_settingsWindow, theme, material);
}

void WindowManager::applyMaterial()
{
    const QString requested = m_settings->material();
    const EffectiveMaterial current = m_materialBackend->effectiveMaterial();
    const EffectiveMaterial target =
        MaterialBackend::resolveMaterial(requested, m_materialBackend->capabilities());
    const QString theme = m_themeManager->effectiveTheme();

    if (m_materialSettleTimer.isActive()) {
        m_materialSettleTimer.stop();
        m_pendingMaterial.clear();
    }

    if (target == current) {
        applyNativeToWindows(target, theme);
        return;
    }

    const bool currentNative = current == EffectiveMaterial::Acrylic;
    const bool targetNative = target == EffectiveMaterial::Acrylic;

    if (targetNative && !currentNative) {
        // 纯色 → 亚克力：先开启原生亚克力，QML 保持不透明覆盖，稳定后再切换 QML 着色 alpha
        applyNativeToWindows(target, theme);
        m_pendingMaterial = requested;
        m_pendingCommitDisplay = true;
        m_materialSettleTimer.start();
        return;
    }

    if (!targetNative && currentNative) {
        // 亚克力 → 纯色：先让 QML 恢复不透明覆盖，稳定后再关闭原生亚克力
        m_materialBackend->setRequestedMaterial(requested);
        m_pendingMaterial = requested;
        m_pendingCommitDisplay = false;
        m_materialSettleTimer.start();
        return;
    }

    m_materialBackend->setRequestedMaterial(requested);
    applyNativeToWindows(target, theme);
}

void WindowManager::applyTheme()
{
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
    }
    return window;
}
