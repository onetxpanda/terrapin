#include "go2rtc_client.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QNetworkRequest>
#include <QPointer>
#include <QRegularExpression>
#include <QUrl>

#include <gst/gst.h>

Q_DECLARE_LOGGING_CATEGORY(go2rtcclient)
Q_LOGGING_CATEGORY(go2rtcclient, "go2rtcclient")

static const char *Go2RtcHostKey = "go2rtc/host";
static const char *Go2RtcApiPortKey = "go2rtc/apiPort";
static const char *Go2RtcRtspPortKey = "go2rtc/rtspPort";
static const char *Go2RtcMinResKey = "go2rtc/minResolutionHeight";
static const char *Go2RtcDecodePolicyKey = "go2rtc/decodePolicy";
static const char *Go2RtcEnabledStreamsKey = "go2rtc/enabledStreams";
static const char *Go2RtcPreferredVariantsKey = "go2rtc/preferredVariants";
static const char *Go2RtcCustomTitlesKey = "go2rtc/customTitles";
static const char *Go2RtcPipConfigsKey = "go2rtc/pipConfigs";

namespace {

class BitReader {
public:
    BitReader(const uint8_t *data, size_t size)
        : m_data(data), m_sizeBits(size * 8) {}

    bool ok() const { return !m_error; }

    uint32_t readBits(int n) {
        if (n <= 0 || n > 32 || m_pos + static_cast<size_t>(n) > m_sizeBits) {
            m_error = true;
            return 0;
        }
        uint32_t val = 0;
        for (int i = 0; i < n; ++i) {
            size_t byteIdx = m_pos >> 3;
            int bitIdx = 7 - static_cast<int>(m_pos & 7);
            val = (val << 1) | ((m_data[byteIdx] >> bitIdx) & 1U);
            ++m_pos;
        }
        return val;
    }

    void skipBits(size_t n) {
        if (m_pos + n > m_sizeBits) {
            m_error = true;
            m_pos = m_sizeBits;
            return;
        }
        m_pos += n;
    }

    uint32_t readUE() {
        int zeros = 0;
        while (m_pos < m_sizeBits && readBits(1) == 0) {
            ++zeros;
            if (zeros > 31) {
                m_error = true;
                return 0;
            }
        }
        if (m_error) {
            return 0;
        }
        uint32_t base = (1U << zeros) - 1U;
        if (zeros == 0) {
            return base;
        }
        return base + readBits(zeros);
    }

