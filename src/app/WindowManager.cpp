#include "WindowManager.h"

#include "core/Logging.h"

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

WindowManager::WindowManager(QQmlEngine *engine, QObject *parent)
    : QObject(parent)
    , m_engine(engine)
{
    s_instance = this;

    m_mainWindow = createWindow(QStringLiteral("MainWindow"));
    if (m_mainWindow)
        connect(m_mainWindow, &QWindow::visibleChanged, this, &WindowManager::mainVisibleChanged);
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
    }
    m_settingsWindow->show();
    m_settingsWindow->raise();
    m_settingsWindow->requestActivate();
}

void WindowManager::settingsClosed(QObject *window)
{
    if (!window || window != m_settingsWindow)
        return;
    m_settingsWindow = nullptr;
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
    }
    return window;
}
