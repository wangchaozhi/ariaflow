<div align="center">

<img src="resources/icons/appicon.png" width="96" height="96" alt="AriaFlow 图标" />

# AriaFlow

**免费开源、原生 C++20 / Qt 6 打造的双引擎跨平台轻量下载器（Motrix 替代）**  
`aria2` + `libtorrent` 双引擎 · 下载前 BT/磁力选文件 · 系统代理热切换 · 本机 / 远程 NAS 无缝切换

[![Release](https://img.shields.io/github/v/release/wangchaozhi/ariaflow?color=007aff&label=Release)](https://github.com/wangchaozhi/ariaflow/releases)
[![CI](https://img.shields.io/github/actions/workflow/status/wangchaozhi/ariaflow/ci.yml?branch=main&label=CI)](https://github.com/wangchaozhi/ariaflow/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20macOS%20%7C%20Linux-brightgreen.svg)](https://github.com/wangchaozhi/ariaflow/releases)
[![Stars](https://img.shields.io/github/stars/wangchaozhi/ariaflow?style=flat&color=f59e0b)](https://github.com/wangchaozhi/ariaflow/stargazers)

**简体中文** | [English](README.en.md) | [日本語](README.ja.md)

[下载最新版](https://github.com/wangchaozhi/ariaflow/releases/latest) · [对比同类](#对比同类) · [功能亮点](#功能亮点) · [快捷键](#快捷键) · [安装说明](#安装说明) · [源码构建](#源码构建)

</div>

> 原生 C++20 + Qt 6 (QML) 编写，告别 Electron 臃肿内存占用；三端发行版均已内置引擎与运行库，打开即用。如果 AriaFlow 让你的日常和 BT 下载更顺手，欢迎点一颗 ⭐ **Star** 支持项目持续迭代！

---

## 对比同类

| 特性 | **AriaFlow** | Motrix | Persepolis | AriaNg |
| :--- | :---: | :---: | :---: | :---: |
| **技术栈与内存占用** | **原生 C++20 / Qt 6（极低内存）** | Electron（高内存） | Python / PyQt | 纯 Web 前端（需浏览器） |
| **下载引擎架构** | **`aria2` + `libtorrent` (uTP) 双引擎**<br>*(macOS/Linux 双引擎，Windows 内置 aria2)* | 仅 `aria2` | 仅 `aria2` | 仅连接外部 `aria2` |
| **下载前 BT / 磁力解析选文件** | **✅ 支持（种子/磁力预解析 + 拖入 `.torrent`）** | ⚠️ 基础支持 | ❌ | ⚠️ 依赖外部解析 |
| **系统代理自动检测与热切换** | **✅ 自动跟随并实时热切换** | ⚠️ 手动静态配置 | ⚠️ 手动配置 | ❌ |
| **SQLite 历史 + 断点续传** | **✅ WAL SQLite 历史 + session / fastresume** | ⚠️ 仅 session 文件 | ✅ | ❌（仅浏览器缓存） |
| **零依赖开箱即用安装包** | **✅ 全平台内置引擎与运行库，打开即用** | ✅ | ⚠️ 部分平台需配环境 | ❌（需自行部署服务端） |
| **响应式桌面 / 窄屏双端 UI** | **✅ 统一 QML 自适应布局 + 深浅色主题** | 仅桌面端 | 仅桌面端 | 响应式 Web |

---

## 功能亮点

- **⚡ 双引擎高速驱动（`aria2` + `libtorrent`）**
  - HTTP / HTTPS / FTP 多线程分片下载由内置 `aria2c` 接管；BitTorrent / Magnet 任务在 macOS 与 Linux 上支持原生 `libtorrent-rasterbar`（uTP / DHT / PEX / 公开 Tracker 自动同步），复杂 NAT 穿透更稳定，并可随时一键在 `libtorrent` 与 `aria2` 之间切换。
  - Windows 便携版内置官方 `aria2c.exe`，同样原生支持 HTTP / HTTPS / FTP / BitTorrent / Magnet 全协议下载。
- **🗂️ 下载前 BT 种子解析与按需选文件**
  - 内置原生 Bencode 解析器（支持 BitTorrent v1、v2 `file tree` 及 BEP 47 填充文件过滤，并自动校验 `info_hash` 与路径安全），支持点击选择或直接将 `.torrent` 拖入主窗口，在开始下载前预览完整文件列表，提供全选 / 仅选视频 / 反选等快捷操作。
  - 磁力链接支持优先通过 HTTPS 缓存校验 `info_hash` 极速解析或调用本地引擎拉取元数据，也支持跳过预解析直接下载全部。
- **🌐 系统代理自动检测与实时热切换**
  - 异步自动检测系统 HTTP / SOCKS5 代理配置（不卡顿界面），也支持手动指定 HTTP / SOCKS5 代理或一键直连。
  - 切换代理时实时热更新本机 `aria2` 与 `libtorrent` 配置，无需重启应用，同时严格隔离不会误改远程 NAS 节点设置。
- **🏠 本机安全托管 + 远程 NAS RPC 无缝切换**
  - 桌面端自动启动并守护内置 `aria2c` 进程，每次启动自动生成随机本地 RPC 密钥保护本机端口安全，退出时优雅保存会话并清理进程。
  - 完整支持标准 aria2 JSON-RPC 2.0（`system.multicall` 原子轮询），可持久化配置并一键切换连接家庭 NAS、软路由或 Docker 中的远程 aria2 节点。
- **💾 SQLite 历史持久化 + 完整断点续传**
  - 使用 WAL 模式 SQLite 持久化已完成任务与多文件明细，配合 `aria2.session` 与 `libtorrent` `fastresume` 机制，重启应用后无需重算大文件哈希即可秒速续传。
- **🎨 现代原生 QML UI & 深浅色主题**
  - 基于 Qt 6 Quick (QML) 构建，默认跟随系统深浅色模式并持久化偏好；宽屏呈现高效三栏桌面布局（导航栏 + 任务列表 + 详情/分片地图），窄屏自动切换为自适应底栏与详情抽屉；支持批量多行粘贴链接、失败任务一键重试、移除任务时可选同时删除本地文件。
- **📦 零外部依赖，下载打开即用**
  - 官方 Release 安装包已完整打包 `aria2c`、`libtorrent`（macOS / Linux）、Qt 6 运行时、QML 模块、SQLite / TLS 插件与 MSVC C++ 运行库（Windows 无需另装 `vc_redist`），无需 Homebrew / apt / 命令行配置，打开即下。

---

## 快捷键

| 快捷键 | 功能 |
| :--- | :--- |
| `Ctrl+N` / `Cmd+N` | 新建下载任务 |
| `Ctrl+F` / `Cmd+F` | 聚焦任务搜索框 |
| `Ctrl+,` / `Cmd+,` | 打开代理设置 |
| 拖入 `.torrent` 文件到窗口 | 自动打开新建弹窗并解析种子文件列表 |

---

## 安装说明

前往 [GitHub Releases](https://github.com/wangchaozhi/ariaflow/releases/latest) 下载对应平台的最新发行包。所有平台均**已内置引擎与完整运行库**，无需额外下载其他软件或运行库，打开即可使用。

### macOS 14+（Apple Silicon / arm64）

1. 下载 `AriaFlow-vX.Y.Z-macos-arm64.dmg`（推荐）或 `.zip`（已内置 `aria2c`、`libtorrent` 与全部动态库）。
2. 打开 `.dmg` 将 `AriaFlow.app` 拖入「应用程序（Applications）」文件夹，或解压 `.zip` 后直接运行。
3. 本安装包使用 ad-hoc 签名（非苹果开发者付费证书），若首次打开提示“无法验证开发者”或“已损坏”，请在终端执行一次以下命令解除隔离属性即可：

```bash
xattr -cr /Applications/AriaFlow.app
```

### Windows（x64 绿色免安装）

1. 下载 `AriaFlow-vX.Y.Z-windows-x64.zip`（已内置 `aria2c.exe`、Qt 6 运行时与 MSVC C++ 运行库，无需安装 `vc_redist`）。
2. 解压到任意目录（支持中文路径）。
3. 双击 `AriaFlow.exe` 即可直接启动使用。

### Linux（x86_64 AppImage）

1. 下载 `AriaFlow-vX.Y.Z-linux-x86_64.AppImage`（在 Ubuntu 22.04 构建以兼容广泛发行版，已内置 `aria2c`、`libtorrent` 与 X11 / Wayland 支持）。
2. 赋予可执行权限并直接运行：

```bash
chmod +x AriaFlow-*-linux-x86_64.AppImage
./AriaFlow-*-linux-x86_64.AppImage
```

> 若系统未安装 FUSE（如部分容器或精简发行版），可附加参数直接运行：`./AriaFlow-*-linux-x86_64.AppImage --appimage-extract-and-run`

---

## 源码构建

### 环境要求

- **CMake** >= 3.21 & **Ninja**
- 支持 **C++20** 的编译器（Clang / GCC / MSVC 2022）
- **Qt 6.5+**（`Core`, `Gui`, `Qml`, `Quick`, `QuickControls2`, `QuickDialogs2`, `QuickLayouts`, `Network`, `Sql`）
- **可选**：`libtorrent-rasterbar`（检测到后自动启用 `aria2 + libtorrent` 双引擎；传入 `-DARIAFLOW_REQUIRE_LIBTORRENT=ON` 可强制开启）
- **运行时引擎**：`aria2c`（仅连接远程 NAS RPC 节点时本机可不安装）

### 安装依赖

```bash
# macOS (Homebrew)
brew install qt cmake ninja aria2 libtorrent-rasterbar

# Ubuntu / Debian
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build aria2 libtorrent-rasterbar-dev \
  libgl1-mesa-dev libegl1-mesa-dev libxkbcommon-dev libxcb-cursor0
```

### 编译与测试

```bash
# 1. 配置工程（macOS 示例，Linux / Windows 请将 CMAKE_PREFIX_PATH 指向 Qt 6 安装目录）
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qt);$(brew --prefix libtorrent-rasterbar);$(brew --prefix)"

# 2. 并行编译
cmake --build build --parallel

# 3. 运行单元测试（6 套测试）
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure

# 4. 启动应用（macOS）
open build/AriaFlow.app
```

> 仓库同时提供 [`CMakePresets.json`](CMakePresets.json)，可通过 `cmake --preset debug` / `cmake --preset release` 快速构建。推送 `v*` 标签会自动触发 GitHub Actions 完成三端编译、测试、独立打包与 Release 发布。

---

## 项目结构

```text
ariaflow/
├── CMakeLists.txt
├── CMakePresets.json
├── scripts/
│   └── macos_bundle_fixup.py       # macOS 独立依赖重定位、全量校验与由内而外签名脚本
├── resources/
│   ├── icons/                      # 应用图标（PNG / ICNS / ICO / Mobile）
│   ├── macos/Info.plist.in         # macOS Bundle 元数据模板
│   ├── windows/                    # Windows 版本资源模板与 UTF-8/DPI 清单
│   └── linux/ariaflow.desktop      # Linux 桌面入口与协议关联
├── src/
│   ├── main.cpp                    # 应用入口、系统 CA 证书配置、QML 启动与冒烟自检
│   └── core/
│       ├── DownloadTask.h          # 统一任务数据结构与状态枚举
│       ├── AppController.*         # 暴露给 QML 的顶层应用控制器
│       ├── TaskListModel.*         # 增量 diff 更新的 QAbstractListModel 任务模型
│       ├── Aria2RpcClient.*        # aria2 JSON-RPC 2.0 客户端（system.multicall）
│       ├── Aria2ProcessManager.*   # 本地 aria2c 进程安全托管与 CA/生命周期管理
│       ├── Aria2EngineInstaller.*  # 内置 / 本地 aria2 引擎发现与校验安装
│       ├── LibtorrentEngine.*      # libtorrent-rasterbar BT/uTP 引擎（fastresume + 代理）
│       ├── TorrentParser.*         # 原生安全 Bencode 解析器（v1/v2 + info_hash 校验）
│       ├── BtTrackerManager.*      # 公开 BT Tracker 自动缓存与同步管理
│       ├── SystemProxyHelper.*     # 跨平台系统代理检测与凭据脱敏
│       └── HistoryDatabase.*       # WAL SQLite 历史记录与多文件明细持久化
├── qml/
│   ├── Main.qml                    # 响应式三栏桌面 / 窄屏主界面、快捷键与拖拽支持
│   ├── theme/Theme.qml             # 统一设计 Token（深浅色主题）
│   └── components/
│       ├── TaskCard.qml            # 任务卡片组件
│       ├── TaskInspector.qml       # 任务详情、虚拟化文件列表与分片地图
│       ├── NewTaskDialog.qml       # 新建任务、目录选择与 BT 预解析选文件弹窗
│       └── ProxySettingsDialog.qml # 代理设置与实时热切换弹窗
└── tests/                          # Qt Test 单元测试（模型、解析、代理、历史库、RPC、双引擎）
```

---

## Roadmap

- [x] Qt 6 QML + C++20 跨平台工程、三端 CI 与完整单元测试体系
- [x] `aria2` JSON-RPC 2.0（`system.multicall`）与本机随机密钥安全托管
- [x] `libtorrent-rasterbar` 双引擎支持（uTP / fastresume / 代理 / 选择性下载）
- [x] 下载前 `.torrent`（v1/v2）与磁力解析选文件、窗口拖拽支持
- [x] 公开 BT Tracker 自动更新与缓存管理
- [x] 跨平台系统代理异步检测与实时热切换
- [x] WAL SQLite 历史记录持久化与断点续传
- [x] 三端零依赖开箱即用自动打包发布（DMG / ZIP / AppImage）
- [ ] WebSocket 实时事件推送（进一步降低轮询功耗）
- [ ] 剪贴板链接监听 & 浏览器扩展一键接管
- [ ] 定时限速计划与全局速度曲线

---

## 开源协议

本项目基于 [MIT License](LICENSE) 开源。

Copyright © 2026 [wangchaozhi](https://github.com/wangchaozhi).
