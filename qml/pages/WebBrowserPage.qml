import QtQuick 2.2
import Sailfish.Silica 1.0
import Sailfish.WebView 1.0

Page {
    id: page

    property string pageUrl: "https://www.zhihu.com/"
    property string pageTitle: "知乎网页"

    backNavigation: false

    WebView {
        id: webView
        anchors.fill: parent
        url: page.pageUrl

        // Do not let the edge-swipe chrome gesture steal in-page drags.
        chromeGestureEnabled: false
        chromeGestureThreshold: 0

        // Simple floating "back into app" affordance since we disabled the
        // system back gesture for this page.
        Rectangle {
            anchors {
                right: parent.right
                rightMargin: Theme.paddingMedium
                bottom: parent.bottom
                bottomMargin: Theme.paddingLarge
            }
            width: Theme.iconSizeMedium
            height: width
            radius: width / 2
            color: Theme.rgba(Theme.highlightBackgroundColor, 0.85)
            opacity: mouse.pressed ? 0.6 : 1.0

            Label {
                anchors.centerIn: parent
                text: "←"
                font.pixelSize: Theme.fontSizeMedium
                color: Theme.primaryColor
            }

            MouseArea {
                id: mouse
                anchors.fill: parent
                onClicked: pageStack.pop()
            }
        }
    }

    Component.onCompleted: {
        console.log("[zhihu] WebBrowserPage url:", page.pageUrl)
    }
}
