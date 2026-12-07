#include "zhihuclient.h"
#include "zhihuimageprovider.h"
#include "zse96.h"

#include <QDateTime>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QNetworkCookie>
#include <QRegularExpression>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>
#include <QDebug>

static const char *WEB_BASE = "https://www.zhihu.com";
static const char *APP_BASE = "https://api.zhihu.com";
static const char *USER_AGENT =
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/146.0.0.0 Safari/537.36";
static const char *APP_USER_AGENT =
    "ZhihuHybrid/1.0 (Linux; Sailfish) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/146.0.0.0 Safari/537.36";
static const char *COOKIE_KEY = "zhihu/cookies_v2";
static const char *LEGACY_COOKIE_KEY = "zhihu/cookies";

static const char *QUESTION_INCLUDE =
    "detail,excerpt,answer_count,comment_count,follower_count,visit_count,topics,relationship.is_following";
static const char *ANSWER_INCLUDE =
    "content,editable_content,paid_info,can_comment,excerpt,thanks_count,voteup_count,comment_count,visited_count,"
    "author.name,author.headline,author.avatar_url,question.id,question.title,reaction.relation.voting,is_collapsed";
static const char *ANSWER_LIST_INCLUDE =
    "content,excerpt,voteup_count,comment_count,thanks_count,created_time,updated_time,"
    "author.name,author.headline,author.avatar_url,author.url_token,is_collapsed,question.id,question.title";

// --------------------------------------------------------------------------
// Cookie jar with reliable Set-Cookie line persistence
// --------------------------------------------------------------------------

ZhihuCookieJar::ZhihuCookieJar(QObject *parent)
    : QNetworkCookieJar(parent)
{
    load();
}

void ZhihuCookieJar::load()
{
    QSettings settings;
    const QByteArray raw = settings.value(QString::fromLatin1(COOKIE_KEY)).toByteArray();
    if (!raw.isEmpty()) {
        const QList<QNetworkCookie> cookies = QNetworkCookie::parseCookies(raw);
        if (!cookies.isEmpty()) {
            setAllCookies(cookies);
            return;
        }
    }
    const QString legacy = settings.value(QString::fromLatin1(LEGACY_COOKIE_KEY)).toString();
    if (!legacy.isEmpty())
        importFromHeader(legacy);
}

void ZhihuCookieJar::save() const
{
    QSettings settings;
    const QList<QNetworkCookie> all = allCookies();
    QByteArray raw;
    for (int i = 0; i < all.size(); ++i) {
        QNetworkCookie c = all.at(i);
        if (c.domain().isEmpty())
            c.setDomain(QStringLiteral(".zhihu.com"));
        if (c.path().isEmpty())
            c.setPath(QStringLiteral("/"));
        raw += c.toRawForm(QNetworkCookie::Full);
        raw += '\n';
    }
    settings.setValue(QString::fromLatin1(COOKIE_KEY), raw);
    settings.sync();
}

QString ZhihuCookieJar::header(const QUrl &url) const
{
    const QList<QNetworkCookie> cookies = cookiesForUrl(url);
    QByteArray out;
    for (int i = 0; i < cookies.size(); ++i) {
        if (i)
            out += "; ";
        out += cookies.at(i).toRawForm(QNetworkCookie::NameAndValueOnly);
    }
    return QString::fromLatin1(out);
}

QString ZhihuCookieJar::value(const QString &name) const
{
    const QList<QNetworkCookie> all = allCookies();
    const QByteArray target = name.toLatin1();
    for (int i = 0; i < all.size(); ++i) {
        if (all.at(i).name() == target && !all.at(i).value().isEmpty())
            return QString::fromLatin1(all.at(i).value());
    }
    return QString();
}

bool ZhihuCookieJar::hasSession() const
{
    return !value(QStringLiteral("z_c0")).isEmpty();
}

bool ZhihuCookieJar::importFromHeader(const QString &cookieHeader)
{
    const QString trimmed = cookieHeader.trimmed();
    if (trimmed.isEmpty())
        return false;

    static const QSet<QString> attrNames = QSet<QString>()
        << QStringLiteral("path") << QStringLiteral("domain")
        << QStringLiteral("expires") << QStringLiteral("max-age")
        << QStringLiteral("samesite") << QStringLiteral("priority");

    QString normalized = trimmed;
    normalized.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    const QStringList parts = normalized.split(QRegularExpression(QStringLiteral("[;\n]")), QString::SkipEmptyParts);

    int imported = 0;
    for (int i = 0; i < parts.size(); ++i) {
        const QString item = parts.at(i).trimmed();
        const int eq = item.indexOf(QLatin1Char('='));
        if (eq <= 0)
            continue;
        QString name = item.left(eq).trimmed();
        if (name.startsWith(QStringLiteral("Cookie:"), Qt::CaseInsensitive))
            name = name.mid(7).trimmed();
        if (name.isEmpty() || attrNames.contains(name.toLower()))
            continue;
        const QString val = item.mid(eq + 1).trimmed();

        QNetworkCookie cookie(name.toUtf8(), val.toUtf8());
        cookie.setDomain(QStringLiteral(".zhihu.com"));
        cookie.setPath(QStringLiteral("/"));
        insertCookie(cookie);
        ++imported;
    }

    if (imported == 0 || !hasSession())
        return false;

    save();
    return true;
}

bool ZhihuCookieJar::importFromMozillaDb(const QString &dbPath)
{
    qWarning() << "[zhihu] importFromMozillaDb path:" << dbPath
               << "exists:" << QFileInfo::exists(dbPath);
    if (!QFileInfo::exists(dbPath))
        return false;

    QTemporaryDir tmpDir;
    if (!tmpDir.isValid())
        return false;

    const QString tmpDb = tmpDir.path() + QStringLiteral("/cookies.sqlite");
    if (!QFile::copy(dbPath, tmpDb))
        return false;
    QFile::copy(dbPath + QStringLiteral("-wal"), tmpDb + QStringLiteral("-wal"));
    QFile::copy(dbPath + QStringLiteral("-shm"), tmpDb + QStringLiteral("-shm"));

    const QString connName = QStringLiteral("zhihu_moz_%1").arg(QDateTime::currentMSecsSinceEpoch());
    bool hasSessionNow = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName);
        db.setDatabaseName(tmpDb);
        db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        if (db.open()) {
            QSqlQuery query(db);
            if (query.exec(QStringLiteral(
                    "SELECT host, path, name, value FROM moz_cookies WHERE host LIKE '%zhihu.com%'"))) {
                int n = 0;
                while (query.next()) {
                    ++n;
                    const QString host = query.value(0).toString();
                    const QString path = query.value(1).toString();
                    const QString name = query.value(2).toString();
                    const QString val = query.value(3).toString();
                    if (name.isEmpty())
                        continue;
                    QNetworkCookie cookie(name.toUtf8(), val.toUtf8());
                    cookie.setDomain(host.isEmpty() ? QStringLiteral(".zhihu.com") : host);
                    cookie.setPath(path.isEmpty() ? QStringLiteral("/") : path);
                    insertCookie(cookie);
                }
                qWarning() << "[zhihu] moz_cookies rows read:" << n;
            } else {
                qWarning() << "[zhihu] moz query failed:" << query.lastError().text();
            }
            db.close();
        } else {
            qWarning() << "[zhihu] sqlite open failed:" << db.lastError().text();
        }
        hasSessionNow = hasSession();
        qWarning() << "[zhihu] hasSession after import:" << hasSessionNow;
    }
    QSqlDatabase::removeDatabase(connName);

    if (hasSessionNow) {
        save();
        return true;
    }
    return false;
}

void ZhihuCookieJar::clearAll()
{
    setAllCookies(QList<QNetworkCookie>());
    QSettings settings;
    settings.remove(QString::fromLatin1(COOKIE_KEY));
    settings.remove(QString::fromLatin1(LEGACY_COOKIE_KEY));
    settings.sync();
}

// --------------------------------------------------------------------------
// Client initialization
// --------------------------------------------------------------------------

