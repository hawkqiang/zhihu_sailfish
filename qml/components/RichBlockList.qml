import QtQuick 2.2
import Sailfish.Silica 1.0

Column {
    id: root

    property var blocks: []
    property int fontSize: Theme.fontSizeSmall
    property color textColor: Theme.primaryColor

    spacing: Theme.paddingSmall

    Repeater {
        model: root.blocks

        Column {
            width: root.width
            spacing: Theme.paddingSmall

            Label {
                visible: modelData.type === "text" && !!modelData.text && modelData.text.length > 0
                width: parent.width
                text: visible ? modelData.text : ""
                textFormat: Text.RichText
                wrapMode: Text.Wrap
                font.pixelSize: root.fontSize
                color: root.textColor
                onLinkActivated: Qt.openUrlExternally(link)
            }

            Item {
                id: imgWrap
                visible: modelData.type === "image" && modelData.url && modelData.url.length > 0
                width: parent.width
                height: visible
                        ? (inlineImg.status === Image.Ready && inlineImg.implicitWidth > 0
                           ? Math.min(parent.width * 1.45,
                                      Math.max(Theme.itemSizeSmall,
                                               parent.width * inlineImg.implicitHeight / inlineImg.implicitWidth))
                           : Theme.itemSizeLarge)
                        : 0
                clip: true

                Rectangle {
                    anchors.fill: parent
                    color: Theme.rgba(Theme.highlightBackgroundColor, Theme.highlightBackgroundOpacity * 0.12)
                    visible: inlineImg.status !== Image.Ready
                }

                Image {
                    id: inlineImg
                    anchors.fill: parent
                    source: visible ? (modelData.source ? modelData.source : zhihu.imageSource(modelData.url)) : ""
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                    smooth: true
                }

                BusyIndicator {
                    anchors.centerIn: parent
                    size: BusyIndicatorSize.Small
                    running: imgWrap.visible && inlineImg.status === Image.Loading
                    visible: running
                }

                Label {
                    anchors.centerIn: parent
                    visible: imgWrap.visible && inlineImg.status === Image.Error
                    text: "图片加载失败 · 点此重试"
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }

                MouseArea {
                    anchors.fill: parent
                    enabled: imgWrap.visible
                    onClicked: {
                        if (inlineImg.status === Image.Error) {
                            var s = inlineImg.source
                            inlineImg.source = ""
                            inlineImg.source = s
                        } else {
                            pageStack.push(Qt.resolvedUrl("../pages/ImageViewPage.qml"),
                                           { imageUrl: modelData.url })
                        }
                    }
                }
            }
        }
    }
}
