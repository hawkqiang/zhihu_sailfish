import QtQuick 2.2
import Sailfish.Silica 1.0
import Sailfish.WebView 1.0

Page {
    id: page

    property string targetUrl: "https://www.zhihu.com/signin?next=%2F"
    property bool completed: false
    property int pollCount: 0
    property string statusHint: "登录成功后会自动返回；也可点右上角「已登录」手动同步"

    backNavigation: false

    // Poll the app's own WebEngine cookie DB. The login page is rendered by
    // this same WebEngine profile, so once login succeeds the z_c0 cookie is
    // already in <cache>/org.zhihuweb/zhihu_sailfish/.mozilla/cookies.sqlite.
    function trySync(manual) {
        if (completed)
            return
        if (zhihu.importFromMozillaCookies()) {
            completed = true
            pollTimer.stop()
            statusHint = "登录成功，正在返回..."
            pageStack.pop()
        } else if (manual) {
            statusHint = "尚未检测到登录 Cookie，请确认已登录并停留在知乎页面"
        } else if (pollCount > 12) {
            statusHint = "还没检测到登录状态，完成后可点右上角「已登录」"
        }
    }

    Timer {
        id: pollTimer
        interval: 2000
        repeat: true
        running: true
        onTriggered: {
            page.pollCount += 1
            page.trySync(false)
        }
    }

    // One more attempt when leaving the page.
    Component.onDestruction: {
        if (!completed)
            zhihu.importFromMozillaCookies()
    }

    Column {
        id: topBar
        width: parent.width
        spacing: Theme.paddingSmall

        PageHeader {
            title: "登录知乎"
        }

        Row {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * Theme.horizontalPageMargin
            spacing: Theme.paddingSmall

            Label {
                width: parent.width - syncBtn.width - Theme.paddingSmall
                anchors.verticalCenter: parent.verticalCenter
                text: page.statusHint
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeTiny
                color: Theme.secondaryColor
            }

            Button {
                id: syncBtn
                preferredWidth: Theme.buttonWidthExtraSmall
                text: "已登录"
                onClicked: page.trySync(true)
            }
        }
    }

    WebView {
        id: webView
        anchors {
            top: topBar.bottom
            topMargin: Theme.paddingSmall
            left: parent.left
            right: parent.right
            bottom: parent.bottom
        }
        url: page.targetUrl

        // Keep the compositor edge-swipe gesture out of the page so the
        // captcha slider can be dragged normally.
        chromeGestureEnabled: false
        chromeGestureThreshold: 0

        // Attempt cookie sync whenever a navigation finishes — this catches
        // the redirect that Zhihu performs immediately after a successful
        // login, instead of waiting for the next timer tick.
        onLoadingChanged: {
            if (!loading) {
                if (String(url).indexOf("signin") === -1)
                    page.trySync(false)
                else
                    page.trySync(false)
            }
        }
    }
}
