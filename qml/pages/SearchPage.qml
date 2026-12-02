import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    property string currentQuery: ""
    property bool loading: false
    property string errorText: ""
    property bool needLogin: false
    property string nextUrl: ""

    SilicaListView {
        id: list

        anchors.fill: parent
        model: ListModel { id: listModel }

        header: Column {
            width: list.width
            spacing: Theme.paddingSmall

            PageHeader {
                title: "搜索知乎"
            }

            SearchField {
                id: field
                width: parent.width
                placeholderText: "搜索问题、回答或文章"
                EnterKey.enabled: text.length > 0
                EnterKey.iconSource: "image://theme/icon-m-search"
                EnterKey.onClicked: page.runSearch(text)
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
                visible: page.needLogin && !zhihu.signedIn
                x: Theme.horizontalPageMargin
                spacing: Theme.paddingMedium

                Button {
                    text: "登录知乎"
                    preferredWidth: Theme.buttonWidthSmall
                    onClicked: app.openLoginPage()
                }

                Button {
                    visible: page.currentQuery.length > 0
                    text: "内置网页搜索"
                    preferredWidth: Theme.buttonWidthSmall
                    onClicked: app.openWebPage(
                        "https://www.zhihu.com/search?type=content&q=" + encodeURIComponent(page.currentQuery),
                        "搜索：" + page.currentQuery)
                }
            }
        }

        delegate: BackgroundItem {
            id: row
            width: list.width
            height: cardColumn.height + Theme.paddingLarge * 2

            Column {
                id: cardColumn
                width: row.width - 2 * Theme.horizontalPageMargin
                x: Theme.horizontalPageMargin
                y: Theme.paddingLarge
                spacing: Theme.paddingMedium

                FeedDelegate {
                    width: parent.width
                    itemKind: model.kind ? model.kind : ""
                    itemId: model.id ? model.id : ""
                    title: model.title ? model.title : ""
                    excerpt: model.excerpt ? model.excerpt : ""
                    author: model.author ? model.author : ""
                    votes: model.votes ? model.votes : 0
                }

                Separator {
                    width: parent.width
                    color: Theme.primaryColor
                }
            }

            onClicked: {
                var kind = model.kind ? model.kind : ""
                var id = model.id ? model.id : ""
                if (kind === "answer")
                    pageStack.push(Qt.resolvedUrl("AnswerPage.qml"), { answerId: id })
                else
                    pageStack.push(Qt.resolvedUrl("QuestionPage.qml"), { questionId: id })
            }
        }

        footer: Column {
            width: list.width

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                size: BusyIndicatorSize.Medium
                running: page.loading
                visible: running
            }

            Button {
                visible: page.nextUrl.length > 0 && !page.loading
                anchors.horizontalCenter: parent.horizontalCenter
                text: "加载更多"
                onClicked: {
                    page.loading = true
                    zhihu.search(page.currentQuery, listModel.count)
                }
            }

            Item { width: 1; height: Theme.paddingLarge }
        }

        VerticalScrollDecorator { }
    }

    function runSearch(text) {
        var query = String(text).trim()
        if (query.length === 0)
            return
        page.currentQuery = query
        listModel.clear()
        page.nextUrl = ""
        page.errorText = ""
        page.needLogin = false
        page.loading = true
        zhihu.search(query, 0)
    }

    Connections {
        target: zhihu

        onSearchReady: {
            page.loading = false
            page.errorText = ""
            page.needLogin = false
            page.nextUrl = isEnd ? "" : next
            for (var i = 0; i < items.length; ++i)
                listModel.append(items[i])
            if (listModel.count === 0)
                page.errorText = "没有找到相关内容"
        }

        onSessionChanged: {
            if (zhihu.signedIn && page.needLogin && page.currentQuery.length > 0)
                page.runSearch(page.currentQuery)
        }

        onFailed: {
            if (operation !== "search")
                return
            page.loading = false
            page.errorText = message
            page.needLogin = (status === 401 || status === 403)
        }
    }
}