    int32_t readSE() {
        uint32_t v = readUE();
        if (v & 1U) {
            return static_cast<int32_t>((v + 1U) >> 1);
        }
        return -static_cast<int32_t>(v >> 1);
    }

private:
    const uint8_t *m_data;
    size_t m_sizeBits;
    size_t m_pos = 0;
    bool m_error = false;
};

std::vector<uint8_t> decodeRbspFromBase64(const QByteArray &b64) {
    QByteArray raw = QByteArray::fromBase64(b64);
    std::vector<uint8_t> rbsp;
    rbsp.reserve(static_cast<size_t>(raw.size()));
    const int n = raw.size();
    for (int i = 0; i < n; ++i) {
        if (i + 2 < n &&
            static_cast<uint8_t>(raw[i]) == 0x00 &&
            static_cast<uint8_t>(raw[i + 1]) == 0x00 &&
            static_cast<uint8_t>(raw[i + 2]) == 0x03) {
            rbsp.push_back(0x00);
            rbsp.push_back(0x00);
            i += 2;
        } else {
            rbsp.push_back(static_cast<uint8_t>(raw[i]));
        }
    }
    return rbsp;
}

bool parseH264Sps(const QByteArray &b64, int &width, int &height) {
    std::vector<uint8_t> rbsp = decodeRbspFromBase64(b64);
    if (rbsp.size() < 5) {
        return false;
    }

    BitReader br(rbsp.data() + 1, rbsp.size() - 1);
    uint32_t profileIdc = br.readBits(8);
    br.skipBits(16);
    br.readUE();

    if (profileIdc == 100 || profileIdc == 110 || profileIdc == 122 || profileIdc == 244 ||
        profileIdc == 44 || profileIdc == 83 || profileIdc == 86 || profileIdc == 118 ||
        profileIdc == 128 || profileIdc == 138 || profileIdc == 139 || profileIdc == 134 || profileIdc == 135) {
        uint32_t chroma = br.readUE();
        if (chroma == 3) {
            br.skipBits(1);
        }
        br.readUE();
        br.readUE();
        br.skipBits(1);
        uint32_t scalingPresent = br.readBits(1);
        if (scalingPresent) {
            int count = (chroma != 3) ? 8 : 12;
            for (int i = 0; i < count; ++i) {
                if (br.readBits(1)) {
                    int size = (i < 6) ? 16 : 64;
                    int lastScale = 8;
                    int nextScale = 8;
                    for (int j = 0; j < size; ++j) {
                        if (nextScale != 0) {
                            int delta = br.readSE();
                            nextScale = (lastScale + delta + 256) % 256;
                        }
                        lastScale = (nextScale == 0) ? lastScale : nextScale;
                    }
                }
            }
        }
    }

    br.readUE();
    uint32_t pocType = br.readUE();
    if (pocType == 0) {
        br.readUE();
    } else if (pocType == 1) {
        br.skipBits(1);
        br.readSE();
        br.readSE();
        uint32_t numRef = br.readUE();
        for (uint32_t i = 0; i < numRef && br.ok(); ++i) {
            br.readSE();
        }
    }

    br.readUE();
    br.skipBits(1);
    uint32_t picWidthMbs = br.readUE();
    uint32_t picHeightMapUnits = br.readUE();
    uint32_t frameMbsOnly = br.readBits(1);
    if (!frameMbsOnly) {
        br.skipBits(1);
    }
    br.skipBits(1);

    uint32_t cropLeft = 0, cropRight = 0, cropTop = 0, cropBottom = 0;
    if (br.readBits(1)) {
        cropLeft = br.readUE();
        cropRight = br.readUE();
        cropTop = br.readUE();
        cropBottom = br.readUE();
    }

    if (!br.ok()) {
        return false;
    }

    int w = static_cast<int>((picWidthMbs + 1) * 16) - static_cast<int>((cropLeft + cropRight) * 2);
    int h = static_cast<int>((2 - frameMbsOnly) * (picHeightMapUnits + 1) * 16) -
            static_cast<int>((cropTop + cropBottom) * 2 * (2 - frameMbsOnly));

    if (w <= 0 || h <= 0 || w > 16384 || h > 16384) {
        return false;
    }

    width = w;
    height = h;
    return true;
}

bool parseH265Sps(const QByteArray &b64, int &width, int &height) {
    std::vector<uint8_t> rbsp = decodeRbspFromBase64(b64);
    if (rbsp.size() < 16) {
        return false;
    }

    BitReader br(rbsp.data() + 2, rbsp.size() - 2);
    br.skipBits(4);
    uint32_t maxSubLayers = br.readBits(3);
    br.skipBits(1);
    br.skipBits(96);

    std::vector<uint32_t> subProfile(maxSubLayers, 0);
    std::vector<uint32_t> subLevel(maxSubLayers, 0);
    for (uint32_t i = 0; i < maxSubLayers; ++i) {
        subProfile[i] = br.readBits(1);
        subLevel[i] = br.readBits(1);
    }
    if (maxSubLayers > 0) {
        br.skipBits(2 * (8 - maxSubLayers));
    }
    for (uint32_t i = 0; i < maxSubLayers; ++i) {
        if (subProfile[i]) {
            br.skipBits(88);
        }
        if (subLevel[i]) {
            br.skipBits(8);
        }
    }

    br.readUE();
    uint32_t chroma = br.readUE();
    if (chroma == 3) {
        br.skipBits(1);
    }
    uint32_t w = br.readUE();
    uint32_t h = br.readUE();
    if (br.readBits(1)) {
        uint32_t cl = br.readUE();
        uint32_t cr = br.readUE();
        uint32_t ct = br.readUE();
        uint32_t cb = br.readUE();
        uint32_t subX = (chroma == 1 || chroma == 2) ? 2 : 1;
        uint32_t subY = (chroma == 1) ? 2 : 1;
        w -= subX * (cl + cr);
        h -= subY * (ct + cb);
    }

    if (!br.ok() || w == 0 || h == 0 || w > 16384 || h > 16384) {
        return false;
    }

    width = static_cast<int>(w);
    height = static_cast<int>(h);
    return true;
}

void parseSdpVideoInfo(const QString &sdp, QString &codec, int &width, int &height) {
    bool inVideo = false;
    static const QRegularExpression rtpmapRe(QStringLiteral(R"(a=rtpmap:\d+\s+([A-Za-z0-9_-]+)/)"));
    static const QRegularExpression h264SpsRe(QStringLiteral(R"(sprop-parameter-sets=([^;,\r\n]+))"));
    static const QRegularExpression h265SpsRe(QStringLiteral(R"(sprop-sps=([^;,\r\n]+))"));

    const QStringList lines = sdp.split(QRegularExpression(QStringLiteral("[\r\n]+")), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        if (line.startsWith(QStringLiteral("m="))) {
            inVideo = line.startsWith(QStringLiteral("m=video"));
            continue;
        }
        if (!inVideo) {
            continue;
        }
        QRegularExpressionMatch rm = rtpmapRe.match(line);
        if (rm.hasMatch() && codec.isEmpty()) {
            codec = rm.captured(1).toUpper();
        }
        QRegularExpressionMatch m4 = h264SpsRe.match(line);
        if (m4.hasMatch() && width == 0) {
            parseH264Sps(m4.captured(1).toLatin1(), width, height);
        }
        QRegularExpressionMatch m5 = h265SpsRe.match(line);
        if (m5.hasMatch() && width == 0) {
            parseH265Sps(m5.captured(1).toLatin1(), width, height);
        }
    }
}

bool probeRtspDescribe(const QString &host, int port, const QString &stream,
                       QString &codec, int &width, int &height) {
    struct addrinfo hints {};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    struct addrinfo *res = nullptr;
    QByteArray hostUtf8 = host.toUtf8();
    QByteArray portStr = QByteArray::number(port);
    if (getaddrinfo(hostUtf8.constData(), portStr.constData(), &hints, &res) != 0 || !res) {
        return false;
    }

    int fd = -1;
    for (struct addrinfo *p = res; p != nullptr; p = p->ai_next) {
        fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (fd < 0) {
            continue;
        }
        struct timeval tv {};
        tv.tv_sec = 2;
        tv.tv_usec = 500000;
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

        if (connect(fd, p->ai_addr, p->ai_addrlen) == 0) {
            break;
        }
        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);

    if (fd < 0) {
        return false;
    }

    QByteArray req = QString(
        "DESCRIBE rtsp://%1:%2/%3 RTSP/1.0\r\n"
        "CSeq: 1\r\n"
        "Accept: application/sdp\r\n\r\n"
    ).arg(host).arg(port).arg(stream).toUtf8();

    ssize_t sent = send(fd, req.constData(), static_cast<size_t>(req.size()), MSG_NOSIGNAL);
    if (sent != req.size()) {
        close(fd);
        return false;
    }

    QByteArray resp;
    char buf[4096];
    int headerEnd = -1;
    int contentLength = -1;

    while (resp.size() < 65536) {
        ssize_t n = recv(fd, buf, sizeof(buf), 0);
        if (n <= 0) {
            break;
        }
        resp.append(buf, static_cast<int>(n));
        if (headerEnd < 0) {
            headerEnd = resp.indexOf("\r\n\r\n");
            if (headerEnd >= 0) {
                QByteArray headers = resp.left(headerEnd);
                const QList<QByteArray> headerLines = headers.split('\n');
                if (headerLines.isEmpty() || !headerLines.first().contains(" 200 ")) {
                    close(fd);
                    return false;
                }
                for (const QByteArray &hl : headerLines) {
                    if (hl.toLower().startsWith("content-length:")) {
                        contentLength = hl.mid(15).trimmed().toInt();
                    }
                }
            }
        }
        if (headerEnd >= 0 && contentLength >= 0) {
            if (resp.size() >= headerEnd + 4 + contentLength) {
                break;
            }
        }
    }

    close(fd);

    if (headerEnd < 0) {
        return false;
    }

    QString sdp = QString::fromUtf8(resp.mid(headerEnd + 4));
    parseSdpVideoInfo(sdp, codec, width, height);
    return !codec.isEmpty() || (width > 0 && height > 0);
}

}

