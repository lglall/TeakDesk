#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QWindow>
#include <QtQml/qqmlregistration.h>

#include "core/MaterialBackend.h"

class AppSettings;
class QJSEngine;
class QQmlEngine;
class ThemeManager;

class WindowManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool mainVisible READ mainVisible NOTIFY mainVisibleChanged)

public:
    WindowManager(QQmlEngine *engine, AppSettings *settings, ThemeManager *themeManager,
                  MaterialBackend *materialBackend, QObject *parent = nullptr);
    ~WindowManager() override;

    static WindowManager *create(QQmlEngine *engine, QJSEngine *jsEngine = nullptr);

    bool mainVisible() const;

    Q_INVOKABLE void showMain();
    Q_INVOKABLE void hideMain();
    Q_INVOKABLE void toggleMain();
    Q_INVOKABLE void minimizeMain();
    Q_INVOKABLE void openSettings();
    Q_INVOKABLE void settingsClosed(QObject *window);
    Q_INVOKABLE void openPluginMarket();
    Q_INVOKABLE void pluginMarketClosed(QObject *window);
    Q_INVOKABLE void chooseBackgroundImage();

signals:
    void mainVisibleChanged();

private:
    QWindow *createWindow(const QString &qmlType);
    void showAuxiliaryWindow(QPointer<QWindow> &target, const QString &qmlType);
    void closeAuxiliaryWindow(QObject *window, QPointer<QWindow> &target);
    void applyMaterial();
    void applyTheme();
    void finishPendingMaterial();
    void applyNativeToWindows(MaterialBackend::EffectiveMaterial material, const QString &theme);

    QQmlEngine *m_engine = nullptr;
    AppSettings *m_settings = nullptr;
    ThemeManager *m_themeManager = nullptr;
    MaterialBackend *m_materialBackend = nullptr;
    QPointer<QWindow> m_mainWindow;
    QPointer<QWindow> m_settingsWindow;
    QPointer<QWindow> m_pluginMarketWindow;
    QTimer m_materialSettleTimer;
    QString m_pendingMaterial;
    bool m_pendingCommitDisplay = false;

    static WindowManager *s_instance;
};
