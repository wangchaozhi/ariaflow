# AriaFlow

一款基于 **Qt 6 (QML) + C++20 + aria2** 的现代化、轻量级跨平台下载器（面向桌面端与移动端统一架构）。

## 特性规划

- **极致轻量**：纯 C++20 Core + Qt Quick (QML)，告别 Electron 高内存占用
- **响应式双端 UI**：一套 QML 界面自适应桌面端（三栏布局）与移动端（底部 TabBar + 悬浮按钮 + 详情抽屉）
- **本机 + 远程 NAS 双模式**：
  - 桌面端自动检测并托管本地 `aria2c` 进程
  - 支持连接并一键切换远程 aria2 JSON-RPC 节点（如家庭 NAS / Docker aria2）
- **标准 aria2 JSON-RPC 2.0**：支持 HTTP / HTTPS / FTP / BitTorrent / Magnet 任务管理、全局限速与实时速率监控

## 环境依赖

- CMake >= 3.21
- Qt 6.5+（`Core`, `Gui`, `Qml`, `Quick`, `QuickControls2`, `QuickLayouts`, `Network`）
- `aria2c`（本地下载引擎；若仅连接远程 NAS 节点则无需本机安装）

### macOS 快速安装依赖

```bash
brew install qt cmake ninja aria2
```

## 构建与运行

```bash
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build
open build/AriaFlow.app
```

## 项目结构

```text
ariaflow/
├── CMakeLists.txt
├── src/
│   ├── main.cpp
│   └── core/
│       ├── DownloadTask.h          # 下载任务数据结构
│       ├── Aria2RpcClient.*        # aria2 JSON-RPC 2.0 客户端
│       ├── Aria2ProcessManager.*   # 桌面端本地 aria2c 进程托管
│       ├── TaskListModel.*         # QAbstractListModel 任务列表模型
│       └── AppController.*         # 暴露给 QML 的顶层应用控制器
└── qml/
    ├── Main.qml                    # 响应式桌面/移动端主界面
    ├── theme/Theme.qml             # 统一设计 Token（支持深浅色切换）
    └── components/
        ├── TaskCard.qml            # 任务卡片
        ├── TaskInspector.qml       # 任务详情与分片状态视图
        └── NewTaskDialog.qml       # 新建下载任务弹窗
```

## Roadmap

- [x] Qt 6 QML + C++20 跨平台工程骨架
- [x] aria2 JSON-RPC 2.0 核心封装（查询/新建/暂停/继续/删除）
- [x] 桌面端本地 `aria2c` 自动检测与进程托管
- [x] 桌面三栏 / 移动底栏自适应原型 UI
- [ ] WebSocket 实时事件推送（`aria2.onDownloadComplete` 等）
- [ ] BT 种子文件选择与自动更新 Tracker
- [ ] 剪贴板链接监听 & 浏览器扩展对接
- [ ] Android APK 打包与前台保活服务

## License

[MIT](./LICENSE)