Go2RtcClient::Go2RtcClient(QQuickItem *parent)
    : QQuickItem{parent}
{
    detectHwDecoders();
    loadPreferredVariants();
    loadCustomTitles();
    loadPipConfigs();

    if (m_settings.contains(Go2RtcEnabledStreamsKey)) {
        m_enabledStreams = m_settings.value(Go2RtcEnabledStreamsKey).toStringList();
    } else {
        m_enabledStreams = QStringList{ QStringLiteral("tortoise_camera") };
        m_settings.setValue(Go2RtcEnabledStreamsKey, m_enabledStreams);
    }

    QObject::connect(&m_manager, &QNetworkAccessManager::finished, this, &Go2RtcClient::handleReply);
    QObject::connect(&m_pollTimer, &QTimer::timeout, this, &Go2RtcClient::refresh);

    recomputeFilteredAndActive();
}

Go2RtcClient::~Go2RtcClient() {
    m_pollTimer.stop();
    stopProbeWorker();
}

void Go2RtcClient::detectHwDecoders() {
    auto findFirst = [](std::initializer_list<const char *> names) -> QString {
        for (const char *name : names) {
            GstElementFactory *f = gst_element_factory_find(name);
            if (f) {
                gst_object_unref(f);
                return QString::fromLatin1(name);
            }
        }
        return QString();
    };

    m_hwH264Element = findFirst({"vah264dec", "nvh264dec", "v4l2h264dec"});
    m_hwH265Element = findFirst({"vah265dec", "nvh265dec", "v4l2slh265dec"});
    m_hwH264Available = !m_hwH264Element.isEmpty();
    m_hwH265Available = !m_hwH265Element.isEmpty();

    if (m_hwH264Element == QStringLiteral("vah264dec") || m_hwH264Element == QStringLiteral("nvh264dec")) {
        m_hwH264MaxWidth = 4096;
        m_hwH264MaxHeight = 2160;
        m_hwBackendTag = (m_hwH264Element == QStringLiteral("vah264dec")) ? QStringLiteral("VA") : QStringLiteral("NV");
    } else {
        m_hwH264MaxWidth = 1920;
        m_hwH264MaxHeight = 1088;
        m_hwBackendTag = QString();
    }
}

QString Go2RtcClient::hwDecodeSummary() const {
    QStringList caps;
    if (m_hwH264Available) {
        QString limit = (m_hwH264MaxWidth >= 3840) ? QStringLiteral("\u22644K") : QStringLiteral("\u22641080p");
        caps.append(m_hwBackendTag.isEmpty()
            ? QStringLiteral("H264 ") + limit
            : QStringLiteral("H264 %1 (%2)").arg(limit, m_hwBackendTag));
    }
    if (m_hwH265Available) {
        caps.append(m_hwBackendTag.isEmpty()
            ? QStringLiteral("H265 \u22644K")
            : QStringLiteral("H265 \u22644K (%1)").arg(m_hwBackendTag));
    }
    if (caps.isEmpty()) {
        return QStringLiteral("Software decode only");
    }
    return QStringLiteral("HW decode: ") + caps.join(QStringLiteral(" \u00B7 "));
}

bool Go2RtcClient::canHardwareDecode(const Go2RtcStreamMeta &m) const {
    if (m.width <= 0 || m.height <= 0) {
        return false;
    }
    const QString c = m.codec.toUpper();
    const int64_t pixels = static_cast<int64_t>(m.width) * m.height;
    if (c == QStringLiteral("H264")) {
        int64_t maxPx = static_cast<int64_t>(m_hwH264MaxWidth) * m_hwH264MaxHeight;
        return m_hwH264Available && m.width <= m_hwH264MaxWidth && m.height <= m_hwH264MaxWidth && pixels <= maxPx;
    }
    if (c == QStringLiteral("H265") || c == QStringLiteral("HEVC")) {
        return m_hwH265Available && m.width <= 4096 && m.height <= 4096 && pixels <= 4096LL * 2160LL;
    }
    return false;
}

bool Go2RtcClient::passesDecodePolicy(const Go2RtcStreamMeta &m) const {
    if (canHardwareDecode(m)) {
        return true;
    }
    const int policy = decodePolicy();
    if (policy == 0) {
        return false;
    }
    if (policy == 1) {
        int shortEdge = std::min(m.width, m.height);
        int longEdge = std::max(m.width, m.height);
        return shortEdge <= 1520 && longEdge <= 2700;
    }
    return true;
}

int Go2RtcClient::decodePolicy() const {
    return m_settings.value(Go2RtcDecodePolicyKey, 1).toInt();
}

void Go2RtcClient::setDecodePolicy(int policy) {
    if (decodePolicy() == policy) {
        return;
    }
    m_settings.setValue(Go2RtcDecodePolicyKey, policy);
    Q_EMIT decodePolicyChanged();
    recomputeFilteredAndActive();
}

void Go2RtcClient::stopProbeWorker() {
    m_probeCancel.store(true);
    if (m_probeThread.joinable()) {
        m_probeThread.join();
    }
}

void Go2RtcClient::loadPreferredVariants() {
    m_preferredVariants.clear();
    QByteArray raw = m_settings.value(Go2RtcPreferredVariantsKey).toByteArray();
    if (raw.isEmpty()) {
        return;
    }
    QJsonDocument doc = QJsonDocument::fromJson(raw);
    if (!doc.isObject()) {
        return;
    }
    const QJsonObject obj = doc.object();
    for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
        m_preferredVariants.insert(it.key(), it.value().toString());
    }
}

