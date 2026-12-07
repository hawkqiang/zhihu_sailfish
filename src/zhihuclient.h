#ifndef ZHIHUCLIENT_H
#define ZHIHUCLIENT_H

#include <QObject>
#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QNetworkCookieJar>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

class ZhihuCookieJar : public QNetworkCookieJar
{
    Q_OBJECT
public:
    explicit ZhihuCookieJar(QObject *parent = 0);
    void load();
    void save() const;
    QString header(const QUrl &url) const;
    QString value(const QString &name) const;
    bool hasSession() const;
    bool importFromHeader(const QString &cookieHeader);
    bool importFromMozillaDb(const QString &dbPath);
    void clearAll();
};

class ZhihuClient : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool signedIn READ signedIn NOTIFY sessionChanged)
    Q_PROPERTY(QString userName READ userName NOTIFY sessionChanged)
    Q_PROPERTY(QString userAvatar READ userAvatar NOTIFY sessionChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit ZhihuClient(QObject *parent = 0);

    bool signedIn() const { return m_signedIn; }
    QString userName() const { return m_userName; }
    QString userAvatar() const { return m_userAvatar; }
    bool busy() const { return m_busy; }

    Q_INVOKABLE void loadHot();
    Q_INVOKABLE void loadRecommend(const QString &nextUrl = QString());
    Q_INVOKABLE void loadFollowing(const QString &nextUrl = QString());
    Q_INVOKABLE void search(const QString &query, int offset = 0);
    Q_INVOKABLE void loadQuestion(const QString &id);
    Q_INVOKABLE void loadAnswers(const QString &questionId, int offset = 0, const QString &sortBy = QString());
    Q_INVOKABLE void loadAnswer(const QString &answerId);
    Q_INVOKABLE void loadComments(const QString &answerId, const QString &offset = QString());
    Q_INVOKABLE void loadReplies(const QString &commentId, const QString &offset = QString());
    Q_INVOKABLE void postComment(const QString &answerId, const QString &text, const QString &replyTo = QString());
    Q_INVOKABLE void publishAnswer(const QString &questionId, const QString &text);
    Q_INVOKABLE void loadMe();
    Q_INVOKABLE bool importCookies(const QString &cookieHeader);
    Q_INVOKABLE bool importFromMozillaCookies();
    Q_INVOKABLE void signOut();

    Q_INVOKABLE QVariantMap cachedQuestionPreview(const QString &questionId) const;
    Q_INVOKABLE QVariantMap cachedAnswerPreview(const QString &answerId) const;
    Q_INVOKABLE QString imageSource(const QString &rawUrl, bool thumbnail = false) const;

signals:
    void feedReady(const QString &feedName, const QVariantList &items, const QString &next, bool isEnd);
    void searchReady(const QVariantList &items, const QString &next, bool isEnd);
    void questionReady(const QVariantMap &question);
    void answersReady(const QVariantList &items, const QString &next, bool isEnd);
    void answerReady(const QVariantMap &answer);
    void commentsReady(const QString &answerId, const QVariantList &items, const QString &next, bool isEnd);
    void repliesReady(const QString &commentId, const QVariantList &items, const QString &next, bool isEnd);
    void commentPosted(bool ok, const QString &message, const QString &replyTo);
    void answerPublished(bool ok, const QString &message);
    void sessionChanged();
    void busyChanged();
    void failed(const QString &operation, const QString &message, int status);

private slots:
    void onFinished();

private:
    struct Ctx {
        QString op;
        QString targetId;
        QString nextUrl;
        QString questionId;
        QString htmlBody;
        QString replyTo;
        int batchPagesLeft;
        int batchTarget;
        QVariantList accumulated;
        QSet<QString> seenKeys;
        bool isFallback;

        Ctx() : batchPagesLeft(0), batchTarget(0), isFallback(false) {}
    };

    void bootstrapCookies();
    QString mozillaCookiePath() const;
    void fetchRecommendPage(const Ctx &ctx);
    QNetworkReply *getWeb(const QString &path, const Ctx &ctx);
    QNetworkReply *getApp(const QString &path, const QString &query, const Ctx &ctx);
    QNetworkReply *getFullUrl(const QUrl &url, bool useWebHeaders, const Ctx &ctx);
    QNetworkReply *postWebJson(const QString &path, const QByteArray &body, const Ctx &ctx);
    void applyWebHeaders(QNetworkRequest &request, const QString &path) const;
    void applyAppHeaders(QNetworkRequest &request, const QString &path) const;
    void handle(QNetworkReply *reply, Ctx ctx);
    void setBusy(bool value);
    void refreshSession(bool notify);

    static QByteArray quoteLargeJsonInts(const QByteArray &json);
    static QVariantMap parseObject(const QByteArray &data, bool *ok = 0);
    static QVariantList parseArray(const QVariantMap &object, const QString &key);
    static QString idString(const QVariant &v);
    static QString pagingNext(const QVariantMap &object);
    static bool pagingEnd(const QVariantMap &object);
    static QString describeError(int status, const QVariantMap &payload);
    static QString stripToText(const QString &html);
    static QString sanitizeRichHtml(const QString &html);
    static QStringList extractImageUrls(const QString &html);
    static QVariantList extractContentBlocks(const QString &html);
    static QString extractFirstImage(const QString &html);
    static QVariantMap normalizeAnswer(const QVariantMap &target);
    static QVariantMap normalizeComment(const QVariantMap &item);
    QVariantList normalizeFeedRows(const QVariantList &rows, const QString &source);
    void dumpError(const QString &op, const QByteArray &data, int status);

    QNetworkAccessManager m_net;
    ZhihuCookieJar *m_jar;
    QHash<QNetworkReply *, Ctx> m_pending;
    QHash<QString, QVariantMap> m_questionPreviews;
    QHash<QString, QVariantMap> m_answerPreviews;
    QString m_userName;
    QString m_userAvatar;
    bool m_signedIn;
    bool m_busy;
};

#endif // ZHIHUCLIENT_H
