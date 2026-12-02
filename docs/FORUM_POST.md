# 【软件分享】zhihu_sailfish —— Sailfish OS 原生知乎客户端

> 发布版块建议：旗鱼俱乐部 → 软件分享 → App（https://sailfishos.club/category/6/app）
> 说明：论坛启用了邮箱白名单注册，需要你用自己的账号登录后发帖；把下面「正文」部分复制过去即可。

---

## 标题

【分享】zhihu_sailfish —— 原生 Silica 知乎客户端（热榜/推荐/搜索/回答/评论，附三架构 RPM）

## 正文

大家好，分享一个最近做的 Sailfish OS 原生知乎客户端：**zhihu_sailfish**。

![图标](icons/86x86/zhihu_sailfish.png)

### 简介

纯 Qt Quick / Sailfish Silica 编写的原生应用，不打包浏览器内核、不用 Electron / Web 套壳。界面是原生 Silica，网络与业务逻辑是 C++ + QtNetwork，只有登录页复用系统的 `Sailfish.WebView`。

项目地址：https://github.com/hawkqiang/zhihu_sailfish

### 功能

- 热榜（带排名）、推荐流（跟随 `paging.next` 分页，"加载更多"原地追加）
- 关注动态、搜索（分页）
- 问题详情、回答列表、回答详情
- 评论与楼中楼就地展开；登录后可发表评论/回复、写回答
- 图片点击查看原图：捏合缩放、双击放大、拖动平移、2x/3x 快捷按钮
- 账号登录：应用内打开知乎官方登录页（扫码/短信），Cookie 自动注入 API 请求；重启后自动恢复登录态
- 本地 RPM 包，不依赖任何云端服务

### 下载（预编译 RPM）

仓库 `dist/` 目录：https://github.com/hawkqiang/zhihu_sailfish/tree/main/dist

| 架构 | 文件 | 适用 |
|---|---|---|
| aarch64 | zhihu_sailfish-0.1.0-1.aarch64.rpm | Xperia 10 系列、Jolla C2 等现代设备 |
| armv7hl | zhihu_sailfish-0.1.0-1.armv7hl.rpm | 旧款 32 位 ARM 设备 |
| i486 | zhihu_sailfish-0.1.0-1.i486.rpm | 模拟器 / x86 设备 |

安装：

```
pkcon install-local zhihu_sailfish-0.1.0-1.aarch64.rpm
```

### 编译

需要 Sailfish SDK 3.13.5+（目标 SailfishOS 5.1.0.11）。在构建引擎内执行：

```
bash tools/build.sh
```

脚本会在每个目标前清理构建状态（避免跨目标污染打出错误架构的包），并在打包后校验 ELF 架构。详见仓库 `docs/BUILD.md`。

### 已知限制

- 非官方项目，与知乎无隶属关系；使用非公开接口，服务端变更可能导致部分功能失效。
- 知乎对游客访问详情接口会返回 403/风控，查看完整回答、评论、关注、搜索等需登录。
- `rpmlint` 有两个非致命 warning（未生成 debuginfo 子包、SPDX 许可串不被 SFOS lint 白名单识别），RPM 可正常安装。

### 许可

GPL-3.0-or-later。x-zse-96 签名算法移植自 huamurui/zhihu-minus-minus（GPL-3.0）。

欢迎反馈问题和建议！
