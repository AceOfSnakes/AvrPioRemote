#include "singleapplication.h"
#include <QLocalSocket>
#ifdef Q_OS_WIN
#include <windows.h>
#endif
#include "singleapplication.h"
#include <QCoreApplication>
#include <QLocalServer>
#include <QLocalSocket>

SingleApplication::SingleApplication(const QString &uniqueKey, QObject *parent)
    : QObject(parent), serverName(uniqueKey)
{
}

// ---------------------------------------------------------------------
// Destructor
// ---------------------------------------------------------------------
SingleApplication::~SingleApplication()
{
    if (server) {
        if (server->isListening()) {
            server->close();
        }
        // Explicitly unlinks the socket file from the Linux file system (e.g., /tmp/uniqueKey)
        QLocalServer::removeServer(serverName);
    }
}

bool SingleApplication::checkInstance()
{
    QLocalSocket socket;
    socket.connectToServer(serverName);

    if (socket.waitForConnected(500)) {
        // Send wake up command to the running instance
        socket.write("WAKE_UP");
        socket.waitForBytesWritten(500);

        // Wait for the primary instance to send its PID reply back
        if (socket.waitForReadyRead(500)) {
            QByteArray reply = socket.readAll();
            Q_UNUSED(reply); // Unblocks instantly
        }

        return false; // Tells main() to exit this secondary copy
    }

    // No existing instance found. Start this instance as the server.
    server = new QLocalServer(this);
    
    // Connects to your declared private slot
    connect(server, &QLocalServer::newConnection, this, &SingleApplication::handleNewConnection);

    // Clean up any stale sockets left over from system crashes before listening
    QLocalServer::removeServer(serverName);
    server->listen(serverName);
    return true;
}

// ---------------------------------------------------------------------
//    Private Slot Implementation
// ---------------------------------------------------------------------
void SingleApplication::handleNewConnection()
{
    QLocalSocket *socket = server->nextPendingConnection();
    if (!socket) return;

    connect(socket, &QLocalSocket::readyRead, this, [this, socket]() {
        if (socket->readAll() == "WAKE_UP") {
            emit wakeUpRequested(); // Triggers your MainWindow wake-up slot
            
            // Fixes the 500ms block: write the PID back to the secondary instance
            QByteArray pidString = QByteArray::number(QCoreApplication::applicationPid());
            socket->write(pidString);
            socket->waitForBytesWritten(500);
        }
        socket->disconnectFromServer();
    });

    // Safely free the dynamic socket memory once it disconnects
    connect(socket, &QLocalSocket::disconnected, socket, &QLocalSocket::deleteLater);
}