void Go2RtcClient::savePreferredVariants() {
    QJsonObject obj;
    for (auto it = m_preferredVariants.constBegin(); it != m_preferredVariants.constEnd(); ++it) {
        obj.insert(it.key(), it.value());
    }
    m_settings.setValue(Go2RtcPreferredVariantsKey, QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

void Go2RtcClient::loadCustomTitles() {
    m_customTitles.clear();
    QByteArray raw = m_settings.value(Go2RtcCustomTitlesKey).toByteArray();
    if (raw.isEmpty()) {
        return;
    }
    QJsonDocument doc = QJsonDocument::fromJson(raw);
    if (!doc.isObject()) {
        return;
    }
    const QJsonObject obj = doc.object();
    for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
        QString val = it.value().toString().trimmed();
        if (!val.isEmpty()) {
            m_customTitles.insert(it.key(), val);
        }
    }
}

void Go2RtcClient::saveCustomTitles() {
    QJsonObject obj;
    for (auto it = m_customTitles.constBegin(); it != m_customTitles.constEnd(); ++it) {
        obj.insert(it.key(), it.value());
    }
    m_settings.setValue(Go2RtcCustomTitlesKey, QJsonDocument(obj).toJson(QJsonDocument::Compact));
    m_settings.sync();
}

void Go2RtcClient::setCameraTitle(const QString &groupKey, const QString &title) {
    if (groupKey.isEmpty()) {
        return;
    }
    QString trimmed = title.trimmed();
    if (trimmed.isEmpty()) {
        m_customTitles.remove(groupKey);
    } else {
        m_customTitles.insert(groupKey, trimmed);
    }
    saveCustomTitles();
    recomputeFilteredAndActive();
}

void Go2RtcClient::loadPipConfigs() {
    m_pipConfigs.clear();
    QByteArray raw = m_settings.value(Go2RtcPipConfigsKey).toByteArray();
    if (raw.isEmpty()) {
        return;
    }
    QJsonDocument doc = QJsonDocument::fromJson(raw);
    if (!doc.isObject()) {
        return;
    }
    const QJsonObject obj = doc.object();
    bool migrated = false;
    for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
        if (it.value().isObject()) {
            QVariantMap cfg = it.value().toObject().toVariantMap();
            const QString src = cfg.value(QStringLiteral("sourceStream")).toString().trimmed();
            if (src.startsWith(QStringLiteral("rtsp://192.168.1.204"), Qt::CaseInsensitive)) {
                qInfo(go2rtcclient) << "Migrating PiP source for" << it.key()
                                    << "from direct ESP32-P4 URL" << src << "to go2rtc stream thermal_camera";
                cfg.insert(QStringLiteral("sourceStream"), QStringLiteral("thermal_camera"));
                migrated = true;
            }
            m_pipConfigs.insert(it.key(), cfg);
        }
    }
    if (migrated) {
        savePipConfigs();
    }
}

void Go2RtcClient::probeDirectUrlAsync(const QString &urlStr) {
    QUrl u(urlStr);
    if (!u.isValid() || u.host().isEmpty()) {
        return;
    }
    const QString h = u.host();
    const int p = u.port(554);
    QString path = u.path();
    while (path.startsWith('/')) {
        path.remove(0, 1);
    }
    QPointer<Go2RtcClient> self(this);
    std::thread([self, urlStr, h, p, path]() {
        QString codec;
        int w = 0;
        int ht = 0;
        bool ok = probeRtspDescribe(h, p, path, codec, w, ht);
        if (!self) {
            return;
        }
        QMetaObject::invokeMethod(self, [self, urlStr, codec, w, ht, ok]() {
            if (!self) {
                return;
            }
            Go2RtcStreamMeta meta = self->m_meta.value(urlStr);
            meta.name = urlStr;
            meta.groupKey = urlStr;
            meta.title = urlStr;
            meta.probed = true;
            meta.reachable = ok;
            if (!codec.isEmpty()) meta.codec = codec;
            if (w > 0 && ht > 0) {
                meta.width = w;
                meta.height = ht;
            }
            self->m_meta.insert(urlStr, meta);
            ++self->m_pipRevision;
            Q_EMIT self->pipConfigsChanged();
            Q_EMIT self->filteredStreamsChanged();
        }, Qt::QueuedConnection);
    }).detach();
}

void Go2RtcClient::savePipConfigs() {
    QJsonObject root;
    for (auto it = m_pipConfigs.constBegin(); it != m_pipConfigs.constEnd(); ++it) {
        root.insert(it.key(), QJsonObject::fromVariantMap(it.value()));
    }
    m_settings.setValue(Go2RtcPipConfigsKey, QJsonDocument(root).toJson(QJsonDocument::Compact));
    m_settings.sync();
}

QVariantList Go2RtcClient::allStreamsInfo() const {
    QVariantList list;
    for (const QString &name : m_availableStreams) {
        list.append(streamInfo(name));
    }
    return list;
}

static bool isValidPipCorner(const QString &c) {
    return c == QStringLiteral("top-left") || c == QStringLiteral("top-center") || c == QStringLiteral("top-right") ||
           c == QStringLiteral("mid-left") || c == QStringLiteral("mid-right") ||
           c == QStringLiteral("bottom-left") || c == QStringLiteral("bottom-center") || c == QStringLiteral("bottom-right");
}

QVariantMap Go2RtcClient::pipConfigFor(const QString &cameraKey) const {
    QVariantMap cfg;
    cfg.insert(QStringLiteral("enabled"), false);
    cfg.insert(QStringLiteral("sourceStream"), QString());
    cfg.insert(QStringLiteral("corner"), QStringLiteral("top-right"));
    cfg.insert(QStringLiteral("sizePercent"), 24);
    cfg.insert(QStringLiteral("label"), QString());
    cfg.insert(QStringLiteral("avoidTortoise"), false);

    auto it = m_pipConfigs.constFind(cameraKey);
    if (it != m_pipConfigs.constEnd()) {
        const QVariantMap &saved = it.value();
        cfg.insert(QStringLiteral("enabled"), saved.value(QStringLiteral("enabled"), false).toBool());
        cfg.insert(QStringLiteral("sourceStream"), saved.value(QStringLiteral("sourceStream"), QString()).toString());
        QString corner = saved.value(QStringLiteral("corner"), QStringLiteral("top-right")).toString();
        if (!isValidPipCorner(corner)) {
            corner = QStringLiteral("top-right");
        }
        cfg.insert(QStringLiteral("corner"), corner);
        int sz = saved.value(QStringLiteral("sizePercent"), 24).toInt();
        if (sz < 12) sz = 12;
        if (sz > 60) sz = 60;
        cfg.insert(QStringLiteral("sizePercent"), sz);
        cfg.insert(QStringLiteral("label"), saved.value(QStringLiteral("label"), QString()).toString().trimmed());
        cfg.insert(QStringLiteral("avoidTortoise"), saved.value(QStringLiteral("avoidTortoise"), false).toBool());
    }
    cfg.insert(QStringLiteral("summary"), pipSummary(cameraKey));
    return cfg;
}

