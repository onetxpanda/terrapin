#include "ws_stream_output.hpp"

#include <QtEndian>
#include <QtWebSockets/qwebsocketserver.h>
#include <QtWebSockets/qwebsocket.h>

#include "util.hpp"

namespace {

bool isH264Keyframe(const QByteArray &data) {
    const auto *bytes = reinterpret_cast<const uint8_t *>(data.constData());
    const int n = data.size();
    for (int i = 0; i + 4 < n; ++i) {
        if (bytes[i] == 0x00 && bytes[i + 1] == 0x00) {
            int nalPos = -1;
            if (bytes[i + 2] == 0x01) {
                nalPos = i + 3;
            } else if (bytes[i + 2] == 0x00 && i + 4 < n && bytes[i + 3] == 0x01) {
                nalPos = i + 4;
            }
            if (nalPos >= 0 && nalPos < n) {
                uint8_t nalType = bytes[nalPos] & 0x1F;
                if (nalType == 5 || nalType == 7) {
                    return true;
                }
                i = nalPos;
            }
        }
    }
    return false;
}

} // namespace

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
    int wsPort = qEnvironmentVariableIntValue("TERRAPIN_WS_PORT");
    if (wsPort <= 0) {
        wsPort = m_settings->value("ws/port", 8081).toInt();
    }

    m_pWebSocketServer = new QWebSocketServer(QStringLiteral("H264 WebSocket Server"),
                                              QWebSocketServer::NonSecureMode, this);
    if (m_pWebSocketServer->listen(QHostAddress(listenURL), static_cast<quint16>(wsPort)))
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

    if (m_clients.isEmpty() || data.isEmpty()) {
        return;
    }

    const bool key = isH264Keyframe(data);
    const quint64 ptsUs = static_cast<quint64>(timestamp.tv_sec) * 1000000ULL + static_cast<quint64>(timestamp.tv_usec);

    QByteArray frame;
    frame.resize(9 + data.size());
    frame[0] = key ? static_cast<char>(0x01) : static_cast<char>(0x00);
    qToBigEndian<quint64>(ptsUs, reinterpret_cast<uchar *>(frame.data() + 1));
    memcpy(frame.data() + 9, data.constData(), static_cast<size_t>(data.size()));

    const auto clients = m_clients;
    for (auto *client : clients) {
        if (!client || client->state() != QAbstractSocket::ConnectedState) {
            continue;
        }
        bool &needsKey = m_clientNeedsKey[client];
        if (needsKey && !key) {
            continue;
        }
        if (client->bytesToWrite() > 512 * 1024) {
            needsKey = !key;
            if (!key) {
                continue;
            }
        }
        client->sendBinaryMessage(frame);
        needsKey = false;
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
    m_clientNeedsKey.insert(pSocket, true);
    Q_EMIT keyframeRequested();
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
        m_clientNeedsKey.remove(pClient);
        pClient->deleteLater();
    }
}
