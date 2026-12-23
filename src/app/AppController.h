#pragma once

#include <QObject>

class QQmlEngine;
class SingleInstanceGuard;
class TrayController;
class WindowManager;

class AppController : public QObject
{
    Q_OBJECT

public:
    AppController(QQmlEngine *engine, SingleInstanceGuard *guard, QObject *parent = nullptr);

    void start();

private:
    TrayController *m_tray = nullptr;
    WindowManager *m_windowManager = nullptr;
};
