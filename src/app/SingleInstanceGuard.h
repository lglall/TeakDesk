#pragma once

#include <QLocalServer>
#include <QObject>

class SingleInstanceGuard : public QObject
{
    Q_OBJECT

public:
    explicit SingleInstanceGuard(QObject *parent = nullptr);

    // 返回 false 表示已有实例在运行，且已通知其激活主窗口
    bool tryAcquire();

signals:
    void activated();

private:
    void handleNewConnection();
    bool notifyExisting();

    QLocalServer m_server;
    QString m_serverName;
};
