# Contributing to AriaFlow / 参与贡献指南

感谢你对 **AriaFlow** 的关注与支持！欢迎通过 Issue、Discussion 或 Pull Request 参与共建。

Thank you for your interest in **AriaFlow**! Bug reports, feature proposals, documentation improvements, and Pull Requests are all welcome.

---

## 1. Local Build Instructions / 本地构建指南

### Prerequisites / 前置依赖

- **CMake** >= 3.21
- **Ninja** (recommended / 推荐)
- **C++20 compiler** (Clang / GCC / MSVC)
- **Qt 6.5+** (recommended **Qt 6.8+**), with components: `Core`, `Gui`, `Qml`, `Quick`, `QuickControls2`, `QuickLayouts`, `Network`
- **aria2c** (optional if connecting only to a remote NAS/Docker aria2 RPC node / 若仅连接远程节点则可选)

### macOS

```bash
brew install qt cmake ninja aria2
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build --parallel
open build/AriaFlow.app
```

### Linux (Ubuntu / Debian)

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake ninja-build aria2 \
  qt6-base-dev qt6-declarative-dev qml6-module-qtquick-controls \
  qml6-module-qtquick-layouts libgl1-mesa-dev libxkbcommon-dev

cmake -S . -B build -G Ninja
cmake --build build --parallel
./build/AriaFlow
```

> 若使用 Qt 官方安装器或 `aqtinstall`，请通过 `-DCMAKE_PREFIX_PATH=/path/to/Qt/6.8.x/gcc_64` 指定 Qt 路径。

### Windows (MSVC / MinGW)

1. 使用 Qt Online Installer 或 `aqtinstall` 安装 **Qt 6.8+**（Desktop MSVC 2022 64-bit 或 MinGW）。
2. 安装 **CMake**、**Ninja** 与 **aria2**（可选：`winget install aria2.aria2`）。
3. 在开发者命令行（如 *x64 Native Tools Command Prompt*）中执行：

```powershell
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH="C:/Qt/6.8.2/msvc2022_64"
cmake --build build --parallel
.\build\AriaFlow.exe
```

---

## 2. Architecture Overview / 架构概览

AriaFlow 采用 **C++20 Core + Qt Quick (QML) UI** 分层解耦架构，便于桌面端与移动端共享核心逻辑：

AriaFlow separates core download logic from the declarative UI so desktop and mobile targets can share the same foundation:

### C++ Core (`src/`)

- `src/main.cpp`: 应用入口、Qt Quick 引擎初始化与上下文注册。
- `src/core/DownloadTask.h`: 下载任务核心数据结构（GID、状态、进度、速率、路径等）。
- `src/core/Aria2RpcClient.{h,cpp}`: 标准 aria2 JSON-RPC 2.0 异步网络客户端（基于 `Qt6::Network`）。
- `src/core/Aria2ProcessManager.{h,cpp}`: 桌面端本地 `aria2c` 进程探测、启动与生命周期托管。
- `src/core/TaskListModel.{h,cpp}`: 继承自 `QAbstractListModel` 的响应式任务列表模型，面向 QML 视图增量更新。
- `src/core/AppController.{h,cpp}`: 暴露给 QML 的顶层控制器，统一协调 RPC 节点切换、任务操作与全局状态。

### QML UI (`qml/`)

- `qml/Main.qml`: 响应式主窗口，自适应桌面端三栏布局与移动端底部导航布局。
- `qml/theme/Theme.qml`: QML 单例设计 Token（色彩、圆角、间距、深浅色主题切换）。
- `qml/components/TaskCard.qml`: 下载任务卡片组件。
- `qml/components/TaskInspector.qml`: 任务详情与分片状态检查器。
- `qml/components/NewTaskDialog.qml`: 新建下载任务弹窗。

**Design Principle / 设计原则**:
- 业务逻辑、网络请求、进程管理与数据聚合统一放在 `src/core/`（C++）。
- `qml/` 仅负责视图呈现、交互反馈与响应式布局，避免在 QML 中编写复杂状态逻辑。

---

## 3. Code Style / 代码规范

### C++20
- 使用现代 C++20 语法与 Qt 6 惯用法（优先智能指针/Qt 对象树管理内存，使用 `QStringLiteral`、基于函数指针的 `connect` 语法）。
- 缩进使用 **4 个空格**，类/结构体使用 `PascalCase`，函数与变量使用 `camelCase`，成员变量统一使用 `m_` 前缀。
- 头文件使用 `#pragma once`，保持 `#include` 精简，优先前置声明。

### QML
- 缩进使用 **4 个空格**，组件文件名使用 `PascalCase.qml`。
- 所有颜色、字号、间距尽量复用 `Theme.qml` 中的设计 Token，避免硬编码色值。
- 优先使用声明式属性绑定与强类型属性声明（如 `required property string taskId`）。

---

## 4. Submitting Pull Requests / 提交 PR 流程

1. **Fork & Branch**：从 `main` 分支创建语义化分支：
   - 新功能：`feat/<short-description>`
   - 问题修复：`fix/<short-description>`
   - 文档/工程配置：`docs/<short-description>` 或 `chore/<short-description>`
2. **Commit Convention**：推荐使用 [Conventional Commits](https://www.conventionalcommits.org/)（如 `feat(rpc): add websocket notification support`、`fix(ui): align progress bar on compact width`）。
3. **Local Verification**：提交前请确保本地 CMake + Ninja 构建通过，且无新增编译告警。
4. **Open a Pull Request**：
   - 清晰描述改动动机、实现方式与测试环境（OS + Qt 版本）。
   - 若涉及 UI 改动，请附上深浅色模式或桌面/窄屏截图。
   - 确保 GitHub Actions CI（Ubuntu + macOS）全部通过后再等待 Review。
