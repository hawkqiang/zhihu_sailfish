#include <QtQuick>
#include <QFile>
#include <QDebug>
#include <QDateTime>
#include <QMutex>
#include <cstdio>
#include <sailfishapp.h>

#include "zhihuclient.h"
#include "zhihuimageprovider.h"

static QMutex g_logMutex;
static void zhihuMessageHandler(QtMsgType type, const QMessageLogContext &, const QString &msg)
{
    // Keep a small rolling diagnostics file for warnings/errors only.
    if (type != QtWarningMsg && type != QtCriticalMsg && type != QtFatalMsg)
        return;
    QMutexLocker lock(&g_logMutex);
    if (FILE *f = fopen("/tmp/zh_dbg.log", "a")) {
        const char *lvl = "WARN";
        if (type == QtCriticalMsg) lvl = "CRIT";
        else if (type == QtFatalMsg) lvl = "FATAL";
        fprintf(f, "%s %s %s\n",
                qPrintable(QDateTime::currentDateTime().toString("HH:mm:ss.zzz")),
                lvl, qPrintable(msg));
        fflush(f);
        fclose(f);
    }
}

int main(int argc, char *argv[])
{
    qInstallMessageHandler(zhihuMessageHandler);
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    app->setOrganizationName(QStringLiteral("org.zhihuweb"));
    app->setApplicationName(QStringLiteral("zhihu_sailfish"));

    QScopedPointer<QQuickView> view(SailfishApp::createView());

    // NOTE: images are loaded by QML's Image element directly from the Zhihu
    // CDN (main-thread, reliable). The old QQuickImageProvider performed network
    // fetches on worker threads and deadlocked, so it is no longer registered.


    ZhihuClient client;
    view->rootContext()->setContextProperty(QStringLiteral("zhihu"), &client);

    const QString qmlPath = SailfishApp::pathTo(QStringLiteral("qml/zhihu_sailfish.qml")).toLocalFile();
    qWarning() << "[zhihu] qml path:" << qmlPath << "exists:" << QFile::exists(qmlPath);

    view->setSource(QUrl::fromLocalFile(qmlPath));

    if (view->status() == QQuickView::Error) {
        const QList<QQmlError> errors = view->errors();
        for (int i = 0; i < errors.size(); ++i)
            qWarning() << "[zhihu] QML ERROR:" << errors.at(i).toString();
    } else {
        qWarning() << "[zhihu] qml loaded ok, status=" << view->status();
    }

    view->show();

    return app->exec();
}