void Go2RtcClient::setPipConfig(const QString &cameraKey, const QVariantMap &cfg) {
    if (cameraKey.isEmpty()) {
        return;
    }
    QVariantMap cur = pipConfigFor(cameraKey);
    cur.remove(QStringLiteral("summary"));

    if (cfg.contains(QStringLiteral("enabled"))) {
        cur.insert(QStringLiteral("enabled"), cfg.value(QStringLiteral("enabled")).toBool());
    }
    if (cfg.contains(QStringLiteral("sourceStream"))) {
        cur.insert(QStringLiteral("sourceStream"), cfg.value(QStringLiteral("sourceStream")).toString().trimmed());
    }
    if (cfg.contains(QStringLiteral("corner"))) {
        QString corner = cfg.value(QStringLiteral("corner")).toString().trimmed();
        if (isValidPipCorner(corner)) {
            cur.insert(QStringLiteral("corner"), corner);
        }
    }
    if (cfg.contains(QStringLiteral("sizePercent"))) {
        int sz = cfg.value(QStringLiteral("sizePercent")).toInt();
        if (sz < 12) sz = 12;
        if (sz > 60) sz = 60;
        cur.insert(QStringLiteral("sizePercent"), sz);
    }
    if (cfg.contains(QStringLiteral("label"))) {
        cur.insert(QStringLiteral("label"), cfg.value(QStringLiteral("label")).toString().trimmed());
    }
    if (cfg.contains(QStringLiteral("avoidTortoise"))) {
        cur.insert(QStringLiteral("avoidTortoise"), cfg.value(QStringLiteral("avoidTortoise")).toBool());
    }

    m_pipConfigs.insert(cameraKey, cur);
    savePipConfigs();
    ++m_pipRevision;
    Q_EMIT pipConfigsChanged();
}

QString Go2RtcClient::pipSummary(const QString &cameraKey) const {
    auto it = m_pipConfigs.constFind(cameraKey);
    if (it == m_pipConfigs.constEnd()) {
        return QStringLiteral("Off");
    }
    const QVariantMap &saved = it.value();
    const bool enabled = saved.value(QStringLiteral("enabled"), false).toBool();
    const QString src = saved.value(QStringLiteral("sourceStream"), QString()).toString().trimmed();
    if (!enabled || src.isEmpty()) {
        return QStringLiteral("Off");
    }
    const QString lbl = saved.value(QStringLiteral("label"), QString()).toString().trimmed();
    QString title = lbl;
    if (title.isEmpty()) {
        if (src.startsWith(QStringLiteral("rtsp://"), Qt::CaseInsensitive) ||
            src.startsWith(QStringLiteral("rtsps://"), Qt::CaseInsensitive)) {
            QUrl u(src);
            title = u.host() + u.path();
        } else {
            title = displayNameFor(src);
        }
    }
    QString corner = saved.value(QStringLiteral("corner"), QStringLiteral("top-right")).toString();
    if (corner == QStringLiteral("top-left")) corner = QStringLiteral("Top-Left");
    else if (corner == QStringLiteral("top-center")) corner = QStringLiteral("Top-Center");
    else if (corner == QStringLiteral("top-right")) corner = QStringLiteral("Top-Right");
    else if (corner == QStringLiteral("mid-left")) corner = QStringLiteral("Mid-Left");
    else if (corner == QStringLiteral("mid-right")) corner = QStringLiteral("Mid-Right");
    else if (corner == QStringLiteral("bottom-left")) corner = QStringLiteral("Bottom-Left");
    else if (corner == QStringLiteral("bottom-center")) corner = QStringLiteral("Bottom-Center");
    else if (corner == QStringLiteral("bottom-right")) corner = QStringLiteral("Bottom-Right");
    const int sz = saved.value(QStringLiteral("sizePercent"), 24).toInt();
    const bool avoid = saved.value(QStringLiteral("avoidTortoise"), false).toBool();
    QString out = QStringLiteral("%1 \u00B7 %2 (%3%)").arg(title, corner).arg(sz);
    if (avoid) {
        out += QStringLiteral(" \u00B7 Auto-avoid");
    }
    return out;
}

QString Go2RtcClient::extractGroupKey(const QString &streamName) {
    static const QRegularExpression suffixRe(
        QStringLiteral(R"([_-](sub|main|ext|hd|sd|low|med|high|hi|lo|stream\d+|\d{3,4}p?|4k|2k|uhd|fhd)$)"),
        QRegularExpression::CaseInsensitiveOption
    );

    QString key = streamName.trimmed();
    while (true) {
        QString next = key;
        next.remove(suffixRe);
        if (next.isEmpty() || next == key) {
            break;
        }
        key = next;
    }
    return key;
}

QString Go2RtcClient::groupKeyFor(const QString &streamName) const {
    auto it = m_meta.constFind(streamName);
    if (it != m_meta.constEnd() && !it->groupKey.isEmpty()) {
        return it->groupKey;
    }
    return extractGroupKey(streamName);
}

void Go2RtcClient::run() {
    refresh();
    m_pollTimer.setSingleShot(false);
    m_pollTimer.start(60000);
}

void Go2RtcClient::refresh() {
    QString h = host().trimmed();
    if (h.isEmpty()) {
        return;
    }

    QUrl url;
    url.setScheme(QStringLiteral("http"));
    url.setHost(h);
    url.setPort(apiPort());
    url.setPath(QStringLiteral("/api/streams"));

    QNetworkRequest req(url);
    req.setTransferTimeout(5000);
    m_manager.get(req);
}

void Go2RtcClient::forceRefresh() {
    stopProbeWorker();
    m_meta.clear();
    refresh();
}

QString Go2RtcClient::host() const {
    return m_settings.value(Go2RtcHostKey, QStringLiteral("192.168.1.12")).toString();
}

void Go2RtcClient::setHost(const QString &host) {
    if (this->host() == host) {
        return;
    }
    m_settings.setValue(Go2RtcHostKey, host);
    Q_EMIT hostChanged();
    forceRefresh();
}

int Go2RtcClient::apiPort() const {
    return m_settings.value(Go2RtcApiPortKey, 1984).toInt();
}

void Go2RtcClient::setApiPort(int port) {
    if (apiPort() == port) {
        return;
    }
    m_settings.setValue(Go2RtcApiPortKey, port);
    Q_EMIT apiPortChanged();
    forceRefresh();
}

int Go2RtcClient::rtspPort() const {
    return m_settings.value(Go2RtcRtspPortKey, 8554).toInt();
}

void Go2RtcClient::setRtspPort(int port) {
    if (rtspPort() == port) {
        return;
    }
    m_settings.setValue(Go2RtcRtspPortKey, port);
    Q_EMIT rtspPortChanged();
    forceRefresh();
}

int Go2RtcClient::minResolutionHeight() const {
    return m_settings.value(Go2RtcMinResKey, 720).toInt();
}

void Go2RtcClient::setMinResolutionHeight(int height) {
    if (minResolutionHeight() == height) {
        return;
    }
    m_settings.setValue(Go2RtcMinResKey, height);
    Q_EMIT minResolutionHeightChanged();
    recomputeFilteredAndActive();
}

