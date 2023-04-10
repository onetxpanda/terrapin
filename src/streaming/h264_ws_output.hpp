/*
 * This class receives h264 encoded data from V4L2Capture and passes it along
 * to a websocket handler.
 * 
 */

#ifndef _H264WSOUTPUT_H_
#define _H264WSOUTPUT_H_

#include <QObject>
#include <QThread>
#include <QSettings>
#include <QElapsedTimer>
#include <QTimer>
#include <QList>
#include <QByteArray>

QT_FORWARD_DECLARE_CLASS(QWebSocketServer)
QT_FORWARD_DECLARE_CLASS(QWebSocket)

#define H264_WS_OUTPUT_WATCHDOG_TIMEOUT_SEC 30

class H264WSOutput : public QObject {
    Q_OBJECT

public:
    explicit H264WSOutput();

    ~H264WSOutput();

Q_SIGNALS:
    void start();
    void stop();
    void restart();

    void closed();

public Q_SLOTS:
    /*
     * This slot expects the h264 buffers to be in byte-stream form with AU alignment
     */
    void h264DataReceived(QByteArray data, struct timeval timestamp);

    void run();

private Q_SLOTS:
    void watchdog();

    void handleStart();
    void handleStop();
    void handleRestart();

    void onNewConnection();
    void processTextMessage(QString message);
    void processBinaryMessage(QByteArray message);
    void socketDisconnected();

private:
    Q_DISABLE_COPY(H264WSOutput)

    QTimer *m_watchdog;

    QSettings *m_settings;

    bool m_run = true;
    bool m_debug = true;

    QElapsedTimer *m_elapsed_timer;

    QWebSocketServer *m_pWebSocketServer;
    QList<QWebSocket *> m_clients;
};

#endif // _H264WSOUTPUT_H_
