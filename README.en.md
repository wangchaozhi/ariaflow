<div align="center">

<img src="resources/icons/appicon.png" width="96" height="96" alt="AriaFlow Logo" />

# AriaFlow

**Free, Open-Source, Native C++20 / Qt 6 Cross-Platform Download Manager (Motrix Alternative)**  
`aria2` + `libtorrent` Dual Engine · Pre-Download BT/Magnet File Selection · Live Proxy Hot-Switch · Local & Remote NAS RPC

[![Release](https://img.shields.io/github/v/release/wangchaozhi/ariaflow?color=007aff&label=Release)](https://github.com/wangchaozhi/ariaflow/releases)
[![CI](https://img.shields.io/github/actions/workflow/status/wangchaozhi/ariaflow/ci.yml?branch=main&label=CI)](https://github.com/wangchaozhi/ariaflow/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20macOS%20%7C%20Linux-brightgreen.svg)](https://github.com/wangchaozhi/ariaflow/releases)
[![Stars](https://img.shields.io/github/stars/wangchaozhi/ariaflow?style=flat&color=f59e0b)](https://github.com/wangchaozhi/ariaflow/stargazers)

[简体中文](README.md) | **English** | [日本語](README.ja.md)

[Download Latest](https://github.com/wangchaozhi/ariaflow/releases/latest) · [Comparison](#comparison) · [Features](#features) · [Shortcuts](#shortcuts) · [Installation](#installation) · [Build from Source](#build-from-source)

</div>

> Built with native C++20 and Qt 6 (QML) — zero Electron memory bloat, and every official release bundles all engines and runtimes ready to open and use. If AriaFlow makes your downloads faster and cleaner, consider giving it a ⭐ **Star**!

---

## Comparison

| Feature | **AriaFlow** | Motrix | Persepolis | AriaNg |
| :--- | :---: | :---: | :---: | :---: |
| **Tech Stack & Memory** | **Native C++20 / Qt 6 (Ultra-low RAM)** | Electron (High RAM) | Python / PyQt | Web-only (Browser required) |
| **Download Engine** | **`aria2` + `libtorrent` (uTP) Dual Engine**<br>*(Dual engine on macOS/Linux; bundled `aria2` on Windows)* | `aria2` only | `aria2` only | External `aria2` only |
| **Pre-Download BT / Magnet Selection** | **✅ Built-in parser & drag-drop `.torrent`** | ⚠️ Basic | ❌ | ⚠️ External daemon |
| **System Proxy Auto-Detect & Hot-Switch** | **✅ Async auto-detect & live hot-switch** | ⚠️ Manual static config | ⚠️ Manual config | ❌ |
| **SQLite History & Resume** | **✅ WAL SQLite + session / fastresume** | ⚠️ Session file only | ✅ | ❌ (Browser cache only) |
| **Zero-Dependency Bundled Releases** | **✅ Bundled engines & runtimes, open & use** | ✅ | ⚠️ Extra setup on some OS | ❌ (Self-hosted backend) |
| **Responsive Desktop / Narrow UI** | **✅ Adaptive QML UI + Dark/Light Theme** | Desktop only | Desktop only | Responsive Web |

---

## Features

- **⚡ Dual-Engine Architecture (`aria2` + `libtorrent`)**
  - High-speed multi-connection HTTP / HTTPS / FTP downloads powered by bundled `aria2c`, paired with native `libtorrent-rasterbar` on macOS & Linux for BitTorrent / Magnet tasks (uTP, DHT, PEX, and automatic public Tracker sync) with one-click switching between `libtorrent` and `aria2`.
  - The Windows portable package ships with bundled `aria2c.exe`, natively supporting HTTP / HTTPS / FTP / BitTorrent / Magnet out of the box.
- **🗂️ Pre-Download BT Parsing & Selective File Download**
  - Built-in hardened Bencode parser supporting BitTorrent v1, v2 `file tree`, BEP 47 pad file filtering, strict path traversal protection, and raw `info_hash` verification. Open or drag-and-drop `.torrent` files onto the window to inspect files and pick only what you need (Select All / Videos Only / Invert).
  - Magnet links resolve metadata via SHA-1 verified HTTPS cache or local engine before downloading, with an option to bypass preview and download immediately.
- **🌐 Async System Proxy Detection & Live Hot-Switching**
  - Non-blocking system proxy detection for HTTP / SOCKS5 proxies, plus manual proxy configuration and direct mode.
  - Updates local `aria2` and `libtorrent` proxy settings live without restarting the app, while never overwriting remote NAS node configurations.
- **🏠 Hardened Local Supervision + Remote NAS RPC**
  - Automatically launches and supervises the bundled `aria2c` daemon using a per-session random RPC secret token and saves sessions cleanly on exit.
  - Full aria2 JSON-RPC 2.0 support (`system.multicall` atomic polling) to persist and switch seamlessly to remote NAS, router, or Docker aria2 nodes.
- **💾 WAL SQLite History & Fast Breakpoint Resume**
  - Persists completed tasks and multi-file details in WAL-mode SQLite alongside `aria2.session` and `libtorrent` `fastresume` data so large downloads resume instantly across restarts without full re-hashing.
- **🎨 Native Adaptive QML UI & Dark/Light Theme**
  - Follows your OS color scheme by default and persists theme preferences; transitions smoothly from a 3-column desktop workspace (sidebar, task list, inspector & piece map) to a compact narrow layout with bottom tabs and drawer. Supports multi-line batch URL paste, one-click retry for failed tasks, and optional local file deletion on removal.
- **📦 Truly Open-and-Use Releases**
  - Every release package bundles `aria2c`, `libtorrent` (macOS / Linux), Qt 6 runtime, QML modules, SQLite & TLS plugins, and MSVC C++ CRT DLLs (no `vc_redist` needed on Windows).

---

## Shortcuts

| Shortcut | Action |
| :--- | :--- |
| `Ctrl+N` / `Cmd+N` | Open New Task dialog |
| `Ctrl+F` / `Cmd+F` | Focus task search box |
| `Ctrl+,` / `Cmd+,` | Open Proxy Settings |
| Drag & drop `.torrent` onto window | Open and preview torrent file list |

---

## Installation

Download the latest release for your OS from [GitHub Releases](https://github.com/wangchaozhi/ariaflow/releases/latest). Every package **bundles the download engine and all required runtime libraries** so you can open and start downloading immediately.

### macOS 14+ (Apple Silicon / arm64)

1. Download `AriaFlow-vX.Y.Z-macos-arm64.dmg` (recommended) or `.zip` (`aria2c`, `libtorrent`, and all frameworks/dylibs are bundled inside).
2. Open the `.dmg` and drag `AriaFlow.app` to **Applications**, or unzip and launch directly.
3. Because releases use ad-hoc signing (no paid Apple Developer certificate), if macOS Gatekeeper warns on first launch, run this command once:

```bash
xattr -cr /Applications/AriaFlow.app
```

### Windows (x64 Portable)

1. Download `AriaFlow-vX.Y.Z-windows-x64.zip` (bundles `aria2c.exe`, Qt 6 runtime, and MSVC CRT DLLs — no `vc_redist` install needed).
2. Extract to any folder.
3. Double-click `AriaFlow.exe` to start immediately.

### Linux (x86_64 AppImage)

1. Download `AriaFlow-vX.Y.Z-linux-x86_64.AppImage` (built on Ubuntu 22.04 for broad glibc compatibility; bundles `aria2c`, `libtorrent`, and X11 / Wayland plugins).
2. Make it executable and run:

```bash
chmod +x AriaFlow-*-linux-x86_64.AppImage
./AriaFlow-*-linux-x86_64.AppImage
```

> On systems without FUSE (e.g., containers or minimal distros), run with `--appimage-extract-and-run`.

---

## Build from Source

### Prerequisites

- **CMake** >= 3.21 & **Ninja**
- A **C++20** compiler (Clang / GCC / MSVC 2022)
- **Qt 6.5+** (`Core`, `Gui`, `Qml`, `Quick`, `QuickControls2`, `QuickDialogs2`, `QuickLayouts`, `Network`, `Sql`)
- **Optional**: `libtorrent-rasterbar` (auto-enables dual-engine mode when found; pass `-DARIAFLOW_REQUIRE_LIBTORRENT=ON` to enforce)
- **Runtime engine**: `aria2c` (optional if connecting exclusively to remote NAS RPC nodes)

### Install Dependencies

```bash
# macOS (Homebrew)
brew install qt cmake ninja aria2 libtorrent-rasterbar

# Ubuntu / Debian
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build aria2 libtorrent-rasterbar-dev \
  libgl1-mesa-dev libegl1-mesa-dev libxkbcommon-dev libxcb-cursor0
```

### Configure, Build & Test

```bash
# 1. Configure (macOS example; set CMAKE_PREFIX_PATH to your Qt 6 install on Linux/Windows)
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qt);$(brew --prefix libtorrent-rasterbar);$(brew --prefix)"

# 2. Build
cmake --build build --parallel

# 3. Run unit tests (6 suites)
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure

# 4. Launch (macOS)
open build/AriaFlow.app
```

> [`CMakePresets.json`](CMakePresets.json) is also provided (`cmake --preset debug` / `cmake --preset release`). Pushing a `v*` tag triggers GitHub Actions to build, test, package, smoke-test, and publish all three platforms automatically.

---

## Project Structure

```text
ariaflow/
├── CMakeLists.txt
├── CMakePresets.json
├── scripts/
│   └── macos_bundle_fixup.py       # macOS dylib relocation, strict verification & inside-out signing
├── resources/
│   ├── icons/                      # App icons (PNG / ICNS / ICO / Mobile)
│   ├── macos/Info.plist.in         # macOS bundle Info.plist template
│   ├── windows/                    # Windows VS_VERSION_INFO RC template & UTF-8/DPI manifest
│   └── linux/ariaflow.desktop      # Linux desktop entry & MIME/magnet handlers
├── src/
│   ├── main.cpp                    # Entry point, CA cert bootstrap, QML setup & smoke self-test
│   └── core/
│       ├── DownloadTask.h          # Unified task data model & status enums
│       ├── AppController.*         # Top-level QML-exposed controller
│       ├── TaskListModel.*         # Incremental-diff QAbstractListModel
│       ├── Aria2RpcClient.*        # aria2 JSON-RPC 2.0 client (system.multicall)
│       ├── Aria2ProcessManager.*   # Local aria2c supervision, CA certs & lifecycle management
│       ├── Aria2EngineInstaller.*  # Bundled / local aria2 discovery & verified installer
│       ├── LibtorrentEngine.*      # libtorrent-rasterbar BT/uTP engine (fastresume + proxy)
│       ├── TorrentParser.*         # Hardened Bencode parser (v1/v2 + info_hash verification)
│       ├── BtTrackerManager.*      # Public BT tracker cache & auto-sync
│       ├── SystemProxyHelper.*     # Cross-platform proxy detection & credential redaction
│       └── HistoryDatabase.*       # WAL SQLite history & multi-file persistence
├── qml/
│   ├── Main.qml                    # Adaptive desktop/mobile workspace, shortcuts & drag-drop
│   ├── theme/Theme.qml             # Unified design tokens (dark/light themes)
│   └── components/
│       ├── TaskCard.qml            # Download task card
│       ├── TaskInspector.qml       # Task inspector, virtualized file list & piece map
│       ├── NewTaskDialog.qml       # New task, folder picker & BT file selector dialog
│       └── ProxySettingsDialog.qml # Proxy settings & live hot-switch dialog
└── tests/                          # Qt Test suites (model, parser, proxy, DB, RPC, libtorrent)
```

---

## Roadmap

- [x] Qt 6 QML + C++20 cross-platform architecture, 3-OS CI & unit test suite
- [x] `aria2` JSON-RPC 2.0 (`system.multicall`) & random-secret local daemon supervision
- [x] `libtorrent-rasterbar` dual-engine support (uTP / fastresume / proxy / selective download)
- [x] Pre-download `.torrent` (v1/v2) & magnet file selection + drag-and-drop support
- [x] Automatic public BT Tracker sync with caching
- [x] Async cross-platform system proxy detection & live hot-switching
- [x] WAL SQLite history persistence & breakpoint resume
- [x] Zero-dependency open-and-use releases across macOS, Windows & Linux
- [ ] WebSocket real-time event push
- [ ] Clipboard URL monitoring & browser extension integration
- [ ] Speed limit scheduler & global bandwidth graph

---

## License

Released under the [MIT License](LICENSE).

Copyright © 2026 [wangchaozhi](https://github.com/wangchaozhi).