bool Go2RtcClient::isStreamEnabled(const QString &name) const {
    return m_enabledStreams.contains(name);
}

void Go2RtcClient::setStreamEnabled(const QString &name, bool enabled) {
    QStringList updated = m_enabledStreams;
    if (enabled) {
        if (!updated.contains(name)) {
            updated.append(name);
        }
    } else {
        updated.removeAll(name);
    }
    setEnabledStreams(updated);
}

void Go2RtcClient::setCameraEnabled(const QString &groupKey, bool enabled) {
    if (groupKey.isEmpty()) {
        return;
    }

    QStringList updated;
    int existingPos = -1;
    for (int i = 0; i < m_enabledStreams.size(); ++i) {
        if (groupKeyFor(m_enabledStreams[i]) == groupKey) {
            if (existingPos < 0) {
                existingPos = updated.size();
            }
        } else {
            updated.append(m_enabledStreams[i]);
        }
    }

    if (enabled) {
        QString target;
        for (const QVariant &gv : m_cameraGroups) {
            QVariantMap gm = gv.toMap();
            if (gm.value(QStringLiteral("groupKey")).toString() == groupKey) {
                target = gm.value(QStringLiteral("selectedStream")).toString();
                break;
            }
        }
        if (target.isEmpty()) {
            target = m_preferredVariants.value(groupKey);
        }
        if (target.isEmpty()) {
            for (const QString &s : m_availableStreams) {
                if (groupKeyFor(s) == groupKey) {
                    target = s;
                    break;
                }
            }
        }
        if (!target.isEmpty()) {
            if (existingPos >= 0 && existingPos <= updated.size()) {
                updated.insert(existingPos, target);
            } else {
                updated.append(target);
            }
        }
    }

    setEnabledStreams(updated);
}

void Go2RtcClient::selectCameraVariant(const QString &groupKey, const QString &streamName) {
    if (groupKey.isEmpty() || streamName.isEmpty()) {
        return;
    }

    m_preferredVariants.insert(groupKey, streamName);
    savePreferredVariants();

    bool wasEnabled = false;
    QStringList updated;
    for (const QString &s : m_enabledStreams) {
        if (groupKeyFor(s) == groupKey) {
            if (!wasEnabled) {
                updated.append(streamName);
                wasEnabled = true;
            }
        } else {
            updated.append(s);
        }
    }

    if (wasEnabled && updated != m_enabledStreams) {
        setEnabledStreams(updated);
    } else {
        recomputeFilteredAndActive();
    }
}

void Go2RtcClient::setEnabledStreams(const QStringList &streams) {
    if (m_enabledStreams == streams) {
        return;
    }
    m_enabledStreams = streams;
    m_settings.setValue(Go2RtcEnabledStreamsKey, m_enabledStreams);
    Q_EMIT enabledStreamsChanged();
    recomputeFilteredAndActive();
}

QString Go2RtcClient::formatTitle(const QString &name) {
    QStringList parts = name.split('_', Qt::SkipEmptyParts);
    for (QString &p : parts) {
        if (!p.isEmpty()) {
            p[0] = p[0].toUpper();
        }
    }
    return parts.join(' ');
}

QString Go2RtcClient::displayNameFor(const QString &name) const {
    const QString gKey = groupKeyFor(name);
    auto it = m_customTitles.constFind(gKey);
    if (it != m_customTitles.constEnd() && !it.value().isEmpty()) {
        return it.value();
    }
    return formatTitle(gKey);
}

QString Go2RtcClient::detailFor(const QString &name) const {
    auto it = m_meta.constFind(name);
    if (it == m_meta.constEnd()) {
        return name;
    }
    return variantLabel(it.value());
}

QString Go2RtcClient::variantLabel(const Go2RtcStreamMeta &m) const {
    if (!m.probed) {
        return QStringLiteral("Probing...");
    }
    if (!m.reachable) {
        return QStringLiteral("Offline");
    }
    QStringList tags;
    if (m.width > 0 && m.height > 0) {
        tags.append(QStringLiteral("%1\u00D7%2").arg(m.width).arg(m.height));
    }
    if (!m.codec.isEmpty()) {
        if (canHardwareDecode(m)) {
            tags.append(m.codec + QStringLiteral(" HW"));
        } else {
            tags.append(m.codec + QStringLiteral(" SW"));
        }
    }
    int shortEdge = std::min(m.width, m.height);
    bool isSub = m.substreamHint || (shortEdge > 0 && shortEdge < 720);
    if (isSub) {
        tags.append(QStringLiteral("Sub"));
    }
    return tags.isEmpty() ? m.name : tags.join(QStringLiteral(" \u00B7 "));
}

QVariantMap Go2RtcClient::metaToVariant(const Go2RtcStreamMeta &meta) const {
    int shortEdge = std::min(meta.width, meta.height);
    bool isSub = meta.substreamHint || (shortEdge > 0 && shortEdge < 720);

    QVariantMap map;
    map.insert(QStringLiteral("name"), meta.name);
    map.insert(QStringLiteral("groupKey"), meta.groupKey);
    const QString customTitle = m_customTitles.value(meta.groupKey);
    map.insert(QStringLiteral("title"), customTitle.isEmpty() ? meta.title : customTitle);
    map.insert(QStringLiteral("codec"), meta.codec);
    map.insert(QStringLiteral("width"), meta.width);
    map.insert(QStringLiteral("height"), meta.height);
    map.insert(QStringLiteral("resolution"), (meta.width > 0 && meta.height > 0)
        ? QStringLiteral("%1\u00D7%2").arg(meta.width).arg(meta.height)
        : QString());
    map.insert(QStringLiteral("detail"), variantLabel(meta));
    map.insert(QStringLiteral("probed"), meta.probed);
    map.insert(QStringLiteral("reachable"), meta.reachable);
    map.insert(QStringLiteral("hwDecode"), canHardwareDecode(meta));
    map.insert(QStringLiteral("substream"), isSub);
    map.insert(QStringLiteral("enabled"), m_enabledStreams.contains(meta.name));
    return map;
}

QVariantMap Go2RtcClient::streamInfo(const QString &name) const {
    auto it = m_meta.constFind(name);
    if (it != m_meta.constEnd()) {
        return metaToVariant(it.value());
    }
    Go2RtcStreamMeta fallback;
    fallback.name = name;
    fallback.groupKey = extractGroupKey(name);
    fallback.title = formatTitle(fallback.groupKey);
    return metaToVariant(fallback);
}

