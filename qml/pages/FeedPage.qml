import QtQuick 2.2
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    property string feedKind: "hot"   // hot | recommend | following
    property bool loading: false
    property string errorText: ""
    property string nextUrl: ""
    property bool needLogin: false

    readonly property bool canLoadMore: nextUrl.length > 0

    function titleFor(kind) {
        if (kind === "recommend")
            return "推荐"
        if (kind === "following")
            return "关注"
        return "热榜"
    }

    function reload() {
        errorText = ""
        needLogin = false
        listModel.clear()
        nextUrl = ""
        loading = true
        if (feedKind === "following" && !zhihu.signedIn) {
            loading = false
            needLogin = true
            errorText = "关注动态需要登录知乎账号"
            return
        }
        if (feedKind === "hot")
            zhihu.loadHot()
        else if (feedKind === "recommend")
            zhihu.loadRecommend("")
        else
            zhihu.loadFollowing("")
    }

    Component.onCompleted: reload()

    Connections {
        target: zhihu

        onFeedReady: {
            if (page.feedKind !== feedName)
                return
            page.loading = false
            page.errorText = ""
            page.needLogin = false
            page.nextUrl = isEnd ? "" : next
            for (var i = 0; i < items.length; ++i)
                listModel.append(items[i])
        }

        onSessionChanged: {
            if (page.feedKind === "following" && zhihu.signedIn && listModel.count === 0)
                page.reload()
        }

        onFailed: {
            var own = (page.feedKind === "hot" && operation === "hot")
                   || (page.feedKind === "recommend" && operation === "recommend")
                   || (page.feedKind === "following" && operation === "following")
            if (!own)
                return
            page.loading = false
            page.errorText = message
            page.needLogin = (status === 401 || status === 403)
        }
    }

    SilicaListView {
        id: list

        anchors.fill: parent
        model: ListModel { id: listModel }
        cacheBuffer: 400

        header: Column {
            width: list.width
            spacing: Theme.paddingSmall

            PageHeader {
                title: page.titleFor(page.feedKind)
                description: zhihu.signedIn
                             ? (zhihu.userName.length > 0 ? zhihu.userName : "已登录")
                             : "游客模式"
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
                    text: "重试"
                    preferredWidth: Theme.buttonWidthSmall
                    onClicked: page.reload()
                }

                Button {
                    visible: page.needLogin && !zhihu.signedIn
                    text: "登录知乎"
                    preferredWidth: Theme.buttonWidthSmall
                    onClicked: app.openLoginPage()
                }
            }
        }

        delegate: BackgroundItem {
            id: row
            width: list.width
            // Explicit height: relying on the contentHeight alias while the
            // column is also the default child left rows overlapping.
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
                    metrics: model.metrics ? model.metrics : ""
                    imageUrl: model.image ? model.image : ""
                    votes: model.votes ? model.votes : 0
                    comments: model.comments ? model.comments : 0
                    createdTime: model.time ? model.time : 0
                    rank: model.rank ? model.rank : 0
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
            spacing: Theme.paddingMedium

            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                size: BusyIndicatorSize.Medium
                running: page.loading
                visible: running
            }

            Button {
                visible: page.canLoadMore && !page.loading
                anchors.horizontalCenter: parent.horizontalCenter
                text: "加载更多"
                onClicked: {
                    page.loading = true
                    if (page.feedKind === "recommend")
                        zhihu.loadRecommend(page.nextUrl)
                    else if (page.feedKind === "following")
                        zhihu.loadFollowing(page.nextUrl)
                }
            }

            Item { width: 1; height: Theme.paddingLarge }
        }

        PullDownMenu {
            MenuItem {
                text: "设置与登录"
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
            }
            MenuItem {
                text: "搜索"
                onClicked: pageStack.push(Qt.resolvedUrl("SearchPage.qml"))
            }
            MenuItem {
                visible: page.feedKind !== "hot"
                text: "热榜"
                onClicked: pageStack.replace(Qt.resolvedUrl("FeedPage.qml"), { feedKind: "hot" })
            }
            MenuItem {
                visible: page.feedKind !== "recommend"
                text: "推荐"
                onClicked: pageStack.replace(Qt.resolvedUrl("FeedPage.qml"), { feedKind: "recommend" })
            }
            MenuItem {
                visible: page.feedKind !== "following"
                text: "关注"
                onClicked: pageStack.replace(Qt.resolvedUrl("FeedPage.qml"), { feedKind: "following" })
            }
            MenuItem {
                text: "刷新"
                onClicked: page.reload()
            }
        }

        VerticalScrollDecorator { }
    }
}
