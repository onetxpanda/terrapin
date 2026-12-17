/*
 * This class receives h264 encoded data from V4L2Capture and passes it along
 * to a websocket handler.
 * 
 */

#ifndef _WSSTREAMOUTPUT_H_
#define _WSSTREAMOUTPUT_H_

#include <QHash>

#include "stream_output.hpp"

QT_FORWARD_DECLARE_CLASS(QWebSocketServer)
QT_FORWARD_DECLARE_CLASS(QWebSocket)

class WSStreamOutput : public StreamOutput {
    Q_OBJECT

public:
    explicit WSStreamOutput(StreamDestination destination);

    ~WSStreamOutput();

public Q_SLOTS:
    /*
     * This slot expects the h264 buffers to be in byte-stream form with AU alignment
     */
    void h264DataReceived(QByteArray data, struct timeval timestamp) override;

    void run() override;

Q_SIGNALS:
    void keyframeRequested();

private Q_SLOTS:
    void watchdog() override;
    void handleStart() override;
    void handleStop() override;
    void handleRestart() override;

    void handleClosed();

    void onNewConnection();
    void processTextMessage(QString message);
    void processBinaryMessage(QByteArray message);
    void socketDisconnected();

private:
    Q_DISABLE_COPY(WSStreamOutput)

    QWebSocketServer *m_pWebSocketServer;
    QList<QWebSocket *> m_clients;
    QHash<QWebSocket *, bool> m_clientNeedsKey;
    QByteArray m_cachedSpsPps;
};

#endif // _WSSTREAMOUTPUT_H_
