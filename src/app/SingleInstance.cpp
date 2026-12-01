#include "app/SingleInstance.h"

#include <QLocalSocket>

namespace {

constexpr int kConnectTimeoutMs = 500;
constexpr auto kShowMessage = "show";

} // namespace

SingleInstance::SingleInstance(const QString &name, QObject *parent)
    : QObject(parent)
    , m_name(name)
{
    connect(&m_server, &QLocalServer::newConnection, this, &SingleInstance::acceptConnection);
}

bool SingleInstance::becomePrimary()
{
    QLocalSocket socket;
    socket.connectToServer(m_name);
    if (socket.waitForConnected(kConnectTimeoutMs)) {
        socket.write(kShowMessage);
        socket.waitForBytesWritten(kConnectTimeoutMs);
        socket.disconnectFromServer();
        return false;
    }

    // Nobody answered: any leftover socket file (Linux/macOS, after a crash) is stale.
    QLocalServer::removeServer(m_name);
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    m_server.listen(m_name); // A failure here only disables "show existing window".
    return true;
}

void SingleInstance::acceptConnection()
{
    while (QLocalSocket *client = m_server.nextPendingConnection()) {
        connect(client, &QLocalSocket::disconnected, client, &QObject::deleteLater);
        connect(client, &QLocalSocket::readyRead, this, [this, client] {
            if (client->readAll() == kShowMessage) {
                emit showRequested();
            }
        });
    }
}
