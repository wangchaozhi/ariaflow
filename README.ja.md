<div align="center">

<img src="resources/icons/appicon.png" width="96" height="96" alt="AriaFlow Logo" />

# AriaFlow

**無料・オープンソースのネイティブ C++20 / Qt 6 製マルチプラットフォーム軽量ダウンローダー（Motrix 代替）**  
`aria2` + `libtorrent` デュアルエンジン · Android / iOS ネイティブ対応 · WebSocket リアルタイム通知 · ブラウザ拡張 · 速度制限スケジュール＆グラフ

[![Release](https://img.shields.io/github/v/release/wangchaozhi/ariaflow?color=007aff&label=Release)](https://github.com/wangchaozhi/ariaflow/releases)
[![CI](https://img.shields.io/github/actions/workflow/status/wangchaozhi/ariaflow/ci.yml?branch=main&label=CI)](https://github.com/wangchaozhi/ariaflow/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20macOS%20%7C%20Linux%20%7C%20Android%20%7C%20iOS-brightgreen.svg)](https://github.com/wangchaozhi/ariaflow/releases)
[![Stars](https://img.shields.io/github/stars/wangchaozhi/ariaflow?style=flat&color=f59e0b)](https://github.com/wangchaozhi/ariaflow/stargazers)

[简体中文](README.md) | [English](README.en.md) | **日本語**

[最新版をダウンロード](https://github.com/wangchaozhi/ariaflow/releases/latest) · [他ツールとの比較](#他ツールとの比較) · [主な機能](#主な機能) · [インストール](#インストール)

</div>

> Electron 不使用のネイティブ C++20 / Qt 6 (QML) 製。**macOS / Windows / Linux / Android / iOS** と **Chrome / Edge / Firefox 拡張** に対応し、すべてのリリースが解凍・インストール後すぐ使えます。気に入ったら ⭐ **Star** で応援してください！

---

## 他ツールとの比較

| 機能 | **AriaFlow** | Motrix | Persepolis | AriaNg |
| :--- | :---: | :---: | :---: | :---: |
| **技術スタック・メモリ消費** | **ネイティブ C++20 / Qt 6（超軽量）** | Electron（高メモリ） | Python / PyQt | Web フロントのみ |
| **対応プラットフォーム** | **✅ macOS / Windows / Linux / Android / iOS** | デスクトップのみ | デスクトップのみ | ブラウザ Web |
| **ダウンロードエンジン** | **`aria2` + `libtorrent` (uTP) + モバイル内蔵 HTTP** | `aria2` のみ | `aria2` のみ | 外部 `aria2` のみ |
| **WebSocket 通知・複数 NAS 管理** | **✅ WS プッシュ通知 ＋ 複数ノード保存切替** | ❌ | ❌ | ✅ |
| **クリップボード監視・ブラウザ拡張** | **✅ 自動検出 ＋ MV3 公式ブラウザ拡張** | ⚠️ サードパーティ | ✅ | ⚠️ サードパーティ |
| **スケジュール速度制限・帯域グラフ** | **✅ 日跨ぎ対応スケジュール ＋ リアルタイムグラフ** | ⚠️ 静的制限のみ | ✅ | ❌ |
| **依存ゼロの即利用パッケージ** | **✅ エンジン・ランタイム完全同梱** | ✅ | ⚠️ 一部環境設定要 | ❌ |

---

## 主な機能

- **⚡ マルチエンジン（`aria2` + `libtorrent` + モバイル内蔵 HTTP レジューム）**：デスクトップは `aria2c` + `libtorrent-rasterbar`（uTP/DHT/PEX）で高速ダウンロード。Android / iOS は端末単体で使える HTTP/HTTPS レジューム対応エンジンを内蔵し、複数台の自宅 NAS ともワンタップで切り替え可能。
- **📱 Android / iOS ネイティブ統合**：Android はフォアグラウンドサービスによるバックグラウンド維持と通知バー速度表示に対応。iOS は `UIFileSharingEnabled` により「ファイル」アプリの `AriaFlow` フォルダへ直接保存されます。
- **⚡ WebSocket リアルタイムプッシュ**：`ws://` / `wss://` による即時イベント通知とアイドル時の省電力ポーリング最適化。
- **🧩 クリップボード監視 ＋ Manifest V3 ブラウザ拡張**：コピーした直リンクやマグネットリンクを自動検出し、同梱の Chrome / Edge / Firefox 拡張からワンクリック送信・自動ダウンロード引き継ぎが可能。
- **📈 速度制限スケジュール＆60 秒リアルタイム帯域グラフ**：全体速度制限と日跨ぎ対応の時間帯スケジュール（例：`23:00–07:00`）、リアルタイムの上下速度スパークライングラフを搭載。
- **🗂️ BT 事前ファイル選択・プロキシホットスイッチ・WAL SQLite 履歴**：`.torrent` ドラッグ＆ドロップ解析、非同期システムプロキシ検出、再起動後の高速レジュームを完備。

---

## インストール

[GitHub Releases](https://github.com/wangchaozhi/ariaflow/releases/latest) から各プラットフォーム向けの最新版をダウンロードしてください。

- **macOS 14+ (arm64)**：`AriaFlow-vX.Y.Z-macos-arm64.dmg` または `.zip`（初回警告時は `xattr -cr /Applications/AriaFlow.app` を実行）。
- **Windows (x64)**：`AriaFlow-vX.Y.Z-windows-x64.zip`（展開して `AriaFlow.exe` を起動、`vc_redist` 不要）。
- **Linux (x86_64)**：`AriaFlow-vX.Y.Z-linux-x86_64.AppImage`（`chmod +x` して実行）。
- **Android (arm64-v8a)**：`AriaFlow-vX.Y.Z-android-arm64.apk`（署名済み、そのままインストール可能）。
- **iOS**：`AriaFlow-vX.Y.Z-ios-device-arm64.ipa`（AltStore / SideStore / TrollStore 向け）および `AriaFlow-vX.Y.Z-ios-simulator-x86_64.zip`。
- **ブラウザ拡張 (MV3)**：`AriaFlow-vX.Y.Z-browser-extension.zip` を展開して Chrome / Edge / Firefox に読み込み、アプリ設定画面のペアリングトークンを入力してください。

---

## ライセンス

[MIT License](LICENSE) の下で公開されています。

Copyright © 2026 [wangchaozhi](https://github.com/wangchaozhi).
