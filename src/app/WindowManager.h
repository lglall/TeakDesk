#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QWindow>
#include <QtQml/qqmlregistration.h>

#include "core/MaterialBackend.h"

class AppSettings;
class DesktopWatcher;
class QJSEngine;
class QQmlEngine;
class QScreen;
class ThemeManager;

class WindowManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool mainVisible READ mainVisible NOTIFY mainVisibleChanged)
    // 文件夹设置对话框目标：row 为顶层行或容器行，childIndex >= 0 时为容器子项；
    // 对话框关闭后重置为 -1，DesktopSurface 据此恢复空白区切页
    Q_PROPERTY(int folderSettingsRow READ folderSettingsRow NOTIFY folderSettingsTargetChanged)
    Q_PROPERTY(int folderSettingsChildIndex READ folderSettingsChildIndex NOTIFY
                   folderSettingsTargetChanged)

public:
    WindowManager(QQmlEngine *engine, AppSettings *settings, ThemeManager *themeManager,
                  MaterialBackend *materialBackend, QObject *parent = nullptr);
    ~WindowManager() override;

    static WindowManager *create(QQmlEngine *engine, QJSEngine *jsEngine = nullptr);

    bool mainVisible() const;
    // 主窗口原生 QWindow*（供 AppController 作为平台右键菜单的 owner，未创建时为空）
    QWindow *mainWindow() const { return m_mainWindow; }
    int folderSettingsRow() const { return m_folderSettingsRow; }
    int folderSettingsChildIndex() const { return m_folderSettingsChildIndex; }

    Q_INVOKABLE void showMain();
    Q_INVOKABLE void hideMain();
    Q_INVOKABLE void toggleMain();
    Q_INVOKABLE void openSettings();
    Q_INVOKABLE void settingsClosed(QObject *window);
    Q_INVOKABLE void openPluginMarket();
    Q_INVOKABLE void pluginMarketClosed(QObject *window);
    Q_INVOKABLE void openFolderSettings(int row, int childIndex);
    Q_INVOKABLE void folderSettingsClosed(QObject *window);
    Q_INVOKABLE void openClockSettings();
    Q_INVOKABLE void clockSettingsClosed(QObject *window);
    Q_INVOKABLE QString chooseFolder(const QString &startPath);
    Q_INVOKABLE void chooseBackgroundImage();
    Q_INVOKABLE void chooseDataDirectory();
    // 系统移动/缩放循环开始与结束（Windows 上 startSystemMove/Resize 阻塞，需及时暂停特效）
    Q_INVOKABLE void beginWindowMove(QObject *window);
    Q_INVOKABLE void endWindowMove(QObject *window);

signals:
    void mainVisibleChanged();
    void folderSettingsTargetChanged();

private:
    QWindow *createWindow(const QString &qmlType);
    void showAuxiliaryWindow(QPointer<QWindow> &target, const QString &qmlType);
    void closeAuxiliaryWindow(QObject *window, QPointer<QWindow> &target);
    void applyMaterial();
    void applyTheme();
    void finishPendingMaterial();
    void applyNativeToWindows(MaterialBackend::EffectiveMaterial material, const QString &theme);
    // 创建主窗口并应用任务栏图标隐藏与桌面层设置
    void setupMainWindow();
    void noteWindowMoved(QWindow *window);
    void completeWindowMove();
    // 主窗口固定在桌面底层：监听主显示器切换与工作区变化，自动贴合 availableGeometry
    void watchPrimaryScreen();
    void fitMainWindowToPrimaryScreen();

    QQmlEngine *m_engine = nullptr;
    AppSettings *m_settings = nullptr;
    ThemeManager *m_themeManager = nullptr;
    MaterialBackend *m_materialBackend = nullptr;
    QPointer<QWindow> m_mainWindow;
    QPointer<QScreen> m_primaryScreen;
    QPointer<QWindow> m_settingsWindow;
    QPointer<QWindow> m_pluginMarketWindow;
    QPointer<QWindow> m_folderSettingsWindow;
    QPointer<QWindow> m_clockSettingsWindow;
    // 仅主窗口隐藏时启用：检测系统桌面空白区域双击，用于重新显示主窗口
    DesktopWatcher *m_desktopWatcher = nullptr;
    int m_folderSettingsRow = -1;
    int m_folderSettingsChildIndex = -1;
    QTimer m_materialSettleTimer;
    QString m_pendingMaterial;
    bool m_pendingCommitDisplay = false;
    // 拖动/缩放状态：同一时刻仅一个窗口处于系统移动或缩放循环
    QPointer<QWindow> m_movingWindow;
    QTimer m_moveSettleTimer;

    static WindowManager *s_instance;
};
