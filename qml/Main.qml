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

    readonly property bool isMobile: width < 760
    property string activeFilter: "all"
    property string selectedGid: ""
    property var selectedTaskData: ({})
    property int mobileTabIndex: 0 // 0: 下载中, 1: 已完成, 2: 节点

    function refreshSelectedTask() {
        if (selectedGid.length === 0) {
            selectedTaskData = ({})
            return
        }
        var data = appController.taskModel.taskByGid(selectedGid)
        if (!data || !data.gid) {
            selectedGid = ""
            selectedTaskData = ({})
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
        if (isMobile && selectedGid.length > 0) {
            mobileInspectorSheet.open()
        }
    }

    onIsMobileChanged: {
        if (isMobile) {
            if (mobileTabIndex === 0) {
                applyFilter("active")
            } else if (mobileTabIndex === 1) {
                applyFilter("completed")
            }
        } else {
            mobileInspectorSheet.close()
            applyFilter("all")
        }
    }

    // Keep inspector data synced whenever task model updates
    Connections {
        target: appController.taskModel
        function onCountsChanged() {
            window.refreshSelectedTask()
        }
        function onModelReset() {
            window.refreshSelectedTask()
        }
        function onDataChanged() {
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
            height: 58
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
                spacing: 10

                // Brand logo & title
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

                // Node status pill (click to configure node)
                Button {
                    implicitHeight: 32
                    leftPadding: 12
                    rightPadding: 12

                    background: Rectangle {
                        radius: Theme.radiusPill
                        color: parent.hovered ? Theme.surfaceHover : Theme.inputBg
                        border.width: 1
                        border.color: Theme.border
                    }

                    contentItem: RowLayout {
                        spacing: 7
                        Rectangle {
                            width: 8
                            height: 8
                            radius: 4
                            color: appController.rpcConnected ? Theme.success : Theme.warning
                        }
                        Label {
                            text: appController.activeNodeLabel
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: Theme.textPrimary
                        }
                        Label {
                            text: "▾"
                            font.pixelSize: 11
                            color: Theme.textSecondary
                        }
                    }

                    onClicked: remoteNodeDialog.openWithCurrent()
                }

                // Search input
                TextField {
                    id: desktopSearch
                    Layout.fillWidth: true
                    Layout.maximumWidth: 320
                    implicitHeight: 34
                    placeholderText: "搜索任务名称或协议..."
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

                Item { Layout.fillWidth: true }

                // BT Engine Switcher Pill
                Button {
                    visible: appController.activeNodeId === "local" && appController.libtorrentAvailable
                    implicitHeight: 34
                    leftPadding: 10
                    rightPadding: 10
                    ToolTip.visible: hovered
                    ToolTip.text: "点击切换本机 BT/磁力下载引擎（libtorrent uTP / aria2）"

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: parent.hovered ? Theme.surfaceHover : Theme.inputBg
                        border.width: 1
                        border.color: appController.btEngine === "libtorrent" ? Theme.protocolColor("BT") : Theme.border
                    }

                    contentItem: RowLayout {
                        spacing: 6
                        Rectangle {
                            width: 7
                            height: 7
                            radius: 3.5
                            color: appController.btEngine === "libtorrent" ? Theme.protocolColor("BT") : Theme.textSecondary
                        }
                        Label {
                            text: appController.btEngineLabel
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: Theme.textPrimary
                        }
                    }

                    onClicked: appController.setBtEngine(appController.btEngine === "libtorrent" ? "aria2" : "libtorrent")
                }

                // Proxy Settings Button
                Button {
                    implicitHeight: 34
                    leftPadding: 10
                    rightPadding: 10
                    ToolTip.visible: hovered
                    ToolTip.text: appController.proxyStatusSummary

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: parent.hovered ? Theme.surfaceHover : Theme.inputBg
                        border.width: 1
                        border.color: appController.effectiveProxyUrl.length > 0 ? Theme.primary : Theme.border
                    }

                    contentItem: RowLayout {
                        spacing: 6
                        Rectangle {
                            width: 7
                            height: 7
                            radius: 3.5
                            color: appController.effectiveProxyUrl.length > 0 ? Theme.primary : Theme.textSecondary
                        }
                        Label {
                            text: appController.proxyBadgeLabel
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: Theme.textPrimary
                        }
                    }

                    onClicked: proxyDialog.openWithCurrent()
                }

                // Pause All
                Button {
                    implicitHeight: 34
                    leftPadding: 12
                    rightPadding: 12

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: parent.hovered ? Theme.surfaceHover : "transparent"
                        border.width: 1
                        border.color: Theme.border
                    }

                    contentItem: Label {
                        text: "全部暂停"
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
                    implicitHeight: 34
                    leftPadding: 12
                    rightPadding: 12

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: parent.hovered ? Theme.surfaceHover : "transparent"
                        border.width: 1
                        border.color: Theme.border
                    }

                    contentItem: Label {
                        text: "全部继续"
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
                    implicitWidth: 34
                    implicitHeight: 34
                    padding: 0
                    ToolTip.visible: hovered
                    ToolTip.text: Theme.darkMode ? "切换浅色模式" : "切换深色模式"

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: parent.hovered ? Theme.surfaceHover : "transparent"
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

                    onClicked: Theme.darkMode = !Theme.darkMode
                }

                // + New Task
                Button {
                    implicitHeight: 34
                    leftPadding: 14
                    rightPadding: 14

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: parent.hovered ? Theme.primaryHover : Theme.primary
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
            implicitHeight: visible ? 44 : 0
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
                             ? "本机 aria2c 已安装但当前未运行（点击右侧按钮立即启动）"
                             : "未检测到本机 aria2c 下载引擎（可一键自动安装，或点击顶部节点切换至远程 NAS）")
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: Theme.textPrimary
                    elide: Text.ElideRight
                }

                Button {
                    implicitHeight: 28
                    leftPadding: 12
                    rightPadding: 12
                    enabled: !appController.engineInstalling

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: !parent.enabled ? Qt.alpha(Theme.primary, 0.45) : (parent.hovered ? Theme.primaryHover : Theme.primary)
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

        // 3-Column Body
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Left Sidebar
            Rectangle {
                Layout.preferredWidth: 210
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

                    Repeater {
                        model: [
                            { key: "all",       label: "全部任务", count: appController.taskModel.totalCount },
                            { key: "active",    label: "下载中",   count: appController.taskModel.activeCount },
                            { key: "paused",    label: "已暂停",   count: appController.taskModel.pausedCount },
                            { key: "completed", label: "已完成",   count: appController.taskModel.completedCount },
                            { key: "bt",        label: "BT 种子",  count: appController.taskModel.btCount }
                        ]

                        delegate: Button {
                            required property var modelData
                            readonly property bool active: window.activeFilter === modelData.key
                            Layout.fillWidth: true
                            implicitHeight: 38
                            leftPadding: 10
                            rightPadding: 10

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: active
                                       ? Theme.surfaceActive
                                       : (parent.hovered ? Theme.surfaceHover : "transparent")
                            }

                            contentItem: RowLayout {
                                spacing: 8
                                Label {
                                    Layout.fillWidth: true
                                    text: modelData.label
                                    font.pixelSize: 13
                                    font.weight: active ? Font.DemiBold : Font.Normal
                                    color: active ? Theme.primary : Theme.textPrimary
                                }
                                Rectangle {
                                    implicitWidth: Math.max(24, countLbl.implicitWidth + 10)
                                    implicitHeight: 20
                                    radius: Theme.radiusPill
                                    color: active
                                           ? Qt.alpha(Theme.primary, 0.16)
                                           : (Theme.darkMode ? "#232836" : "#E2E8F0")

                                    Label {
                                        id: countLbl
                                        anchors.centerIn: parent
                                        text: String(modelData.count)
                                        font.pixelSize: 11
                                        font.weight: Font.Medium
                                        color: active ? Theme.primary : Theme.textSecondary
                                    }
                                }
                            }

                            onClicked: window.applyFilter(modelData.key)
                        }
                    }

                    Item { Layout.fillHeight: true }

                    // RPC Node quick card
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: speedCardCol.implicitHeight + 20
                        radius: Theme.radiusCard
                        color: Theme.surface
                        border.width: 1
                        border.color: Theme.border

                        ColumnLayout {
                            id: speedCardCol
                            anchors.fill: parent
                            anchors.margins: 10
                            spacing: 6

                            Label {
                                Layout.fillWidth: true
                                text: appController.statusBanner
                                font.pixelSize: 11
                                color: appController.rpcConnected ? Theme.success : Theme.warning
                                elide: Text.ElideRight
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
                    model: appController.taskModel
                    boundsBehavior: Flickable.StopAtBounds

                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: TaskCard {
                        width: desktopTaskList.width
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
                        isSelected: window.selectedGid === model.gid
                        onSelected: function(taskGid) {
                            window.selectTask(taskGid)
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
                        text: "点击右上角「+ 新建任务」粘贴 HTTP/HTTPS/Magnet 链接开始下载"
                        font.pixelSize: 12
                        color: Theme.textSecondary
                    }
                }
            }

            // Right Task Inspector
            Rectangle {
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
                    taskData: window.selectedTaskData
                    compact: false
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
            height: 54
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

                Label {
                    text: "AriaFlow"
                    font.pixelSize: 16
                    font.bold: true
                    color: Theme.textPrimary
                }

                Item { Layout.fillWidth: true }

                // Compact node switcher pill
                Button {
                    implicitHeight: 30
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
                            width: 7
                            height: 7
                            radius: 4
                            color: appController.rpcConnected ? Theme.success : Theme.warning
                        }
                        Label {
                            text: appController.activeNodeId === "local" ? "本机节点" : "远程节点"
                            font.pixelSize: 12
                            color: Theme.textPrimary
                        }
                    }

                    onClicked: remoteNodeDialog.openWithCurrent()
                }

                // Theme Toggle
                Button {
                    implicitWidth: 30
                    implicitHeight: 30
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

                    onClicked: Theme.darkMode = !Theme.darkMode
                }
            }
        }

        // Compact Speed Banner
        Rectangle {
            Layout.fillWidth: true
            height: 36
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
                spacing: 12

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
                    text: appController.rpcConnected ? "已连接" : "连接中"
                    font.pixelSize: 11
                    color: appController.rpcConnected ? Theme.success : Theme.warning
                }
            }
        }

        // Mobile Main Content Area
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Tab 0 & 1: Task List
            Item {
                anchors.fill: parent
                visible: window.mobileTabIndex !== 2

                ListView {
                    id: mobileTaskList
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 10
                    clip: true
                    model: appController.taskModel
                    boundsBehavior: Flickable.StopAtBounds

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
                        isSelected: window.selectedGid === model.gid
                        onSelected: function(taskGid) {
                            window.selectTask(taskGid)
                        }
                    }
                }

                Label {
                    anchors.centerIn: parent
                    visible: mobileTaskList.count === 0
                    text: window.mobileTabIndex === 0 ? "当前没有进行中的下载任务" : "暂无已完成任务"
                    font.pixelSize: 13
                    color: Theme.textSecondary
                }
            }

            // Tab 2: Node Management Panel
            Flickable {
                anchors.fill: parent
                anchors.margins: 14
                visible: window.mobileTabIndex === 2
                clip: true
                contentWidth: width
                contentHeight: mobileNodeCol.implicitHeight

                ColumnLayout {
                    id: mobileNodeCol
                    width: parent.width
                    spacing: 12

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
                            anchors.fill: parent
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
                            anchors.fill: parent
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
                                text: "配置远程 NAS"
                                font.pixelSize: 13
                                font.weight: Font.Medium
                                color: Theme.textOnPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            onClicked: remoteNodeDialog.openWithCurrent()
                        }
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
                visible: window.mobileTabIndex !== 2
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 16
                width: 52
                height: 52
                padding: 0

                background: Rectangle {
                    radius: 26
                    color: parent.hovered ? Theme.primaryHover : Theme.primary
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
            height: 54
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
                    window.applyFilter("active")
                } else if (currentIndex === 1) {
                    window.applyFilter("completed")
                }
            }

            TabButton {
                text: "下载中 (" + appController.taskModel.activeCount + ")"
                background: Rectangle { color: "transparent" }
                contentItem: Label {
                    text: parent.text
                    font.pixelSize: 13
                    font.weight: parent.checked ? Font.DemiBold : Font.Normal
                    color: parent.checked ? Theme.primary : Theme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            TabButton {
                text: "已完成 (" + appController.taskModel.completedCount + ")"
                background: Rectangle { color: "transparent" }
                contentItem: Label {
                    text: parent.text
                    font.pixelSize: 13
                    font.weight: parent.checked ? Font.DemiBold : Font.Normal
                    color: parent.checked ? Theme.primary : Theme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }

            TabButton {
                text: "节点"
                background: Rectangle { color: "transparent" }
                contentItem: Label {
                    text: parent.text
                    font.pixelSize: 13
                    font.weight: parent.checked ? Font.DemiBold : Font.Normal
                    color: parent.checked ? Theme.primary : Theme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }

    // =========================================================================
    // MOBILE INSPECTOR BOTTOM SHEET
    // =========================================================================
    Popup {
        id: mobileInspectorSheet
        modal: true
        dim: true
        x: 0
        y: parent.height - height
        width: parent.width
        height: Math.min(parent.height * 0.78, 520)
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
            taskData: window.selectedTaskData
            compact: true
            onCloseRequested: mobileInspectorSheet.close()
        }
    }

    // =========================================================================
    // NEW TASK DIALOG
    // =========================================================================
    NewTaskDialog {
        id: newTaskDialog
    }

    // =========================================================================
    // REMOTE RPC NODE DIALOG
    // =========================================================================
    Dialog {
        id: remoteNodeDialog
        modal: true
        dim: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(460, window.width - 32)
        padding: 0
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        function openWithCurrent() {
            remoteUrlInput.text = appController.activeNodeId === "remote"
                    ? appController.rpcUrl
                    : "http://192.168.1.100:6800/jsonrpc"
            remoteSecretInput.text = ""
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

            // Header
            RowLayout {
                Layout.fillWidth: true
                Layout.margins: 18
                Layout.bottomMargin: 12

                Label {
                    Layout.fillWidth: true
                    text: "RPC 节点配置"
                    font.pixelSize: 16
                    font.bold: true
                    color: Theme.textPrimary
                }

                Button {
                    implicitWidth: 28
                    implicitHeight: 28
                    padding: 0
                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: parent.hovered ? Theme.surfaceHover : "transparent"
                    }
                    contentItem: Label {
                        text: "✕"
                        font.pixelSize: 12
                        color: Theme.textSecondary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: remoteNodeDialog.close()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: Theme.border
            }

            // Form
            ColumnLayout {
                Layout.fillWidth: true
                Layout.margins: 18
                spacing: 14

                // Quick switch to local
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 48
                    radius: Theme.radiusControl
                    color: Theme.inputBg
                    border.width: 1
                    border.color: Theme.border

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 8

                        Label {
                            Layout.fillWidth: true
                            text: "本机内置节点 (127.0.0.1:6800)"
                            font.pixelSize: 13
                            color: Theme.textPrimary
                        }

                        Button {
                            implicitHeight: 28
                            leftPadding: 10
                            rightPadding: 10

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: appController.activeNodeId === "local"
                                       ? Theme.primarySubtle
                                       : (parent.hovered ? Theme.surfaceHover : "transparent")
                                border.width: 1
                                border.color: appController.activeNodeId === "local" ? Theme.primary : Theme.border
                            }

                            contentItem: Label {
                                text: appController.activeNodeId === "local" ? "当前使用" : "切回本机"
                                font.pixelSize: 12
                                color: appController.activeNodeId === "local" ? Theme.primary : Theme.textPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            onClicked: {
                                appController.switchToLocalNode()
                                remoteNodeDialog.close()
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Label {
                        text: "远程 NAS RPC 地址"
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        color: Theme.textSecondary
                    }

                    TextField {
                        id: remoteUrlInput
                        Layout.fillWidth: true
                        implicitHeight: 38
                        placeholderText: "http://192.168.1.100:6800/jsonrpc"
                        placeholderTextColor: Theme.textSecondary
                        color: Theme.textPrimary
                        font.pixelSize: 13
                        leftPadding: 10
                        rightPadding: 10

                        background: Rectangle {
                            radius: Theme.radiusControl
                            color: Theme.inputBg
                            border.width: 1
                            border.color: remoteUrlInput.activeFocus ? Theme.primary : Theme.border
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Label {
                        text: "RPC Secret Token (可选)"
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        color: Theme.textSecondary
                    }

                    TextField {
                        id: remoteSecretInput
                        Layout.fillWidth: true
                        implicitHeight: 38
                        echoMode: TextInput.Password
                        placeholderText: "若远程 aria2 未设置密钥可留空"
                        placeholderTextColor: Theme.textSecondary
                        color: Theme.textPrimary
                        font.pixelSize: 13
                        leftPadding: 10
                        rightPadding: 10

                        background: Rectangle {
                            radius: Theme.radiusControl
                            color: Theme.inputBg
                            border.width: 1
                            border.color: remoteSecretInput.activeFocus ? Theme.primary : Theme.border
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: Theme.border
            }

            // Footer
            RowLayout {
                Layout.fillWidth: true
                Layout.margins: 18
                Layout.topMargin: 12
                spacing: 10

                Item { Layout.fillWidth: true }

                Button {
                    implicitHeight: 36
                    implicitWidth: 84

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: parent.hovered ? Theme.surfaceHover : "transparent"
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

                    onClicked: remoteNodeDialog.close()
                }

                Button {
                    implicitHeight: 36
                    implicitWidth: 118
                    enabled: remoteUrlInput.text.trim().length > 0

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: !parent.enabled
                               ? Qt.alpha(Theme.primary, 0.4)
                               : (parent.hovered ? Theme.primaryHover : Theme.primary)
                    }

                    contentItem: Label {
                        text: "连接远程节点"
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: Theme.textOnPrimary
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    onClicked: {
                        appController.switchToRemoteNode(remoteUrlInput.text.trim(), remoteSecretInput.text.trim())
                        remoteNodeDialog.close()
                    }
                }
            }
        }
    }

    ProxySettingsDialog {
        id: proxyDialog
    }

    // =========================================================================
    // SUBTLE TOAST BANNER
    // =========================================================================
    Rectangle {
        id: toastBanner
        property string message: ""

        function show(msg) {
            message = msg
            opacity = 1
            toastTimer.restart()
        }

        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: window.isMobile ? 72 : 24
        z: 100
        visible: opacity > 0.01
        opacity: 0
        implicitWidth: Math.min(window.width - 40, toastLabel.implicitWidth + 32)
        implicitHeight: 38
        radius: Theme.radiusPill
        color: Theme.darkMode ? "#262D3F" : "#1E293B"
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
            color: "#F8FAFC"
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