ZhihuClient::ZhihuClient(QObject *parent)
    : QObject(parent), m_jar(new ZhihuCookieJar(this)), m_signedIn(false), m_busy(false)
{
    m_net.setCookieJar(m_jar);
    m_net.setNetworkAccessible(QNetworkAccessManager::Accessible);
    refreshSession(false);

    // A previous session (typically a WebView login from last run) may still be
    // sitting in the embedded WebEngine profile. Adopt it at startup so the user
    // does not have to log in again on every launch.
    if (!m_signedIn) {
        if (m_jar->importFromMozillaDb(mozillaCookiePath())) {
            m_signedIn = m_jar->hasSession();
            emit sessionChanged();
        }
    }

    if (m_jar->value(QStringLiteral("d_c0")).isEmpty())
        bootstrapCookies();
    if (m_signedIn)
        loadMe();
}

void ZhihuClient::bootstrapCookies()
{
    QNetworkRequest request(QUrl(QString::fromLatin1(WEB_BASE) + QStringLiteral("/")));
    request.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(USER_AGENT));
    request.setRawHeader("Accept", "text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8");
    request.setRawHeader("Accept-Language", "zh-CN,zh;q=0.9");
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
    QNetworkReply *reply = m_net.get(request);
    Ctx ctx;
    ctx.op = QStringLiteral("bootstrap");
    m_pending.insert(reply, ctx);
    connect(reply, SIGNAL(finished()), this, SLOT(onFinished()));
}

void ZhihuClient::setBusy(bool value)
{
    if (m_busy == value)
        return;
    m_busy = value;
    emit busyChanged();
}

void ZhihuClient::refreshSession(bool notify)
{
    const bool signedIn = m_jar->hasSession();
    const bool changed = (signedIn != m_signedIn);
    m_signedIn = signedIn;
    if (!signedIn) {
        m_userName.clear();
        m_userAvatar.clear();
    }
    if (notify && changed)
        emit sessionChanged();
}

void ZhihuClient::applyWebHeaders(QNetworkRequest &request, const QString &path) const
{
    request.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(USER_AGENT));
    request.setRawHeader("Accept", "application/json, text/plain, */*");
    request.setRawHeader("Accept-Language", "zh-CN,zh;q=0.9");
    request.setRawHeader("Referer", "https://www.zhihu.com/");
    request.setRawHeader("x-requested-with", "fetch");
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);

    const QString dc0 = m_jar->value(QStringLiteral("d_c0"));
    const QString xsrf = m_jar->value(QStringLiteral("_xsrf"));
    if (!xsrf.isEmpty())
        request.setRawHeader("x-xsrftoken", xsrf.toLatin1());
    if (!dc0.isEmpty()) {
        request.setRawHeader("x-udid", dc0.split(QLatin1Char('|')).first().toLatin1());
        request.setRawHeader("x-zse-93", QByteArray(Zse96::ZSE_VERSION));
        request.setRawHeader("x-zse-96", Zse96::sign96(path, dc0).toLatin1());
    }
}

void ZhihuClient::applyAppHeaders(QNetworkRequest &request, const QString &path) const
{
    request.setHeader(QNetworkRequest::UserAgentHeader, QString::fromLatin1(APP_USER_AGENT));
    request.setRawHeader("Accept", "application/json, text/plain, */*");
    request.setRawHeader("Accept-Language", "zh-CN,zh;q=0.9");
    request.setRawHeader("x-requested-with", "fetch");
    request.setRawHeader("x-app-za", "OS=Web");
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);

    if (path == QStringLiteral("/topstory/recommend")) {
        request.setRawHeader("x-api-version", "3.1.8");
        request.setRawHeader("x-page-id", "44");
        request.setRawHeader("x-close-recommend", "0");
        request.setRawHeader("x-feed-prefetch", "0");
    } else if (path == QStringLiteral("/moments_v3")) {
        request.setRawHeader("x-api-version", "3.0.93");
        request.setRawHeader("x-page-id", "43");
        request.setRawHeader("x-moments-ab-param", "follow_tab=1");
    } else if (path.endsWith(QStringLiteral("/feeds"))) {
        request.setRawHeader("x-api-version", "3.0.89");
        request.setRawHeader("x-page-id", "172");
    } else {
        request.setRawHeader("x-api-version", "3.0.93");
        request.setRawHeader("x-page-id", "172");
    }
}

QNetworkReply *ZhihuClient::getWeb(const QString &path, const Ctx &ctx)
{
    const QUrl url(QString::fromLatin1(WEB_BASE) + path);
    QNetworkRequest request(url);
    applyWebHeaders(request, path);
    QNetworkReply *reply = m_net.get(request);
    m_pending.insert(reply, ctx);
    connect(reply, SIGNAL(finished()), this, SLOT(onFinished()));
    return reply;
}

QNetworkReply *ZhihuClient::getApp(const QString &path, const QString &query, const Ctx &ctx)
{
    QUrl url(QString::fromLatin1(APP_BASE) + path);
    if (!query.isEmpty())
        url.setQuery(query);
    QNetworkRequest request(url);
    applyAppHeaders(request, path);
    QNetworkReply *reply = m_net.get(request);
    m_pending.insert(reply, ctx);
    connect(reply, SIGNAL(finished()), this, SLOT(onFinished()));
    return reply;
}

QNetworkReply *ZhihuClient::getFullUrl(const QUrl &url, bool useWebHeaders, const Ctx &ctx)
{
    QNetworkRequest request(url);
    if (useWebHeaders) {
        QString path = url.path();
        if (url.hasQuery())
            path += QLatin1Char('?') + url.query(QUrl::FullyEncoded);
        applyWebHeaders(request, path);
    } else {
        applyAppHeaders(request, url.path());
    }
    QNetworkReply *reply = m_net.get(request);
    m_pending.insert(reply, ctx);
    connect(reply, SIGNAL(finished()), this, SLOT(onFinished()));
    return reply;
}

QNetworkReply *ZhihuClient::postWebJson(const QString &path, const QByteArray &body, const Ctx &ctx)
{
    const QUrl url(QString::fromLatin1(WEB_BASE) + path);
    QNetworkRequest request(url);
    applyWebHeaders(request, path);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Origin", WEB_BASE);
    QNetworkReply *reply = m_net.post(request, body);
    m_pending.insert(reply, ctx);
    connect(reply, SIGNAL(finished()), this, SLOT(onFinished()));
    return reply;
}

// --------------------------------------------------------------------------
// 64-bit JSON ID preservation & HTML sanitization
// --------------------------------------------------------------------------

QByteArray ZhihuClient::quoteLargeJsonInts(const QByteArray &json)
{
    // Qt 5.6 QJsonValue stores all numbers as IEEE-754 double (53-bit precision),
    // corrupting 19-digit Zhihu snowflake IDs into e.g. "2.10892e+18".
    // Wrap unquoted integer tokens >= 15 digits in JSON quotes before parsing.
    QByteArray out;
    out.reserve(json.size() + 256);

    const int n = json.size();
    bool inString = false;
    bool escaped = false;
    int i = 0;

    while (i < n) {
        const char ch = json.at(i);
        if (inString) {
            out.append(ch);
            if (escaped) {
                escaped = false;
            } else if (ch == '\\') {
                escaped = true;
            } else if (ch == '"') {
                inString = false;
            }
            ++i;
            continue;
        }

        if (ch == '"') {
            inString = true;
            out.append(ch);
            ++i;
            continue;
        }

        if (ch >= '0' && ch <= '9') {
            // Check previous non-whitespace char is ':', '[', or ','
            int prev = out.size() - 1;
            while (prev >= 0 && (out.at(prev) == ' ' || out.at(prev) == '\t'
                                 || out.at(prev) == '\r' || out.at(prev) == '\n')) {
                --prev;
            }
            const bool afterSep = (prev >= 0 && (out.at(prev) == ':' || out.at(prev) == ',' || out.at(prev) == '['));
            int j = i;
            while (j < n && json.at(j) >= '0' && json.at(j) <= '9')
                ++j;
            const bool isPlainInt = (j == n || (json.at(j) != '.' && json.at(j) != 'e' && json.at(j) != 'E'));
            if (afterSep && isPlainInt && (j - i) >= 15) {
                out.append('"');
                out.append(json.constData() + i, j - i);
                out.append('"');
                i = j;
                continue;
            }
            out.append(json.constData() + i, j - i);
            i = j;
            continue;
        }

        out.append(ch);
        ++i;
    }
    return out;
}

