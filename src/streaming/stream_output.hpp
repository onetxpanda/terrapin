/*
 * This class receives h264 encoded data from V4L2Capture and passes it along
 * to a GStreamer pipeline via appsrc.
 * 
 * It is the last step in this graph:
 *  
 * rendering->encoding->transmission
 * 
 * The first and second elements are closely related and are implemented in
 * RenderStream.cpp.
 * 
 * Once the h264DataReceived() slot is called, the data is fed into a GStreamer
 * appsrc element and then streamed as RTP h264 to an IP, and to a Youtube Live
 * endpoint with RTMP.
 * 
 * To enable the Youtube Live stream, place a Youtube Live key linked to the
 * channel in the settings file at /var/lib/terrapin/terrapin.conf. If the
 * file doesn't exist, run the program at least once, the settings rows
 * will be written to the file and then they can be edited.
 * 
 */

#ifndef _STREAMOUTPUT_H_
#define _STREAMOUTPUT_H_

#include <atomic>
#include <sys/time.h>

#include <QMetaType>
#include <QObject>
#include <QThread>
#include <QSettings>
#include <QElapsedTimer>
#include <QTimer>

#include "stream_destination.hpp"

Q_DECLARE_METATYPE(struct timeval)

#define STREAM_OUTPUT_WATCHDOG_TIMEOUT_SEC 30

class StreamOutput : public QObject {
    Q_OBJECT

public:
    explicit StreamOutput(StreamDestination destination);

    ~StreamOutput();

    QString destination()
    {
        QString _s;
        QTextStream __s(&_s);
        switch (m_destination) {
            case StreamDestination::RTMP: {
                __s << "StreamDestination::RTMP";
                break;
            }
            case StreamDestination::UDPRTP: {
                __s << "StreamDestination::UDPRTP";
                break;
            }
            case StreamDestination::WS: {
                __s << "StreamDestination::WS";
                break;
            }
            default: {
                __s << "StreamDestination::None";
                break;
            }
        }
        return _s;
    };

    bool beginRestart() { return !m_restarting.exchange(true); }
    void endRestart() { m_restarting.store(false); }
    bool isRestarting() const { return m_restarting.load(); }

Q_SIGNALS:
    void start();
    void stop();
    void restart();

public Q_SLOTS:
    /*
     * This slot expects the h264 buffers to be in byte-stream
     * format with AU alignment.
     */
    virtual void h264DataReceived(QByteArray data, struct timeval timestamp) = 0;
    virtual void run() = 0;

private Q_SLOTS:
    virtual void watchdog() = 0;
    virtual void handleRestart() = 0;
    virtual void handleStart() = 0;
    virtual void handleStop() = 0;

protected:
    Q_DISABLE_COPY(StreamOutput)

    bool m_run = true;

    StreamDestination m_destination;

    QTimer *m_watchdog = nullptr;

    QSettings *m_settings = nullptr;

    QElapsedTimer *m_elapsed_timer = nullptr;

    std::atomic<bool> m_restarting{false};
};

#endif // _STREAMOUTPUT_H_
