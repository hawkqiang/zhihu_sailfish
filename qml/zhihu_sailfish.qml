import QtQuick 2.2
import Sailfish.Silica 1.0

import "pages"
import "cover"

ApplicationWindow {
    id: app
    cover: Component { CoverPage { } }
    allowedOrientations: Orientation.All

    function openLoginPage() {
        var comp = Qt.createComponent(Qt.resolvedUrl("pages/LoginWebPage.qml"))
        if (comp.status === Component.Ready) {
            pageStack.push(comp)
            return true
        }
        console.log("[zhihu] LoginWebPage unavailable:", comp.errorString())
        pageStack.push(Qt.resolvedUrl("pages/SettingsPage.qml"), {
            errorText: "当前系统缺少 Sailfish.WebView，请使用下方 Cookie 导入登录"
        })
        return false
    }

    function openWebPage(url, title) {
        var comp = Qt.createComponent(Qt.resolvedUrl("pages/WebBrowserPage.qml"))
        if (comp.status === Component.Ready) {
            pageStack.push(comp, { pageUrl: url, pageTitle: title || "知乎网页" })
            return true
        }
        Qt.openUrlExternally(url)
        return false
    }

    Component.onCompleted: {
        pageStack.push(Qt.resolvedUrl("pages/FeedPage.qml"), { feedKind: "hot" })
    }

    Connections {
        target: zhihu
        onFailed: {
            console.log("zhihu failed:", operation, message, status)
        }
    }
}
