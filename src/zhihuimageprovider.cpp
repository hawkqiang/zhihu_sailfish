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

ZhihuImageProvider::ZhihuImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image, QQuickImageProvider::ForceAsynchronousImageLoading)
    , m_cache(16 * 1024 * 1024)
    , m_netSlots(4)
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

    // Sailfish Qt 5.6 imageformats lacks libqwebp by default. Zhihu's zhimg.com
    // CDN serves real JPEG when the .webp path suffix is replaced with .jpg.
    if (url.contains(QStringLiteral("zhimg.com"), Qt::CaseInsensitive)) {
        static const QRegularExpression webpRe(
            QStringLiteral("\\.webp(?=($|[?#]))"),
            QRegularExpression::CaseInsensitiveOption);
        url.replace(webpRe, QStringLiteral(".jpg"));
    }
    return url;
}

QString ZhihuImageProvider::encodeProviderUrl(const QString &raw)
{
    const QString norm = normalizeUrl(raw);
    if (norm.isEmpty())
        return QString();
    const QByteArray b64 = norm.toUtf8().toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
    return QStringLiteral("image://zhihu/") + QString::fromLatin1(b64);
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

    const QSize origSize = reader.size();
    if (origSize.isValid() && maxDim > 0) {
        int w = origSize.width();
        int h = origSize.height();
        if (w > maxDim || h > maxDim) {
            QSize target = origSize;
            target.scale(maxDim, maxDim, Qt::KeepAspectRatio);
            if (target.width() > 0 && target.height() > 0)
                reader.setScaledSize(target);
        }
    }

    QImage img = reader.read();
    if (!img.isNull() && maxDim > 0 && (img.width() > maxDim || img.height() > maxDim)) {
        img = img.scaled(maxDim, maxDim, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    return img;
}

QImage ZhihuImageProvider::fetchAndDecode(const QString &url, int maxDim, bool allowFallback) const
{
    QByteArray bytes;
    bool timedOut = false;

    m_netSlots.acquire();
    {
        QNetworkAccessManager nam;
        QNetworkRequest req((QUrl(url)));
        req.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(IMG_UA));
        req.setRawHeader("Referer", "https://www.zhihu.com/");
        req.setRawHeader("Accept", "image/jpeg,image/png,image/gif,*/*");
        req.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);

        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, SIGNAL(timeout()), &loop, SLOT(quit()));

        QNetworkReply *reply = nam.get(req);
        QObject::connect(reply, SIGNAL(finished()), &loop, SLOT(quit()));
        timer.start(15000);
        loop.exec();

        if (!reply->isFinished()) {
            timedOut = true;
            reply->abort();
        } else if (reply->error() == QNetworkReply::NoError) {
            bytes = reply->readAll();
        } else {
            qWarning() << "[zhihu] image fetch failed:" << url << reply->error() << reply->errorString();
        }
        delete reply;
    }
    m_netSlots.release();

    if (timedOut) {
        qWarning() << "[zhihu] image fetch timeout:" << url;
        return QImage();
    }

    QImage img = decodeScaled(bytes, maxDim);
    if (img.isNull() && !bytes.isEmpty()) {
        qWarning() << "[zhihu] image decode failed:" << url << "bytes:" << bytes.size() << "head:" << bytes.left(12).toHex();
    }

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
    QString url;
    if (id.startsWith(QStringLiteral("http://")) || id.startsWith(QStringLiteral("https://"))) {
        url = normalizeUrl(id);
    } else {
        const QByteArray decoded = QByteArray::fromBase64(id.toLatin1(), QByteArray::Base64UrlEncoding);
        url = normalizeUrl(QString::fromUtf8(decoded));
    }

    if (url.isEmpty())
        return QImage();

    // Cap inline thumbnails at 960px and full-screen zoom images at 2048px
    // so long Zhihu screenshots never blow past GPU GL_MAX_TEXTURE_SIZE or RAM.
    const int maxDim = (requestedSize.width() > 0 && requestedSize.width() <= 1080) ? 960 : 2048;
    const QString cacheKey = (maxDim <= 1080 ? QStringLiteral("s:") : QStringLiteral("f:")) + url;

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
        const int cost = qMax(1, fetched.byteCount());
        QMutexLocker lock(&m_mutex);
        m_cache.insert(cacheKey, new QImage(fetched), cost);
    }
    return fetched;
}