QString Go2RtcClient::rtspPipelineFor(const QString &name) const {
    Go2RtcStreamMeta meta;
    auto it = m_meta.constFind(name);
    if (it != m_meta.constEnd()) {
        meta = it.value();
    }
    const bool isDirectUrl = name.startsWith(QStringLiteral("rtsp://"), Qt::CaseInsensitive) ||
                             name.startsWith(QStringLiteral("rtsps://"), Qt::CaseInsensitive);
    const QString location = isDirectUrl
        ? name
        : QStringLiteral("rtsp://%1:%2/%3").arg(host()).arg(rtspPort()).arg(name);

    const QString codec = meta.codec.toUpper();
    const bool smallStream = (meta.width > 0 && meta.width <= 800) ||
                             name.contains(QStringLiteral("thermal"), Qt::CaseInsensitive);
    const bool hw = !smallStream && (canHardwareDecode(meta) || (isDirectUrl && !meta.probed && m_hwH264Available));
    // Smooth TCP packet bursts on IP cameras via rtspsrc's 200ms jitterbuffer + sink clock sync;
    // keep sync=false on small/ESP32 thermal streams whose MCU RTP timestamps may be irregular.
    const QString sinkProps = smallStream
        ? QStringLiteral("sync=false enable-last-sample=false")
        : QStringLiteral("sync=true qos=false max-lateness=100000000 enable-last-sample=false");
    const QString glTail = QStringLiteral(
        " ! queue max-size-buffers=2 leaky=downstream ! glupload ! glcolorconvert ! "
        "video/x-raw(memory:GLMemory),format=RGBA,texture-target=2D ! "
        "qml6glsink name=qml6glsink %1"
    ).arg(sinkProps);
    auto decChain = [](const QString &dec) -> QString {
        if (dec.startsWith(QStringLiteral("va"))) {
            // Decouple vah264dec/vah265dec DPB surface pool from downstream queue/glupload/qml6glsink
            // so held display buffers cannot starve the VA-API decoder pool and stall playback.
            return dec + QStringLiteral(" ! vapostproc ! video/x-raw,format=NV12");
        }
        return dec;
    };

    if (codec == QStringLiteral("H265") || codec == QStringLiteral("HEVC")) {
        const QString dec = (hw && !m_hwH265Element.isEmpty()) ? m_hwH265Element : QStringLiteral("avdec_h265");
        return QString(
            "rtspsrc protocols=tcp tcp-timeout=10000000 latency=200 drop-on-latency=true location=\"%1\" ! "
            "application/x-rtp,media=video ! queue ! "
            "rtph265depay ! h265parse config-interval=-1 ! queue ! %2%3"
        ).arg(location).arg(decChain(dec)).arg(glTail);
    }

    if (!codec.isEmpty() && codec != QStringLiteral("H264")) {
        return QString(
            "rtspsrc protocols=tcp tcp-timeout=10000000 latency=200 drop-on-latency=true location=\"%1\" ! "
            "application/x-rtp,media=video ! queue ! decodebin%2"
        ).arg(location).arg(glTail);
    }

    const QString dec = (hw && !m_hwH264Element.isEmpty()) ? m_hwH264Element : QStringLiteral("avdec_h264");
    return QString(
        "rtspsrc protocols=tcp tcp-timeout=10000000 latency=200 drop-on-latency=true location=\"%1\" ! "
        "application/x-rtp,media=video ! queue ! "
        "rtph264depay ! h264parse config-interval=-1 ! queue ! %2%3"
    ).arg(location).arg(decChain(dec)).arg(glTail);
}

void Go2RtcClient::handleReply(QNetworkReply *reply) {
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        qWarning(go2rtcclient) << "go2rtc query failed:" << reply->errorString();
        if (m_online) {
            m_online = false;
            Q_EMIT onlineChanged();
        }
        return;
    }

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(reply->readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        qWarning(go2rtcclient) << "go2rtc invalid JSON:" << parseError.errorString();
        return;
    }

    QJsonObject root = doc.object();
    QStringList streams = root.keys();
    streams.sort();

    if (!m_online) {
        m_online = true;
        Q_EMIT onlineChanged();
    }

    QStringList toProbe;
    for (const QString &name : streams) {
        Go2RtcStreamMeta meta = m_meta.value(name);
        meta.name = name;
        meta.groupKey = extractGroupKey(name);
        meta.title = formatTitle(meta.groupKey);
        meta.substreamHint = name.endsWith(QStringLiteral("_sub"), Qt::CaseInsensitive);

        QJsonObject sObj = root.value(name).toObject();
        QJsonArray producers = sObj.value(QStringLiteral("producers")).toArray();

        QString sdpCodec;
        int sdpW = 0;
        int sdpH = 0;
        for (const QJsonValue &pv : producers) {
            QJsonObject pObj = pv.toObject();
            QString url = pObj.value(QStringLiteral("url")).toString();
            if (url.contains(QStringLiteral("_ext."), Qt::CaseInsensitive) ||
                url.contains(QStringLiteral("_sub"), Qt::CaseInsensitive)) {
                meta.substreamHint = true;
            }
            QJsonArray receivers = pObj.value(QStringLiteral("receivers")).toArray();
            for (const QJsonValue &rv : receivers) {
                QJsonObject cObj = rv.toObject().value(QStringLiteral("codec")).toObject();
                if (cObj.value(QStringLiteral("codec_type")).toString() == QStringLiteral("video")) {
                    QString cn = cObj.value(QStringLiteral("codec_name")).toString().toUpper();
                    if (!cn.isEmpty()) {
                        sdpCodec = cn;
                    }
                }
            }
            QString sdp = pObj.value(QStringLiteral("sdp")).toString();
            if (!sdp.isEmpty()) {
                parseSdpVideoInfo(sdp, sdpCodec, sdpW, sdpH);
            }
        }

        if (!sdpCodec.isEmpty() || (sdpW > 0 && sdpH > 0)) {
            meta.codec = sdpCodec;
            meta.width = sdpW;
            meta.height = sdpH;
            meta.probed = true;
            meta.reachable = true;
        } else if (producers.isEmpty()) {
            meta.probed = true;
            meta.reachable = false;
        } else if (!meta.probed) {
            toProbe.append(name);
        }

        m_meta.insert(name, meta);
    }

    QStringList existingKeys = m_meta.keys();
    for (const QString &k : existingKeys) {
        if (!streams.contains(k)) {
            m_meta.remove(k);
        }
    }

    if (m_availableStreams != streams) {
        m_availableStreams = streams;
        Q_EMIT availableStreamsChanged();
    }

    recomputeFilteredAndActive();

    if (!toProbe.isEmpty()) {
        startProbeWorker(toProbe, host().trimmed(), rtspPort());
    }
}

