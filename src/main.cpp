#include <QtQuick>
#include <QFile>
#include <QDebug>
#include <sailfishapp.h>

#include "zhihuclient.h"
#include "zhihuimageprovider.h"

int main(int argc, char *argv[])
{
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    app->setOrganizationName(QStringLiteral("org.zhihuweb"));
    app->setApplicationName(QStringLiteral("zhihu_sailfish"));

    QScopedPointer<QQuickView> view(SailfishApp::createView());

    view->engine()->addImageProvider(QStringLiteral("zhihu"), new ZhihuImageProvider());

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
