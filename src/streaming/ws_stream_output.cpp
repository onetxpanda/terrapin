#include "ws_stream_output.hpp"

#include <QtWebSockets/qwebsocketserver.h>
#include <QtWebSockets/qwebsocket.h>

#include "util.hpp"

Q_DECLARE_LOGGING_CATEGORY(wsstreamoutput)
Q_LOGGING_CATEGORY(wsstreamoutput, "wsstreamoutput")

WSStreamOutput::WSStreamOutput(StreamDestination destination): 
    StreamOutput{destination}, 
    m_pWebSocketServer(nullptr)
{
}

WSStreamOutput::~WSStreamOutput()
{
    delete m_settings;
    delete m_elapsed_timer;
    if (m_watchdog) {
        m_watchdog->stop();
        delete m_watchdog;
    }

    if (m_pWebSocketServer) {
        m_pWebSocketServer->close();
    }
    auto clients = m_clients;
    m_clients.clear();
    for (auto client : clients) {
        client->disconnect(this);
        delete client;
    }
}

void WSStreamOutput::run()
{
    QObject::connect(this, &WSStreamOutput::start, this, &WSStreamOutput::handleStart);
    QObject::connect(this, &WSStreamOutput::stop, this, &WSStreamOutput::handleStop);
    QObject::connect(this, &WSStreamOutput::restart, this, &WSStreamOutput::handleRestart);

    m_settings = new QSettings;
    
    m_elapsed_timer = new QElapsedTimer;
    m_elapsed_timer->start();

    m_watchdog = new QTimer;
    m_watchdog->setSingleShot(false);
    m_watchdog->start(1000);
    QObject::connect(m_watchdog, &QTimer::timeout, this, &WSStreamOutput::watchdog);
    
    QString listenURL = m_settings->value("ws/listenURL", "0.0.0.0").toString();

    m_pWebSocketServer = new QWebSocketServer(QStringLiteral("H264 WebSocket Server"),
                                              QWebSocketServer::NonSecureMode, this);
    if (m_pWebSocketServer->listen(QHostAddress(listenURL), 8081))
    {
        QObject::connect(m_pWebSocketServer, &QWebSocketServer::newConnection, this, &WSStreamOutput::onNewConnection);
        QObject::connect(m_pWebSocketServer, &QWebSocketServer::closed, this, &WSStreamOutput::handleClosed);
    }

    Q_EMIT start();
}

void WSStreamOutput::watchdog()
{
    if (m_elapsed_timer->elapsed() >= STREAM_OUTPUT_WATCHDOG_TIMEOUT_SEC * 1000) {
        qCritical(wsstreamoutput) << "no h264 data received within watchdog timeout";
    }
}

void WSStreamOutput::handleStart()
{

}

void WSStreamOutput::handleStop()
{

}

void WSStreamOutput::handleRestart()
{
    handleStop();
    handleStart();
}

void WSStreamOutput::handleClosed()
{

}

void WSStreamOutput::h264DataReceived(QByteArray data, struct timeval timestamp)
{
    m_elapsed_timer->start();

    const auto clients = m_clients;
    for (auto client : clients) {
        client->sendBinaryMessage(data);
    }
}

void WSStreamOutput::onNewConnection()
{
    QWebSocket *pSocket = m_pWebSocketServer->nextPendingConnection();
    if (!pSocket) {
        return;
    }

    connect(pSocket, &QWebSocket::textMessageReceived, this, &WSStreamOutput::processTextMessage);
    connect(pSocket, &QWebSocket::binaryMessageReceived, this, &WSStreamOutput::processBinaryMessage);
    connect(pSocket, &QWebSocket::disconnected, this, &WSStreamOutput::socketDisconnected);

    m_clients << pSocket;
}

void WSStreamOutput::processTextMessage(QString message)
{
    QWebSocket *pClient = qobject_cast<QWebSocket *>(sender());
    if (pClient) {
        pClient->sendTextMessage(message);
    }
}

void WSStreamOutput::processBinaryMessage(QByteArray message)
{
    QWebSocket *pClient = qobject_cast<QWebSocket *>(sender());
    if (pClient) {
        pClient->sendBinaryMessage(message);
    }
}

void WSStreamOutput::socketDisconnected()
{
    QWebSocket *pClient = qobject_cast<QWebSocket *>(sender());
    if (pClient) {
        m_clients.removeAll(pClient);
        pClient->deleteLater();
    }
}
