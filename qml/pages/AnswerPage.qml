import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    property string answerId: ""
    property string questionId: ""
    property string questionTitle: ""
    property string authorName: ""
    property string authorHeadline: ""
    property string content: ""
    property var contentImages: []
    property string errorText: ""
    property bool needLogin: false
    property int votes: 0
    property int commentCount: 0
    property bool loading: false
    property string commentNext: ""

    function applyAnswer(a) {
        if (!a)
            return
        if (a.questionId)
            page.questionId = a.questionId
        if (a.questionTitle)
            page.questionTitle = a.questionTitle
        if (a.authorName)
            page.authorName = a.authorName
        if (a.authorHeadline)
            page.authorHeadline = a.authorHeadline
        if (a.content)
            page.content = a.content
        else if (a.excerpt)
            page.content = a.excerpt
        page.contentImages = a.images ? a.images : []
        page.votes = a.voteupCount ? a.voteupCount : 0
        page.commentCount = a.commentCount ? a.commentCount : 0
    }

    function load() {
        loading = true
        errorText = ""
        needLogin = false
        commentModel.clear()

        var preview = zhihu.cachedAnswerPreview(answerId)
        if (preview && preview.content)
            applyAnswer(preview)

        zhihu.loadAnswer(answerId)
        zhihu.loadComments(answerId, "")
    }

    Component.onCompleted: load()

    Connections {
        target: zhihu

        onAnswerReady: {
            if (answer.id && answer.id !== page.answerId)
                return
            page.applyAnswer(answer)
            page.loading = false
            page.errorText = ""
            page.needLogin = false
        }

        onCommentsReady: {
            if (answerId !== page.answerId)
                return
            page.loading = false
            page.commentNext = isEnd ? "" : next
            for (var i = 0; i < items.length; ++i)
                commentModel.append(items[i])
        }

        onCommentPosted: {
            if (replyTo.length > 0)
                return
            page.errorText = ok ? "" : message
            if (ok) {
                commentModel.clear()
                zhihu.loadComments(page.answerId, "")
            }
        }

        onSessionChanged: {
            if (zhihu.signedIn && page.needLogin)
                page.load()
        }

        onFailed: {
            if (operation !== "answer" && operation !== "comments")
                return
            page.loading = false
            page.errorText = message
            page.needLogin = (status === 401 || status === 403)
        }
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: page.questionTitle.length > 0 ? page.questionTitle : "回答"
            }

            BackgroundItem {
                visible: page.questionId.length > 0
                width: parent.width
                height: qBtnLabel.height + Theme.paddingLarge
                onClicked: pageStack.push(Qt.resolvedUrl("QuestionPage.qml"), { questionId: page.questionId })

                Label {
                    id: qBtnLabel
                    x: Theme.horizontalPageMargin
                    y: Theme.paddingMedium
                    width: parent.width - 2 * Theme.horizontalPageMargin
                    text: "查看全部回答 ›"
                    color: Theme.highlightColor
                    font.pixelSize: Theme.fontSizeExtraSmall
                }
            }

            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                spacing: 2

                Label {
                    width: parent.width
                    text: page.authorName.length > 0 ? page.authorName : "匿名用户"
                    color: Theme.highlightColor
                    font.pixelSize: Theme.fontSizeSmall
                    font.bold: true
                }
                Label {
                    visible: page.authorHeadline.length > 0
                    width: parent.width
                    text: page.authorHeadline
                    color: Theme.secondaryColor
                    font.pixelSize: Theme.fontSizeTiny
                    elide: Text.ElideRight
                }
            }

            Label {
                visible: page.content.length > 0
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: page.content
                textFormat: Text.RichText
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
            }

            // Tappable image thumbnails. Rich text <img> cannot receive input,
            // so the same pictures are listed here and open in the viewer.
            Flow {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                spacing: Theme.paddingSmall
                visible: page.contentImages && page.contentImages.length > 0

                Repeater {
                    model: page.contentImages

                    Item {
                        width: (parent.width - Theme.paddingSmall * 2) / 3
                        height: width * 1.2
                        clip: true

                        Image {
                            anchors.fill: parent
                            source: modelData
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            smooth: true
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: pageStack.push(Qt.resolvedUrl("ImageViewPage.qml"),
                                                      { imageUrl: modelData })
                        }
                    }
                }
            }

            Row {
                x: Theme.horizontalPageMargin
                spacing: Theme.paddingLarge

                Label {
                    text: "赞同 " + page.votes
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }
                Label {
                    text: page.commentCount + " 评论"
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }
            }

            Label {
                visible: page.errorText.length > 0
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: page.errorText
                color: Theme.highlightColor
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
            }

            Row {
                visible: page.errorText.length > 0
                x: Theme.horizontalPageMargin
                spacing: Theme.paddingMedium

                Button {
                    visible: page.needLogin && !zhihu.signedIn
                    text: "登录知乎"
                    preferredWidth: Theme.buttonWidthSmall
                    onClicked: app.openLoginPage()
                }

                Button {
                    text: "内置网页查看"
                    preferredWidth: Theme.buttonWidthSmall
                    onClicked: app.openWebPage(
                        "https://www.zhihu.com/answer/" + encodeURIComponent(page.answerId),
                        page.questionTitle)
                }
            }

            Separator {
                width: parent.width
                color: Theme.primaryColor
            }

            TextArea {
                id: commentEditor
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                placeholderText: "写下你的评论"
                label: "评论"
            }

            Button {
                x: Theme.horizontalPageMargin
                text: "发送评论"
                enabled: commentEditor.text.trim().length > 0
                onClicked: {
                    if (!zhihu.signedIn) {
                        app.openLoginPage()
                        return
                    }
                    zhihu.postComment(page.answerId, commentEditor.text, "")
                    commentEditor.text = ""
                }
            }

            Separator {
                width: parent.width
                color: Theme.primaryColor
            }

            Label {
                x: Theme.horizontalPageMargin
                text: "评论"
                font.pixelSize: Theme.fontSizeMedium
            }

            Repeater {
                model: ListModel { id: commentModel }

                CommentDelegate {
                    width: column.width
                    answerId: page.answerId
                    commentId: model.id ? model.id : ""
                    authorName: model.authorName ? model.authorName : "知乎用户"
                    content: model.content ? model.content : ""
                    createdTime: model.createdTime ? model.createdTime : 0
                    childCount: model.childCount ? model.childCount : 0
                    likeCount: model.likeCount ? model.likeCount : 0
                }
            }

            Button {
                visible: page.commentNext.length > 0 && !page.loading
                anchors.horizontalCenter: parent.horizontalCenter
                text: "加载更多评论"
                onClicked: {
                    page.loading = true
                    zhihu.loadComments(page.answerId, page.commentNext)
                }
            }

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                size: BusyIndicatorSize.Medium
                running: page.loading
                visible: running
            }
        }

        VerticalScrollDecorator { }
    }
}
