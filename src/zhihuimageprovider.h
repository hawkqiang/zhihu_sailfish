#ifndef ZHIHUIMAGEPROVIDER_H
#define ZHIHUIMAGEPROVIDER_H

#include <QCache>
#include <QImage>
#include <QMutex>
#include <QQuickImageProvider>
#include <QSemaphore>
#include <QString>

class ZhihuImageProvider : public QQuickImageProvider
{
public:
    ZhihuImageProvider();

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) Q_DECL_OVERRIDE;

    static QString normalizeUrl(const QString &raw);
    static QString fullUrl(const QString &raw);
    static QString encodeProviderUrl(const QString &raw, bool thumbnail = false);
    static QString thumbnailUrl(const QString &raw);

private:
    QImage fetchAndDecode(const QString &url, int maxDim, bool allowFallback) const;
    static QImage decodeScaled(const QByteArray &bytes, int maxDim);

    mutable QMutex m_mutex;
    mutable QCache<QString, QImage> m_cache;
};

#endif // ZHIHUIMAGEPROVIDER_H
