#include "zhihuimageprovider.h"

#include <QBuffer>
#include <QByteArray>
#include <QDebug>
#include <QEventLoop>
#include <QImageReader>
#include <QMutexLocker>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QTimer>
#include <QUrl>

static const char *IMG_UA =
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/146.0.0.0 Safari/537.36";

namespace {
// A handful of parallel image fetches is plenty; avoid TLS handshake storms.
QSemaphore g_netSlots(4);
}

ZhihuImageProvider::ZhihuImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image, QQuickImageProvider::ForceAsynchronousImageLoading)
    , m_cache(24 * 1024 * 1024)
{
}

QString ZhihuImageProvider::normalizeUrl(const QString &raw)
{
    QString url = raw.trimmed();
    if (url.isEmpty() || url.startsWith(QStringLiteral("data:"), Qt::CaseInsensitive))
        return QString();
    if (url.startsWith(QStringLiteral("//")))
        url = QStringLiteral("https:") + url;
    else if (url.startsWith(QStringLiteral("http://")))
        url = QStringLiteral("https://") + url.mid(7);
    return url;
}

QString ZhihuImageProvider::fullUrl(const QString &raw)
{
    QString url = normalizeUrl(raw);
    if (url.isEmpty() || !url.contains(QStringLiteral("zhimg.com"), Qt::CaseInsensitive))
        return url;
    // Normalize originals to a large-but-bounded variant for the tap-to-zoom
    // viewer: _1440w is high quality yet ~115 KB.
    static const QRegularExpression re(
        QStringLiteral("^(https?://[^/]+)(?:/[0-9]+[wh]?)?/(v2-[0-9a-f]+)(?:_[0-9a-z]+)?\\.(?:jpg|jpeg|png|webp)(?:[?#].*)?$"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = re.match(url);
    if (m.hasMatch()) {
        return m.captured(1) + QLatin1Char('/') + m.captured(2)
               + QStringLiteral("_1440w.webp");
    }
    return url;
}

QString ZhihuImageProvider::thumbnailUrl(const QString &raw)
{
    QString url = normalizeUrl(raw);
    if (url.isEmpty() || !url.contains(QStringLiteral("zhimg.com"), Qt::CaseInsensitive))
        return url;

    // Zhihu CDN image names look like:
    //   https://picx.zhimg.com/<80|50|100|...>/v2-<hash>_<size>.<ext>?query
    // or without the size-folder. The 3x-md5 hash (v2-...) is the stable part.
    // Rebuild to a known-small, well-balanced variant: _720w.webp (~68 KB) for
    // list thumbnails, which the device (libqwebp present) decodes natively.
    static const QRegularExpression re(
        QStringLiteral("^(https?://[^/]+)(?:/[0-9]+[wh]?)?/(v2-[0-9a-f]+)(?:_[0-9a-z]+)?\\.(?:jpg|jpeg|png|webp)(?:[?#].*)?$"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = re.match(url);
    if (m.hasMatch()) {
        return m.captured(1) + QLatin1Char('/') + m.captured(2)
               + QStringLiteral("_720w.webp");
    }
    return url;
}

QString ZhihuImageProvider::encodeProviderUrl(const QString &raw, bool thumbnail)
{
    const QString norm = thumbnail ? thumbnailUrl(raw) : normalizeUrl(raw);
    if (norm.isEmpty())
        return QString();
    const QByteArray b64 = norm.toUtf8().toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
    return QStringLiteral("image://zhihu/")
           + (thumbnail ? QStringLiteral("t/") : QStringLiteral("f/"))
           + QString::fromLatin1(b64);
}

QImage ZhihuImageProvider::decodeScaled(const QByteArray &bytes, int maxDim)
{
    if (bytes.isEmpty())
        return QImage();

    QByteArray copy = bytes;
    QBuffer buf(&copy);
    buf.open(QIODevice::ReadOnly);
    QImageReader reader(&buf);
    reader.setAutoTransform(true);

    const QSize orig = reader.size();
    if (orig.isValid() && maxDim > 0 && (orig.width() > maxDim || orig.height() > maxDim)) {
        QSize target = orig;
        target.scale(maxDim, maxDim, Qt::KeepAspectRatio);
        if (target.width() > 0 && target.height() > 0)
            reader.setScaledSize(target);
    }
    QImage img = reader.read();
    if (!img.isNull() && maxDim > 0 && (img.width() > maxDim || img.height() > maxDim))
        img = img.scaled(maxDim, maxDim, Qt::KeepAspectRatio, Qt::FastTransformation);
    return img;
}

QImage ZhihuImageProvider::fetchAndDecode(const QString &url, int maxDim, bool allowFallback) const
{
    QByteArray bytes;

    g_netSlots.acquire();
    {
        QNetworkAccessManager nam;
        QNetworkRequest req((QUrl(url)));
        req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(IMG_UA));
        req.setRawHeader("Referer", "https://www.zhihu.com/");
        req.setRawHeader("Accept", "image/jpeg,image/png,image/gif,*/*");
        req.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);

        QNetworkReply *reply = nam.get(req);

        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, SIGNAL(timeout()), &loop, SLOT(quit()));
        QObject::connect(reply, SIGNAL(finished()), &loop, SLOT(quit()));
        timer.start(12000);
        loop.exec();

        if (reply->isFinished()) {
            if (reply->error() == QNetworkReply::NoError)
                bytes = reply->readAll();
            else
                qWarning() << "[zhihu] image fetch failed:" << url << reply->error();
        } else {
            qWarning() << "[zhihu] image fetch timeout:" << url;
            reply->abort();
        }
        // This runs on a worker thread with no event loop to drain deleteLater(),
        // so delete synchronously before the manager is destroyed.
        delete reply;
    }
    g_netSlots.release();

    QImage img = decodeScaled(bytes, maxDim);
    if (img.isNull() && allowFallback && url.contains(QStringLiteral("zhimg.com"), Qt::CaseInsensitive)) {
        QString pngUrl = url;
        static const QRegularExpression jpgRe(
            QStringLiteral("\\.jpg(?=($|[?#]))"),
            QRegularExpression::CaseInsensitiveOption);
        pngUrl.replace(jpgRe, QStringLiteral(".png"));
        if (pngUrl != url)
            img = fetchAndDecode(pngUrl, maxDim, false);
    }
    return img;
}

QImage ZhihuImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    Q_UNUSED(requestedSize)
    QString url;
    bool thumbnail = false;

    if (id.startsWith(QStringLiteral("t/")) || id.startsWith(QStringLiteral("f/"))) {
        thumbnail = id.startsWith(QStringLiteral("t/"));
        const QByteArray decoded = QByteArray::fromBase64(id.mid(2).toLatin1(),
                                                          QByteArray::Base64UrlEncoding);
        url = normalizeUrl(QString::fromUtf8(decoded));
    } else if (id.startsWith(QStringLiteral("http://")) || id.startsWith(QStringLiteral("https://"))) {
        url = normalizeUrl(id);
    } else {
        const QByteArray decoded = QByteArray::fromBase64(id.toLatin1(),
                                                          QByteArray::Base64UrlEncoding);
        url = normalizeUrl(QString::fromUtf8(decoded));
    }

    if (url.isEmpty())
        return QImage();

    const int maxDim = thumbnail ? 480 : 2048;
    const QString cacheKey = (thumbnail ? QStringLiteral("t:") : QStringLiteral("f:")) + url;

    {
        QMutexLocker lock(&m_mutex);
        if (QImage *cached = m_cache.object(cacheKey)) {
            if (size)
                *size = cached->size();
            return *cached;
        }
    }

    const QImage fetched = fetchAndDecode(url, maxDim, true);
    if (!fetched.isNull()) {
        if (size)
            *size = fetched.size();
        QMutexLocker lock(&m_mutex);
        m_cache.insert(cacheKey, new QImage(fetched), qMax(1, fetched.byteCount()));
    }
    return fetched;
}
