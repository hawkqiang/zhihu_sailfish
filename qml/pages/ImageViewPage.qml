import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    id: page

    property string imageUrl: ""
    property real zoomFactor: 1.0

    // Turning the system back-swipe off here is what lets a horizontal drag
    // pan the zoomed image instead of being eaten by "swipe to go back". The
    // toolbar keeps an explicit back button, and the viewer also closes from
    // the page stack normally.
    backNavigation: false

    readonly property real minZoom: 1.0
    readonly property real maxZoom: 5.0
    readonly property real step: 0.5

    function setZoom(z) {
        zoomFactor = Math.max(minZoom, Math.min(maxZoom, z))
    }

    // Everything is drawn inside one Item we control. No SilicaFlickable and no
    // overlapping full-size MouseArea: PinchArea needs to be the only handler
    // that sees two-finger input.
    Item {
        id: surface
        anchors.fill: parent
        clip: true

        Image {
            id: img
            anchors.centerIn: parent
            width: surface.width
            height: surface.height
            source: page.imageUrl.length > 0 ? zhihu.imageSource(page.imageUrl) : ""
            sourceSize.width: 2048
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            cache: false
            smooth: true

            scale: page.zoomFactor
            transformOrigin: Item.Center

            // Pan offset, clamped so the picture cannot be dragged off-screen.
            property real panX: 0
            property real panY: 0
            x: (surface.width - width) / 2 + panX
            y: (surface.height - height) / 2 + panY

            onStatusChanged: {
                if (status === Image.Error)
                    console.log("[zhihu] image load failed:", source)
            }
        }

        function clampPan() {
            var maxX = Math.max(0, (img.width * page.zoomFactor - surface.width) / 2)
            var maxY = Math.max(0, (img.height * page.zoomFactor - surface.height) / 2)
            img.panX = Math.max(-maxX, Math.min(maxX, img.panX))
            img.panY = Math.max(-maxY, Math.min(maxY, img.panY))
        }

        // Drag to pan. Only meaningful when zoomed in; at 1x the clamp keeps it
        // centered. Declared before PinchArea so single-finger drags land here.
        MouseArea {
            id: dragArea
            anchors.fill: parent
            drag.target: null
            property real lastX: 0
            property real lastY: 0
            property bool dragging: false

            onPressed: {
                lastX = mouse.x
                lastY = mouse.y
                dragging = false
            }
            onPositionChanged: {
                if (!pressed || page.zoomFactor <= 1.01)
                    return
                var dx = mouse.x - lastX
                var dy = mouse.y - lastY
                if (Math.abs(dx) + Math.abs(dy) > 2)
                    dragging = true
                img.panX += dx
                img.panY += dy
                lastX = mouse.x
                lastY = mouse.y
                surface.clampPan()
            }
            onReleased: dragging = false

            onDoubleClicked: {
                page.setZoom(page.zoomFactor > 1.05 ? page.minZoom : 2.5)
                if (page.zoomFactor <= 1.01) {
                    img.panX = 0
                    img.panY = 0
                }
            }
        }

        // Pinch for two-finger zoom. Drag/double-tap are handled by dragArea
        // below, so this contains no nested MouseArea to steal events.
        PinchArea {
            id: pinch
            anchors.fill: parent

            property real startZoom: 1.0

            pinch.minimumScale: page.minZoom
            pinch.maximumScale: page.maxZoom
            pinch.dragAxis: Pinch.NoDrag

            onPinchStarted: startZoom = page.zoomFactor
            onPinchUpdated: page.setZoom(startZoom * pinch.scale)
            onPinchFinished: {
                page.setZoom(startZoom * pinch.scale)
                surface.clampPan()
            }
        }
    }

    // ---- toolbar ----
    Rectangle {
        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
        }
        height: Theme.itemSizeMedium
        color: Theme.rgba(Theme.overlayBackgroundColor, Theme.opacityOverlay * 0.55)

        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            x: Theme.horizontalPageMargin
            icon.source: "image://theme/icon-m-back"
            onClicked: pageStack.pop()
        }

        Row {
            anchors.centerIn: parent
            spacing: Theme.paddingLarge

            IconButton {
                icon.source: "image://theme/icon-m-remove"
                enabled: page.zoomFactor > page.minZoom + 0.01
                onClicked: page.setZoom(page.zoomFactor - page.step)
            }

            Label {
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.itemSizeSmall
                horizontalAlignment: Text.AlignHCenter
                text: Math.round(page.zoomFactor * 100) + "%"
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.primaryColor
            }

            IconButton {
                icon.source: "image://theme/icon-m-add"
                enabled: page.zoomFactor < page.maxZoom - 0.01
                onClicked: page.setZoom(page.zoomFactor + page.step)
            }
        }
    }

    // ---- bottom actions: explicit zoom presets (fallback when pinch is not
    // available on the device) ----
    Row {
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: Theme.paddingLarge
        }
        spacing: Theme.paddingMedium

        Button {
            text: "适应屏幕"
            preferredWidth: Theme.buttonWidthSmall
            onClicked: page.setZoom(page.minZoom)
        }

        Button {
            text: "2x"
            preferredWidth: Theme.buttonWidthExtraSmall
            onClicked: page.setZoom(2.0)
        }

        Button {
            text: "3x"
            preferredWidth: Theme.buttonWidthExtraSmall
            onClicked: page.setZoom(3.0)
        }
    }

    BusyIndicator {
        anchors.centerIn: parent
        size: BusyIndicatorSize.Large
        running: img.status === Image.Loading
        visible: running
    }

    Label {
        anchors.centerIn: parent
        visible: img.status === Image.Error
        text: "图片加载失败"
        color: Theme.secondaryColor
        font.pixelSize: Theme.fontSizeSmall
    }
}
