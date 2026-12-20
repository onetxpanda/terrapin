/****************************************************************************
**                                MIT License
**
** Copyright (C) 2018-2023 Klarälvdalens Datakonsult AB, a KDAB Group company, info@kdab.com
** Author: Sérgio Martins <sergio.martins@kdab.com>
****************************************************************************/

#ifndef UIWATCHDOG_H
#define UIWATCHDOG_H

#include <atomic>
#include <cstdio>

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QMutex>
#include <QString>
#include <QThread>
#include <QTimer>

#ifdef Q_OS_LINUX
#include <execinfo.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>
#endif

#ifdef Q_OS_WIN
#include <Windows.h>
#endif

#define MAX_TIME_BLOCKED 500 // ms

inline const QLoggingCategory &uidelays() {
    static const QLoggingCategory category("uidelays");
    return category;
}

namespace UiWatchdogState {
inline std::atomic<qint64> g_uiBlockedMs{0};
#ifdef Q_OS_LINUX
inline std::atomic<int> g_hangDumpFd{-1};
#endif

inline QString hangLogPath() {
    QString root = qEnvironmentVariable("TERRAPIN_CONFIG_DIR").trimmed();
    if (root.isEmpty()) {
        root = QDir(QStringLiteral("/config")).exists() ? QStringLiteral("/config") : QStringLiteral("/var/lib");
    }
    return QDir(root).filePath(QStringLiteral("terrapin/last_hang.log"));
}

inline qint64 currentBlockedMs() {
    return g_uiBlockedMs.load(std::memory_order_relaxed);
}
} // namespace UiWatchdogState

class UiWatchdog;
class UiWatchdogWorker : public QObject
{
public:
    enum Option
    {
        OptionNone = 0,
        OptionDebugBreak = 1
    };
    typedef int Options;

private:
    UiWatchdogWorker(Options options)
        : QObject()
        , m_watchTimer(new QTimer(this))
        , m_options(options)
    {
        qCDebug(uidelays) << "UiWatchdogWorker created";
        connect(m_watchTimer, &QTimer::timeout, this, &UiWatchdogWorker::checkUI);
    }

    ~UiWatchdogWorker()
    {
        qCDebug(uidelays) << "UiWatchdogWorker destroyed";
        stop();
    }

    void start(int frequency_msecs = 250)
    {
        m_watchTimer->start(frequency_msecs);
        QMutexLocker l(&m_mutex);
        m_elapsedTimeSinceLastBeat.start();
    }

    void stop() { m_watchTimer->stop(); }

    void checkUI()
    {
        qint64 elapsed;
        {
            QMutexLocker l(&m_mutex);
            elapsed = m_elapsedTimeSinceLastBeat.elapsed();
        }

        if (elapsed <= MAX_TIME_BLOCKED) {
            UiWatchdogState::g_uiBlockedMs.store(0, std::memory_order_relaxed);
            m_lastWarnMs = 0;
            m_dumpedHang = false;
            return;
        }

        UiWatchdogState::g_uiBlockedMs.store(elapsed, std::memory_order_relaxed);

        // Rate-limit warnings (first warning >500ms, then at most once every 5s)
        // so Supervisor's log buffer is never flooded and the backtrace stays readable.
        if (m_lastWarnMs == 0 || (elapsed - m_lastWarnMs) >= 5000) {
            m_lastWarnMs = elapsed;
            qWarning(uidelays) << "UI is blocked for" << elapsed << "ms";
        }

#ifdef Q_OS_LINUX
        if (!m_dumpedHang && elapsed >= 4000) {
            m_dumpedHang = true;
            dumpHangDiagnostics(elapsed);
        }

        // In headless mode, auto-exit with code 42 after 30s of permanent UI freeze
        // so run.sh / Supervisor restarts Terrapin cleanly instead of leaving the stream dead.
        if (elapsed >= 30000 &&
            (qEnvironmentVariableIntValue("TERRAPIN_HEADLESS") != 0 ||
             !qEnvironmentVariable("SUPERVISOR_TOKEN").trimmed().isEmpty())) {
            qCritical(uidelays) << "UI permanently frozen for" << elapsed
                                << "ms — exiting (42) for automatic recovery (see"
                                << UiWatchdogState::hangLogPath() << ")";
            fflush(stderr);
            fflush(stdout);
            _exit(42);
        }
#endif
        if ((m_options & OptionDebugBreak))
            debugBreak();
    }

#ifdef Q_OS_LINUX
    static void hangSignalHandler(int)
    {
        void *frames[48];
        int n = backtrace(frames, 48);
        static const char header[] = "\n=== MAIN THREAD BACKTRACE ===\n";
        static const char footer[] = "=== END MAIN THREAD BACKTRACE ===\n";

        (void)write(STDERR_FILENO, header, sizeof(header) - 1);
        backtrace_symbols_fd(frames, n, STDERR_FILENO);
        (void)write(STDERR_FILENO, footer, sizeof(footer) - 1);

        int fd = UiWatchdogState::g_hangDumpFd.load(std::memory_order_acquire);
        if (fd >= 0) {
            (void)write(fd, header, sizeof(header) - 1);
            backtrace_symbols_fd(frames, n, fd);
            (void)write(fd, footer, sizeof(footer) - 1);
        }
    }

