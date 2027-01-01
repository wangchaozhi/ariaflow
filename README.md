<div align="center">

<img src="resources/icons/appicon.png" width="96" height="96" alt="AriaFlow 图标" />

# AriaFlow

**免费开源、原生 C++20 / Qt 6 打造的全平台双引擎轻量下载器（Motrix 替代）**  
`aria2` + `libtorrent` 双引擎 · 移动端原生支持（Android / iOS） · WebSocket 实时推送 · 浏览器伴侣扩展 · 定时限速与速度曲线

[![Release](https://img.shields.io/github/v/release/wangchaozhi/ariaflow?color=007aff&label=Release)](https://github.com/wangchaozhi/ariaflow/releases)
[![CI](https://img.shields.io/github/actions/workflow/status/wangchaozhi/ariaflow/ci.yml?branch=main&label=CI)](https://github.com/wangchaozhi/ariaflow/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20macOS%20%7C%20Linux%20%7C%20Android%20%7C%20iOS-brightgreen.svg)](https://github.com/wangchaozhi/ariaflow/releases)
[![Stars](https://img.shields.io/github/stars/wangchaozhi/ariaflow?style=flat&color=f59e0b)](https://github.com/wangchaozhi/ariaflow/stargazers)

**简体中文** | [English](README.en.md) | [日本語](README.ja.md)

[下载最新版](https://github.com/wangchaozhi/ariaflow/releases/latest) · [对比同类](#对比同类) · [功能亮点](#功能亮点) · [快捷键](#快捷键) · [安装说明](#安装说明) · [源码构建](#源码构建)

</div>

> 原生 C++20 + Qt 6 (QML) 编写，告别 Electron 臃肿内存占用；覆盖 **macOS / Windows / Linux / Android / iOS** 全平台与 **Chrome / Edge / Firefox** 浏览器扩展，所有发行版均开箱即用。如果 AriaFlow 让你的下载体验更清爽高效，欢迎点一颗 ⭐ **Star** 支持项目持续迭代！

---

## 对比同类

| 特性 | **AriaFlow** | Motrix | Persepolis | AriaNg |
| :--- | :---: | :---: | :---: | :---: |
| **技术栈与内存占用** | **原生 C++20 / Qt 6（极低内存）** | Electron（高内存） | Python / PyQt | 纯 Web 前端（需浏览器） |
| **覆盖平台** | **✅ macOS / Windows / Linux / Android / iOS** | 仅桌面端 | 仅桌面端 | 浏览器 Web |
| **下载引擎架构** | **`aria2` + `libtorrent` (uTP) + 移动端内置 HTTP 断点引擎** | 仅 `aria2` | 仅 `aria2` | 仅连接外部 `aria2` |
| **下载前 BT / 磁力解析选文件** | **✅ 支持（v1/v2 种子/磁力预解析 + 拖入 `.torrent`）** | ⚠️ 基础支持 | ❌ | ⚠️ 依赖外部解析 |
| **WebSocket 实时推送 + 多节点 NAS** | **✅ WS 事件推送 + 多节点配置管理** | ❌ 轮询 | ❌ | ✅ |
| **剪贴板监听 + 浏览器伴侣扩展** | **✅ 智能监听 + MV3 伴侣扩展（Chrome/Edge/Firefox）** | ⚠️ 第三方扩展 | ✅ | ⚠️ 第三方扩展 |
| **定时限速与实时带宽曲线** | **✅ 全局/跨零点定时限速 + 60s 实时速度曲线** | ⚠️ 仅静态限速 | ✅ | ❌ |
| **零依赖开箱即用安装包** | **✅ 全平台内置引擎与运行库，打开即用** | ✅ | ⚠️ 部分平台需配环境 | ❌（需自行部署服务端） |

---

## 功能亮点

- **⚡ 全平台多引擎驱动（`aria2` + `libtorrent` + 移动端内置 HTTP 断点引擎）**
  - **桌面端**：HTTP / HTTPS / FTP 多线程分片下载由内置 `aria2c` 接管；BitTorrent / Magnet 在 macOS / Linux 支持原生 `libtorrent-rasterbar`（uTP / DHT / PEX / 公开 Tracker 自动同步），可一键在 `libtorrent` 与 `aria2` 之间切换。
  - **移动端（Android / iOS）**：内置纯 Qt 原生 HTTP/HTTPS 断点续传引擎（`Range` 分段续传、暂停/重试/限速、重启恢复），无需 NAS 即可直接高速下载手机本地文件；同时支持一键切换至多台远程 NAS / Docker `aria2` 节点远程管理 BT/磁力下载。
- **📱 原生移动端适配（Android & iOS）**
  - **Android**：支持前台服务（`FOREGROUND_SERVICE_DATA_SYNC`）后台保活与实时通知栏速度展示，防止切后台被系统回收，支持点击 `magnet:` 链接直达应用。
  - **iOS**：自动开启 `UIFileSharingEnabled` 与 `LSSupportsOpeningDocumentsInPlace`，本地下载文件直接出现在 Apple「文件」App 的 `AriaFlow` 目录中，并内置局域网访问权限声明以直连家中 NAS。
- **⚡ WebSocket 实时事件推送 + 多节点 NAS 管理**
  - 自动在 `ws://` / `wss://` 通道订阅 `aria2.onDownloadStart / Pause / Complete / Error / BtComplete` 事件，状态瞬时刷新且在空闲时自动降低轮询频率省电省 CPU。
  - 内置多节点配置管理器，可保存、编辑、删除并一键切换本机节点与多台家庭 NAS、软路由、海外 Seedbox 节点。
- **🧩 剪贴板智能监听 + Manifest V3 浏览器伴侣扩展**
  - 自动识别剪贴板中的磁力链接、FTP 与可下载文件直链（过滤普通网页链接，不误触发），在顶部以非打扰横幅提供一键新建；支持随时开关（iOS 默认不主动读取剪贴板以尊重隐私）。
  - 内置本地安全配对桥接（`127.0.0.1:16800` + 随机配对令牌）与开源 [`browser-extension/`](browser-extension/)（Manifest V3，兼容 Chrome / Edge / Brave / Firefox），支持右键「使用 AriaFlow 下载」、按文件大小阈值自动接管下载，也可切换为直连远程 NAS RPC 模式。
- **📈 定时限速计划 & 实时带宽曲线**
  - 支持全局上下行限速与自定义时间段定时限速（完美支持跨零点时段，如 `23:00–07:00` 夜间全速 / 白天限速），实时生效于 `aria2`、`libtorrent` 与本机 HTTP 引擎。
  - 侧边栏与移动端节点页均内置 60 秒实时上下行速度曲线图（含峰值标注）。
- **🗂️ 下载前 BT 种子解析与按需选文件**
  - 内置安全 Bencode 解析器（支持 BitTorrent v1/v2 `file tree`、BEP 47 过滤、路径穿越防护与 `info_hash` 校验），支持拖入 `.torrent` 预览全选 / 仅选视频 / 反选。
- **🌐 系统代理异步检测与实时热切换 + WAL SQLite 历史持久化**
  - 异步自动检测系统 HTTP / SOCKS5 代理并实时热更新本机引擎，不卡顿界面且不干扰远程 NAS 设置；WAL 模式 SQLite 持久化历史记录，配合 `aria2.session` / `fastresume` 实现重启秒续。

---

## 快捷键

| 快捷键 | 功能 |
| :--- | :--- |
| `Ctrl+N` / `Cmd+N` | 新建下载任务 |
| `Ctrl+F` / `Cmd+F` | 聚焦任务搜索框 |
| `Ctrl+,` / `Cmd+,` | 打开限速、剪贴板与浏览器扩展设置 |
| 拖入 `.torrent` 文件到窗口 | 自动打开新建弹窗并解析种子文件列表 |

---

## 安装说明

前往 [GitHub Releases](https://github.com/wangchaozhi/ariaflow/releases/latest) 下载对应平台的最新发行包。所有桌面端包均**已内置引擎与完整运行库**，无需额外下载其他软件或运行库，打开即可使用。

### macOS 14+（Apple Silicon / arm64）
1. 下载 `AriaFlow-vX.Y.Z-macos-arm64.dmg`（推荐）或 `.zip`（已内置 `aria2c`、`libtorrent` 与全部框架/动态库）。
2. 打开 `.dmg` 将 `AriaFlow.app` 拖入「应用程序（Applications）」文件夹。
3. 本安装包使用 ad-hoc 签名，若首次打开提示“无法验证开发者”，在终端执行一次以下命令即可：
```bash
xattr -cr /Applications/AriaFlow.app
```

### Windows（x64 绿色免安装）
1. 下载 `AriaFlow-vX.Y.Z-windows-x64.zip`（已内置 `aria2c.exe`、Qt 6 运行时与 MSVC C++ 运行库，无需安装 `vc_redist`）。
2. 解压到任意目录后，直接双击 `AriaFlow.exe` 启动使用。

### Linux（x86_64 AppImage）
1. 下载 `AriaFlow-vX.Y.Z-linux-x86_64.AppImage`（Ubuntu 22.04 构建，已内置 `aria2c`、`libtorrent` 与 X11 / Wayland 支持）。
2. 赋予执行权限并直接运行：
```bash
chmod +x AriaFlow-*-linux-x86_64.AppImage
./AriaFlow-*-linux-x86_64.AppImage
```
> 若系统未安装 FUSE，可附加 `--appimage-extract-and-run` 参数运行。

### Android（arm64-v8a APK）
1. 下载 `AriaFlow-vX.Y.Z-android-arm64.apk` 并直接安装。
2. 开箱即可在本机下载 HTTP / HTTPS 文件（开启通知权限后自动启用后台保活通知）；如需管理远程 BT/磁力下载，点击顶部节点按钮添加你的 NAS / aria2 RPC 地址即可。

### iOS（arm64 IPA / Simulator）
1. 真机自签安装：下载 `AriaFlow-vX.Y.Z-ios-device-arm64.ipa`，通过 **AltStore / SideStore / TrollStore / Xcode** 签名安装到 iPhone / iPad。
2. 模拟器测试：下载 `AriaFlow-vX.Y.Z-ios-simulator-x86_64.zip`，解压后拖入 Xcode iOS Simulator 即可运行。
3. 本机下载文件会保存在「文件 App › 我的 iPhone › AriaFlow」中，随时查看与分享。

### 浏览器伴侣扩展（Chrome / Edge / Firefox）
1. 下载 `AriaFlow-vX.Y.Z-browser-extension.zip` 并解压（或直接使用仓库内的 [`browser-extension/`](browser-extension/) 目录）。
2. Chrome / Edge 打开 `chrome://extensions` 开启开发者模式 -> 点击「加载已解压的扩展程序」选择该目录；Firefox 打开 `about:debugging#/runtime/this-firefox` 载入 `manifest.json`。
3. 在 AriaFlow 桌面端打开「限速与高级设置」复制 **配对令牌**，粘贴到扩展弹窗中即可一键接管浏览器下载。

---

## 源码构建

### 环境要求

- **CMake** >= 3.21 & **Ninja**
- 支持 **C++20** 的编译器（Clang / GCC / MSVC 2022）
- **Qt 6.5+**（必需：`Core`, `Gui`, `Qml`, `Quick`, `QuickControls2`, `QuickDialogs2`, `QuickLayouts`, `Network`, `Sql`；推荐：`WebSockets`）
- **可选（桌面端）**：`libtorrent-rasterbar`（检测到后自动启用双引擎）与 `aria2c`

### 编译与测试

```bash
# macOS (Homebrew)
brew install qt cmake ninja aria2 libtorrent-rasterbar

cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qt);$(brew --prefix libtorrent-rasterbar);$(brew --prefix)"

cmake --build build --parallel
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
open build/AriaFlow.app
```

> 推送 `v*` 标签会自动触发 GitHub Actions 完成 macOS、Windows、Linux、Android APK、iOS IPA/Simulator 与浏览器扩展的自动化编译、测试、打包与 Release 发布。

---

## 项目结构

```text
ariaflow/
├── CMakeLists.txt
├── CMakePresets.json
├── browser-extension/              # Manifest V3 浏览器伴侣扩展（Chrome / Edge / Firefox）
├── scripts/
│   ├── macos_bundle_fixup.py       # macOS 独立依赖重定位、全量校验与由内而外签名脚本
│   └── generate_mobile_icons.py    # Android / iOS / 浏览器扩展多尺寸图标生成脚本
├── resources/
│   ├── icons/                      # 应用图标（PNG / ICNS / ICO / Mobile）
│   ├── macos/Info.plist.in         # macOS Bundle 元数据模板
│   ├── ios/                        # iOS Info.plist 模板（含 Files 共享）与全套 AppIcon
│   ├── android/                    # AndroidManifest、mipmap 图标与前台保活服务 Java 实现
│   ├── windows/                    # Windows 版本资源模板与 UTF-8/DPI 清单
│   └── linux/ariaflow.desktop      # Linux 桌面入口与协议关联
├── src/
│   ├── main.cpp                    # 应用入口、系统 CA 证书配置、QML 启动与冒烟自检
│   ├── mobile/
│   │   └── MobilePlatformHelper.*  # Android JNI 保活桥接 / iOS 目录与平台能力适配
│   └── core/
│       ├── DownloadTask.h          # 统一任务数据结构与状态枚举
│       ├── AppController.*         # 暴露给 QML 的顶层应用控制器
│       ├── TaskListModel.*         # 增量 diff 更新的 QAbstractListModel 任务模型
│       ├── Aria2RpcClient.*        # aria2 JSON-RPC 2.0 + WebSocket 实时事件推送客户端
│       ├── NativeHttpEngine.*      # 移动端内置 HTTP/HTTPS Range 断点续传引擎
│       ├── LibtorrentEngine.*      # libtorrent-rasterbar BT/uTP 引擎（fastresume + 代理 + 限速）
│       ├── SpeedLimitScheduler.*   # 全局/定时限速调度器与 60s 带宽历史采样器
│       ├── ClipboardMonitor.*      # 剪贴板链接智能过滤与防重复监听
│       ├── NodeProfileManager.*    # 多台远程 NAS / aria2 节点持久化管理
│       ├── BrowserBridgeServer.*   # 本机令牌认证 HTTP 桥接服务（供浏览器扩展推送）
│       ├── Aria2ProcessManager.*   # 本地 aria2c 进程安全托管与 CA/生命周期管理
│       ├── Aria2EngineInstaller.*  # 内置 / 本地 aria2 引擎发现与校验安装
│       ├── TorrentParser.*         # 原生安全 Bencode 解析器（v1/v2 + info_hash 校验）
│       ├── BtTrackerManager.*      # 公开 BT Tracker 自动缓存与同步管理
│       ├── SystemProxyHelper.*     # 跨平台系统代理检测与凭据脱敏
│       └── HistoryDatabase.*       # WAL SQLite 历史记录与多文件明细持久化
├── qml/
│   ├── Main.qml                    # 响应式桌面 / 移动端主界面、剪贴板横幅与拖拽支持
│   ├── theme/Theme.qml             # 统一设计 Token（深浅色主题）
│   └── components/
│       ├── TaskCard.qml            # 任务卡片组件
│       ├── TaskInspector.qml       # 任务详情、虚拟化文件列表与分片地图
│       ├── NewTaskDialog.qml       # 新建任务、目录选择与 BT 预解析选文件弹窗
│       ├── SpeedChart.qml          # 实时上下行带宽曲线组件（Canvas）
│       ├── AdvancedSettingsDialog.qml # 限速计划、剪贴板、WS 状态、保活与扩展配对弹窗
│       ├── NodeManagerDialog.qml   # 多节点本机 / 远程 NAS 管理切换弹窗
│       └── ProxySettingsDialog.qml # 代理设置与实时热切换弹窗
└── tests/                          # 8 套 Qt Test 单元测试（模型、解析、代理、历史库、RPC/WS、双引擎、限速/桥接、内置 HTTP）
```

---

## Roadmap

- [x] Qt 6 QML + C++20 跨平台工程、全端 CI 与完整单元测试体系
- [x] `aria2` JSON-RPC 2.0（`system.multicall`）与本机随机密钥安全托管
- [x] `libtorrent-rasterbar` 双引擎支持（uTP / fastresume / 代理 / 选择性下载）
- [x] 下载前 `.torrent`（v1/v2）与磁力解析选文件、窗口拖拽支持
- [x] 公开 BT Tracker 自动更新与缓存管理
- [x] 跨平台系统代理异步检测与实时热切换
- [x] WAL SQLite 历史记录持久化与断点续传
- [x] 三端零依赖开箱即用自动打包发布（DMG / ZIP / AppImage）
- [x] WebSocket 实时事件推送（秒级响应 + 空闲降频省电）
- [x] 剪贴板链接智能监听 & Manifest V3 浏览器伴侣扩展一键接管
- [x] 全局/定时限速计划与实时带宽速度曲线
- [x] 多节点远程 NAS 配置管理
- [x] Android & iOS 移动端原生支持（内置断点续传引擎 + Android 前台保活 + iOS 文件 App 同步 + CI 自动构建 APK/IPA）

---

## 开源协议

本项目基于 [MIT License](LICENSE) 开源。

Copyright © 2026 [wangchaozhi](https://github.com/wangchaozhi).
