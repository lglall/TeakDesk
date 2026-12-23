#include "WindowManager.h"

#include "core/AppSettings.h"
#include "core/Logging.h"
#include "core/MaterialBackend.h"
#include "core/ThemeManager.h"

#include <QJSEngine>
#include <QQmlComponent>
#include <QQmlEngine>

WindowManager *WindowManager::s_instance = nullptr;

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
    connect(m_themeManager, &ThemeManager::effectiveThemeChanged, this, &WindowManager::applyMaterial);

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
        m_materialBackend->applyToWindow(m_settingsWindow, m_themeManager->effectiveTheme());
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

void WindowManager::applyMaterial()
{
    m_materialBackend->setRequestedMaterial(m_settings->material());
    const QString theme = m_themeManager->effectiveTheme();
    if (m_mainWindow)
        m_materialBackend->applyToWindow(m_mainWindow, theme);
    if (m_settingsWindow)
        m_materialBackend->applyToWindow(m_settingsWindow, theme);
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
