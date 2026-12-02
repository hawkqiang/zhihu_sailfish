import QtQuick 2.2
import Sailfish.Silica 1.0

Column {
    id: delegate

    property string answerId: ""
    property string commentId: ""
    property string authorName: ""
    property string content: ""
    property int createdTime: 0
    property int childCount: 0
    property int likeCount: 0

    property bool expanded: false
    property bool loadingReplies: false
    property bool repliesLoaded: false
    property string replyNext: ""
    property bool replying: false
    property string replyStatus: ""

    spacing: Theme.paddingSmall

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
        return Math.floor(diff / 86400) + " 天前"
    }

    ListModel {
        id: replyModel
    }

    Connections {
        target: zhihu

        onRepliesReady: {
            if (commentId !== delegate.commentId)
                return
            delegate.loadingReplies = false
            delegate.repliesLoaded = true
            delegate.replyNext = isEnd ? "" : next
            for (var i = 0; i < items.length; ++i)
                replyModel.append(items[i])
        }

        onCommentPosted: {
            if (replyTo !== delegate.commentId)
                return
            delegate.replyStatus = message
            if (ok) {
                delegate.replying = false
                delegate.expanded = true
                delegate.loadingReplies = true
                replyModel.clear()
                zhihu.loadReplies(delegate.commentId, "")
            }
        }
    }

    Row {
        x: Theme.horizontalPageMargin
        width: parent.width - 2 * Theme.horizontalPageMargin
        spacing: Theme.paddingMedium

        Label {
            text: delegate.authorName.length > 0 ? delegate.authorName : "知乎用户"
            color: Theme.highlightColor
            font.pixelSize: Theme.fontSizeExtraSmall
        }

        Label {
            text: delegate.relativeTime(delegate.createdTime)
            font.pixelSize: Theme.fontSizeTiny
            color: Theme.secondaryColor
            anchors.baseline: parent.children[0].baseline
        }
    }

    Label {
        x: Theme.horizontalPageMargin
        width: parent.width - 2 * Theme.horizontalPageMargin
        text: delegate.content
        textFormat: Text.RichText
        wrapMode: Text.Wrap
        font.pixelSize: Theme.fontSizeExtraSmall
    }

    Row {
        x: Theme.horizontalPageMargin
        spacing: Theme.paddingLarge

        Label {
            visible: delegate.likeCount > 0
            text: "赞 " + delegate.likeCount
            font.pixelSize: Theme.fontSizeTiny
            color: Theme.secondaryColor
        }

        BackgroundItem {
            width: replyLabel.width + Theme.paddingMedium
            height: Theme.itemSizeExtraSmall * 0.55
            onClicked: delegate.replying = !delegate.replying

            Label {
                id: replyLabel
                anchors.centerIn: parent
                text: delegate.replying ? "取消回复" : "回复"
                font.pixelSize: Theme.fontSizeTiny
                color: Theme.highlightColor
            }
        }

        BackgroundItem {
            visible: delegate.childCount > 0 || replyModel.count > 0
            width: expandLabel.width + Theme.paddingMedium
            height: Theme.itemSizeExtraSmall * 0.55
            onClicked: {
                delegate.expanded = !delegate.expanded
                if (delegate.expanded && !delegate.repliesLoaded) {
                    delegate.loadingReplies = true
                    zhihu.loadReplies(delegate.commentId, "")
                }
            }

            Label {
                id: expandLabel
                anchors.centerIn: parent
                text: delegate.expanded ? "收起回复" : ("展开回复 (" + Math.max(delegate.childCount, replyModel.count) + ")")
                font.pixelSize: Theme.fontSizeTiny
                color: Theme.highlightColor
            }
        }
    }

    Column {
        visible: delegate.replying
        x: Theme.horizontalPageMargin + Theme.paddingMedium
        width: parent.width - 2 * Theme.horizontalPageMargin - Theme.paddingMedium
        spacing: Theme.paddingSmall

        TextField {
            id: replyField
            width: parent.width
            placeholderText: "回复 @" + (delegate.authorName.length > 0 ? delegate.authorName : "知乎用户")
            EnterKey.enabled: text.trim().length > 0
            EnterKey.onClicked: {
                zhihu.postComment(delegate.answerId, text, delegate.commentId)
                text = ""
            }
        }

        Button {
            text: "发送回复"
            preferredWidth: Theme.buttonWidthSmall
            enabled: replyField.text.trim().length > 0
            onClicked: {
                zhihu.postComment(delegate.answerId, replyField.text, delegate.commentId)
                replyField.text = ""
            }
        }

        Label {
            visible: delegate.replyStatus.length > 0
            width: parent.width
            text: delegate.replyStatus
            color: Theme.highlightColor
            font.pixelSize: Theme.fontSizeTiny
            wrapMode: Text.Wrap
        }
    }

    Column {
        visible: delegate.expanded
        x: Theme.horizontalPageMargin + Theme.paddingLarge
        width: parent.width - 2 * Theme.horizontalPageMargin - Theme.paddingLarge
        spacing: Theme.paddingSmall

        Repeater {
            model: replyModel

            Column {
                width: parent.width
                spacing: 2

                Label {
                    text: model.authorName ? model.authorName : "知乎用户"
                    color: Theme.highlightColor
                    font.pixelSize: Theme.fontSizeTiny
                }

                Label {
                    width: parent.width
                    text: model.content ? model.content : ""
                    textFormat: Text.RichText
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSizeTiny
                }
            }
        }

        BusyIndicator {
            anchors.horizontalCenter: parent.horizontalCenter
            size: BusyIndicatorSize.Small
            running: delegate.loadingReplies
            visible: running
        }

        Button {
            visible: delegate.replyNext.length > 0 && !delegate.loadingReplies
            text: "更多回复"
            preferredWidth: Theme.buttonWidthSmall
            onClicked: {
                delegate.loadingReplies = true
                zhihu.loadReplies(delegate.commentId, delegate.replyNext)
            }
        }
    }

    Separator {
        width: parent.width
        color: Theme.primaryColor
    }
}
