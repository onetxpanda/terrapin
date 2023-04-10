#include "h264_ws_output.hpp"

#include <QtWebSockets/qwebsocketserver.h>
#include <QtWebSockets/qwebsocket.h>

#include "util.hpp"

Q_DECLARE_LOGGING_CATEGORY(h264wsoutput)
Q_LOGGING_CATEGORY(h264wsoutput, "h264wsoutput")

H264WSOutput::H264WSOutput(): 
    QObject{nullptr}, 
    m_pWebSocketServer(new QWebSocketServer(QStringLiteral("H264 WebSocket Server"),
                                            QWebSocketServer::NonSecureMode, this)) {
    if (m_pWebSocketServer->listen(QHostAddress::Any, 8081)) {
        if (m_debug) {
            qDebug(h264wsoutput) << Q_FUNC_INFO << "listening on 8081";
        }
        QObject::connect(m_pWebSocketServer, &QWebSocketServer::newConnection, this, &H264WSOutput::onNewConnection);
        QObject::connect(m_pWebSocketServer, &QWebSocketServer::closed, this, &H264WSOutput::closed);
    }
}

H264WSOutput::~H264WSOutput() {
    m_pWebSocketServer->close();
    qDeleteAll(m_clients.begin(), m_clients.end());
}

void H264WSOutput::run() {
    QObject::connect(this, &H264WSOutput::start, this, &H264WSOutput::handleStart);
    QObject::connect(this, &H264WSOutput::stop, this, &H264WSOutput::handleStop);
    QObject::connect(this, &H264WSOutput::restart, this, &H264WSOutput::handleRestart);

    m_settings = new QSettings;
    m_elapsed_timer = new QElapsedTimer;
    m_elapsed_timer->start();

    m_watchdog = new QTimer;
    m_watchdog->setSingleShot(false);
    m_watchdog->start(1000);
    QObject::connect(m_watchdog, &QTimer::timeout, this, &H264WSOutput::watchdog);
    
    QString listenURL = m_settings->value("ws/listenURL", "0.0.0.0").toString();

    Q_EMIT start();
}

void H264WSOutput::watchdog() {    
    if (m_elapsed_timer->elapsed() >= H264_WS_OUTPUT_WATCHDOG_TIMEOUT_SEC * 1000) {
        qCritical(h264wsoutput) << "no h264 data received within watchdog timeout";
    }
}

void H264WSOutput::handleStart() {

}

void H264WSOutput::handleStop() {

}

void H264WSOutput::handleRestart() {
    handleStop();
    handleStart();
}

void H264WSOutput::h264DataReceived(QByteArray data, struct timeval timestamp) {
    m_elapsed_timer->start();

    for (auto client : m_clients) {
        client->sendBinaryMessage(data);
    }
}


//! [onNewConnection]
void H264WSOutput::onNewConnection()
{
    QWebSocket *pSocket = m_pWebSocketServer->nextPendingConnection();

    connect(pSocket, &QWebSocket::textMessageReceived, this, &H264WSOutput::processTextMessage);
    connect(pSocket, &QWebSocket::binaryMessageReceived, this, &H264WSOutput::processBinaryMessage);
    connect(pSocket, &QWebSocket::disconnected, this, &H264WSOutput::socketDisconnected);

    m_clients << pSocket;
}
//! [onNewConnection]

//! [processTextMessage]
void H264WSOutput::processTextMessage(QString message)
{
    QWebSocket *pClient = qobject_cast<QWebSocket *>(sender());
    if (m_debug)
        qDebug() << "Message received:" << message;
    if (pClient) {
        pClient->sendTextMessage(message);
    }
}
//! [processTextMessage]

//! [processBinaryMessage]
void H264WSOutput::processBinaryMessage(QByteArray message)
{
    QWebSocket *pClient = qobject_cast<QWebSocket *>(sender());
    if (m_debug)
        qDebug() << "Binary Message received:" << message;
    if (pClient) {
        pClient->sendBinaryMessage(message);
    }
}
//! [processBinaryMessage]

//! [socketDisconnected]
void H264WSOutput::socketDisconnected()
{
    QWebSocket *pClient = qobject_cast<QWebSocket *>(sender());
    if (m_debug)
        qDebug() << "socketDisconnected:" << pClient;
    if (pClient) {
        m_clients.removeAll(pClient);
        pClient->deleteLater();
    }
}
//! [socketDisconnected]
