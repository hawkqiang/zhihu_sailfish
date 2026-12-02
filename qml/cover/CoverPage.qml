import QtQuick 2.2
import Sailfish.Silica 1.0

CoverBackground {
    Column {
        anchors.centerIn: parent
        spacing: Theme.paddingSmall

        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "知乎"
            font.pixelSize: Theme.fontSizeHuge
            font.bold: true
        }

        Label {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "zhihu_sailfish"
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.secondaryColor
        }
    }

    CoverActionList {
        enabled: true
        CoverAction {
            iconSource: "image://theme/icon-cover-refresh"
            onTriggered: console.log("cover refresh")
        }
    }
}