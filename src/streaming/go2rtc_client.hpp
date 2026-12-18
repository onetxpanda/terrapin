#ifndef _GO2RTC_CLIENT_H_
#define _GO2RTC_CLIENT_H_

#include <atomic>
#include <mutex>
#include <thread>

#include <QMap>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QQmlEngine>
#include <QQuickItem>
#include <QSettings>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

struct Go2RtcStreamMeta {
    QString name;
    QString groupKey;
    QString title;
    QString codec;
    int width = 0;
    int height = 0;
    bool probed = false;
    bool reachable = true;
    bool substreamHint = false;
};

class Go2RtcClient : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString host READ host WRITE setHost NOTIFY hostChanged)
    Q_PROPERTY(int apiPort READ apiPort WRITE setApiPort NOTIFY apiPortChanged)
    Q_PROPERTY(int rtspPort READ rtspPort WRITE setRtspPort NOTIFY rtspPortChanged)
    Q_PROPERTY(int minResolutionHeight READ minResolutionHeight WRITE setMinResolutionHeight NOTIFY minResolutionHeightChanged)
    Q_PROPERTY(int decodePolicy READ decodePolicy WRITE setDecodePolicy NOTIFY decodePolicyChanged)
    Q_PROPERTY(QString hwDecodeSummary READ hwDecodeSummary CONSTANT)
    Q_PROPERTY(bool online READ online NOTIFY onlineChanged)
    Q_PROPERTY(bool probing READ probing NOTIFY probingChanged)
    Q_PROPERTY(QStringList availableStreams READ availableStreams NOTIFY availableStreamsChanged)
    Q_PROPERTY(QVariantList filteredStreams READ filteredStreams NOTIFY filteredStreamsChanged)
    Q_PROPERTY(QVariantList cameraGroups READ cameraGroups NOTIFY cameraGroupsChanged)
    Q_PROPERTY(QStringList enabledStreams READ enabledStreams WRITE setEnabledStreams NOTIFY enabledStreamsChanged)
    Q_PROPERTY(QStringList activeStreams READ activeStreams NOTIFY activeStreamsChanged)
    Q_PROPERTY(int pipRevision READ pipRevision NOTIFY pipConfigsChanged)

public:
    explicit Go2RtcClient(QQuickItem *parent = nullptr);
    ~Go2RtcClient() override;

    static void declareQML() {
        qmlRegisterType<Go2RtcClient>("Go2RtcClient", 1, 0, "Go2RtcClient");
    }

    Q_INVOKABLE void run();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void forceRefresh();
    Q_INVOKABLE bool isStreamEnabled(const QString &name) const;
    Q_INVOKABLE void setStreamEnabled(const QString &name, bool enabled);
    Q_INVOKABLE void setCameraEnabled(const QString &groupKey, bool enabled);
    Q_INVOKABLE void selectCameraVariant(const QString &groupKey, const QString &streamName);
    Q_INVOKABLE void setCameraTitle(const QString &groupKey, const QString &title);
    Q_INVOKABLE QString groupKeyFor(const QString &streamName) const;
    Q_INVOKABLE QString rtspPipelineFor(const QString &name) const;
    Q_INVOKABLE QString displayNameFor(const QString &name) const;
    Q_INVOKABLE QString detailFor(const QString &name) const;
    Q_INVOKABLE QVariantMap streamInfo(const QString &name) const;
    Q_INVOKABLE QVariantList allStreamsInfo() const;
    Q_INVOKABLE QVariantMap pipConfigFor(const QString &cameraKey) const;
    Q_INVOKABLE void setPipConfig(const QString &cameraKey, const QVariantMap &cfg);
    Q_INVOKABLE QString pipSummary(const QString &cameraKey) const;

    QString host() const;
    void setHost(const QString &host);

    int apiPort() const;
    void setApiPort(int port);

    int rtspPort() const;
    void setRtspPort(int port);

    int minResolutionHeight() const;
    void setMinResolutionHeight(int height);

    int decodePolicy() const;
    void setDecodePolicy(int policy);
    QString hwDecodeSummary() const;

    bool online() const { return m_online; }
    bool probing() const { return m_probing; }
    QStringList availableStreams() const { return m_availableStreams; }
    QVariantList filteredStreams() const { return m_filteredStreams; }
    QVariantList cameraGroups() const { return m_cameraGroups; }
    QStringList enabledStreams() const { return m_enabledStreams; }
    void setEnabledStreams(const QStringList &streams);
    QStringList activeStreams() const { return m_activeStreams; }
    int pipRevision() const { return m_pipRevision; }

Q_SIGNALS:
    void hostChanged();
    void apiPortChanged();
    void rtspPortChanged();
    void minResolutionHeightChanged();
    void decodePolicyChanged();
    void onlineChanged();
    void probingChanged();
    void availableStreamsChanged();
    void filteredStreamsChanged();
    void cameraGroupsChanged();
    void enabledStreamsChanged();
    void activeStreamsChanged();
    void pipConfigsChanged();

private Q_SLOTS:
    void handleReply(QNetworkReply *reply);

private:
    Q_DISABLE_COPY(Go2RtcClient)

    void startProbeWorker(const QStringList &streamsToProbe, const QString &host, int rtspPort);
    void stopProbeWorker();
    void recomputeFilteredAndActive();
    bool canHardwareDecode(const Go2RtcStreamMeta &meta) const;
    bool passesDecodePolicy(const Go2RtcStreamMeta &meta) const;
    QVariantMap metaToVariant(const Go2RtcStreamMeta &meta) const;
    QString variantLabel(const Go2RtcStreamMeta &meta) const;
    void detectHwDecoders();
    void loadPreferredVariants();
    void savePreferredVariants();
    void loadPipConfigs();
    void savePipConfigs();
    void loadCustomTitles();
    void saveCustomTitles();
    void probeDirectUrlAsync(const QString &url);
    static QString extractGroupKey(const QString &streamName);
    static QString formatTitle(const QString &name);

    QSettings m_settings;
    QNetworkAccessManager m_manager;
    QTimer m_pollTimer;

    bool m_hwH264Available = false;
    bool m_hwH265Available = false;
    QString m_hwH264Element;
    QString m_hwH265Element;
    QString m_hwBackendTag;
    int m_hwH264MaxWidth = 1920;
    int m_hwH264MaxHeight = 1088;
    bool m_online = false;
    bool m_probing = false;
    QStringList m_availableStreams;
    QVariantList m_filteredStreams;
    QVariantList m_cameraGroups;
    QStringList m_enabledStreams;
    QStringList m_activeStreams;
    QMap<QString, Go2RtcStreamMeta> m_meta;
    QMap<QString, QString> m_preferredVariants;
    QMap<QString, QString> m_customTitles;
    QMap<QString, QVariantMap> m_pipConfigs;
    int m_pipRevision = 0;

    std::atomic<bool> m_probeCancel{false};
    std::atomic<uint64_t> m_probeGeneration{0};
    std::thread m_probeThread;
};

#endif
