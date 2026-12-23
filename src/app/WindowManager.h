#pragma once

#include <QObject>
#include <QPointer>
#include <QWindow>
#include <QtQml/qqmlregistration.h>

class QJSEngine;
class QQmlEngine;

class WindowManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool mainVisible READ mainVisible NOTIFY mainVisibleChanged)

public:
    explicit WindowManager(QQmlEngine *engine, QObject *parent = nullptr);
    ~WindowManager() override;

    static WindowManager *create(QQmlEngine *engine, QJSEngine *jsEngine = nullptr);

    bool mainVisible() const;

    Q_INVOKABLE void showMain();
    Q_INVOKABLE void hideMain();
    Q_INVOKABLE void toggleMain();
    Q_INVOKABLE void minimizeMain();
    Q_INVOKABLE void openSettings();
    Q_INVOKABLE void settingsClosed(QObject *window);

signals:
    void mainVisibleChanged();

private:
    QWindow *createWindow(const QString &qmlType);

    QQmlEngine *m_engine = nullptr;
    QPointer<QWindow> m_mainWindow;
    QPointer<QWindow> m_settingsWindow;

    static WindowManager *s_instance;
};
