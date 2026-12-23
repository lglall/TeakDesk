#include "SingleInstanceGuard.h"

#include <QLocalSocket>

namespace {

QString serverName()
{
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