void Go2RtcClient::startProbeWorker(const QStringList &streamsToProbe, const QString &hostStr, int port) {
    stopProbeWorker();

    uint64_t gen = ++m_probeGeneration;
    m_probeCancel.store(false);
    if (!m_probing) {
        m_probing = true;
        Q_EMIT probingChanged();
    }

    m_probeThread = std::thread([this, streamsToProbe, hostStr, port, gen]() {
        for (const QString &name : streamsToProbe) {
            if (m_probeCancel.load()) {
                return;
            }
            QString codec;
            int w = 0;
            int h = 0;
            bool ok = probeRtspDescribe(hostStr, port, name, codec, w, h);

            if (m_probeCancel.load()) {
                return;
            }

            QMetaObject::invokeMethod(this, [this, gen, name, codec, w, h, ok]() {
                if (gen != m_probeGeneration.load() || !m_meta.contains(name)) {
                    return;
                }
                Go2RtcStreamMeta &meta = m_meta[name];
                meta.probed = true;
                meta.reachable = ok;
                if (ok) {
                    if (!codec.isEmpty()) {
                        meta.codec = codec;
                    }
                    if (w > 0 && h > 0) {
                        meta.width = w;
                        meta.height = h;
                    }
                }
                recomputeFilteredAndActive();
            }, Qt::QueuedConnection);
        }

        if (!m_probeCancel.load()) {
            QMetaObject::invokeMethod(this, [this, gen]() {
                if (gen != m_probeGeneration.load()) {
                    return;
                }
                if (m_probing) {
                    m_probing = false;
                    Q_EMIT probingChanged();
                }
                recomputeFilteredAndActive();
            }, Qt::QueuedConnection);
        }
    });
}

void Go2RtcClient::recomputeFilteredAndActive() {
    QStringList active;
    if (m_availableStreams.isEmpty()) {
        active = m_enabledStreams;
    } else {
        for (const QString &s : m_enabledStreams) {
            if (m_availableStreams.contains(s)) {
                active.append(s);
            }
        }
    }

    if (m_activeStreams != active) {
        m_activeStreams = active;
        Q_EMIT activeStreamsChanged();
    }

    const int minRes = minResolutionHeight();
    QVariantList filtered;
    QMap<QString, QList<Go2RtcStreamMeta>> grouped;

    for (const QString &name : m_availableStreams) {
        const Go2RtcStreamMeta meta = m_meta.value(name);
        const bool isEnabled = m_enabledStreams.contains(name);

        bool include = false;
        if (isEnabled) {
            include = true;
        } else if (minRes <= 0 && decodePolicy() == 2) {
            include = true;
        } else if (meta.probed && meta.reachable) {
            int shortEdge = std::min(meta.width, meta.height);
            bool passesMin = (minRes <= 0) || (shortEdge >= minRes);
            if (passesMin && passesDecodePolicy(meta)) {
                include = true;
            }
        }

        if (include) {
            filtered.append(metaToVariant(meta));
            QString gKey = meta.groupKey.isEmpty() ? extractGroupKey(name) : meta.groupKey;
            grouped[gKey].append(meta);
        }
    }

    QVariantList groups;
    for (auto it = grouped.begin(); it != grouped.end(); ++it) {
        const QString &gKey = it.key();
        QList<Go2RtcStreamMeta> &list = it.value();

        std::sort(list.begin(), list.end(), [this](const Go2RtcStreamMeta &a, const Go2RtcStreamMeta &b) {
            if (a.reachable != b.reachable) {
                return a.reachable > b.reachable;
            }
            bool hwA = canHardwareDecode(a);
            bool hwB = canHardwareDecode(b);
            if (hwA != hwB) {
                return hwA > hwB;
            }
            int64_t areaA = static_cast<int64_t>(a.width) * a.height;
            int64_t areaB = static_cast<int64_t>(b.width) * b.height;
            if (areaA != areaB) {
                return areaA > areaB;
            }
            if (a.substreamHint != b.substreamHint) {
                return !a.substreamHint;
            }
            return a.name < b.name;
        });

        QString enabledStream;
        int activeIdx = -1;
        for (const Go2RtcStreamMeta &m : list) {
            int idx = m_activeStreams.indexOf(m.name);
            if (idx >= 0) {
                enabledStream = m.name;
                activeIdx = idx;
                break;
            }
        }

        QString selectedStream = enabledStream;
        if (selectedStream.isEmpty()) {
            QString pref = m_preferredVariants.value(gKey);
            for (const Go2RtcStreamMeta &m : list) {
                if (m.name == pref) {
                    selectedStream = m.name;
                    break;
                }
            }
        }
        if (selectedStream.isEmpty() && !list.isEmpty()) {
            selectedStream = list.first().name;
        }

        QString selectedDetail;
        QVariantList variants;
        for (const Go2RtcStreamMeta &m : list) {
            QVariantMap vm = metaToVariant(m);
            bool sel = (m.name == selectedStream);
            vm.insert(QStringLiteral("selected"), sel);
            vm.insert(QStringLiteral("label"), variantLabel(m));
            if (sel) {
                selectedDetail = variantLabel(m);
            }
            variants.append(vm);
        }

        QVariantMap gm;
        gm.insert(QStringLiteral("groupKey"), gKey);
        const QString customTitle = m_customTitles.value(gKey);
        gm.insert(QStringLiteral("title"), customTitle.isEmpty() ? formatTitle(gKey) : customTitle);
        gm.insert(QStringLiteral("enabled"), !enabledStream.isEmpty());
        gm.insert(QStringLiteral("selectedStream"), selectedStream);
        gm.insert(QStringLiteral("selectedDetail"), selectedDetail);
        gm.insert(QStringLiteral("activeIndex"), activeIdx);
        gm.insert(QStringLiteral("variants"), variants);
        groups.append(gm);
    }

    if (m_filteredStreams != filtered) {
        m_filteredStreams = filtered;
        Q_EMIT filteredStreamsChanged();
    }

    if (m_cameraGroups != groups) {
        m_cameraGroups = groups;
        Q_EMIT cameraGroupsChanged();
    }
}
