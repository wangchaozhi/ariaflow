<div align="center">

<img src="resources/icons/appicon.png" width="96" height="96" alt="AriaFlow Logo" />

# AriaFlow

**無料・オープンソースのネイティブ C++20 / Qt 6 製デュアルエンジン軽量ダウンローダー（Motrix 代替）**  
`aria2` + `libtorrent` デュアルエンジン · ダウンロード前 BT ファイル選択 · プロキシ自動切替 · ローカル / NAS リモート管理

[![Release](https://img.shields.io/github/v/release/wangchaozhi/ariaflow?color=007aff&label=Release)](https://github.com/wangchaozhi/ariaflow/releases)
[![CI](https://img.shields.io/github/actions/workflow/status/wangchaozhi/ariaflow/ci.yml?branch=main&label=CI)](https://github.com/wangchaozhi/ariaflow/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20macOS%20%7C%20Linux-brightgreen.svg)](https://github.com/wangchaozhi/ariaflow/releases)
[![Stars](https://img.shields.io/github/stars/wangchaozhi/ariaflow?style=flat&color=f59e0b)](https://github.com/wangchaozhi/ariaflow/stargazers)

[简体中文](README.md) | [English](README.en.md) | **日本語**

[最新版をダウンロード](https://github.com/wangchaozhi/ariaflow/releases/latest) · [他ツールとの比較](#他ツールとの比較) · [主な機能](#主な機能) · [ショートカット](#ショートカット) · [インストール](#インストール)

</div>

> Electron 不使用のネイティブ C++20 / Qt 6 (QML) 製で超軽量。全プラットフォームのリリースにダウンロードエンジンとランタイムを同梱しており、解凍・起動してすぐ使えます。気に入ったら ⭐ **Star** で応援してください！

---

## 他ツールとの比較

| 機能 | **AriaFlow** | Motrix | Persepolis | AriaNg |
| :--- | :---: | :---: | :---: | :---: |
| **技術スタック・メモリ消費** | **ネイティブ C++20 / Qt 6（超軽量）** | Electron（高メモリ） | Python / PyQt | Web フロントのみ |
| **ダウンロードエンジン** | **`aria2` + `libtorrent` (uTP)**<br>*(macOS/Linux デュアル、Windows は `aria2` 内蔵)* | `aria2` のみ | `aria2` のみ | 外部 `aria2` のみ |
| **BT / マグネット事前ファイル選択** | **✅ 対応（`.torrent` D&D 対応）** | ⚠️ 基本対応 | ❌ | ⚠️ 外部依存 |
| **システムプロキシ自動検出＆即時切替** | **✅ 非同期検出＆再起動不要で反映** | ⚠️ 手動設定 | ⚠️ 手動設定 | ❌ |
| **SQLite 履歴 ＋ レジューム** | **✅ WAL SQLite ＋ session / fastresume** | ⚠️ session のみ | ✅ | ❌（ブラウザ保存のみ） |
| **依存ゼロのオールインワン配布** | **✅ エンジン・ランタイム同梱で即利用可** | ✅ | ⚠️ 一部環境設定要 | ❌（サーバー構築要） |
| **レスポンシブ UI ＋ ダークモード** | **✅ QML アダプティブ UI** | デスクトップのみ | デスクトップのみ | レスポンシブ Web |

---

## 主な機能

- **⚡ デュアルエンジン（`aria2` + `libtorrent`）**：HTTP / HTTPS / FTP は内蔵 `aria2c` でマルチスレッド高速ダウンロード。macOS・Linux では BitTorrent / Magnet にネイティブ `libtorrent-rasterbar`（uTP / DHT / PEX / 公開トラッカー自動同期）を利用でき、ワンクリックでエンジンを切替可能。Windows 版も内蔵 `aria2c.exe` で全プロトコルに対応。
- **🗂️ ダウンロード前の BT 解析とファイル選択**：v1 / v2 (`file tree`)・パストラバーサル対策・`info_hash` 検証を備えたネイティブ Bencode パーサーを内蔵。`.torrent` ファイルをウィンドウへドラッグ＆ドロップするだけで内容を確認し、必要なファイルだけ選択（全選択 / 動画のみ / 反転）してダウンロードできます。
- **🌐 システムプロキシ自動検出＆ホットスイッチ**：システムプロキシを非同期で自動検出し、再起動なしで `aria2` と `libtorrent` へ即時反映（リモート NAS 設定には干渉しません）。
- **🏠 安全なローカル管理 ＋ リモート NAS RPC**：ローカル `aria2c` は起動ごとにランダム RPC シークレットを生成して保護し、終了時にセッションを保存して安全に終了。NAS・ルーター・Docker 上の外部 aria2 JSON-RPC 2.0 ノードにもワンクリックで切替可能。
- **💾 WAL SQLite 履歴 ＋ 高速レジューム**：完了履歴と複数ファイル情報を SQLite に永続化し、`aria2.session` と `libtorrent` `fastresume` により再起動後もハッシュ再計算なしでスムーズに再開。
- **📦 追加ダウンロード不要の即時起動パッケージ**：全プラットフォームで `aria2c`、Qt 6 ランタイム、QML モジュール、SQLite / TLS プラグイン、Windows 向け MSVC C++ ランタイム DLL を同梱。

---

## ショートカット

| ショートカット | 機能 |
| :--- | :--- |
| `Ctrl+N` / `Cmd+N` | 新規タスク追加ダイアログを開く |
| `Ctrl+F` / `Cmd+F` | 検索欄へフォーカス |
| `Ctrl+,` / `Cmd+,` | プロキシ設定を開く |
| `.torrent` をウィンドウにドロップ | トレントを解析してファイル選択画面を開く |

---

## インストール

[GitHub Releases](https://github.com/wangchaozhi/ariaflow/releases/latest) から各 OS 向けの最新版をダウンロードしてください。**追加のツールやランタイムのインストールは一切不要**です。

### macOS 14 以降（Apple Silicon / arm64）
`AriaFlow-vX.Y.Z-macos-arm64.dmg`（推奨）または `.zip` をダウンロードし、`AriaFlow.app` を「アプリケーション」フォルダへドラッグします。ad-hoc 署名ビルドのため、初回起動時に警告が出た場合はターミナルで以下を 1 回実行してください：

```bash
xattr -cr /Applications/AriaFlow.app
```

### Windows（x64 ポータブル版）
`AriaFlow-vX.Y.Z-windows-x64.zip` をダウンロードして展開し、`AriaFlow.exe` をダブルクリックするだけで起動します（`aria2c.exe` と MSVC ランタイム DLL 同梱済みのため `vc_redist` 不要）。

### Linux（x86_64 AppImage）
`AriaFlow-vX.Y.Z-linux-x86_64.AppImage`（Ubuntu 22.04 ベースでビルド、`aria2c`・`libtorrent`・X11/Wayland プラグイン同梱）をダウンロードし、実行権限を付与して起動します：

```bash
chmod +x AriaFlow-*-linux-x86_64.AppImage
./AriaFlow-*-linux-x86_64.AppImage
```

---

## ソースからのビルド

Qt 6.5 以降、CMake 3.21 以降、Ninja、C++20 コンパイラ（任意で `libtorrent-rasterbar`）が必要です。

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

## ライセンス

[MIT License](LICENSE) の下で公開されています。

Copyright © 2026 [wangchaozhi](https://github.com/wangchaozhi).
