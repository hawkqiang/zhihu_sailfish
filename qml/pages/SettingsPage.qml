import QtQuick 2.2
import Sailfish.Silica 1.0

Page {
    id: page

    property string errorText: ""

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            PageHeader {
                title: "设置与账号"
            }

            SectionHeader {
                text: "账号"
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: zhihu.signedIn
                      ? ("已登录：" + (zhihu.userName.length > 0 ? zhihu.userName : "知乎账号"))
                      : "未登录（游客模式）。热榜和推荐可免登录浏览，查看完整回答、搜索与评论建议先登录。"
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryColor
            }

            Row {
                x: Theme.horizontalPageMargin
                spacing: Theme.paddingMedium

                Button {
                    visible: !zhihu.signedIn
                    text: "网页登录知乎"
                    onClicked: app.openLoginPage()
                }

                Button {
                    visible: zhihu.signedIn
                    text: "退出登录"
                    onClicked: {
                        zhihu.signOut()
                        page.errorText = "已退出登录"
                    }
                }
            }

            SectionHeader {
                text: "备用：手动导入 Cookie"
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: "如网页登录遇到人机验证问题，也可在浏览器登录 zhihu.com 后复制 Cookie 请求头粘贴导入（需包含 z_c0）："
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryColor
            }

            TextArea {
                id: cookieField
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                placeholderText: "z_c0=...; d_c0=...; _xsrf=..."
                label: "Cookie"
            }

            Button {
                x: Theme.horizontalPageMargin
                text: "导入 Cookie"
                onClicked: {
                    var ok = zhihu.importCookies(cookieField.text)
                    page.errorText = ok ? "Cookie 已导入，正在验证账号..."
                                      : "导入失败：未找到有效的 z_c0"
                    if (ok)
                        cookieField.text = ""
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

            SectionHeader {
                text: "关于"
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * Theme.horizontalPageMargin
                text: "zhihu_sailfish 0.1.0\n" +
                      "原生 Sailfish Silica 客户端，复用系统 Qt 5.6 与 Silica 组件。\n" +
                      "非知乎官方产品，与知乎无隶属关系。"
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryColor
            }

            Item { width: 1; height: Theme.paddingLarge }
        }

        VerticalScrollDecorator { }
    }
}
