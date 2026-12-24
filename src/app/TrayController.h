#pragma once

#include <QObject>

class QAction;
class QMenu;
class QSystemTrayIcon;

class TrayController : public QObject
{
    Q_OBJECT

public:
    explicit TrayController(QObject *parent = nullptr);
    ~TrayController() override;

    void setMainVisible(bool visible);
    void retranslate();

signals:
    void settingsRequested();
    void pluginMarketRequested();
    void toggleMainRequested();
    void quitRequested();

private:
    void updateToggleText();

    QSystemTrayIcon *m_tray = nullptr;
    QMenu *m_menu = nullptr;
    QAction *m_toggleAction = nullptr;
    QAction *m_settingsAction = nullptr;
    QAction *m_pluginMarketAction = nullptr;
    QAction *m_quitAction = nullptr;
    bool m_mainVisible = false;
};
