#include "SingleInstanceGuard.h"

#include <QLocalSocket>

namespace {

QString serverName()
{
    // 按用户名隔离本地套接字，避免多用户环境互相抢占或激活
    QString user = qEnvironmentVariable("USERNAME");
    if (user.isEmpty())
        user = qEnvironmentVariable("USER");
    if (user.isEmpty())
        user = QStringLiteral("default");
    return QStringLiteral("TeakDesk-") + user.toLower();
}

} // namespace

SingleInstanceGuard::SingleInstanceGuard(QObject *parent)
    : QObject(parent)
    , m_serverName(serverName())
{
    connect(&m_server, &QLocalServer::newConnection, this, &SingleInstanceGuard::handleNewConnection);
}

bool SingleInstanceGuard::tryAcquire()
{
    // 先尝试通知已有实例；能连通说明本进程是第二实例
    if (notifyExisting())
        return false;

    QLocalServer::removeServer(m_serverName);
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server.listen(m_serverName)) {
        // 竞态：另一实例可能刚完成监听
        return !notifyExisting();
    }
    return true;
}

bool SingleInstanceGuard::notifyExisting()
{
    // 短超时探测：没有实例监听时快速失败，避免阻塞启动
    QLocalSocket probe;
    probe.connectToServer(m_serverName);
    if (!probe.waitForConnected(200))
        return false;

    probe.write("activate\n");
    probe.waitForBytesWritten(200);
    probe.disconnectFromServer();
    return true;
}

void SingleInstanceGuard::handleNewConnection()
{
    // 新实例可能一次建立多个连接，全部接收；收到 activate 后通知宿主显示主窗口
    while (QLocalSocket *socket = m_server.nextPendingConnection()) {
        connect(socket, &QLocalSocket::readyRead, this, [this, socket]() {
            if (socket->readAll().contains("activate")) {
                emit activated();
                socket->disconnectFromServer();
            }
        });
        connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
    }
}