    void dumpHangDiagnostics(qint64 elapsedMs)
    {
        const QString dumpPath = UiWatchdogState::hangLogPath();
        QDir().mkpath(QFileInfo(dumpPath).absolutePath());
        int fd = ::open(dumpPath.toUtf8().constData(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) {
            QByteArray hdr = QStringLiteral("Terrapin UI hang detected at %1 (blocked %2 ms)\n")
                                 .arg(QDateTime::currentDateTimeUtc().toString(Qt::ISODate))
                                 .arg(elapsedMs)
                                 .toUtf8();
            (void)::write(fd, hdr.constData(), static_cast<size_t>(hdr.size()));
            UiWatchdogState::g_hangDumpFd.store(fd, std::memory_order_release);
        }

        if (m_hasMainThread) {
            pthread_kill(m_mainThread, SIGUSR2);
            // Brief yield so signal handler completes writing backtrace before thread list.
            ::usleep(50000);
        }

        QString threadSummary;
        QDir tasks(QStringLiteral("/proc/self/task"));
        const QStringList entries = tasks.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QString &tid : entries) {
            QFile commF(tasks.filePath(tid + QStringLiteral("/comm")));
            QFile wchanF(tasks.filePath(tid + QStringLiteral("/wchan")));
            QString comm = commF.open(QIODevice::ReadOnly) ? QString::fromUtf8(commF.readAll()).trimmed() : QString();
            QString wchan = wchanF.open(QIODevice::ReadOnly) ? QString::fromUtf8(wchanF.readAll()).trimmed() : QString();
            qWarning(uidelays) << "thread" << tid << comm << "wchan:" << wchan;
            threadSummary += QStringLiteral("thread %1 %2 wchan: %3\n").arg(tid, comm, wchan);
        }

        if (fd >= 0) {
            UiWatchdogState::g_hangDumpFd.store(-1, std::memory_order_release);
            const QByteArray tsBytes = threadSummary.toUtf8();
            (void)::write(fd, tsBytes.constData(), static_cast<size_t>(tsBytes.size()));
            ::fsync(fd);
            ::close(fd);
        }
    }
#endif

    void debugBreak()
    {
#ifdef Q_OS_WIN
        DebugBreak();
#endif
    }

    void reset()
    {
        QMutexLocker l(&m_mutex);
        m_elapsedTimeSinceLastBeat.restart();
    }

    QTimer *const m_watchTimer;
    QElapsedTimer m_elapsedTimeSinceLastBeat;
    QMutex m_mutex;
    const Options m_options;
    qint64 m_lastWarnMs = 0;
    bool m_dumpedHang = false;
#ifdef Q_OS_LINUX
    pthread_t m_mainThread = 0;
    bool m_hasMainThread = false;
#endif
    friend class UiWatchdog;
};

class UiWatchdog : public QObject
{
public:
    explicit UiWatchdog(UiWatchdogWorker::Options options = UiWatchdogWorker::OptionNone, QObject *parent = nullptr)
        : QObject(parent)
        , m_uiTimer(new QTimer(this))
        , m_options(options)
    {
        qCDebug(uidelays) << "UiWatchdog created";
        connect(m_uiTimer, &QTimer::timeout, this, &UiWatchdog::onUiBeat);
    }

    ~UiWatchdog()
    {
        stop();
        qCDebug(uidelays) << "UiWatchdog destroyed";
    }

    void start(int frequency_msecs = 250)
    {
        if (m_worker)
            return;

        m_uiTimer->start(frequency_msecs);

        m_worker = new UiWatchdogWorker(m_options);
#ifdef Q_OS_LINUX
        m_worker->m_mainThread = pthread_self();
        m_worker->m_hasMainThread = true;
        struct sigaction sa {};
        sa.sa_handler = &UiWatchdogWorker::hangSignalHandler;
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = SA_RESTART;
        sigaction(SIGUSR2, &sa, nullptr);
#endif
        m_watchDogThread = new QThread(this);
        m_watchDogThread->setObjectName(QStringLiteral("UiWatchdog"));
        m_worker->moveToThread(m_watchDogThread);
        connect(m_watchDogThread, &QThread::started, m_worker,
                [this, frequency_msecs] { m_worker->start(frequency_msecs); });
        m_watchDogThread->start();
    }

    void stop()
    {
        if (!m_worker)
            return;

        m_uiTimer->stop();
        m_worker->deleteLater();
        m_watchDogThread->quit();
        const bool didquit = m_watchDogThread->wait(2000);
        qCDebug(uidelays) << "watch thread quit?" << didquit;
        delete m_watchDogThread;

        m_watchDogThread = nullptr;
        m_worker = nullptr;
    }

    void onUiBeat() { m_worker->reset(); }

private:
    QTimer *const m_uiTimer;
    QThread *m_watchDogThread = nullptr;
    UiWatchdogWorker *m_worker = nullptr;
    const UiWatchdogWorker::Options m_options;
};

#endif
