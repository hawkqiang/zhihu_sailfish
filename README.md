# zhihu_sailfish

**Sailfish OS 上的原生知乎客户端** · A native Zhihu client for Sailfish OS

基于 Qt Quick / **Sailfish Silica** 构建的原生应用。不打包浏览器内核、不用 Electron / Node.js / Web 套壳：UI 是纯 Silica，业务逻辑是 C++ + QtNetwork，只有登录页复用系统的 `Sailfish.WebView`。

> **非官方项目**，与知乎无隶属关系。使用非公开接口，服务端变更可能导致部分功能失效。内容版权归原作者所有。

## 功能

| 功能 | 状态 |
|---|---|
| 热榜（带排名） | ✅ |
| 推荐流（跟随 `paging.next` 分页，"加载更多"原地追加） | ✅ |
| 关注动态 | ✅ 需登录 |
| 搜索（分页） | ✅ |
| 问题详情 / 回答列表分页 / 回答详情 | ✅ |
| 评论与楼中楼就地展开、发表评论与回复 | ✅ 需登录 |
| 写回答（草稿 + 发布两步） | ✅ 需登录 |
| 正文/列表图片点击查看原图，捏合缩放、双击、拖动平移 | ✅ |
| 账号登录（系统 WebView 登录页，Cookie 自动注入 API 请求） | ✅ |
| 重启后自动恢复登录态 | ✅ |
| 封面页、下拉菜单、Silica 原生外观 | ✅ |

### 登录说明

登录在应用内的 `Sailfish.WebView` 中打开知乎官方登录页（支持扫码/短信）。登录成功后 Cookie 写入应用的 WebEngine profile：

```
~/.cache/org.zhihuweb/zhihu_sailfish/.mozilla/cookies.sqlite
```

应用启动时自动读取其中的 `z_c0` 并注入后续 API 请求，无需重复登录。设置页也提供手动粘贴 Cookie 作为备用方案。

## 预编译安装包

`dist/` 下提供三个架构的 RPM：

| 架构 | 适用设备 |
|---|---|
| `aarch64` | 大多数现代 Sailfish 设备（Xperia 10 系列、C2 等） |
| `armv7hl` | 旧款 32 位 ARM 设备 |
| `i486` | 模拟器 / x86 设备 |

安装：

```sh
pkcon install-local zhihu_sailfish-0.1.0-1.aarch64.rpm
```

## 编译

需要 Sailfish SDK 3.13.5+（目标 SailfishOS 5.1.0.11）。在构建引擎内：

```sh
cd <project>
bash tools/build.sh
```

或单独指定目标：

```sh
mb2 -t SailfishOS-5.1.0.11-aarch64 build
mb2 -t SailfishOS-5.1.0.11-armv7hl build
```

`tools/build.sh` 会在每个目标前清理构建状态（避免跨目标污染打出错误架构的包），并在打包后校验 ELF 架构。详见 [docs/BUILD.md](docs/BUILD.md)。

## 架构

```text
src/zse96.{h,cpp}          MD5 + SM4-CBC + x-zse-96 签名（可移植 C++）
src/zhihuclient.{h,cpp}    QtNetwork 客户端：Cookie、JSON、全部 API、HTML 清洗
src/main.cpp               SailfishApp 入口，暴露 `zhihu` 上下文对象
qml/zhihu_sailfish.qml     ApplicationWindow + 页面路由
qml/pages/                 Feed / Search / Question / Answer / Settings /
                           LoginWeb / WebBrowser / ImageView 页面
qml/components/            FeedDelegate / CommentDelegate
qml/cover/CoverPage.qml    封面
rpm/zhihu_sailfish.spec    RPM 打包
tools/build.sh             构建脚本
```

QML 不直接发 HTTP 请求，只调用 `zhihu` 对象的 `Q_INVOKABLE` 方法并监听信号，业务逻辑集中在 C++ 层。

## 已知限制

- 知乎对游客访问详情接口会返回 403/风控，需登录使用完整功能。
- 缓存图片使用 Qt RichText 无法点击，正文图片以可点缩略图形式展示在文字下方。
- `rpmlint` 有两个非致命 warning（未生成 debuginfo 子包、SPDX 许可串不被 SFOS lint 白名单识别），RPM 可正常安装。

## 许可

GPL-3.0-or-later。签名算法移植自 [huamurui/zhihu-minus-minus](https://github.com/huamurui/zhihu-minus-minus)（GPL-3.0）。
