# AriaFlow Browser Companion (Chrome / Edge / Firefox)

Manifest V3 浏览器伴侣扩展，支持右键「使用 AriaFlow 下载」以及自动接管大文件下载。

## 安装步骤（30 秒完成）

### Chrome / Edge / Brave
1. 打开扩展管理页：`chrome://extensions`（Edge 为 `edge://extensions`）。
2. 开启右上角 **开发者模式 (Developer Mode)**。
3. 点击 **加载已解压的扩展程序 (Load unpacked)**，选择本 `browser-extension` 目录。

### Firefox (109+)
1. 打开 `about:debugging#/runtime/this-firefox`。
2. 点击 **临时载入附加组件 (Load Temporary Add-on)**，选择本目录下的 `manifest.json`。

## 与 AriaFlow 配对
1. 启动 AriaFlow 桌面端，点击顶部工具栏 **限速 / 设置** 按钮，复制 **浏览器扩展配对令牌 (Pairing Token)**。
2. 点击浏览器工具栏上的 AriaFlow 图标，粘贴配对令牌并保存即可使用。
3. 若需在桌面端关闭时直接发送到远程 NAS，可在弹窗中切换为 **直连 aria2 RPC** 模式。
