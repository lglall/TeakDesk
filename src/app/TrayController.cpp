#include "TrayController.h"

#include <QAction>
#include <QIcon>
#include <QMenu>
#include <QSystemTrayIcon>

namespace {

QIcon trayIcon()
{
#ifdef Q_OS_MACOS
    // macOS 菜单栏使用模板图（自动适配深浅色），由系统按 mask 着色
    QIcon icon;
    icon.addFile(QStringLiteral(":/assets/tray/trayTemplate.png"));
    icon.addFile(QStringLiteral(":/assets/tray/trayTemplate@2x.png"));
    icon.setIsMask(true);
    return icon;
#else
    QIcon icon;
    icon.addFile(QStringLiteral(":/assets/tray/tray_16.png"));
    icon.addFile(QStringLiteral(":/assets/tray/tray_32.png"));
    icon.addFile(QStringLiteral(":/assets/tray/tray_48.png"));
    return icon;
#endif
}

} // namespace

TrayController::TrayController(QObject *parent)
    : QObject(parent)
    , m_tray(new QSystemTrayIcon(this))
    , m_menu(new QMenu())
{
    m_toggleAction = m_menu->addAction(QString());
    m_settingsAction = m_menu->addAction(QString());
    m_pluginMarketAction = m_menu->addAction(QString());
    m_menu->addSeparator();
    m_quitAction = m_menu->addAction(QString());

    connect(m_toggleAction, &QAction::triggered, this, &TrayController::toggleMainRequested);
    connect(m_settingsAction, &QAction::triggered, this, &TrayController::settingsRequested);
    connect(m_pluginMarketAction, &QAction::triggered, this, &TrayController::pluginMarketRequested);
    connect(m_quitAction, &QAction::triggered, this, &TrayController::quitRequested);

    m_tray->setIcon(trayIcon());
    m_tray->setToolTip(QStringLiteral("TeakDesk"));
    m_tray->setContextMenu(m_menu);
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::DoubleClick)
            emit settingsRequested();
    });

    retranslate();
    m_tray->show();
}

TrayController::~TrayController()
{
    // QMenu 无父对象，先在托盘图标上解除引用再手动释放，避免销毁顺序问题
    m_tray->hide();
    m_tray->setContextMenu(nullptr);
    delete m_menu;
}

void TrayController::setMainVisible(bool visible)
{
    if (m_mainVisible == visible)
        return;
    m_mainVisible = visible;
    updateToggleText();
}

void TrayController::retranslate()
{
    updateToggleText();
    m_settingsAction->setText(tr("Settings…"));
    m_pluginMarketAction->setText(tr("Plugin Market"));
    m_quitAction->setText(tr("Quit"));
}

void TrayController::updateToggleText()
{
    m_toggleAction->setText(m_mainVisible ? tr("Hide Main Window") : tr("Show Main Window"));
}