QVariantMap ZhihuClient::parseObject(const QByteArray &data, bool *ok)
{
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(quoteLargeJsonInts(data), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        if (ok)
            *ok = false;
        return QVariantMap();
    }
    if (ok)
        *ok = true;
    return doc.object().toVariantMap();
}

QVariantList ZhihuClient::parseArray(const QVariantMap &object, const QString &key)
{
    return object.value(key).toList();
}

QString ZhihuClient::idString(const QVariant &v)
{
    if (!v.isValid() || v.isNull())
        return QString();
    if (v.type() == QVariant::String)
        return v.toString();
    if (v.type() == QVariant::LongLong || v.type() == QVariant::ULongLong || v.type() == QVariant::Int)
        return QString::number(v.toLongLong());
    if (v.type() == QVariant::Double)
        return QString::number(static_cast<qlonglong>(v.toDouble()));
    return v.toString();
}

QString ZhihuClient::pagingNext(const QVariantMap &object)
{
    const QVariantMap paging = object.value(QStringLiteral("paging")).toMap();
    return paging.value(QStringLiteral("next")).toString();
}

bool ZhihuClient::pagingEnd(const QVariantMap &object)
{
    const QVariantMap paging = object.value(QStringLiteral("paging")).toMap();
    if (paging.isEmpty())
        return true;
    if (paging.value(QStringLiteral("is_end")).toBool())
        return true;
    return paging.value(QStringLiteral("next")).toString().isEmpty();
}

QString ZhihuClient::describeError(int status, const QVariantMap &payload)
{
    const QVariantMap error = payload.value(QStringLiteral("error")).toMap();
    const int code = error.value(QStringLiteral("code")).toInt();
    if (status == 401)
        return QStringLiteral("需要登录知乎账号才能查看");
    if (status == 403) {
        if (code == 40353 || error.value(QStringLiteral("need_login")).toBool())
            return QStringLiteral("需要登录知乎账号才能查看完整内容");
        if (code == 40362)
            return QStringLiteral("触发知乎访问风控（40362），请先登录或在内置网页中验证");
        if (code == 10003)
            return QStringLiteral("知乎限制未登录请求该接口，请先登录");
        return QStringLiteral("知乎拒绝访问（403）");
    }
    if (status == 404)
        return QStringLiteral("内容不存在或已被删除");
    if (status == 429)
        return QStringLiteral("请求过于频繁，请稍后再试");
    if (status >= 500)
        return QStringLiteral("知乎服务暂时不可用");
    const QString message = error.value(QStringLiteral("message")).toString();
    if (!message.isEmpty())
        return message;
    return QStringLiteral("请求失败（%1）").arg(status);
}

QString ZhihuClient::stripToText(const QString &html)
{
    QString text = html;
    text.remove(QRegularExpression(QStringLiteral("<[^>]*>")));
    text.replace(QStringLiteral("&nbsp;"), QStringLiteral(" "));
    text.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    text.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    text.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    text.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    return text.simplified();
}

