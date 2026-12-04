import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    property string questionId: ""
    property bool loading: false
    property string title: ""
    property string detail: ""
    property var detailImages: []
    property var detailBlocks: []
    property var answersList: []
    property int answerCount: 0
    property int followerCount: 0
    property int visitCount: 0
    property string errorText: ""
    property bool needLogin: false
    property bool writing: false
    property bool isPreviewOnly: false
    property string answersNext: ""
    property bool answersEnd: true

    function load() {
        loading = true
        errorText = ""
        needLogin = false
        isPreviewOnly = false
        answersNext = ""
        answersEnd = true
        answersList = []

        var preview = zhihu.cachedQuestionPreview(questionId)
        if (preview && preview.title && page.title.length === 0) {
            page.title = preview.title
            if (preview.excerpt && page.detail.length === 0)
                page.detail = preview.excerpt
        }

        zhihu.loadQuestion(questionId)
        zhihu.loadAnswers(questionId, 0, "default")
    }

    function applyPreviewFallback() {
        if (answersList.length > 0)
            return
        var preview = zhihu.cachedQuestionPreview(questionId)
        if (preview && preview.answer && (preview.answer.content || (preview.answer.blocks && preview.answer.blocks.length > 0))) {
            page.isPreviewOnly = true
            answersList = [preview.answer]
        }
    }

    Component.onCompleted: load()

    Connections {
        target: zhihu

        onQuestionReady: {
            if (question.id && question.id !== page.questionId)
                return
            if (question.title)
                page.title = question.title
            if (question.detail)
                page.detail = question.detail
            else if (question.excerpt && page.detail.length === 0)
                page.detail = question.excerpt
            page.detailImages = question.detailImages ? question.detailImages : []
            page.detailBlocks = question.detailBlocks ? question.detailBlocks : []
            page.answerCount = question.answerCount ? question.answerCount : 0
            page.followerCount = question.followerCount ? question.followerCount : 0
            page.visitCount = question.visitCount ? question.visitCount : 0
            page.loading = false
        }

        onAnswersReady: {
            page.loading = false
            page.errorText = ""
            page.needLogin = false
            page.isPreviewOnly = false
            page.answersNext = isEnd ? "" : next
            page.answersEnd = isEnd
            page.answersList = page.answersList.concat(items)
        }

        onSessionChanged: {
            if (zhihu.signedIn && (page.needLogin || page.isPreviewOnly || page.answersList.length === 0))
                page.load()
        }

        onFailed: {
            if (operation !== "question" && operation !== "answers")
                return
            page.loading = false
            if (operation === "answers") {
                page.errorText = message
                page.needLogin = (status === 401 || status === 403)
                page.applyPreviewFallback()
            } else if (page.title.length === 0) {
                page.errorText = message
                page.needLogin = (status === 401 || status === 403)
            }
        }

        onAnswerPublished: {
            page.writing = false
            if (ok) {
                page.errorText = ""
                page.load()
            } else {
                page.errorText = message
            }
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
                title: "问题"
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: page.title.length > 0 ? page.title : "加载中..."
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeMedium
                font.bold: true
            }

            Flow {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                spacing: Theme.paddingLarge
                visible: page.answerCount > 0 || page.followerCount > 0 || page.visitCount > 0

                Label {
                    visible: page.answerCount > 0
                    text: page.answerCount + " 个回答"
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }
                Label {
                    visible: page.followerCount > 0
                    text: page.followerCount + " 人关注"
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }
                Label {
                    visible: page.visitCount > 0
                    text: page.visitCount + " 次浏览"
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }
            }

            RichBlockList {
                visible: page.detailBlocks && page.detailBlocks.length > 0
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                blocks: page.detailBlocks
                fontSize: Theme.fontSizeSmall
                textColor: Theme.secondaryColor
            }

            Label {
                visible: (!page.detailBlocks || page.detailBlocks.length === 0) && page.detail.length > 0
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: page.detail
                textFormat: Text.RichText
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryColor
            }

            Row {
                x: Theme.horizontalPageMargin
                spacing: Theme.paddingMedium

                Button {
                    text: page.writing ? "取消写回答" : "写回答"
                    preferredWidth: Theme.buttonWidthSmall
                    onClicked: {
                        if (!zhihu.signedIn)
                            app.openLoginPage()
                        else
                            page.writing = !page.writing
                    }
                }

                Button {
                    text: "内置网页查看"
                    preferredWidth: Theme.buttonWidthSmall
                    onClicked: app.openWebPage(
                        "https://www.zhihu.com/question/" + encodeURIComponent(page.questionId),
                        page.title)
                }
            }

            Column {
                visible: page.writing
                width: parent.width
                spacing: Theme.paddingSmall

                TextArea {
                    id: editor
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * Theme.horizontalPageMargin
                    placeholderText: "写下你的回答，空行分段"
                    label: "回答内容"
                }

                Button {
                    x: Theme.horizontalPageMargin
                    text: "发布"
                    enabled: editor.text.trim().length > 0
                    onClicked: zhihu.publishAnswer(page.questionId, editor.text)
                }
            }

            Label {
                visible: page.isPreviewOnly
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: "以下显示的是推荐流里的节选回答；登录后可加载全部回答与评论。"
                color: Theme.highlightColor
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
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
                    text: "重试"
                    preferredWidth: Theme.buttonWidthSmall
                    onClicked: page.load()
                }
            }

            Separator {
                width: parent.width
                color: Theme.primaryColor
            }

            Repeater {
                model: page.answersList

                BackgroundItem {
                    id: ansRow
                    width: column.width
                    height: ansCol.height + Theme.paddingLarge * 2

                    Column {
                        id: ansCol
                        x: Theme.horizontalPageMargin
                        y: Theme.paddingLarge
                        width: ansRow.width - 2 * Theme.horizontalPageMargin
                        spacing: Theme.paddingMedium

                        Label {
                            width: parent.width
                            text: modelData.authorName && modelData.authorName.length > 0 ? modelData.authorName : "匿名用户"
                            color: Theme.highlightColor
                            font.pixelSize: Theme.fontSizeSmall
                            font.bold: true
                        }

                        RichBlockList {
                            visible: modelData.blocks && modelData.blocks.length > 0
                            width: parent.width
                            blocks: modelData.blocks ? modelData.blocks : []
                            fontSize: Theme.fontSizeSmall
                        }

                        Label {
                            visible: (!modelData.blocks || modelData.blocks.length === 0)
                            width: parent.width
                            text: modelData.content && modelData.content.length > 0 ? modelData.content : (modelData.excerpt ? modelData.excerpt : "")
                            textFormat: Text.RichText
                            wrapMode: Text.Wrap
                            font.pixelSize: Theme.fontSizeSmall
                        }

                        Row {
                            spacing: Theme.paddingLarge

                            Label {
                                text: "赞同 " + (modelData.voteupCount ? modelData.voteupCount : 0)
                                font.pixelSize: Theme.fontSizeExtraSmall
                                color: Theme.secondaryColor
                            }
                            Label {
                                text: (modelData.commentCount ? modelData.commentCount : 0) + " 评论 · 点按查看详情与评论"
                                font.pixelSize: Theme.fontSizeExtraSmall
                                color: Theme.secondaryColor
                            }
                        }

                        Separator {
                            width: parent.width
                            color: Theme.primaryColor
                        }
                    }

                    onClicked: {
                        if (modelData.id) {
                            pageStack.push(Qt.resolvedUrl("AnswerPage.qml"), { answerId: modelData.id })
                        }
                    }
                }
            }

            Button {
                visible: !page.answersEnd && !page.loading
                anchors.horizontalCenter: parent.horizontalCenter
                text: "加载更多回答"
                onClicked: {
                    page.loading = true
                    zhihu.loadAnswers(page.questionId, page.answersList.length, "default")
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
