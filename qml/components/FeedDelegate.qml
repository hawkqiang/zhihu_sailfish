import QtQuick 2.2
import Sailfish.Silica 1.0

Column {
    id: delegate

    // Filled by the list for each model entry.
    property string itemKind: ""
    property string itemId: ""
    property string title: ""
    property string excerpt: ""
    property string author: ""
    property string headline: ""
    property string metrics: ""
    property string imageUrl: ""
    property int votes: 0
    property int comments: 0
    property int createdTime: 0
    property int rank: 0

    width: parent ? parent.width : 0
    spacing: Theme.paddingSmall

    function kindLabel() {
        if (itemKind === "article")
            return "文章"
        if (itemKind === "answer")
            return "回答"
        return "问题"
    }

    function relativeTime(seconds) {
        if (!seconds)
            return ""
        var diff = Math.floor(Date.now() / 1000) - seconds
        if (diff < 60)
            return "刚刚"
        if (diff < 3600)
            return Math.floor(diff / 60) + " 分钟前"
        if (diff < 86400)
            return Math.floor(diff / 3600) + " 小时前"
        if (diff < 2592000)
            return Math.floor(diff / 86400) + " 天前"
        return Qt.formatDate(new Date(seconds * 1000), "yyyy-MM-dd")
    }

    // ---- title row (rank + title) ----
    Item {
        width: parent.width
        height: Math.max(rankLabel.height, titleLabel.height)

        Label {
            id: rankLabel
            visible: delegate.rank > 0
            width: visible ? Theme.paddingLarge : 0
            text: visible ? delegate.rank.toString() : ""
            color: delegate.rank > 0 && delegate.rank <= 3
                   ? Theme.highlightColor : Theme.secondaryColor
            font.bold: delegate.rank > 0 && delegate.rank <= 3
            font.pixelSize: Theme.fontSizeSmall
            horizontalAlignment: Text.AlignRight
        }

        Label {
            id: titleLabel
            anchors.left: rankLabel.right
            anchors.leftMargin: delegate.rank > 0 ? Theme.paddingSmall : 0
            width: parent.width - x
            text: delegate.title
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSizeSmall
            font.bold: delegate.rank > 0 && delegate.rank <= 3
        }
    }

    // ---- excerpt ----
    Label {
        visible: delegate.excerpt.length > 0
        width: parent.width
        text: delegate.excerpt
        wrapMode: Text.Wrap
        maximumLineCount: 3
        elide: Text.ElideRight
        font.pixelSize: Theme.fontSizeExtraSmall
        color: Theme.secondaryColor
    }

    // ---- thumbnail, capped and rounded via clipped container ----
    Item {
        visible: delegate.imageUrl.length > 0
        width: parent.width
        height: visible ? Math.min(Theme.itemSizeLarge, delegate.width * 0.42) : 0
        clip: true

        Image {
            id: thumb
            anchors.fill: parent
            anchors.rightMargin: delegate.width * 0.18
            source: delegate.imageUrl.length > 0 ? zhihu.imageSource(delegate.imageUrl, true) : ""
            sourceSize.width: 400
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            cache: false
            smooth: true
        }

        // Tap the thumbnail to open the full image with pinch/double-tap zoom.
        // This sits above the card's own click handler, so tapping the picture
        // does not navigate away into the article.
        MouseArea {
            anchors.fill: parent
            onClicked: pageStack.push(Qt.resolvedUrl("../pages/ImageViewPage.qml"),
                                      { imageUrl: delegate.imageUrl })
        }
    }

    // ---- meta row ----
    Flow {
        width: parent.width
        spacing: Theme.paddingMedium

        Label {
            visible: delegate.author.length > 0
            text: delegate.author
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.highlightColor
        }
        Label {
            visible: delegate.votes > 0
            text: "赞同 " + delegate.votes
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.secondaryColor
        }
        Label {
            visible: delegate.comments > 0
            text: delegate.comments + " 评论"
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.secondaryColor
        }
        Label {
            visible: delegate.metrics.length > 0
            text: delegate.metrics
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.secondaryColor
        }
        Label {
            text: kindLabel() + (delegate.createdTime > 0 ? " · " + relativeTime(delegate.createdTime) : "")
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.secondaryColor
        }
    }
}
