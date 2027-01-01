import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AriaFlow

ApplicationWindow {
    id: window

    visible: true
    width: 1120
    height: 700
    minimumWidth: 360
    minimumHeight: 600
    title: "AriaFlow"
    color: Theme.bg

    readonly property bool isMobile: appController.isMobilePlatform || width < 760
    readonly property bool isCompactDesktop: !isMobile && width >= 760 && width < 1020
    property string activeFilter: "all"
    property string selectedGid: ""
    property var selectedTaskData: ({})
    property int mobileTabIndex: 0 // 0: 进行中/全部未完成, 1: 已完成, 2: 节点

    Binding {
        target: Theme
        property: "darkMode"
        value: appController.darkMode
    }

    function countForFilter(key) {
        if (key === "all") return appController.taskModel.totalCount
        if (key === "active") return appController.taskModel.activeCount
        if (key === "paused") return appController.taskModel.pausedCount
        if (key === "completed") return appController.taskModel.completedCount
        if (key === "bt") return appController.taskModel.btCount
        if (key === "error") return appController.taskModel.errorCount
        return 0
    }

    function refreshSelectedTask() {
        if (selectedGid.length === 0) {
            selectedTaskData = ({})
            return
        }
        var data = appController.taskModel.taskByGid(selectedGid)
        if (!data || !data.gid) {
            selectedGid = ""
            selectedTaskData = ({})
            if (mobileInspectorSheet.opened) {
                mobileInspectorSheet.close()
            }
        } else {
            selectedTaskData = data
        }
    }

    function applyFilter(filterKey) {
        activeFilter = filterKey
        appController.setFilter(filterKey)
    }

    function selectTask(gid) {
        selectedGid = gid
        refreshSelectedTask()
        if ((isMobile || isCompactDesktop) && selectedGid.length > 0) {
            mobileInspectorSheet.open()
        }
    }

    function requestRemoveTask(gid, taskName, status) {
        deleteConfirmDialog.openForTask(gid, taskName, status)
    }

    Component.onCompleted: {
        if (isMobile) {
            applyFilter(mobileTabIndex === 1 ? "completed" : "downloading")
        }
    }

    onIsMobileChanged: {
        if (isMobile) {
            if (mobileTabIndex === 0) {
                applyFilter("downloading")
            } else if (mobileTabIndex === 1) {
                applyFilter("completed")
            }
        } else {
            if (!isCompactDesktop) {
                mobileInspectorSheet.close()
            }
            applyFilter("all")
        }
    }

    // Keyboard shortcuts
    Shortcut {
        sequences: [StandardKey.New]
        onActivated: newTaskDialog.openFresh()
    }
    Shortcut {
        sequences: [StandardKey.Find]
        onActivated: {
            if (!window.isMobile) {
                desktopSearch.forceActiveFocus()
                desktopSearch.selectAll()
            } else {
                mobileSearch.forceActiveFocus()
                mobileSearch.selectAll()
            }
        }
    }
    Shortcut {
        sequences: ["Ctrl+,", "Meta+,"]
        onActivated: advancedSettingsDialog.openWithCurrent()
    }

    // Single coalesced listener for inspector refresh (avoids duplicate rebuilds)
    Connections {
        target: appController.taskModel
        function onTasksRefreshed() {
            window.refreshSelectedTask()
        }
    }

    // Toast notification handler
    Connections {
        target: appController
        function onToastMessage(message) {
            toastBanner.show(message)
        }
    }

    // Window-level .torrent drag-and-drop support
    DropArea {
        anchors.fill: parent
        z: 50
        keys: ["text/uri-list"]
        onDropped: function(drop) {
            if (drop.hasUrls && drop.urls.length > 0) {
                for (var i = 0; i < drop.urls.length; ++i) {
                    var u = String(drop.urls[i])
                    if (u.toLowerCase().endsWith(".torrent")) {
                        newTaskDialog.openWithTorrentUrl(drop.urls[i])
                        drop.acceptProposedAction()
                        return
                    }
                }
            }
        }
    }

    // =========================================================================
    // DESKTOP LAYOUT (!isMobile)
    // =========================================================================
    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        visible: !window.isMobile

        // Top Toolbar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 58
            color: Theme.surface

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Theme.border
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 8

                Image {
                    source: "qrc:/icons/appicon.png"
                    sourceSize.width: 56
                    sourceSize.height: 56
                    Layout.preferredWidth: 28
                    Layout.preferredHeight: 28
                    smooth: true
                    mipmap: true
                }
                Label {
                    text: "AriaFlow"
                    font.pixelSize: 17
                    font.bold: true
                    color: Theme.textPrimary
                }

                // Node status pill
                Button {
                    id: desktopNodeBtn
                    implicitHeight: 32
                    leftPadding: 10
                    rightPadding: 10

                    background: Rectangle {
                        radius: Theme.radiusPill
                        color: desktopNodeBtn.hovered ? Theme.surfaceHover : Theme.inputBg
                        border.width: 1
                        border.color: Theme.border
                    }

                    contentItem: RowLayout {
                        spacing: 7
                        Rectangle {
                            Layout.preferredWidth: 8
                            Layout.preferredHeight: 8
                            radius: 4
                            color: appController.rpcConnected ? Theme.success : Theme.warning
                        }
                        Label {
                            text: appController.activeNodeLabel
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: Theme.textPrimary
                        }
                        Rectangle {
                            visible: appController.wsConnected
                            implicitWidth: wsBadgeLbl.implicitWidth + 8
                            implicitHeight: 16
                            radius: Theme.radiusPill
                            color: Theme.successSubtle
                            Label {
                                id: wsBadgeLbl
                                anchors.centerIn: parent
                                text: "WS"
                                font.pixelSize: 9
                                font.bold: true
                                color: Theme.success
                            }
                        }
                        Label {
                            text: "▾"
                            font.pixelSize: 11
                            color: Theme.textSecondary
                        }
                    }

                    onClicked: nodeManagerDialog.openWithCurrent()
                }

                // Search input
                TextField {
                    id: desktopSearch
                    Layout.fillWidth: true
                    Layout.minimumWidth: 120
                    Layout.maximumWidth: 300
                    implicitHeight: 34
                    placeholderText: "搜索任务名称、协议或链接..."
                    placeholderTextColor: Theme.textSecondary
                    color: Theme.textPrimary
                    font.pixelSize: 13
                    leftPadding: 12
                    rightPadding: 12

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: Theme.inputBg
                        border.width: 1
                        border.color: desktopSearch.activeFocus ? Theme.primary : Theme.border
                    }

                    onTextChanged: appController.setSearchQuery(text)
                }

                Item { Layout.fillWidth: true; Layout.minimumWidth: 4 }

                // BT Engine Switcher Pill
                Button {
                    id: desktopBtEngineBtn
                    visible: appController.activeNodeId === "local" && appController.libtorrentAvailable
                    implicitHeight: 34
                    leftPadding: 10
                    rightPadding: 10
                    ToolTip.visible: hovered
                    ToolTip.delay: 400
                    ToolTip.text: "点击切换本机 BT/磁力下载引擎（libtorrent uTP / aria2）"

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: desktopBtEngineBtn.hovered ? Theme.surfaceHover : Theme.inputBg
                        border.width: 1
                        border.color: appController.btEngine === "libtorrent" ? Theme.protocolColor("BT") : Theme.border
                    }

                    contentItem: RowLayout {
                        spacing: 6
                        Rectangle {
                            Layout.preferredWidth: 7
                            Layout.preferredHeight: 7
                            radius: 3.5
                            color: appController.btEngine === "libtorrent" ? Theme.protocolColor("BT") : Theme.textSecondary
                        }
                        Label {
                            text: window.isCompactDesktop
                                  ? (appController.btEngine === "libtorrent" ? "LT" : "aria2")
                                  : appController.btEngineLabel
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: Theme.textPrimary
                        }
                    }

                    onClicked: appController.setBtEngine(appController.btEngine === "libtorrent" ? "aria2" : "libtorrent")
                }

                // Proxy Settings Button
                Button {
                    id: desktopProxyBtn
                    implicitHeight: 34
                    leftPadding: 10
                    rightPadding: 10
                    ToolTip.visible: hovered
                    ToolTip.delay: 400
                    ToolTip.text: appController.proxyStatusSummary

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: desktopProxyBtn.hovered ? Theme.surfaceHover : Theme.inputBg
                        border.width: 1
                        border.color: appController.proxyActive ? Theme.primary : Theme.border
                    }

                    contentItem: RowLayout {
                        spacing: 6
                        Rectangle {
                            Layout.preferredWidth: 7
                            Layout.preferredHeight: 7
                            radius: 3.5
                            color: appController.proxyActive ? Theme.primary : Theme.textSecondary
                        }
                        Label {
                            text: window.isCompactDesktop ? "代理" : appController.proxyBadgeLabel
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: Theme.textPrimary
                        }
                    }

                    onClicked: proxyDialog.openWithCurrent()
                }

                // Speed Limits & Advanced Settings Button
                Button {
                    id: desktopSpeedBtn
                    implicitHeight: 34
                    leftPadding: 10
                    rightPadding: 10
                    ToolTip.visible: hovered
                    ToolTip.delay: 400
                    ToolTip.text: "限速计划、剪贴板监听与浏览器扩展设置 (Ctrl+,)"

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: desktopSpeedBtn.hovered ? Theme.surfaceHover : Theme.inputBg
                        border.width: 1
                        border.color: (appController.scheduleLimitActive || appController.globalDownLimitKbps > 0)
                                      ? Theme.warning : Theme.border
                    }

                    contentItem: RowLayout {
                        spacing: 5
                        Label {
                            text: "⚙"
                            font.pixelSize: 13
                            color: (appController.scheduleLimitActive || appController.globalDownLimitKbps > 0)
                                   ? Theme.warning : Theme.textSecondary
                        }
                        Label {
                            text: window.isCompactDesktop ? "设置" : appController.speedLimitBadge
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: Theme.textPrimary
                        }
                    }

                    onClicked: advancedSettingsDialog.openWithCurrent()
                }

                // Pause All
                Button {
                    id: pauseAllBtn
                    implicitHeight: 34
                    leftPadding: window.isCompactDesktop ? 9 : 12
                    rightPadding: window.isCompactDesktop ? 9 : 12
                    ToolTip.visible: hovered && window.isCompactDesktop
                    ToolTip.delay: 400
                    ToolTip.text: "全部暂停"

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: pauseAllBtn.hovered ? Theme.surfaceHover : "transparent"
                        border.width: 1
                        border.color: Theme.border
                    }

                    contentItem: Label {
                        text: window.isCompactDesktop ? "⏸" : "全部暂停"
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        color: Theme.textPrimary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    onClicked: appController.pauseAll()
                }

                // Resume All
                Button {
                    id: resumeAllBtn
                    implicitHeight: 34
                    leftPadding: window.isCompactDesktop ? 9 : 12
                    rightPadding: window.isCompactDesktop ? 9 : 12
                    ToolTip.visible: hovered && window.isCompactDesktop
                    ToolTip.delay: 400
                    ToolTip.text: "全部继续"

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: resumeAllBtn.hovered ? Theme.surfaceHover : "transparent"
                        border.width: 1
                        border.color: Theme.border
                    }

                    contentItem: Label {
                        text: window.isCompactDesktop ? "▶" : "全部继续"
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        color: Theme.textPrimary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    onClicked: appController.unpauseAll()
                }

                // Theme Toggle
                Button {
                    id: desktopThemeBtn
                    implicitWidth: 34
                    implicitHeight: 34
                    padding: 0
                    ToolTip.visible: hovered
                    ToolTip.delay: 400
                    ToolTip.text: Theme.darkMode ? "切换浅色模式" : "切换深色模式"

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: desktopThemeBtn.hovered ? Theme.surfaceHover : "transparent"
                        border.width: 1
                        border.color: Theme.border
                    }

                    contentItem: Label {
                        text: Theme.darkMode ? "☀" : "☾"
                        font.pixelSize: 15
                        color: Theme.textPrimary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    onClicked: appController.darkMode = !appController.darkMode
                }

                // + New Task
                Button {
                    id: newTaskBtn
                    implicitHeight: 34
                    leftPadding: 14
                    rightPadding: 14

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: newTaskBtn.hovered ? Theme.primaryHover : Theme.primary
                    }

                    contentItem: Label {
                        text: "+ 新建任务"
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: Theme.textOnPrimary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    onClicked: newTaskDialog.openFresh()
                }
            }
        }

        // Missing / Stopped Engine Banner
        Rectangle {
            Layout.fillWidth: true
            visible: appController.engineMissing || appController.engineStopped || appController.engineInstalling
            Layout.preferredHeight: visible ? 44 : 0
            color: Qt.alpha(Theme.warning, Theme.darkMode ? 0.16 : 0.12)

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Qt.alpha(Theme.warning, 0.35)
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 10

                Label {
                    Layout.fillWidth: true
                    text: appController.engineInstalling
                          ? (appController.engineInstallStatus.length > 0 ? appController.engineInstallStatus : "正在自动适配并安装 aria2 引擎...")
                          : (appController.engineStopped
                             ? (appController.statusBanner.length > 0 ? appController.statusBanner : "本机 aria2c 当前未运行（点击右侧按钮立即启动）")
                             : "未检测到本机 aria2c 下载引擎（可一键自动安装，或点击顶部节点切换至远程 NAS）")
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: Theme.textPrimary
                    elide: Text.ElideRight
                }

                Button {
                    id: engineActionBtn
                    implicitHeight: 28
                    leftPadding: 12
                    rightPadding: 12
                    enabled: !appController.engineInstalling

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: !engineActionBtn.enabled
                               ? Qt.alpha(Theme.primary, 0.45)
                               : (engineActionBtn.hovered ? Theme.primaryHover : Theme.primary)
                    }

                    contentItem: Label {
                        text: appController.engineInstalling
                              ? "安装中..."
                              : (appController.engineStopped ? "立即启动引擎" : "一键自动安装引擎")
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        color: Theme.textOnPrimary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    onClicked: {
                        if (appController.engineStopped) {
                            appController.startLocalEngine()
                        } else {
                            appController.installLocalEngine()
                        }
                    }
                }
            }
        }

        // Clipboard Link Detected Banner (Desktop)
        Rectangle {
            Layout.fillWidth: true
            visible: appController.pendingClipboardUrl.length > 0
            Layout.preferredHeight: visible ? 42 : 0
            color: Qt.alpha(Theme.primary, Theme.darkMode ? 0.16 : 0.10)

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Qt.alpha(Theme.primary, 0.30)
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 10

                Label {
                    Layout.fillWidth: true
                    text: "检测到剪贴板链接：" + appController.pendingClipboardUrl
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: Theme.textPrimary
                    elide: Text.ElideMiddle
                }

                Button {
                    id: clipDesktopAddBtn
                    implicitHeight: 28
                    leftPadding: 12
                    rightPadding: 12
                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: clipDesktopAddBtn.hovered ? Theme.primaryHover : Theme.primary
                    }
                    contentItem: Label {
                        text: "一键新建"
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        color: Theme.textOnPrimary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: {
                        var url = appController.pendingClipboardUrl
                        appController.dismissClipboardLink()
                        newTaskDialog.openWithUrl(url)
                    }
                }

                Button {
                    id: clipDesktopDismissBtn
                    implicitHeight: 28
                    leftPadding: 10
                    rightPadding: 10
                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: clipDesktopDismissBtn.hovered ? Theme.surfaceHover : "transparent"
                        border.width: 1
                        border.color: Theme.border
                    }
                    contentItem: Label {
                        text: "忽略"
                        font.pixelSize: 12
                        color: Theme.textSecondary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: appController.dismissClipboardLink()
                }
            }
        }

        // 3-Column Body
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Left Sidebar
            Rectangle {
                Layout.preferredWidth: 204
                Layout.fillHeight: true
                color: Theme.sidebar

                Rectangle {
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.right: parent.right
                    width: 1
                    color: Theme.border
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 6

                    Label {
                        text: "任务分类"
                        font.pixelSize: 11
                        font.bold: true
                        color: Theme.textSecondary
                        Layout.leftMargin: 8
                        Layout.topMargin: 4
                        Layout.bottomMargin: 2
                    }

                    // Static descriptor array: buttons are NEVER destroyed/recreated on count changes
                    Repeater {
                        model: [
                            { key: "all",       label: "全部任务" },
                            { key: "active",    label: "下载中" },
                            { key: "paused",    label: "已暂停" },
                            { key: "completed", label: "已完成" },
                            { key: "bt",        label: "BT 种子" },
                            { key: "error",     label: "异常任务" }
                        ]

                        delegate: Button {
                            id: navBtn
                            required property var modelData
                            readonly property bool active: window.activeFilter === modelData.key
                            readonly property int itemCount: window.countForFilter(modelData.key)
                            visible: modelData.key !== "error" || itemCount > 0 || active
                            Layout.fillWidth: true
                            implicitHeight: 38
                            leftPadding: 10
                            rightPadding: 10

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: navBtn.active
                                       ? Theme.surfaceActive
                                       : (navBtn.hovered ? Theme.surfaceHover : "transparent")
                            }

                            contentItem: RowLayout {
                                spacing: 8
                                Label {
                                    Layout.fillWidth: true
                                    text: navBtn.modelData.label
                                    font.pixelSize: 13
                                    font.weight: navBtn.active ? Font.DemiBold : Font.Normal
                                    color: navBtn.active
                                           ? (navBtn.modelData.key === "error" ? Theme.error : Theme.primary)
                                           : Theme.textPrimary
                                }
                                Rectangle {
                                    implicitWidth: Math.max(24, countLbl.implicitWidth + 10)
                                    implicitHeight: 20
                                    radius: Theme.radiusPill
                                    color: navBtn.active
                                           ? Qt.alpha(navBtn.modelData.key === "error" ? Theme.error : Theme.primary, 0.16)
                                           : Theme.badgeMutedBg

                                    Label {
                                        id: countLbl
                                        anchors.centerIn: parent
                                        text: String(navBtn.itemCount)
                                        font.pixelSize: 11
                                        font.weight: Font.Medium
                                        color: navBtn.active
                                               ? (navBtn.modelData.key === "error" ? Theme.error : Theme.primary)
                                               : Theme.textSecondary
                                    }
                                }
                            }

                            onClicked: window.applyFilter(navBtn.modelData.key)
                        }
                    }

                    Item { Layout.fillHeight: true }

                    // RPC Node & Live Speed Curve Card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: speedCardCol.implicitHeight + 20
                        radius: Theme.radiusCard
                        color: Theme.surface
                        border.width: 1
                        border.color: Theme.border

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: advancedSettingsDialog.openWithCurrent()
                        }

                        ColumnLayout {
                            id: speedCardCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 10
                            spacing: 6

                            Label {
                                Layout.fillWidth: true
                                text: appController.statusBanner
                                font.pixelSize: 11
                                color: appController.rpcConnected ? Theme.success : Theme.warning
                                elide: Text.ElideRight
                            }

                            SpeedChart {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 50
                                downHistory: appController.downSpeedHistory
                                upHistory: appController.upSpeedHistory
                                peakSpeed: appController.peakHistorySpeed
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    text: "↓"
                                    font.pixelSize: 13
                                    font.bold: true
                                    color: Theme.primary
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: appController.downloadSpeedText
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                    color: Theme.textPrimary
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    text: "↑"
                                    font.pixelSize: 13
                                    font.bold: true
                                    color: Theme.success
                                }
                                Label {
                                    Layout.fillWidth: true
                                    text: appController.uploadSpeedText
                                    font.pixelSize: 12
                                    color: Theme.textSecondary
                                }
                            }
                        }
                    }
                }
            }

            // Center Task List
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ListView {
                    id: desktopTaskList
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 10
                    clip: true
                    model: window.isMobile ? null : appController.taskModel
                    boundsBehavior: Flickable.StopAtBounds

                    ScrollBar.vertical: ScrollBar {
                        id: desktopScrollBar
                        policy: ScrollBar.AsNeeded
                    }

                    delegate: TaskCard {
                        width: Math.max(0, desktopTaskList.width - (desktopScrollBar.visible ? 12 : 0))
                        gid: model.gid
                        taskName: model.name
                        protocol: model.protocol
                        status: model.status
                        totalLength: model.totalLength
                        completedLength: model.completedLength
                        downloadSpeed: model.downloadSpeed
                        uploadSpeed: model.uploadSpeed
                        connections: model.connections
                        progress: model.progress
                        taskDir: model.dir
                        primaryFilePath: model.primaryFilePath
                        errorMessage: model.errorMessage
                        isSelected: window.selectedGid === model.gid
                        onSelected: function(taskGid) {
                            window.selectTask(taskGid)
                        }
                        onRemoveRequested: function(taskGid, title, st) {
                            window.requestRemoveTask(taskGid, title, st)
                        }
                    }
                }

                // Empty list placeholder
                ColumnLayout {
                    anchors.centerIn: parent
                    visible: desktopTaskList.count === 0
                    spacing: 8

                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: "暂无符合条件的下载任务"
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                        color: Theme.textPrimary
                    }
                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        text: "点击右上角「+ 新建任务」粘贴链接，或直接拖入 .torrent 种子文件"
                        font.pixelSize: 12
                        color: Theme.textSecondary
                    }
                }
            }

            // Right Task Inspector (hidden in compact desktop; opens as bottom sheet on click)
            Rectangle {
                visible: !window.isCompactDesktop
                Layout.preferredWidth: 310
                Layout.fillHeight: true
                color: Theme.surface

                Rectangle {
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    width: 1
                    color: Theme.border
                }

                TaskInspector {
                    anchors.fill: parent
                    anchors.leftMargin: 1
                    taskData: (!window.isMobile && !window.isCompactDesktop) ? window.selectedTaskData : ({})
                    compact: false
                    onRemoveRequested: function(taskGid, title, st) {
                        window.requestRemoveTask(taskGid, title, st)
                    }
                }
            }
        }
    }

    // =========================================================================
    // MOBILE LAYOUT (isMobile)
    // =========================================================================
    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        visible: window.isMobile

        // Mobile Top Header
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 54
            color: Theme.surface

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Theme.border
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 8

                Image {
                    source: "qrc:/icons/appicon.png"
                    sourceSize.width: 48
                    sourceSize.height: 48
                    Layout.preferredWidth: 24
                    Layout.preferredHeight: 24
                    smooth: true
                    mipmap: true
                }

                Label {
                    text: "AriaFlow"
                    font.pixelSize: 16
                    font.bold: true
                    color: Theme.textPrimary
                }

                Item { Layout.fillWidth: true }

                Button {
                    id: mobileNodeBtn
                    implicitHeight: 34
                    leftPadding: 10
                    rightPadding: 10

                    background: Rectangle {
                        radius: Theme.radiusPill
                        color: Theme.inputBg
                        border.width: 1
                        border.color: Theme.border
                    }

                    contentItem: RowLayout {
                        spacing: 6
                        Rectangle {
                            Layout.preferredWidth: 7
                            Layout.preferredHeight: 7
                            radius: 4
                            color: appController.rpcConnected ? Theme.success : Theme.warning
                        }
                        Label {
                            text: appController.activeNodeId === "local" ? "本机" : appController.activeNodeLabel.replace("远程 · ", "")
                            font.pixelSize: 12
                            color: Theme.textPrimary
                            elide: Text.ElideRight
                            Layout.maximumWidth: 110
                        }
                    }

                    onClicked: nodeManagerDialog.openWithCurrent()
                }

                Button {
                    id: mobileSettingsBtn
                    implicitWidth: 34
                    implicitHeight: 34
                    padding: 0

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: "transparent"
                        border.width: 1
                        border.color: Theme.border
                    }

                    contentItem: Label {
                        text: "⚙"
                        font.pixelSize: 14
                        color: Theme.textPrimary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    onClicked: advancedSettingsDialog.openWithCurrent()
                }

                Button {
                    id: mobileThemeBtn
                    implicitWidth: 34
                    implicitHeight: 34
                    padding: 0

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: "transparent"
                        border.width: 1
                        border.color: Theme.border
                    }

                    contentItem: Label {
                        text: Theme.darkMode ? "☀" : "☾"
                        font.pixelSize: 14
                        color: Theme.textPrimary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    onClicked: appController.darkMode = !appController.darkMode
                }
            }
        }

        // Compact Speed Banner
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            color: Theme.sidebar

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Theme.border
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 10

                Label {
                    text: "↓ " + appController.downloadSpeedText
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                    color: Theme.primary
                }

                Label {
                    text: "↑ " + appController.uploadSpeedText
                    font.pixelSize: 12
                    color: Theme.success
                }

                Item { Layout.fillWidth: true }

                Label {
                    visible: appController.wsConnected
                    text: "WS"
                    font.pixelSize: 10
                    font.bold: true
                    color: Theme.success
                }

                Label {
                    text: appController.rpcConnected ? "已就绪" : "连接中"
                    font.pixelSize: 11
                    color: appController.rpcConnected ? Theme.success : Theme.warning
                }
            }
        }

        // Mobile Clipboard Link Detected Banner
        Rectangle {
            Layout.fillWidth: true
            visible: appController.pendingClipboardUrl.length > 0
            Layout.preferredHeight: visible ? 44 : 0
            color: Qt.alpha(Theme.primary, Theme.darkMode ? 0.18 : 0.10)

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: "剪贴板：" + appController.pendingClipboardUrl
                    font.pixelSize: 11
                    color: Theme.textPrimary
                    elide: Text.ElideMiddle
                }

                Button {
                    implicitHeight: 30
                    leftPadding: 10
                    rightPadding: 10
                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: Theme.primary
                    }
                    contentItem: Label {
                        text: "新建"
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        color: Theme.textOnPrimary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: {
                        var url = appController.pendingClipboardUrl
                        appController.dismissClipboardLink()
                        newTaskDialog.openWithUrl(url)
                    }
                }

                Button {
                    implicitHeight: 30
                    leftPadding: 8
                    rightPadding: 8
                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: "transparent"
                        border.width: 1
                        border.color: Theme.border
                    }
                    contentItem: Label {
                        text: "✕"
                        font.pixelSize: 11
                        color: Theme.textSecondary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: appController.dismissClipboardLink()
                }
            }
        }

        // Mobile Missing / Stopped Engine Banner
        Rectangle {
            Layout.fillWidth: true
            visible: appController.engineMissing || appController.engineStopped || appController.engineInstalling
            Layout.preferredHeight: visible ? 40 : 0
            color: Qt.alpha(Theme.warning, Theme.darkMode ? 0.16 : 0.12)

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: appController.engineInstalling
                          ? "正在安装引擎..."
                          : (appController.engineStopped ? "本机 aria2c 未运行" : "未检测到本机 aria2c")
                    font.pixelSize: 12
                    color: Theme.textPrimary
                    elide: Text.ElideRight
                }

                Button {
                    id: mobileEngineBtn
                    implicitHeight: 26
                    leftPadding: 10
                    rightPadding: 10
                    enabled: !appController.engineInstalling
                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: Theme.primary
                    }
                    contentItem: Label {
                        text: appController.engineStopped ? "启动" : "安装"
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        color: Theme.textOnPrimary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: appController.engineStopped ? appController.startLocalEngine() : appController.installLocalEngine()
                }
            }
        }

        // Mobile Main Content Area
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Tab 0 & 1: Search + Task List
            ColumnLayout {
                anchors.fill: parent
                visible: window.mobileTabIndex !== 2
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 46
                    color: Theme.bg

                    TextField {
                        id: mobileSearch
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        anchors.topMargin: 8
                        anchors.bottomMargin: 4
                        placeholderText: "搜索任务..."
                        placeholderTextColor: Theme.textSecondary
                        color: Theme.textPrimary
                        font.pixelSize: 13
                        leftPadding: 10
                        rightPadding: 10
                        background: Rectangle {
                            radius: Theme.radiusControl
                            color: Theme.surface
                            border.width: 1
                            border.color: mobileSearch.activeFocus ? Theme.primary : Theme.border
                        }
                        onTextChanged: appController.setSearchQuery(text)
                    }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ListView {
                        id: mobileTaskList
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 10
                        clip: true
                        model: window.isMobile ? appController.taskModel : null
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        delegate: TaskCard {
                            width: mobileTaskList.width
                            gid: model.gid
                            taskName: model.name
                            protocol: model.protocol
                            status: model.status
                            totalLength: model.totalLength
                            completedLength: model.completedLength
                            downloadSpeed: model.downloadSpeed
                            uploadSpeed: model.uploadSpeed
                            connections: model.connections
                            progress: model.progress
                            taskDir: model.dir
                            primaryFilePath: model.primaryFilePath
                            errorMessage: model.errorMessage
                            isSelected: window.selectedGid === model.gid
                            onSelected: function(taskGid) {
                                window.selectTask(taskGid)
                            }
                            onRemoveRequested: function(taskGid, title, st) {
                                window.requestRemoveTask(taskGid, title, st)
                            }
                        }
                    }

                    Label {
                        anchors.centerIn: parent
                        visible: mobileTaskList.count === 0
                        text: window.mobileTabIndex === 0 ? "当前没有未完成的下载任务" : "暂无已完成任务"
                        font.pixelSize: 13
                        color: Theme.textSecondary
                    }
                }
            }

            // Tab 2: Node & Engine Management Panel
            Flickable {
                anchors.fill: parent
                anchors.margins: 14
                visible: window.mobileTabIndex === 2
                clip: true
                contentWidth: width
                contentHeight: mobileNodeCol.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                ColumnLayout {
                    id: mobileNodeCol
                    width: parent.width
                    spacing: 12

                    // Real-time Speed Curve Card (Mobile)
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: mobileSpeedCol.implicitHeight + 24
                        radius: Theme.radiusCard
                        color: Theme.surface
                        border.width: 1
                        border.color: Theme.border

                        ColumnLayout {
                            id: mobileSpeedCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 12
                            spacing: 8

                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    text: "实时全局带宽"
                                    font.pixelSize: 12
                                    color: Theme.textSecondary
                                    Layout.fillWidth: true
                                }
                                Label {
                                    text: appController.speedLimitBadge
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                    color: Theme.primary
                                }
                            }

                            SpeedChart {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 68
                                downHistory: appController.downSpeedHistory
                                upHistory: appController.upSpeedHistory
                                peakSpeed: appController.peakHistorySpeed
                            }
                        }
                    }

                    // Speed Limit & Clipboard Settings Card (Mobile)
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: mobileAdvCol.implicitHeight + 24
                        radius: Theme.radiusCard
                        color: Theme.surface
                        border.width: 1
                        border.color: Theme.border

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: advancedSettingsDialog.openWithCurrent()
                        }

                        ColumnLayout {
                            id: mobileAdvCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 12
                            spacing: 4

                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    text: "限速计划 / 剪贴板 / 后台保活"
                                    font.pixelSize: 12
                                    color: Theme.textSecondary
                                    Layout.fillWidth: true
                                }
                                Label {
                                    text: appController.speedLimitBadge + " ›"
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: Theme.primary
                                }
                            }

                            Label {
                                Layout.fillWidth: true
                                text: appController.isIos
                                      ? "本地文件自动同步至 Apple「文件」App › AriaFlow 目录"
                                      : (appController.isAndroid
                                         ? (appController.keepAliveEnabled ? "Android 前台服务保活已开启" : "Android 前台服务保活已关闭")
                                         : "点击配置全局与定时限速规则")
                                font.pixelSize: 11
                                color: Theme.textPrimary
                                wrapMode: Text.WordWrap
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        visible: appController.activeNodeId === "local" && appController.libtorrentAvailable
                        implicitHeight: mobileBtCol.implicitHeight + 24
                        radius: Theme.radiusCard
                        color: Theme.surface
                        border.width: 1
                        border.color: Theme.border

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: appController.setBtEngine(appController.btEngine === "libtorrent" ? "aria2" : "libtorrent")
                        }

                        ColumnLayout {
                            id: mobileBtCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 12
                            spacing: 4

                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    text: "本机 BT 下载引擎"
                                    font.pixelSize: 12
                                    color: Theme.textSecondary
                                    Layout.fillWidth: true
                                }
                                Label {
                                    text: appController.btEngineLabel + " ⇄"
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: Theme.protocolColor("BT")
                                }
                            }
                            Label {
                                Layout.fillWidth: true
                                text: "点击切换 libtorrent (uTP) 或 aria2 内核"
                                font.pixelSize: 11
                                color: Theme.textSecondary
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: mobileProxyCol.implicitHeight + 24
                        radius: Theme.radiusCard
                        color: Theme.surface
                        border.width: 1
                        border.color: Theme.border

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: proxyDialog.openWithCurrent()
                        }

                        ColumnLayout {
                            id: mobileProxyCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 12
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                Label {
                                    text: "下载代理设置"
                                    font.pixelSize: 12
                                    color: Theme.textSecondary
                                    Layout.fillWidth: true
                                }
                                Label {
                                    text: appController.proxyBadgeLabel + " ›"
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: Theme.primary
                                }
                            }

                            Label {
                                Layout.fillWidth: true
                                text: appController.proxyStatusSummary
                                font.pixelSize: 12
                                color: Theme.textPrimary
                                wrapMode: Text.WordWrap
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: nodeInfoCol.implicitHeight + 24
                        radius: Theme.radiusCard
                        color: Theme.surface
                        border.width: 1
                        border.color: Theme.border

                        ColumnLayout {
                            id: nodeInfoCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 12
                            spacing: 8

                            Label {
                                text: "当前 RPC 节点"
                                font.pixelSize: 12
                                color: Theme.textSecondary
                            }

                            Label {
                                Layout.fillWidth: true
                                text: appController.activeNodeLabel
                                font.pixelSize: 15
                                font.bold: true
                                color: Theme.textPrimary
                                wrapMode: Text.WrapAnywhere
                            }

                            Label {
                                Layout.fillWidth: true
                                text: appController.rpcUrl
                                font.pixelSize: 12
                                color: Theme.textSecondary
                                wrapMode: Text.WrapAnywhere
                            }

                            Label {
                                Layout.fillWidth: true
                                text: appController.statusBanner
                                font.pixelSize: 12
                                color: appController.rpcConnected ? Theme.success : Theme.warning
                                wrapMode: Text.Wrap
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Button {
                            Layout.fillWidth: true
                            implicitHeight: 40

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: appController.activeNodeId === "local" ? Theme.primarySubtle : Theme.surface
                                border.width: 1
                                border.color: appController.activeNodeId === "local" ? Theme.primary : Theme.border
                            }

                            contentItem: Label {
                                text: "切换至本机节点"
                                font.pixelSize: 13
                                font.weight: Font.Medium
                                color: appController.activeNodeId === "local" ? Theme.primary : Theme.textPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            onClicked: appController.switchToLocalNode()
                        }

                        Button {
                            Layout.fillWidth: true
                            implicitHeight: 40

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: Theme.primary
                            }

                            contentItem: Label {
                                text: "管理远程 NAS"
                                font.pixelSize: 13
                                font.weight: Font.Medium
                                color: Theme.textOnPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            onClicked: nodeManagerDialog.openWithCurrent()
                        }
                    }

                    Button {
                        Layout.fillWidth: true
                        implicitHeight: 42
                        background: Rectangle {
                            radius: Theme.radiusControl
                            color: Theme.surface
                            border.width: 1
                            border.color: Theme.border
                        }
                        contentItem: Label {
                            text: "从剪贴板识别下载链接"
                            font.pixelSize: 13
                            font.weight: Font.Medium
                            color: Theme.primary
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        onClicked: appController.checkClipboardNow()
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Button {
                            Layout.fillWidth: true
                            implicitHeight: 38

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: Theme.surface
                                border.width: 1
                                border.color: Theme.border
                            }

                            contentItem: Label {
                                text: "全部暂停"
                                font.pixelSize: 13
                                color: Theme.textPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            onClicked: appController.pauseAll()
                        }

                        Button {
                            Layout.fillWidth: true
                            implicitHeight: 38

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: Theme.surface
                                border.width: 1
                                border.color: Theme.border
                            }

                            contentItem: Label {
                                text: "全部继续"
                                font.pixelSize: 13
                                color: Theme.textPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            onClicked: appController.unpauseAll()
                        }
                    }
                }
            }

            // Floating + Action Button
            Button {
                id: mobileFabBtn
                visible: window.mobileTabIndex !== 2
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 16
                width: 52
                height: 52
                padding: 0

                background: Rectangle {
                    radius: 26
                    color: mobileFabBtn.hovered ? Theme.primaryHover : Theme.primary
                    border.width: 1
                    border.color: Qt.alpha("#FFFFFF", 0.2)
                }

                contentItem: Label {
                    text: "+"
                    font.pixelSize: 26
                    font.weight: Font.Normal
                    color: Theme.textOnPrimary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                onClicked: newTaskDialog.openFresh()
            }
        }

        // Mobile Bottom TabBar
        TabBar {
            id: mobileTabBar
            Layout.fillWidth: true
            Layout.preferredHeight: 54
            currentIndex: window.mobileTabIndex

            background: Rectangle {
                color: Theme.surface
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    height: 1
                    color: Theme.border
                }
            }

            onCurrentIndexChanged: {
                window.mobileTabIndex = currentIndex
                if (currentIndex === 0) {
                    window.applyFilter("downloading")
                } else if (currentIndex === 1) {
                    window.applyFilter("completed")
                }
            }

            TabButton {
                id: tabDownloading
                text: "任务 (" + appController.taskModel.downloadingCount + ")"
                background: Rectangle { color: "transparent" }
                contentItem: Label {
                    text: tabDownloading.text
                    font.pixelSize: 13
                    font.weight: tabDownloading.checked ? Font.DemiBold : Font.Normal
                    color: tabDownloading.checked ? Theme.primary : Theme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            TabButton {
                id: tabCompleted
                text: "已完成 (" + appController.taskModel.completedCount + ")"
                background: Rectangle { color: "transparent" }
                contentItem: Label {
                    text: tabCompleted.text
                    font.pixelSize: 13
                    font.weight: tabCompleted.checked ? Font.DemiBold : Font.Normal
                    color: tabCompleted.checked ? Theme.primary : Theme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            TabButton {
                id: tabNode
                text: "节点"
                background: Rectangle { color: "transparent" }
                contentItem: Label {
                    text: tabNode.text
                    font.pixelSize: 13
                    font.weight: tabNode.checked ? Font.DemiBold : Font.Normal
                    color: tabNode.checked ? Theme.primary : Theme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }

    // =========================================================================
    // MOBILE / COMPACT INSPECTOR BOTTOM SHEET
    // =========================================================================
    Popup {
        id: mobileInspectorSheet
        modal: true
        dim: true
        x: 0
        y: parent.height - height
        width: parent.width
        height: Math.min(parent.height * 0.78, 540)
        padding: 0
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        Overlay.modal: Rectangle {
            color: Qt.rgba(0, 0, 0, 0.45)
        }

        background: Rectangle {
            color: Theme.surface
            radius: Theme.radiusCard
            border.width: 1
            border.color: Theme.border
        }

        contentItem: TaskInspector {
            taskData: mobileInspectorSheet.opened ? window.selectedTaskData : ({})
            compact: true
            onCloseRequested: mobileInspectorSheet.close()
            onRemoveRequested: function(taskGid, title, st) {
                window.requestRemoveTask(taskGid, title, st)
            }
        }
    }

    // =========================================================================
    // DELETE CONFIRMATION DIALOG
    // =========================================================================
    Dialog {
        id: deleteConfirmDialog
        modal: true
        dim: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(420, window.width - 32)
        padding: 0
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        property string targetGid: ""
        property string targetName: ""
        property string targetStatus: ""

        function openForTask(gid, name, status) {
            targetGid = gid
            targetName = name
            targetStatus = status
            deleteFilesCheck.checked = false
            open()
        }

        Overlay.modal: Rectangle {
            color: Qt.rgba(0, 0, 0, 0.45)
        }

        background: Rectangle {
            radius: Theme.radiusCard
            color: Theme.surface
            border.width: 1
            border.color: Theme.border
        }

        contentItem: ColumnLayout {
            spacing: 0

            ColumnLayout {
                Layout.fillWidth: true
                Layout.margins: 18
                spacing: 10

                Label {
                    text: "确认移除任务？"
                    font.pixelSize: 15
                    font.bold: true
                    color: Theme.textPrimary
                }

                Label {
                    Layout.fillWidth: true
                    text: deleteConfirmDialog.targetName.length > 0
                          ? deleteConfirmDialog.targetName
                          : deleteConfirmDialog.targetGid
                    font.pixelSize: 12
                    color: Theme.textSecondary
                    wrapMode: Text.WrapAnywhere
                    maximumLineCount: 2
                    elide: Text.ElideMiddle
                }

                CheckBox {
                    id: deleteFilesCheck
                    visible: appController.activeNodeId === "local"
                    checked: false
                    text: "同时删除本地已下载的文件"
                    spacing: 8
                    padding: 0
                    indicator: Rectangle {
                        implicitWidth: 16
                        implicitHeight: 16
                        y: (deleteFilesCheck.height - height) / 2
                        radius: 4
                        color: deleteFilesCheck.checked ? Theme.error : Theme.surface
                        border.width: 1
                        border.color: deleteFilesCheck.checked ? Theme.error : Theme.border
                        Label {
                            anchors.centerIn: parent
                            visible: deleteFilesCheck.checked
                            text: "✓"
                            font.pixelSize: 11
                            font.bold: true
                            color: Theme.textOnPrimary
                        }
                    }
                    contentItem: Label {
                        leftPadding: deleteFilesCheck.indicator.width + deleteFilesCheck.spacing
                        text: deleteFilesCheck.text
                        font.pixelSize: 12
                        color: deleteFilesCheck.checked ? Theme.error : Theme.textPrimary
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: Theme.border
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.margins: 14
                spacing: 10

                Item { Layout.fillWidth: true }

                Button {
                    id: cancelDelBtn
                    implicitHeight: 34
                    implicitWidth: 80
                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: cancelDelBtn.hovered ? Theme.surfaceHover : "transparent"
                        border.width: 1
                        border.color: Theme.border
                    }
                    contentItem: Label {
                        text: "取消"
                        font.pixelSize: 13
                        color: Theme.textPrimary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: deleteConfirmDialog.close()
                }

                Button {
                    id: confirmDelBtn
                    implicitHeight: 34
                    leftPadding: 14
                    rightPadding: 14
                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: confirmDelBtn.hovered ? Qt.darker(Theme.error, 1.1) : Theme.error
                    }
                    contentItem: Label {
                        text: deleteFilesCheck.checked ? "移除并删文件" : "确认移除"
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: Theme.textOnPrimary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: {
                        var gidToRemove = deleteConfirmDialog.targetGid
                        appController.removeTask(gidToRemove, deleteConfirmDialog.targetStatus, deleteFilesCheck.checked)
                        if (window.selectedGid === gidToRemove && mobileInspectorSheet.opened) {
                            mobileInspectorSheet.close()
                        }
                        deleteConfirmDialog.close()
                    }
                }
            }
        }
    }

    // =========================================================================
    // DIALOGS
    // =========================================================================
    NewTaskDialog {
        id: newTaskDialog
    }

    NodeManagerDialog {
        id: nodeManagerDialog
    }

    AdvancedSettingsDialog {
        id: advancedSettingsDialog
    }

    ProxySettingsDialog {
        id: proxyDialog
    }

    // =========================================================================
    // SUBTLE TOAST BANNER (on Overlay.overlay so it always renders above Dialogs)
    // =========================================================================
    Rectangle {
        id: toastBanner
        parent: Overlay.overlay
        property string message: ""

        function show(msg) {
            message = msg
            opacity = 1
            toastTimer.restart()
        }

        anchors.horizontalCenter: parent ? parent.horizontalCenter : undefined
        anchors.bottom: parent ? parent.bottom : undefined
        anchors.bottomMargin: window.isMobile ? 72 : 24
        z: 9999
        visible: opacity > 0.01
        opacity: 0
        implicitWidth: Math.min(window.width - 40, toastLabel.implicitWidth + 32)
        implicitHeight: 38
        radius: Theme.radiusPill
        color: Theme.tooltipBg
        border.width: 1
        border.color: Qt.alpha("#FFFFFF", 0.12)

        Behavior on opacity { NumberAnimation { duration: 180 } }

        Label {
            id: toastLabel
            anchors.centerIn: parent
            width: Math.min(implicitWidth, toastBanner.implicitWidth - 24)
            text: toastBanner.message
            font.pixelSize: 12
            font.weight: Font.Medium
            color: Theme.tooltipText
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter
        }

        Timer {
            id: toastTimer
            interval: 2800
            onTriggered: toastBanner.opacity = 0
        }
    }
}
