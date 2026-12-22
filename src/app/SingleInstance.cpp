#include "app/SingleInstance.h"

#include <QLocalSocket>
#include <QStandardPaths>

#include <unistd.h>

SingleInstance::SingleInstance(QObject *parent)
    : QObject(parent)
{
    m_name = QStringLiteral("meez-%1").arg(static_cast<qlonglong>(::getuid()));
    connect(&m_server, &QLocalServer::newConnection, this, &SingleInstance::onNewConnection);
}

bool SingleInstance::notifyExisting()
{
    QLocalSocket socket;
    socket.connectToServer(m_name);
    if (!socket.waitForConnected(250))
        return false;

    socket.write("show\n");
    socket.waitForBytesWritten(250);
    socket.disconnectFromServer();
    return true;
}

bool SingleInstance::listen()
{
    QLocalServer::removeServer(m_name);
    return m_server.listen(m_name);
}

void SingleInstance::onNewConnection()
{
    while (QLocalSocket *socket = m_server.nextPendingConnection()) {
        connect(socket, &QLocalSocket::disconnected, socket, &QLocalSocket::deleteLater);
        if (socket->canReadLine()) {
            const QByteArray line = socket->readLine().trimmed();
            if (line == "show")
                emit showRequested();
            socket->disconnectFromServer();
        } else {
            connect(socket, &QLocalSocket::readyRead, this, [this, socket] {
                const QByteArray line = socket->readLine().trimmed();
                if (line == "show")
                    emit showRequested();
                socket->disconnectFromServer();
            });
        }
    }
}