QString ZhihuClient::extractFirstImage(const QString &html)
{
    if (html.isEmpty())
        return QString();
    static const QRegularExpression reActual(
        QStringLiteral("data-(?:actualsrc|original)=[\"']([^\"']+)[\"']"),
        QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch m = reActual.match(html);
    if (!m.hasMatch()) {
        static const QRegularExpression reSrc(
            QStringLiteral("<img[^>]+src=[\"']([^\"']+)[\"']"),
            QRegularExpression::CaseInsensitiveOption);
        m = reSrc.match(html);
    }
    if (m.hasMatch()) {
        const QString u = ZhihuImageProvider::normalizeUrl(m.captured(1));
        if (!u.isEmpty())
            return u;
    }
    return QString();
}

QString ZhihuClient::sanitizeRichHtml(const QString &html)
{
    if (html.isEmpty())
        return QString();

    QString out = html;
    // Strip dangerous blocks.
    out.remove(QRegularExpression(QStringLiteral("<script[^>]*>[\\s\\S]*?</script>"),
                                  QRegularExpression::CaseInsensitiveOption));
    out.remove(QRegularExpression(QStringLiteral("<style[^>]*>[\\s\\S]*?</style>"),
                                  QRegularExpression::CaseInsensitiveOption));
    out.remove(QRegularExpression(QStringLiteral("<iframe[^>]*>[\\s\\S]*?</iframe>"),
                                  QRegularExpression::CaseInsensitiveOption));

    // Drop <noscript> wrappers so embedded <img> inside becomes visible,
    // while removing duplicate placeholder <img src="data:..."> when followed/preceded.
    out.remove(QRegularExpression(QStringLiteral("</?noscript>"),
                                  QRegularExpression::CaseInsensitiveOption));

    // Rewrite <img> tags: prefer data-actualsrc / data-original, drop data: placeholders,
    // upgrade protocol to https, and cap width for Qt RichText.
    static const QRegularExpression imgRe(QStringLiteral("<img\\b[^>]*>"),
                                          QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression attrActual(
        QStringLiteral("(?:data-actualsrc|data-original|data-default-watermark-src)=[\"']([^\"']+)[\"']"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression attrSrc(
        QStringLiteral("\\bsrc=[\"']([^\"']+)[\"']"),
        QRegularExpression::CaseInsensitiveOption);

    QString rebuilt;
    rebuilt.reserve(out.size());
    int lastPos = 0;
    QString prevImgUrl;
    QRegularExpressionMatchIterator it = imgRe.globalMatch(out);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        rebuilt += out.midRef(lastPos, match.capturedStart() - lastPos);
        lastPos = match.capturedEnd();

        const QString tag = match.captured(0);
        QString url;
        const QRegularExpressionMatch mActual = attrActual.match(tag);
        if (mActual.hasMatch() && !mActual.captured(1).startsWith(QStringLiteral("data:"), Qt::CaseInsensitive))
            url = mActual.captured(1);
        if (url.isEmpty()) {
            const QRegularExpressionMatch mSrc = attrSrc.match(tag);
            if (mSrc.hasMatch() && !mSrc.captured(1).startsWith(QStringLiteral("data:"), Qt::CaseInsensitive))
                url = mSrc.captured(1);
        }
        if (url.isEmpty())
            continue;

        if (url.startsWith(QStringLiteral("//")))
            url = QStringLiteral("https:") + url;
        else if (url.startsWith(QStringLiteral("http://")))
            url = QStringLiteral("https://") + url.mid(7);

        if (url == prevImgUrl)
            continue;
        prevImgUrl = url;

        // Rich text cannot receive taps in Qt Quick, so an inline <img> would be
        // a picture the user can see but not open. Drop it from the flowing
        // text; the QML layer renders the same picture from "images" as a
        // tappable thumbnail that opens the viewer.
    }
    rebuilt += out.midRef(lastPos);
    return rebuilt;
}

QStringList ZhihuClient::extractImageUrls(const QString &html)
{
    QStringList urls;
    if (html.isEmpty())
        return urls;

    static const QRegularExpression imgRe(QStringLiteral("<img\\b[^>]*>"),
                                          QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression attrAny(
        QStringLiteral("(?:data-actualsrc|data-original|data-default-watermark-src|data-src|src)"
                       "\\s*=\\s*[\"']([^\"']+)[\"']"),
        QRegularExpression::CaseInsensitiveOption);

    QRegularExpressionMatchIterator it = imgRe.globalMatch(html);
    while (it.hasNext()) {
        const QString tag = it.next().captured(0);

        // Collect every candidate attribute in priority order and take the
        // first real (non data:) URL. Zhihu puts the real picture in
        // data-actualsrc / data-original and a blank placeholder in src.
        QRegularExpressionMatchIterator ai = attrAny.globalMatch(tag);
        QString best;
        QString fallback;
        while (ai.hasNext()) {
            const QString u = ZhihuImageProvider::normalizeUrl(ai.next().captured(1));
            if (u.isEmpty())
                continue;
            if (u.contains(QStringLiteral("zhimg.com")) || u.endsWith(QStringLiteral(".gif"))) {
                best = u;
                break;
            }
            if (fallback.isEmpty())
                fallback = u;
        }
        const QString url = best.isEmpty() ? fallback : best;
        if (!url.isEmpty() && !urls.contains(url))
            urls.append(url);
    }
    return urls;
}

static QString pickBestImgUrl(const QString &tag)
{
    static const QRegularExpression attrActual(
        QStringLiteral("(?:data-actualsrc|data-original|data-default-watermark-src|data-src)"
                       "\\s*=\\s*[\"']([^\"']+)[\"']"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression attrSrc(
        QStringLiteral("\\bsrc\\s*=\\s*[\"']([^\"']+)[\"']"),
        QRegularExpression::CaseInsensitiveOption);

    const QRegularExpressionMatch mActual = attrActual.match(tag);
    if (mActual.hasMatch()) {
        const QString u = ZhihuImageProvider::normalizeUrl(mActual.captured(1));
        if (!u.isEmpty())
            return u;
    }
    const QRegularExpressionMatch mSrc = attrSrc.match(tag);
    if (mSrc.hasMatch()) {
        const QString u = ZhihuImageProvider::normalizeUrl(mSrc.captured(1));
        if (!u.isEmpty())
            return u;
    }
    return QString();
}

static QString cleanTextFragment(QString chunk)
{
    chunk.remove(QRegularExpression(QStringLiteral("</?figure[^>]*>"), QRegularExpression::CaseInsensitiveOption));
    chunk.replace(QRegularExpression(QStringLiteral("<figcaption[^>]*>"), QRegularExpression::CaseInsensitiveOption),
                  QStringLiteral("<p><i>"));
    chunk.replace(QRegularExpression(QStringLiteral("</figcaption>"), QRegularExpression::CaseInsensitiveOption),
                  QStringLiteral("</i></p>"));
    return chunk.trimmed();
}

QVariantList ZhihuClient::extractContentBlocks(const QString &html)
{
    QVariantList blocks;
    if (html.isEmpty())
        return blocks;

    QString out = html;
    out.remove(QRegularExpression(QStringLiteral("<script[^>]*>[\\s\\S]*?</script>"),
                                  QRegularExpression::CaseInsensitiveOption));
    out.remove(QRegularExpression(QStringLiteral("<style[^>]*>[\\s\\S]*?</style>"),
                                  QRegularExpression::CaseInsensitiveOption));
    out.remove(QRegularExpression(QStringLiteral("<iframe[^>]*>[\\s\\S]*?</iframe>"),
                                  QRegularExpression::CaseInsensitiveOption));
    out.remove(QRegularExpression(QStringLiteral("</?noscript>"),
                                  QRegularExpression::CaseInsensitiveOption));

    static const QRegularExpression imgRe(QStringLiteral("<img\\b[^>]*>"),
                                          QRegularExpression::CaseInsensitiveOption);

    int lastPos = 0;
    QString prevImgUrl;
    QString pendingText;
    QRegularExpressionMatchIterator it = imgRe.globalMatch(out);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        pendingText += out.mid(lastPos, match.capturedStart() - lastPos);
        lastPos = match.capturedEnd();

        const QString url = pickBestImgUrl(match.captured(0));
        if (url.isEmpty() || url == prevImgUrl)
            continue;
        prevImgUrl = url;

        const QString cleanedText = cleanTextFragment(pendingText);
        if (!stripToText(cleanedText).isEmpty()) {
            QVariantMap tb;
            tb.insert(QStringLiteral("type"), QStringLiteral("text"));
            tb.insert(QStringLiteral("text"), cleanedText);
            blocks.append(tb);
        }
        pendingText.clear();

        QVariantMap ib;
        ib.insert(QStringLiteral("type"), QStringLiteral("image"));
        ib.insert(QStringLiteral("url"), ZhihuImageProvider::fullUrl(url));
        ib.insert(QStringLiteral("source"), ZhihuImageProvider::thumbnailUrl(url));
        blocks.append(ib);
    }

    pendingText += out.mid(lastPos);
    const QString tailText = cleanTextFragment(pendingText);
    if (!stripToText(tailText).isEmpty()) {
        QVariantMap tb;
        tb.insert(QStringLiteral("type"), QStringLiteral("text"));
        tb.insert(QStringLiteral("text"), tailText);
        blocks.append(tb);
    }
    return blocks;
}

QVariantMap ZhihuClient::normalizeAnswer(const QVariantMap &target)
{
    const QVariantMap author = target.value(QStringLiteral("author")).toMap();
    const QVariantMap question = target.value(QStringLiteral("question")).toMap();
    QString content = sanitizeRichHtml(target.value(QStringLiteral("content")).toString());
    const QString excerpt = stripToText(target.value(QStringLiteral("excerpt")).toString());
    if (content.isEmpty() && !excerpt.isEmpty())
        content = QStringLiteral("<p>%1</p>").arg(excerpt.toHtmlEscaped());

    QVariantMap out;
    out.insert(QStringLiteral("id"), idString(target.value(QStringLiteral("id"))));
    out.insert(QStringLiteral("questionId"), idString(question.value(QStringLiteral("id"))));
    out.insert(QStringLiteral("questionTitle"), question.value(QStringLiteral("title")).toString());
    out.insert(QStringLiteral("authorName"), author.value(QStringLiteral("name")).toString());
    out.insert(QStringLiteral("authorHeadline"), author.value(QStringLiteral("headline")).toString());
    out.insert(QStringLiteral("authorAvatar"), author.value(QStringLiteral("avatar_url")).toString());
    out.insert(QStringLiteral("content"), content);

    // Images may live in content, in excerpt, or (for collapsed answers) only
    // in the excerpt HTML. Merge all sources, de-duplicated.
    QStringList imgs = extractImageUrls(target.value(QStringLiteral("content")).toString());
    const QStringList excerptImgs = extractImageUrls(target.value(QStringLiteral("excerpt")).toString());
    for (int i = 0; i < excerptImgs.size(); ++i) {
        if (!imgs.contains(excerptImgs.at(i)))
            imgs.append(excerptImgs.at(i));
    }
    const QString thumb = target.value(QStringLiteral("thumbnail")).toString();
    if (!thumb.isEmpty()) {
        QString t = thumb;
        if (t.startsWith(QStringLiteral("//")))
            t = QStringLiteral("https:") + t;
        if (!imgs.contains(t))
            imgs.prepend(t);
    }
    out.insert(QStringLiteral("images"), imgs);

    const QString rawContent = target.value(QStringLiteral("content")).toString();
    QVariantList blocks = extractContentBlocks(rawContent);
    if (blocks.isEmpty() && !content.isEmpty()) {
        QVariantMap tb;
        tb.insert(QStringLiteral("type"), QStringLiteral("text"));
        tb.insert(QStringLiteral("text"), content);
        blocks.append(tb);
    }
    bool hasImgBlock = false;
    for (int i = 0; i < blocks.size(); ++i) {
        if (blocks.at(i).toMap().value(QStringLiteral("type")) == QLatin1String("image")) {
            hasImgBlock = true;
            break;
        }
    }
    if (!hasImgBlock && !imgs.isEmpty()) {
        for (int i = 0; i < imgs.size(); ++i) {
            const QString u = ZhihuImageProvider::normalizeUrl(imgs.at(i));
            if (u.isEmpty())
                continue;
            QVariantMap ib;
            ib.insert(QStringLiteral("type"), QStringLiteral("image"));
            ib.insert(QStringLiteral("url"), ZhihuImageProvider::fullUrl(u));
            ib.insert(QStringLiteral("source"), ZhihuImageProvider::thumbnailUrl(u));
            blocks.append(ib);
        }
    }
    out.insert(QStringLiteral("blocks"), blocks);
    out.insert(QStringLiteral("blocksJson"),
               QString::fromUtf8(QJsonDocument(QJsonArray::fromVariantList(blocks)).toJson(QJsonDocument::Compact)));
    out.insert(QStringLiteral("excerpt"), excerpt);
    out.insert(QStringLiteral("voteupCount"), target.value(QStringLiteral("voteup_count")).toInt());
    out.insert(QStringLiteral("commentCount"), target.value(QStringLiteral("comment_count")).toInt());
    out.insert(QStringLiteral("createdTime"), target.value(QStringLiteral("created_time")).toInt());
    out.insert(QStringLiteral("isCollapsed"), target.value(QStringLiteral("is_collapsed")).toBool());
    return out;
}

QVariantMap ZhihuClient::normalizeComment(const QVariantMap &item)
{
    const QVariantMap authorWrap = item.value(QStringLiteral("author")).toMap();
    QVariantMap member = authorWrap.value(QStringLiteral("member")).toMap();
    if (member.isEmpty())
        member = authorWrap;

    int likes = item.value(QStringLiteral("like_count")).toInt();
    if (likes == 0)
        likes = item.value(QStringLiteral("vote_count")).toInt();

    QVariantMap out;
    out.insert(QStringLiteral("id"), idString(item.value(QStringLiteral("id"))));
    out.insert(QStringLiteral("authorName"), member.value(QStringLiteral("name")).toString());
    out.insert(QStringLiteral("content"), sanitizeRichHtml(item.value(QStringLiteral("content")).toString()));
    out.insert(QStringLiteral("createdTime"), item.value(QStringLiteral("created_time")).toInt());
    out.insert(QStringLiteral("childCount"), item.value(QStringLiteral("child_comment_count")).toInt());
    out.insert(QStringLiteral("likeCount"), likes);
    return out;
}

QVariantList ZhihuClient::normalizeFeedRows(const QVariantList &rows, const QString &source)
{
    QVariantList out;
    for (int i = 0; i < rows.size(); ++i) {
        const QVariantMap row = rows.at(i).toMap();
        QVariantMap target = row.value(QStringLiteral("target")).toMap();
        if (target.isEmpty())
            target = row;

        const QString type = target.value(QStringLiteral("type")).toString();
        const QVariantMap question = target.value(QStringLiteral("question")).toMap();
        const QVariantMap author = target.value(QStringLiteral("author")).toMap();

        QVariantMap item;
        if (type == QLatin1String("answer") || !question.isEmpty()) {
            const QString questionId = idString(question.value(QStringLiteral("id")));
            const QString answerId = idString(target.value(QStringLiteral("id")));
            const QString qTitle = question.value(QStringLiteral("title")).toString();
            item.insert(QStringLiteral("kind"),
                        questionId.isEmpty() ? QStringLiteral("answer") : QStringLiteral("question"));
            item.insert(QStringLiteral("id"), questionId.isEmpty() ? answerId : questionId);
            item.insert(QStringLiteral("answerId"), answerId);
            item.insert(QStringLiteral("title"), qTitle.isEmpty() ? target.value(QStringLiteral("title")).toString() : qTitle);

            if (!answerId.isEmpty() && !target.value(QStringLiteral("content")).toString().isEmpty())
                m_answerPreviews.insert(answerId, normalizeAnswer(target));
            if (!questionId.isEmpty()) {
                QVariantMap qPrev;
                qPrev.insert(QStringLiteral("id"), questionId);
                qPrev.insert(QStringLiteral("title"), item.value(QStringLiteral("title")).toString());
                qPrev.insert(QStringLiteral("excerpt"), stripToText(target.value(QStringLiteral("excerpt")).toString()));
                if (!answerId.isEmpty())
                    qPrev.insert(QStringLiteral("answer"), normalizeAnswer(target));
                m_questionPreviews.insert(questionId, qPrev);
            }
        } else if (type == QLatin1String("article")) {
            item.insert(QStringLiteral("kind"), QStringLiteral("article"));
            item.insert(QStringLiteral("id"), idString(target.value(QStringLiteral("id"))));
            item.insert(QStringLiteral("title"), target.value(QStringLiteral("title")).toString());
        } else {
            continue;
        }

        QString img = target.value(QStringLiteral("thumbnail")).toString();
        if (img.isEmpty())
            img = target.value(QStringLiteral("image_url")).toString();
        if (img.isEmpty())
            img = extractFirstImage(target.value(QStringLiteral("content")).toString());
        if (img.startsWith(QStringLiteral("//")))
            img = QStringLiteral("https:") + img;
        else if (img.startsWith(QStringLiteral("http://")))
            img = QStringLiteral("https://") + img.mid(7);

        item.insert(QStringLiteral("excerpt"),
                    stripToText(target.value(QStringLiteral("excerpt")).toString()).left(300));
        item.insert(QStringLiteral("image"), img);
        item.insert(QStringLiteral("author"), author.value(QStringLiteral("name")).toString());
        item.insert(QStringLiteral("headline"), author.value(QStringLiteral("headline")).toString());
        item.insert(QStringLiteral("avatar"), author.value(QStringLiteral("avatar_url")).toString());
        item.insert(QStringLiteral("votes"), target.value(QStringLiteral("voteup_count")).toInt());
        item.insert(QStringLiteral("comments"), target.value(QStringLiteral("comment_count")).toInt());
        item.insert(QStringLiteral("time"), target.value(QStringLiteral("created_time")).toInt());
        item.insert(QStringLiteral("source"), source);
        if (!item.value(QStringLiteral("title")).toString().isEmpty())
            out.append(item);
    }
    return out;
}

void ZhihuClient::dumpError(const QString &op, const QByteArray &data, int status)
{
    qWarning() << "zhihu request failed" << op << status << data.left(240);
}

// --------------------------------------------------------------------------
// Response dispatch
// --------------------------------------------------------------------------

void ZhihuClient::onFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;
    const Ctx ctx = m_pending.take(reply);
    handle(reply, ctx);
    reply->deleteLater();
}

void ZhihuClient::handle(QNetworkReply *reply, Ctx ctx)
{
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray data = reply->readAll();

    if (ctx.op == QLatin1String("bootstrap")) {
        m_jar->save();
        refreshSession(true);
        return;
    }

    if (reply->error() != QNetworkReply::NoError && status == 0) {
        if (ctx.op == QLatin1String("recommend") && !ctx.isFallback && ctx.accumulated.isEmpty()) {
            Ctx fb = ctx;
            fb.isFallback = true;
            getWeb(QStringLiteral("/api/v3/explore/guest/feeds?limit=30&ws_qiangzhisafe=0"), fb);
            return;
        }
        setBusy(false);
        emit failed(ctx.op, reply->errorString(), 0);
        return;
    }

    bool ok = false;
    QVariantMap object = parseObject(data, &ok);

    if (status >= 400 || !ok) {
        if (ctx.op == QLatin1String("recommend") && !ctx.isFallback && ctx.accumulated.isEmpty()) {
            Ctx fb = ctx;
            fb.isFallback = true;
            getWeb(QStringLiteral("/api/v3/explore/guest/feeds?limit=30&ws_qiangzhisafe=0"), fb);
            return;
        }
        setBusy(false);
        dumpError(ctx.op, data, status);
        if (ctx.op == QLatin1String("post_comment")) {
            emit commentPosted(false, describeError(status, object), ctx.replyTo);
            return;
        }
        if (ctx.op == QLatin1String("publish_answer")) {
            emit answerPublished(false, describeError(status, object));
            return;
        }
        emit failed(ctx.op, describeError(status, object), status);
        return;
    }

    m_jar->save();
    refreshSession(true);

    if (ctx.op == QLatin1String("hot")) {
        setBusy(false);
        QVariantList out;
        const QVariantList rows = parseArray(object, QStringLiteral("data"));
        for (int i = 0; i < rows.size(); ++i) {
            const QVariantMap row = rows.at(i).toMap();
            const QVariantMap target = row.value(QStringLiteral("target")).toMap();
            if (target.isEmpty())
                continue;
            QVariantMap item;
            const QVariantMap titleArea = target.value(QStringLiteral("title_area")).toMap();
            const QVariantMap excerptArea = target.value(QStringLiteral("excerpt_area")).toMap();
            const QVariantMap metricsArea = target.value(QStringLiteral("metrics_area")).toMap();
            const QVariantMap imageArea = target.value(QStringLiteral("image_area")).toMap();
            const QVariantMap link = target.value(QStringLiteral("link")).toMap();
            const QString linkUrl = link.value(QStringLiteral("url")).toString();
            const QString qId = linkUrl.section(QLatin1Char('/'), -1);
            const QString title = titleArea.value(QStringLiteral("text")).toString();
            const QString excerpt = excerptArea.value(QStringLiteral("text")).toString();
            QString img = imageArea.value(QStringLiteral("url")).toString();
            if (img.startsWith(QStringLiteral("http://")))
                img = QStringLiteral("https://") + img.mid(7);

            item.insert(QStringLiteral("kind"), QStringLiteral("question"));
            item.insert(QStringLiteral("id"), qId);
            item.insert(QStringLiteral("title"), title);
            item.insert(QStringLiteral("excerpt"), excerpt);
            item.insert(QStringLiteral("metrics"), metricsArea.value(QStringLiteral("text")).toString());
            item.insert(QStringLiteral("image"), img);
            item.insert(QStringLiteral("rank"), i + 1);

            if (!qId.isEmpty() && !title.isEmpty()) {
                QVariantMap qPrev;
                qPrev.insert(QStringLiteral("id"), qId);
                qPrev.insert(QStringLiteral("title"), title);
                qPrev.insert(QStringLiteral("excerpt"), excerpt);
                m_questionPreviews.insert(qId, qPrev);
                out.append(item);
            }
        }
        emit feedReady(QStringLiteral("hot"), out, QString(), true);
        return;
    }

    if (ctx.op == QLatin1String("recommend")) {
        QVariantList rows = parseArray(object, QStringLiteral("dataV1"));
        if (rows.isEmpty())
            rows = parseArray(object, QStringLiteral("data"));
        const QVariantList batch = normalizeFeedRows(rows, QStringLiteral("recommend"));
        for (int i = 0; i < batch.size(); ++i) {
            const QVariantMap item = batch.at(i).toMap();
            const QString key = item.value(QStringLiteral("kind")).toString()
                              + QLatin1Char(':') + item.value(QStringLiteral("id")).toString();
            if (!ctx.seenKeys.contains(key)) {
                ctx.seenKeys.insert(key);
                ctx.accumulated.append(item);
            }
        }

        const QString next = pagingNext(object);
        const bool isEnd = pagingEnd(object);
        if (!isEnd && !next.isEmpty() && next != ctx.nextUrl
            && ctx.accumulated.size() < ctx.batchTarget && ctx.batchPagesLeft > 1 && !rows.isEmpty()) {
            ctx.nextUrl = next;
            ctx.batchPagesLeft -= 1;
            fetchRecommendPage(ctx);
            return;
        }

        setBusy(false);
        emit feedReady(QStringLiteral("recommend"), ctx.accumulated, isEnd ? QString() : next, isEnd);
        return;
    }

    if (ctx.op == QLatin1String("following")) {
        setBusy(false);
        QVariantList rows = parseArray(object, QStringLiteral("dataV1"));
        if (rows.isEmpty())
            rows = parseArray(object, QStringLiteral("data"));
        const QVariantList out = normalizeFeedRows(rows, QStringLiteral("following"));
        emit feedReady(QStringLiteral("following"), out, pagingNext(object), pagingEnd(object));
        return;
    }

    if (ctx.op == QLatin1String("search")) {
        setBusy(false);
        QVariantList out;
        const QVariantList rows = parseArray(object, QStringLiteral("data"));
        for (int i = 0; i < rows.size(); ++i) {
            const QVariantMap row = rows.at(i).toMap();
            QVariantMap object2 = row.value(QStringLiteral("object")).toMap();
            if (object2.isEmpty())
                continue;
            const QString type = object2.value(QStringLiteral("type")).toString();
            const QVariantMap question = object2.value(QStringLiteral("question")).toMap();
            const QVariantMap author = object2.value(QStringLiteral("author")).toMap();
            QVariantMap item;
            if (type == QLatin1String("answer")) {
                const QString questionId = idString(question.value(QStringLiteral("id")));
                const QString answerId = idString(object2.value(QStringLiteral("id")));
                const QString qTitle = stripToText(question.value(QStringLiteral("name")).toString());
                item.insert(QStringLiteral("kind"),
                            questionId.isEmpty() ? QStringLiteral("answer") : QStringLiteral("question"));
                item.insert(QStringLiteral("id"), questionId.isEmpty() ? answerId : questionId);
                item.insert(QStringLiteral("answerId"), answerId);
                item.insert(QStringLiteral("title"), qTitle);
                if (!questionId.isEmpty()) {
                    QVariantMap qPrev;
                    qPrev.insert(QStringLiteral("id"), questionId);
                    qPrev.insert(QStringLiteral("title"), qTitle);
                    qPrev.insert(QStringLiteral("excerpt"), stripToText(object2.value(QStringLiteral("excerpt")).toString()));
                    m_questionPreviews.insert(questionId, qPrev);
                }
            } else if (type == QLatin1String("article")) {
                item.insert(QStringLiteral("kind"), QStringLiteral("article"));
                item.insert(QStringLiteral("id"), idString(object2.value(QStringLiteral("id"))));
                item.insert(QStringLiteral("title"), stripToText(object2.value(QStringLiteral("title")).toString()));
            } else {
                continue;
            }
            item.insert(QStringLiteral("excerpt"),
                        stripToText(object2.value(QStringLiteral("excerpt")).toString()).left(300));
            item.insert(QStringLiteral("author"), author.value(QStringLiteral("name")).toString());
            item.insert(QStringLiteral("votes"), object2.value(QStringLiteral("voteup_count")).toInt());
            if (!item.value(QStringLiteral("title")).toString().isEmpty())
                out.append(item);
        }
        emit searchReady(out, pagingNext(object), pagingEnd(object));
        return;
    }

    if (ctx.op == QLatin1String("question")) {
        setBusy(false);
        QVariantMap out;
        out.insert(QStringLiteral("id"), idString(object.value(QStringLiteral("id"))));
        out.insert(QStringLiteral("title"), object.value(QStringLiteral("title")).toString());
        out.insert(QStringLiteral("detail"), sanitizeRichHtml(object.value(QStringLiteral("detail")).toString()));
        out.insert(QStringLiteral("detailImages"), extractImageUrls(object.value(QStringLiteral("detail")).toString()));
        out.insert(QStringLiteral("detailBlocks"), extractContentBlocks(object.value(QStringLiteral("detail")).toString()));
        out.insert(QStringLiteral("excerpt"), stripToText(object.value(QStringLiteral("excerpt")).toString()));
        out.insert(QStringLiteral("answerCount"), object.value(QStringLiteral("answer_count")).toInt());
        out.insert(QStringLiteral("followerCount"), object.value(QStringLiteral("follower_count")).toInt());
        out.insert(QStringLiteral("visitCount"), object.value(QStringLiteral("visit_count")).toInt());
        emit questionReady(out);
        return;
    }

    if (ctx.op == QLatin1String("answers")) {
        setBusy(false);
        QVariantList out;
        const QVariantList rows = parseArray(object, QStringLiteral("data"));
        for (int i = 0; i < rows.size(); ++i) {
            const QVariantMap row = rows.at(i).toMap();
            QVariantMap target = row.value(QStringLiteral("target")).toMap();
            if (target.isEmpty())
                target = row;
            if (target.value(QStringLiteral("content")).toString().isEmpty()
                && target.value(QStringLiteral("excerpt")).toString().isEmpty())
                continue;
            out.append(normalizeAnswer(target));
        }
        emit answersReady(out, pagingNext(object), pagingEnd(object));
        return;
    }

    if (ctx.op == QLatin1String("answer")) {
        setBusy(false);
        emit answerReady(normalizeAnswer(object));
        return;
    }

    if (ctx.op == QLatin1String("comments")) {
        setBusy(false);
        QVariantList out;
        const QVariantList rows = parseArray(object, QStringLiteral("data"));
        for (int i = 0; i < rows.size(); ++i) {
            const QVariantMap row = rows.at(i).toMap();
            if (!row.value(QStringLiteral("is_delete")).toBool())
                out.append(normalizeComment(row));
        }
        emit commentsReady(ctx.targetId, out, pagingNext(object), pagingEnd(object));
        return;
    }

    if (ctx.op == QLatin1String("comment_reply")) {
        setBusy(false);
        QVariantList out;
        const QVariantList rows = parseArray(object, QStringLiteral("data"));
        for (int i = 0; i < rows.size(); ++i) {
            const QVariantMap row = rows.at(i).toMap();
            if (!row.value(QStringLiteral("is_delete")).toBool())
                out.append(normalizeComment(row));
        }
        emit repliesReady(ctx.targetId, out, pagingNext(object), pagingEnd(object));
        return;
    }

    if (ctx.op == QLatin1String("post_comment")) {
        setBusy(false);
        emit commentPosted(true, QStringLiteral("评论已发布"), ctx.replyTo);
        return;
    }

    if (ctx.op == QLatin1String("publish_draft")) {
        // Step 2 of publishing: submit /api/v4/content/publish
        const QString traceId = QStringLiteral("%1,%2")
                                    .arg(QDateTime::currentMSecsSinceEpoch())
                                    .arg(QUuid::createUuid().toString().mid(1, 36));
        QVariantMap businessMap;
        businessMap.insert(QStringLiteral("is_paid_column"), false);
        businessMap.insert(QStringLiteral("is_report"), false);
        businessMap.insert(QStringLiteral("push_activity"), true);
        businessMap.insert(QStringLiteral("table_of_contents_enabled"), false);
        businessMap.insert(QStringLiteral("disclaimer_status"), QStringLiteral("close"));
        businessMap.insert(QStringLiteral("disclaimer_type"), QStringLiteral("none"));

        QVariantMap extraInfo;
        extraInfo.insert(QStringLiteral("question_id"), ctx.questionId);
        extraInfo.insert(QStringLiteral("publisher"), QStringLiteral("pc"));
        extraInfo.insert(QStringLiteral("include"), QString::fromLatin1(ANSWER_INCLUDE));
        extraInfo.insert(QStringLiteral("pc_business_params"),
                         QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(businessMap))
                                               .toJson(QJsonDocument::Compact)));

        QVariantMap publish;
        publish.insert(QStringLiteral("traceId"), traceId);
        QVariantMap draft;
        draft.insert(QStringLiteral("isPublished"), false);
        draft.insert(QStringLiteral("disabled"), 1);
        QVariantMap hybrid;
        hybrid.insert(QStringLiteral("html"), ctx.htmlBody);
        hybrid.insert(QStringLiteral("textLength"), stripToText(ctx.htmlBody).length());

        QVariantMap dataMap;
        dataMap.insert(QStringLiteral("publish"), publish);
        dataMap.insert(QStringLiteral("hybridInfo"), QVariantMap());
        dataMap.insert(QStringLiteral("draft"), draft);
        dataMap.insert(QStringLiteral("extra_info"), extraInfo);
        dataMap.insert(QStringLiteral("hybrid"), hybrid);
        dataMap.insert(QStringLiteral("reprint"), QVariantMap());
        dataMap.insert(QStringLiteral("commentsPermission"), QVariantMap());
        dataMap.insert(QStringLiteral("publishSwitch"), QVariantMap());
        dataMap.insert(QStringLiteral("toFollower"), QVariantMap());

        QVariantMap req;
        req.insert(QStringLiteral("action"), QStringLiteral("answer"));
        req.insert(QStringLiteral("data"), dataMap);

        const QByteArray body = QJsonDocument(QJsonObject::fromVariantMap(req)).toJson(QJsonDocument::Compact);
        Ctx nextCtx;
        nextCtx.op = QStringLiteral("publish_answer");
        nextCtx.questionId = ctx.questionId;
        postWebJson(QStringLiteral("/api/v4/content/publish"), body, nextCtx);
        return;
    }

    if (ctx.op == QLatin1String("publish_answer")) {
        setBusy(false);
        emit answerPublished(true, QStringLiteral("回答已发布"));
        return;
    }

    if (ctx.op == QLatin1String("me")) {
        setBusy(false);
        m_userName = object.value(QStringLiteral("name")).toString();
        m_userAvatar = object.value(QStringLiteral("avatar_url")).toString();
        emit sessionChanged();
        return;
    }

    setBusy(false);
}

// --------------------------------------------------------------------------
// Public API
// --------------------------------------------------------------------------

void ZhihuClient::loadHot()
{
    setBusy(true);
    Ctx ctx;
    ctx.op = QStringLiteral("hot");
    getApp(QStringLiteral("/topstory/hot-list"), QStringLiteral("limit=50"), ctx);
}

void ZhihuClient::fetchRecommendPage(const Ctx &ctx)
{
    if (!ctx.nextUrl.isEmpty()) {
        const QUrl nextTarget(ctx.nextUrl);
        const bool isWeb = (nextTarget.host() == QLatin1String("www.zhihu.com"));
        getFullUrl(nextTarget, isWeb, ctx);
        return;
    }
    if (m_jar->hasSession()) {
        getWeb(QStringLiteral("/api/v3/feed/topstory/recommend?desktop=true&page_number=1&limit=15&action=down&ad_interval=-1"),
               ctx);
        return;
    }
    const QString query = QStringLiteral(
        "action=down&ad_interval=-10&after_id=0&end_offset=0&page_number=1"
        "&start_type=cold&refresh_scene=0&device=pad&short_container_setting_value=0"
        "&include_guide_relation=false&is_feed_first_request=1");
    getApp(QStringLiteral("/topstory/recommend"), query, ctx);
}

void ZhihuClient::loadRecommend(const QString &nextUrl)
{
    setBusy(true);
    Ctx ctx;
    ctx.op = QStringLiteral("recommend");
    ctx.nextUrl = nextUrl;
    // Show the first page immediately so the list appears fast. Additional items
    // come from the "load more" footer (which passes the paging.next URL).
    ctx.batchTarget = nextUrl.isEmpty() ? 15 : 15;
    ctx.batchPagesLeft = 1;
    fetchRecommendPage(ctx);
}

void ZhihuClient::loadFollowing(const QString &nextUrl)
{
    if (!m_jar->hasSession()) {
        setBusy(false);
        emit failed(QStringLiteral("following"), QStringLiteral("关注动态需要登录知乎账号"), 401);
        return;
    }
    setBusy(true);
    Ctx ctx;
    ctx.op = QStringLiteral("following");
    ctx.nextUrl = nextUrl;
    if (!nextUrl.isEmpty()) {
        const QUrl nextTarget(nextUrl);
        getFullUrl(nextTarget, nextTarget.host() == QLatin1String("www.zhihu.com"), ctx);
        return;
    }
    getWeb(QStringLiteral("/api/v3/moments?limit=15&desktop=true"), ctx);
}

void ZhihuClient::search(const QString &query, int offset)
{
    setBusy(true);
    const QString path = QStringLiteral("/api/v4/search_v3?t=general&q=%1&correction=1&offset=%2"
                                        "&limit=20&search_source=Normal")
                             .arg(QString::fromUtf8(QUrl::toPercentEncoding(query)))
                             .arg(offset);
    Ctx ctx;
    ctx.op = QStringLiteral("search");
    getWeb(path, ctx);
}

void ZhihuClient::loadQuestion(const QString &id)
{
    setBusy(true);
    const QString path = QStringLiteral("/api/v4/questions/%1?include=%2")
                             .arg(id, QString::fromLatin1(QUESTION_INCLUDE));
    Ctx ctx;
    ctx.op = QStringLiteral("question");
    ctx.targetId = id;
    getWeb(path, ctx);
}

void ZhihuClient::loadAnswers(const QString &questionId, int offset, const QString &sortBy)
{
    setBusy(true);
    const QString sort = sortBy.isEmpty() ? QStringLiteral("default") : sortBy;
    const QString path = QStringLiteral("/api/v4/questions/%1/answers?limit=8&offset=%2"
                                        "&sort_by=%3&platform=desktop&include=%4")
                             .arg(questionId)
                             .arg(offset)
                             .arg(sort, QString::fromLatin1(ANSWER_LIST_INCLUDE));
    Ctx ctx;
    ctx.op = QStringLiteral("answers");
    ctx.targetId = questionId;
    getWeb(path, ctx);
}

void ZhihuClient::loadAnswer(const QString &answerId)
{
    setBusy(true);
    const QString path = QStringLiteral("/api/v4/answers/%1?include=%2")
                             .arg(answerId, QString::fromLatin1(ANSWER_INCLUDE));
    Ctx ctx;
    ctx.op = QStringLiteral("answer");
    ctx.targetId = answerId;
    getWeb(path, ctx);
}

void ZhihuClient::loadComments(const QString &answerId, const QString &offset)
{
    setBusy(true);
    const QString path = QStringLiteral("/api/v4/comment_v5/answers/%1/root_comment"
                                        "?order_by=score&limit=20&offset=%2")
                             .arg(answerId, QString::fromUtf8(QUrl::toPercentEncoding(offset)));
    Ctx ctx;
    ctx.op = QStringLiteral("comments");
    ctx.targetId = answerId;
    getWeb(path, ctx);
}

void ZhihuClient::loadReplies(const QString &commentId, const QString &offset)
{
    setBusy(true);
    const QString path = QStringLiteral("/api/v4/comment_v5/comment/%1/child_comment"
                                        "?order_by=ts&limit=20&offset=%2")
                             .arg(commentId, QString::fromUtf8(QUrl::toPercentEncoding(offset)));
    Ctx ctx;
    ctx.op = QStringLiteral("comment_reply");
    ctx.targetId = commentId;
    getWeb(path, ctx);
}

void ZhihuClient::postComment(const QString &answerId, const QString &text, const QString &replyTo)
{
    if (!m_jar->hasSession()) {
        emit commentPosted(false, QStringLiteral("请先登录知乎"), replyTo);
        return;
    }
    if (text.trimmed().isEmpty()) {
        emit commentPosted(false, QStringLiteral("评论内容不能为空"), replyTo);
        return;
    }
    setBusy(true);
    QVariantMap payload;
    payload.insert(QStringLiteral("content"), text.trimmed());
    payload.insert(QStringLiteral("type"), QStringLiteral("comment"));
    if (!replyTo.isEmpty())
        payload.insert(QStringLiteral("reply_comment_id"), replyTo);
    const QByteArray body = QJsonDocument(QJsonObject::fromVariantMap(payload)).toJson(QJsonDocument::Compact);
    const QString path = QStringLiteral("/api/v4/comment_v5/answers/%1/comment").arg(answerId);
    Ctx ctx;
    ctx.op = QStringLiteral("post_comment");
    ctx.targetId = answerId;
    ctx.replyTo = replyTo;
    postWebJson(path, body, ctx);
}

void ZhihuClient::publishAnswer(const QString &questionId, const QString &text)
{
    if (!m_jar->hasSession()) {
        emit answerPublished(false, QStringLiteral("请先登录知乎"));
        return;
    }
    if (text.trimmed().isEmpty()) {
        emit answerPublished(false, QStringLiteral("回答内容不能为空"));
        return;
    }
    setBusy(true);

    QString html;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (int i = 0; i < lines.size(); ++i) {
        const QString line = lines.at(i).trimmed();
        if (line.isEmpty())
            continue;
        QString escaped = line;
        escaped.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
        escaped.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
        escaped.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
        html += QStringLiteral("<p>%1</p>").arg(escaped);
    }

    QVariantMap settingsMap;
    settingsMap.insert(QStringLiteral("reshipment_settings"), QStringLiteral("allowed"));
    settingsMap.insert(QStringLiteral("comment_permission"), QStringLiteral("all"));
    settingsMap.insert(QStringLiteral("can_reward"), false);
    settingsMap.insert(QStringLiteral("tagline"), QString());
    settingsMap.insert(QStringLiteral("disclaimer_status"), QStringLiteral("close"));
    settingsMap.insert(QStringLiteral("disclaimer_type"), QStringLiteral("none"));
    settingsMap.insert(QStringLiteral("table_of_contents_enabled"), false);

    QVariantMap draftReq;
    draftReq.insert(QStringLiteral("content"), html);
    draftReq.insert(QStringLiteral("draft_type"), QStringLiteral("normal"));
    draftReq.insert(QStringLiteral("delta_time"), 0);
    draftReq.insert(QStringLiteral("settings"), settingsMap);

    const QByteArray draftBody = QJsonDocument(QJsonObject::fromVariantMap(draftReq)).toJson(QJsonDocument::Compact);
    const QString draftPath = QStringLiteral("/api/v4/questions/%1/draft").arg(questionId);
    Ctx ctx;
    ctx.op = QStringLiteral("publish_draft");
    ctx.questionId = questionId;
    ctx.htmlBody = html;
    postWebJson(draftPath, draftBody, ctx);
}

void ZhihuClient::loadMe()
{
    if (!m_jar->hasSession())
        return;
    setBusy(true);
    Ctx ctx;
    ctx.op = QStringLiteral("me");
    getWeb(QStringLiteral("/api/v4/me?include=is_realname,name,avatar_url,url_token,headline"), ctx);
}

bool ZhihuClient::importCookies(const QString &cookieHeader)
{
    if (!m_jar->importFromHeader(cookieHeader))
        return false;
    refreshSession(true);
    loadMe();
    return true;
}

bool ZhihuClient::importFromMozillaCookies()
{
    if (m_jar->importFromMozillaDb(mozillaCookiePath())) {
        refreshSession(true);
        loadMe();
        return true;
    }
    return false;
}

QString ZhihuClient::mozillaCookiePath() const
{
    // Sailfish's embedded WebEngine keeps its Mozilla profile under
    // $XDG_CACHE_HOME, NOT $XDG_DATA_HOME. Verified on device:
    //   /home/defaultuser/.cache/org.zhihuweb/zhihu_sailfish/.mozilla/cookies.sqlite
    const QString cacheRoot = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation);
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    const QString appName = QCoreApplication::applicationName();

    QStringList candidates;
    if (!cacheRoot.isEmpty()) {
        candidates << cacheRoot + QStringLiteral("/org.zhihuweb/") + appName
                          + QStringLiteral("/.mozilla/cookies.sqlite");
        candidates << cacheRoot + QStringLiteral("/zhihu_sailfish/.mozilla/cookies.sqlite");
    }
    if (!home.isEmpty())
        candidates << home + QStringLiteral("/.cache/org.zhihuweb/zhihu_sailfish/.mozilla/cookies.sqlite");

    for (int i = 0; i < candidates.size(); ++i) {
        if (QFileInfo::exists(candidates.at(i)))
            return candidates.at(i);
    }
    return candidates.isEmpty() ? QString() : candidates.first();
}

void ZhihuClient::signOut()
{
    m_jar->clearAll();
    m_userName.clear();
    m_userAvatar.clear();
    m_signedIn = false;
    emit sessionChanged();
}

QVariantMap ZhihuClient::cachedQuestionPreview(const QString &questionId) const
{
    return m_questionPreviews.value(questionId);
}

QVariantMap ZhihuClient::cachedAnswerPreview(const QString &answerId) const
{
    return m_answerPreviews.value(answerId);
}

QString ZhihuClient::imageSource(const QString &rawUrl, bool thumbnail) const
{
    // Return a direct https CDN URL so QML's Image loads it on the main thread
    // via the QML engine's own (reliable, non-deadlocking) network stack.
    // The previous QQuickImageProvider fetched on worker threads and deadlocked.
    const QString u = thumbnail ? ZhihuImageProvider::thumbnailUrl(rawUrl)
                                : ZhihuImageProvider::fullUrl(rawUrl);
    return u;
}
