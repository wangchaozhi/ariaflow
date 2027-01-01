<div align="center">

<img src="resources/icons/appicon.png" width="96" height="96" alt="AriaFlow Logo" />

# AriaFlow

**Free, Open-Source, Native C++20 / Qt 6 All-Platform Download Manager (Motrix Alternative)**  
`aria2` + `libtorrent` Dual Engine · Native Android & iOS · WebSocket Push · Browser Companion Extension · Speed Scheduler & Graph

[![Release](https://img.shields.io/github/v/release/wangchaozhi/ariaflow?color=007aff&label=Release)](https://github.com/wangchaozhi/ariaflow/releases)
[![CI](https://img.shields.io/github/actions/workflow/status/wangchaozhi/ariaflow/ci.yml?branch=main&label=CI)](https://github.com/wangchaozhi/ariaflow/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20macOS%20%7C%20Linux%20%7C%20Android%20%7C%20iOS-brightgreen.svg)](https://github.com/wangchaozhi/ariaflow/releases)
[![Stars](https://img.shields.io/github/stars/wangchaozhi/ariaflow?style=flat&color=f59e0b)](https://github.com/wangchaozhi/ariaflow/stargazers)

[简体中文](README.md) | **English** | [日本語](README.ja.md)

[Download Latest](https://github.com/wangchaozhi/ariaflow/releases/latest) · [Comparison](#comparison) · [Features](#features) · [Shortcuts](#shortcuts) · [Installation](#installation) · [Build from Source](#build-from-source)

</div>

> Built with native C++20 and Qt 6 (QML) — zero Electron memory bloat, spanning **macOS, Windows, Linux, Android, iOS**, and a **Manifest V3 Browser Companion Extension**. Every official release is self-contained and ready to open and use. If AriaFlow speeds up your workflow, consider giving it a ⭐ **Star**!

---

## Comparison

| Feature | **AriaFlow** | Motrix | Persepolis | AriaNg |
| :--- | :---: | :---: | :---: | :---: |
| **Tech Stack & Memory** | **Native C++20 / Qt 6 (Ultra-low RAM)** | Electron (High RAM) | Python / PyQt | Web-only |
| **Platforms** | **✅ macOS / Windows / Linux / Android / iOS** | Desktop only | Desktop only | Browser Web |
| **Download Engines** | **`aria2` + `libtorrent` (uTP) + Mobile Native HTTP Resume** | `aria2` only | `aria2` only | External `aria2` only |
| **Pre-Download BT / Magnet Selection** | **✅ v1/v2 parser + drag-drop `.torrent`** | ⚠️ Basic | ❌ | ⚠️ External daemon |
| **WebSocket Push & Multi-NAS Profiles** | **✅ WS live events + saved multi-node switcher** | ❌ Polling | ❌ | ✅ |
| **Clipboard Monitor & Browser Extension** | **✅ Smart link monitor + MV3 extension** | ⚠️ 3rd-party | ✅ | ⚠️ 3rd-party |
| **Speed Scheduler & Bandwidth Chart** | **✅ Overnight-capable schedule + 60s live graph** | ⚠️ Static only | ✅ | ❌ |
| **Zero-Dependency Bundled Releases** | **✅ All runtimes & engines bundled** | ✅ | ⚠️ Extra setup | ❌ |

---

## Features

- **⚡ Multi-Engine Architecture (`aria2` + `libtorrent` + Native Mobile HTTP)**
  - **Desktop**: Multi-connection HTTP/HTTPS/FTP downloads powered by bundled `aria2c`, paired with native `libtorrent-rasterbar` (uTP / DHT / PEX / automatic public Tracker sync) on macOS & Linux with one-click switching between `libtorrent` and `aria2`.
  - **Mobile (Android & iOS)**: Built-in resumable HTTP/HTTPS download engine (`Range` resume, pause/retry/rate-limit, persistence across restarts) works out of the box with zero NAS required, plus seamless multi-node remote NAS switching for BT/Magnet management.
- **📱 Native Android & iOS Integration**
  - **Android**: Foreground Keep-Alive Service (`FOREGROUND_SERVICE_DATA_SYNC`) displays live active count & download speed in a silent notification and keeps downloads running reliably in the background; handles `magnet:` intents.
  - **iOS**: Enables `UIFileSharingEnabled` and `LSSupportsOpeningDocumentsInPlace` so downloaded files appear directly in Apple's **Files** app under `AriaFlow`, with Local Network permission declared for LAN NAS RPC.
- **⚡ WebSocket Real-Time Event Push & Multi-Node NAS Manager**
  - Automatically connects to `ws://` / `wss://` for instant `aria2.on*` notifications and adaptively slows idle HTTP polling to save CPU and mobile battery.
  - Save, edit, delete, and switch between local engine and multiple remote NAS / Docker / Seedbox nodes effortlessly.
- **🧩 Clipboard Link Monitor & Manifest V3 Browser Extension**
  - Detects magnet links, FTP URLs, and direct file URLs on the clipboard with a clean dismissible quick-add banner (filtering out regular webpages; opt-in on iOS).
  - Ships with a token-authenticated localhost bridge (`127.0.0.1:16800`) and [`browser-extension/`](browser-extension/) for Chrome, Edge, and Firefox — right-click "Download with AriaFlow", auto-intercept downloads above a size threshold, or push straight to a remote aria2 RPC.
- **📈 Speed Limit Scheduler & Real-Time Bandwidth Curve**
  - Global download/upload caps plus scheduled time-window throttling (supporting overnight spans like `23:00–07:00`), applied live across `aria2`, `libtorrent`, and `NativeHttpEngine`.
  - Real-time 60-second download/upload sparkline chart built into both the desktop sidebar and mobile view.
- **🗂️ Hardened Pre-Download BT Selection & Live Proxy Hot-Switch**
  - Native Bencode parser (BitTorrent v1/v2, BEP 47, path traversal protection, `info_hash` check), async system proxy detection with live hot-switch, and WAL SQLite history persistence.

---

## Shortcuts

| Shortcut | Action |
| :--- | :--- |
| `Ctrl+N` / `Cmd+N` | Open New Task dialog |
| `Ctrl+F` / `Cmd+F` | Focus task search box |
| `Ctrl+,` / `Cmd+,` | Open Speed Limits, Clipboard & Browser Extension settings |
| Drag & drop `.torrent` onto window | Open and preview torrent file list |

---

## Installation

Download the latest release for your platform from [GitHub Releases](https://github.com/wangchaozhi/ariaflow/releases/latest).

### macOS 14+ (Apple Silicon / arm64)
Download `AriaFlow-vX.Y.Z-macos-arm64.dmg` (recommended) or `.zip` and drag `AriaFlow.app` to **Applications**. For ad-hoc signed releases, run once if Gatekeeper prompts:
```bash
xattr -cr /Applications/AriaFlow.app
```

### Windows (x64 Portable)
Download `AriaFlow-vX.Y.Z-windows-x64.zip`, extract, and launch `AriaFlow.exe` (bundles `aria2c.exe`, Qt 6 runtime, and MSVC CRT DLLs — no `vc_redist` required).

### Linux (x86_64 AppImage)
Download `AriaFlow-vX.Y.Z-linux-x86_64.AppImage`, `chmod +x`, and run directly (add `--appimage-extract-and-run` if FUSE is unavailable).

### Android (arm64-v8a APK)
Download and install `AriaFlow-vX.Y.Z-android-arm64.apk`. Works immediately for on-device HTTP/HTTPS downloads with background keep-alive notification, and connects to any remote aria2 NAS node.

### iOS (arm64 IPA / Simulator)
- **Device**: Sideload `AriaFlow-vX.Y.Z-ios-device-arm64.ipa` via **AltStore / SideStore / TrollStore / Xcode**.
- **Simulator**: Unzip `AriaFlow-vX.Y.Z-ios-simulator-x86_64.zip` and drag `AriaFlow.app` onto the Xcode iOS Simulator.
- On-device downloads appear directly in **Files › On My iPhone › AriaFlow**.

### Browser Companion Extension (Chrome / Edge / Firefox)
Download and extract `AriaFlow-vX.Y.Z-browser-extension.zip`, load unpacked in `chrome://extensions` (or temporary add-on in Firefox `about:debugging`), then paste your Pairing Token from AriaFlow's **Settings** dialog.

---

## Build from Source

Requires **CMake >= 3.21**, **Ninja**, a **C++20** compiler, and **Qt 6.5+** (`Core`, `Gui`, `Qml`, `Quick`, `QuickControls2`, `QuickDialogs2`, `QuickLayouts`, `Network`, `Sql`, optional `WebSockets`). Optional on desktop: `libtorrent-rasterbar` and `aria2c`.

```bash
# macOS (Homebrew)
brew install qt cmake ninja aria2 libtorrent-rasterbar
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qt);$(brew --prefix libtorrent-rasterbar);$(brew --prefix)"
cmake --build build --parallel
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
open build/AriaFlow.app
```

---

## Roadmap

- [x] Qt 6 QML + C++20 cross-platform architecture, 5-platform CI & 8 unit test suites
- [x] `aria2` JSON-RPC 2.0 (`system.multicall`) & random-secret local supervision
- [x] `libtorrent-rasterbar` dual-engine support (uTP / fastresume / proxy / selective download)
- [x] Pre-download `.torrent` (v1/v2) & magnet file selection + drag-and-drop
- [x] Async system proxy detection & live hot-switch + WAL SQLite history
- [x] Zero-dependency open-and-use desktop releases (DMG / ZIP / AppImage)
- [x] WebSocket real-time event push & adaptive polling
- [x] Clipboard link monitor & Manifest V3 browser companion extension
- [x] Speed limit scheduler & 60s real-time global bandwidth chart
- [x] Multi-node remote NAS profile manager
- [x] Native Android & iOS support (built-in resumable HTTP engine, Android keep-alive service, iOS Files sync, automated APK/IPA releases)

---

## License

Released under the [MIT License](LICENSE).

Copyright © 2026 [wangchaozhi](https://github.com/wangchaozhi).
