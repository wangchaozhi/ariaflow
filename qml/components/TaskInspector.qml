import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AriaFlow

Rectangle {
    id: root

    property var taskData: ({})
    property bool compact: false
    signal closeRequested()
    signal removeRequested(string gid, string taskName, string status)

    readonly property bool hasTask: Boolean(taskData && taskData.gid !== undefined && taskData.gid !== "")
    readonly property real taskProgress: hasTask ? Number(taskData.progress || 0) : 0
    readonly property string taskStatus: hasTask ? String(taskData.status || "") : ""
    readonly property string taskBitfield: hasTask ? String(taskData.bitfield || "") : ""
    readonly property var taskFiles: (hasTask && taskData.files) ? taskData.files : []
    readonly property bool canSelectFiles: hasTask && taskFiles.length > 1 && taskStatus !== "complete" && taskStatus !== "removed"
    readonly property bool showPieceMap: hasTask && (Number(taskData.numPieces || 0) > 1 || taskBitfield.length > 0 || String(taskData.protocol || "") === "BT")

    property string draftGid: ""
    property var draftSelected: ({})
    property bool draftDirty: false
    property int selectedCount: 0
    property real selectedBytes: 0

    function recomputeSelectedStats() {
        var count = 0
        var bytes = 0
        for (var i = 0; i < taskFiles.length; ++i) {
            var f = taskFiles[i]
            if (isFileSelected(f.index, f.selected)) {
                count++
                bytes += Number(f.length || 0)
            }
        }
        selectedCount = count
        selectedBytes = bytes
    }

    function syncDraftFromTask(force) {
        if (!hasTask) {
            draftGid = ""
            draftSelected = ({})
            draftDirty = false
            selectedCount = 0
            selectedBytes = 0
            return
        }
        var currentGid = String(taskData.gid)
        if (!force && draftDirty && draftGid === currentGid) {
            recomputeSelectedStats()
            return
        }
        draftGid = currentGid
        var nextMap = {}
        for (var i = 0; i < taskFiles.length; ++i) {
            var f = taskFiles[i]
            nextMap[String(f.index)] = Boolean(f.selected)
        }
        draftSelected = nextMap
        draftDirty = false
        recomputeSelectedStats()
    }

    function isFileSelected(fileIndex, fallbackSelected) {
        var key = String(fileIndex)
        if (draftSelected.hasOwnProperty(key)) {
            return Boolean(draftSelected[key])
        }
        return Boolean(fallbackSelected)
    }

    function setFileSelected(fileIndex, checked) {
        var nextMap = Object.assign({}, draftSelected)
        nextMap[String(fileIndex)] = Boolean(checked)
        draftSelected = nextMap
        draftDirty = true
        recomputeSelectedStats()
    }

    function selectAllFiles() {
        var nextMap = {}
        for (var i = 0; i < taskFiles.length; ++i) {
            nextMap[String(taskFiles[i].index)] = true
        }
        draftSelected = nextMap
        draftDirty = true
        recomputeSelectedStats()
    }

    function selectVideoFilesOnly() {
        var exts = [".mp4", ".mkv", ".avi", ".mov", ".wmv", ".flv", ".webm", ".ts", ".m2ts", ".rmvb"]
        var nextMap = {}
        var matched = 0
        for (var i = 0; i < taskFiles.length; ++i) {
            var f = taskFiles[i]
            var lower = String(f.name || "").toLowerCase()
            var isVid = false
            for (var j = 0; j < exts.length; ++j) {
                if (lower.endsWith(exts[j])) {
                    isVid = true
                    break
                }
            }
            nextMap[String(f.index)] = isVid
            if (isVid) matched++
        }
        if (matched > 0) {
            draftSelected = nextMap
            draftDirty = true
            recomputeSelectedStats()
        } else {
            appController.notifyToast("该种子中未找到常见视频文件")
        }
    }

    function invertFileSelection() {
        var nextMap = {}
        for (var i = 0; i < taskFiles.length; ++i) {
            var f = taskFiles[i]
            nextMap[String(f.index)] = !isFileSelected(f.index, f.selected)
        }
        draftSelected = nextMap
        draftDirty = true
        recomputeSelectedStats()
    }

    function applyFileSelection() {
        if (!hasTask) return
        var indices = []
        for (var i = 0; i < taskFiles.length; ++i) {
            var f = taskFiles[i]
            if (isFileSelected(f.index, f.selected)) {
                indices.push(Number(f.index))
            }
        }
        if (indices.length === 0) {
            appController.notifyToast("请至少勾选一个要下载的文件")
            return
        }
        appController.updateSelectedFiles(String(taskData.gid), indices)
        draftDirty = false
    }

    onTaskDataChanged: syncDraftFromTask(false)

    // Returns [0.0 .. 1.0] fill ratio for bucket index in [0..31]
    function pieceRatio(index) {
        if (!hasTask) return 0.0
        if (taskStatus === "complete") return 1.0
        if (taskBitfield.length > 0) {
            var start = Math.floor((index * taskBitfield.length) / 32)
            var end = Math.max(start + 1, Math.floor(((index + 1) * taskBitfield.length) / 32))
            var sum = 0
            var count = 0
            for (var c = start; c < end && c < taskBitfield.length; ++c) {
                var nib = parseInt(taskBitfield.charAt(c), 16)
                if (!isNaN(nib)) {
                    // For 32-char libtorrent density map, nibble is 0..15 directly;
                    // for aria2 bitfield, count set bits (popcount / 4)
                    if (taskBitfield.length === 32) {
                        sum += nib / 15.0
                    } else {
                        var bits = ((nib & 1) ? 1 : 0) + ((nib & 2) ? 1 : 0) + ((nib & 4) ? 1 : 0) + ((nib & 8) ? 1 : 0)
                        sum += bits / 4.0
                    }
                    count++
                }
            }
            if (count > 0) return sum / count
        }
        return index < Math.floor(taskProgress * 32) ? 1.0 : 0.0
    }

    color: Theme.surface
    radius: compact ? Theme.radiusCard : 0

    // Empty state
    ColumnLayout {
        anchors.centerIn: parent
        width: Math.max(0, parent.width - 40)
        spacing: 8
        visible: !root.hasTask

        Label {
            Layout.alignment: Qt.AlignHCenter
            text: "未选择任务"
            font.pixelSize: 15
            font.weight: Font.DemiBold
            color: Theme.textPrimary
        }

        Label {
            Layout.fillWidth: true
            text: "点击任意下载任务卡片，查看实时分片、传输速率、文件列表与保存路径。"
            font.pixelSize: 12
            color: Theme.textSecondary
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
        }
    }

    // Detail content + pinned bottom action bar
    ColumnLayout {
        anchors.fill: parent
        visible: root.hasTask
        spacing: 0

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 16
            Layout.bottomMargin: 8
            clip: true
            contentWidth: width
            contentHeight: detailColumn.implicitHeight
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            ColumnLayout {
                id: detailColumn
                width: parent.width
                spacing: 14

                // Header
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Label {
                        Layout.fillWidth: true
                        text: "任务详情"
                        font.pixelSize: 15
                        font.bold: true
                        color: Theme.textPrimary
                    }

                    Button {
                        id: compactCloseBtn
                        visible: root.compact
                        implicitWidth: 28
                        implicitHeight: 28
                        padding: 0

                        background: Rectangle {
                            radius: Theme.radiusControl
                            color: compactCloseBtn.hovered ? Theme.surfaceHover : "transparent"
                            border.width: 1
                            border.color: Theme.border
                        }

                        contentItem: Label {
                            text: "✕"
                            font.pixelSize: 12
                            color: Theme.textSecondary
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }

                        onClicked: root.closeRequested()
                    }
                }

                // Name & Badges
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: headerCol.implicitHeight + 20
                    radius: Theme.radiusControl
                    color: Theme.inputBg
                    border.width: 1
                    border.color: Theme.border

                    ColumnLayout {
                        id: headerCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 10
                        spacing: 8

                        Label {
                            Layout.fillWidth: true
                            text: root.hasTask ? String(root.taskData.name || "") : ""
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                            color: Theme.textPrimary
                            wrapMode: Text.WrapAnywhere
                        }

                        RowLayout {
                            spacing: 8

                            Rectangle {
                                implicitWidth: protoLbl.implicitWidth + 12
                                implicitHeight: 20
                                radius: 5
                                color: Qt.alpha(Theme.protocolColor(root.hasTask ? root.taskData.protocol : "HTTP"), 0.16)

                                Label {
                                    id: protoLbl
                                    anchors.centerIn: parent
                                    text: root.hasTask ? String(root.taskData.protocol || "HTTP") : ""
                                    font.pixelSize: 11
                                    font.bold: true
                                    color: Theme.protocolColor(root.hasTask ? root.taskData.protocol : "HTTP")
                                }
                            }

                            Rectangle {
                                implicitWidth: stLbl.implicitWidth + 12
                                implicitHeight: 20
                                radius: Theme.radiusPill
                                color: Qt.alpha(Theme.statusColor(root.taskStatus), 0.16)

                                Label {
                                    id: stLbl
                                    anchors.centerIn: parent
                                    text: Theme.statusLabel(root.taskStatus)
                                    font.pixelSize: 11
                                    font.weight: Font.Medium
                                    color: Theme.statusColor(root.taskStatus)
                                }
                            }

                            Item { Layout.fillWidth: true }

                            Label {
                                text: Theme.formatPercent(root.taskProgress, root.taskStatus)
                                font.pixelSize: 12
                                font.bold: true
                                color: Theme.statusColor(root.taskStatus)
                            }
                        }

                        // Progress bar
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 6
                            radius: 3
                            color: Theme.progressTrack
                            clip: true

                            Rectangle {
                                width: Math.max(0, Math.min(parent.width, parent.width * root.taskProgress))
                                height: parent.height
                                radius: 3
                                color: Theme.statusColor(root.taskStatus)
                            }
                        }

                        // Error reason callout
                        Rectangle {
                            Layout.fillWidth: true
                            visible: root.hasTask && String(root.taskData.errorMessage || "").length > 0
                            implicitHeight: errDetailLbl.implicitHeight + 12
                            radius: 6
                            color: Qt.alpha(Theme.error, 0.12)
                            border.width: 1
                            border.color: Qt.alpha(Theme.error, 0.35)

                            Label {
                                id: errDetailLbl
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 6
                                text: root.hasTask ? ("错误原因：" + String(root.taskData.errorMessage || "")) : ""
                                font.pixelSize: 11
                                color: Theme.error
                                wrapMode: Text.WrapAnywhere
                            }
                        }
                    }
                }

                // Metrics Grid
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 10
                    rowSpacing: 10

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 54
                        radius: Theme.radiusControl
                        color: Theme.inputBg
                        border.width: 1
                        border.color: Theme.border
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 2
                            Label { text: "大小进度"; font.pixelSize: 11; color: Theme.textSecondary }
                            Label {
                                Layout.fillWidth: true
                                text: root.hasTask ? (appController.formatBytes(Number(root.taskData.completedLength || 0)) + " / " + appController.formatBytes(Number(root.taskData.totalLength || 0))) : "-"
                                font.pixelSize: 13; font.weight: Font.DemiBold; color: Theme.textPrimary; elide: Text.ElideRight
                            }
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 54
                        radius: Theme.radiusControl
                        color: Theme.inputBg
                        border.width: 1
                        border.color: Theme.border
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 2
                            Label { text: "下载速度"; font.pixelSize: 11; color: Theme.textSecondary }
                            Label {
                                Layout.fillWidth: true
                                text: root.hasTask ? appController.formatSpeed(Number(root.taskData.downloadSpeed || 0)) : "-"
                                font.pixelSize: 13; font.weight: Font.DemiBold; color: Theme.textPrimary; elide: Text.ElideRight
                            }
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 54
                        radius: Theme.radiusControl
                        color: Theme.inputBg
                        border.width: 1
                        border.color: Theme.border
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 2
                            Label { text: "上传速度"; font.pixelSize: 11; color: Theme.textSecondary }
                            Label {
                                Layout.fillWidth: true
                                text: root.hasTask ? appController.formatSpeed(Number(root.taskData.uploadSpeed || 0)) : "-"
                                font.pixelSize: 13; font.weight: Font.DemiBold; color: Theme.textPrimary; elide: Text.ElideRight
                            }
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 54
                        radius: Theme.radiusControl
                        color: Theme.inputBg
                        border.width: 1
                        border.color: Theme.border
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 2
                            Label { text: "活动连接"; font.pixelSize: 11; color: Theme.textSecondary }
                            Label {
                                Layout.fillWidth: true
                                text: root.hasTask ? (String(root.taskData.connections || 0) + " 个") : "-"
                                font.pixelSize: 13; font.weight: Font.DemiBold; color: Theme.textPrimary; elide: Text.ElideRight
                            }
                        }
                    }
                }

                // 32-block Piece Map
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    visible: root.showPieceMap

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: "分片地图 (32 块)"
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: Theme.textSecondary
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            visible: root.hasTask && Number(root.taskData.numPieces || 0) > 0
                            text: "共 " + Number(root.taskData.numPieces || 0) + " 片"
                            font.pixelSize: 11
                            color: Theme.textSecondary
                        }
                    }

                    GridLayout {
                        Layout.fillWidth: true
                        columns: 8
                        columnSpacing: 4
                        rowSpacing: 4

                        Repeater {
                            model: 32
                            delegate: Rectangle {
                                required property int index
                                readonly property real ratio: root.pieceRatio(index)
                                Layout.fillWidth: true
                                Layout.preferredHeight: 14
                                radius: 3
                                color: ratio > 0.05
                                       ? Qt.alpha(Theme.statusColor(root.taskStatus), 0.35 + ratio * 0.65)
                                       : Theme.pieceEmpty
                            }
                        }
                    }
                }

                // BT / Multi-File Selective Download (Virtualized ListView)
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    visible: root.hasTask && root.taskFiles.length > 0

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Label {
                            text: root.taskFiles.length > 1 ? "文件列表（可勾选下载）" : "任务文件"
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: Theme.textSecondary
                            Layout.fillWidth: true
                        }

                        Label {
                            text: root.selectedCount + "/" + root.taskFiles.length + " · " + appController.formatBytes(root.selectedBytes)
                            font.pixelSize: 11
                            color: Theme.textSecondary
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        visible: root.canSelectFiles

                        Repeater {
                            model: [
                                { key: "all", label: "全选" },
                                { key: "video", label: "仅选视频" },
                                { key: "invert", label: "反选" }
                            ]
                            delegate: Button {
                                id: quickSelBtn
                                required property var modelData
                                implicitHeight: 24
                                leftPadding: 8
                                rightPadding: 8
                                background: Rectangle {
                                    radius: 6
                                    color: quickSelBtn.hovered ? Theme.surfaceHover : Theme.inputBg
                                    border.width: 1
                                    border.color: Theme.border
                                }
                                contentItem: Label {
                                    text: quickSelBtn.modelData.label
                                    font.pixelSize: 11
                                    color: Theme.textPrimary
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: {
                                    if (quickSelBtn.modelData.key === "all") root.selectAllFiles()
                                    else if (quickSelBtn.modelData.key === "video") root.selectVideoFilesOnly()
                                    else root.invertFileSelection()
                                }
                            }
                        }

                        Item { Layout.fillWidth: true }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(220, Math.max(46, root.taskFiles.length * 42 + 12))
                        radius: Theme.radiusControl
                        color: Theme.inputBg
                        border.width: 1
                        border.color: Theme.border
                        clip: true

                        ListView {
                            id: inspectorFilesView
                            anchors.fill: parent
                            anchors.margins: 6
                            spacing: 4
                            clip: true
                            reuseItems: true
                            boundsBehavior: Flickable.StopAtBounds
                            model: root.taskFiles
                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                            delegate: Rectangle {
                                id: fileDelegate
                                required property var modelData
                                readonly property bool itemChecked: root.isFileSelected(modelData.index, modelData.selected)
                                width: inspectorFilesView.width - 6
                                height: 38
                                radius: 6
                                color: itemChecked ? Qt.alpha(Theme.primary, 0.08) : "transparent"

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 6
                                    anchors.rightMargin: 6
                                    spacing: 8

                                    CheckBox {
                                        id: fileCheck
                                        enabled: root.canSelectFiles
                                        checked: fileDelegate.itemChecked
                                        padding: 0
                                        implicitWidth: 18
                                        implicitHeight: 18
                                        indicator: Rectangle {
                                            implicitWidth: 16
                                            implicitHeight: 16
                                            anchors.centerIn: parent
                                            radius: 4
                                            color: fileCheck.checked ? Theme.primary : Theme.surface
                                            border.width: 1
                                            border.color: fileCheck.checked ? Theme.primary : Theme.border
                                            Label {
                                                anchors.centerIn: parent
                                                visible: fileCheck.checked
                                                text: "✓"
                                                font.pixelSize: 11
                                                font.bold: true
                                                color: Theme.textOnPrimary
                                            }
                                        }
                                        onToggled: root.setFileSelected(fileDelegate.modelData.index, fileCheck.checked)
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 1

                                        Label {
                                            Layout.fillWidth: true
                                            text: String(fileDelegate.modelData.name || "")
                                            font.pixelSize: 11
                                            color: fileDelegate.itemChecked ? Theme.textPrimary : Theme.textSecondary
                                            elide: Text.ElideMiddle
                                        }

                                        Label {
                                            text: appController.formatBytes(Number(fileDelegate.modelData.length || 0))
                                                  + " · " + Math.round(Number(fileDelegate.modelData.progress || 0) * 100) + "%"
                                            font.pixelSize: 10
                                            color: Theme.textSecondary
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Button {
                        id: applyFilesBtn
                        Layout.fillWidth: true
                        implicitHeight: 32
                        visible: root.canSelectFiles && root.draftDirty
                        enabled: root.selectedCount > 0

                        background: Rectangle {
                            radius: Theme.radiusControl
                            color: !applyFilesBtn.enabled
                                   ? Qt.alpha(Theme.primary, 0.4)
                                   : (applyFilesBtn.hovered ? Theme.primaryHover : Theme.primary)
                        }

                        contentItem: Label {
                            text: "应用文件选择 (" + root.selectedCount + ")"
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                            color: Theme.textOnPrimary
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }

                        onClicked: root.applyFileSelection()
                    }
                }

                // Save Directory
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: "保存目录"
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: Theme.textSecondary
                            Layout.fillWidth: true
                        }
                        Button {
                            id: copyDirBtn
                            visible: root.hasTask && String(root.taskData.dir || "").length > 0
                            implicitHeight: 22
                            leftPadding: 8
                            rightPadding: 8
                            background: Rectangle {
                                radius: 5
                                color: copyDirBtn.hovered ? Theme.surfaceHover : Theme.inputBg
                                border.width: 1
                                border.color: Theme.border
                            }
                            contentItem: Label {
                                text: "复制路径"
                                font.pixelSize: 11
                                color: Theme.textPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            onClicked: appController.copyToClipboard(String(root.taskData.dir || ""), "保存路径")
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: dirEdit.implicitHeight + 16
                        radius: Theme.radiusControl
                        color: Theme.inputBg
                        border.width: 1
                        border.color: Theme.border

                        TextEdit {
                            id: dirEdit
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 8
                            readOnly: true
                            selectByMouse: true
                            text: root.hasTask ? String(root.taskData.dir || "-") : "-"
                            font.pixelSize: 12
                            color: Theme.textPrimary
                            wrapMode: TextEdit.WrapAnywhere
                        }
                    }
                }

                // Source URI / Magnet Link (bounded height so massive magnet trackers don't overflow)
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: "源地址 / 磁力链 (URI)"
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            color: Theme.textSecondary
                            Layout.fillWidth: true
                        }
                        Button {
                            id: copyUriBtn
                            visible: root.hasTask && String(root.taskData.uri || "").length > 0
                            implicitHeight: 22
                            leftPadding: 8
                            rightPadding: 8
                            background: Rectangle {
                                radius: 5
                                color: copyUriBtn.hovered ? Theme.surfaceHover : Theme.inputBg
                                border.width: 1
                                border.color: Theme.border
                            }
                            contentItem: Label {
                                text: "复制链接"
                                font.pixelSize: 11
                                color: Theme.primary
                                font.weight: Font.Medium
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            onClicked: appController.copyToClipboard(String(root.taskData.uri || ""), "磁力/下载链接")
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(120, Math.max(36, uriEdit.implicitHeight + 16))
                        radius: Theme.radiusControl
                        color: Theme.inputBg
                        border.width: 1
                        border.color: Theme.border
                        clip: true

                        Flickable {
                            anchors.fill: parent
                            anchors.margins: 8
                            contentWidth: width
                            contentHeight: uriEdit.implicitHeight
                            clip: true
                            boundsBehavior: Flickable.StopAtBounds
                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                            TextEdit {
                                id: uriEdit
                                width: parent.width
                                readOnly: true
                                selectByMouse: true
                                text: root.hasTask ? String(root.taskData.uri || "无直链 / BT 元数据") : "-"
                                font.pixelSize: 12
                                color: Theme.textPrimary
                                wrapMode: TextEdit.WrapAnywhere
                            }
                        }
                    }
                }
            }
        }

        // Pinned Bottom Action Bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Theme.border
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 14
            spacing: 10

            Button {
                id: revealBtn
                Layout.fillWidth: true
                visible: appController.activeNodeId === "local" && root.taskStatus === "complete"
                implicitHeight: 36

                background: Rectangle {
                    radius: Theme.radiusControl
                    color: revealBtn.hovered ? Theme.primaryHover : Theme.primary
                }

                contentItem: Label {
                    text: Theme.revealLabel()
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    color: Theme.textOnPrimary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                onClicked: {
                    if (!root.hasTask) return
                    var firstFile = ""
                    if (root.taskFiles && root.taskFiles.length > 0) {
                        for (var i = 0; i < root.taskFiles.length; ++i) {
                            if (root.taskFiles[i].selected && root.taskFiles[i].path) {
                                firstFile = String(root.taskFiles[i].path)
                                break
                            }
                        }
                        if (firstFile.length === 0 && root.taskFiles[0].path) {
                            firstFile = String(root.taskFiles[0].path)
                        }
                    }
                    appController.openTaskLocation(String(root.taskData.dir || ""), firstFile)
                }
            }

            Button {
                id: inspectorToggleBtn
                Layout.fillWidth: true
                visible: root.taskStatus !== "complete" && root.taskStatus !== "removed"
                implicitHeight: 36

                background: Rectangle {
                    radius: Theme.radiusControl
                    color: inspectorToggleBtn.hovered ? Theme.primaryHover : Theme.primary
                }

                contentItem: Label {
                    text: root.taskStatus === "error"
                          ? "重试下载"
                          : ((root.taskStatus === "active" || root.taskStatus === "waiting") ? "暂停任务" : "继续下载")
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    color: Theme.textOnPrimary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                onClicked: {
                    if (!root.hasTask) return
                    appController.toggleTask(String(root.taskData.gid), root.taskStatus)
                }
            }

            Button {
                id: inspectorRemoveBtn
                Layout.fillWidth: true
                implicitHeight: 36

                background: Rectangle {
                    radius: Theme.radiusControl
                    color: inspectorRemoveBtn.hovered ? Qt.alpha(Theme.error, 0.16) : "transparent"
                    border.width: 1
                    border.color: Theme.error
                }

                contentItem: Label {
                    text: "移除任务"
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    color: Theme.error
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                onClicked: {
                    if (!root.hasTask) return
                    root.removeRequested(String(root.taskData.gid), String(root.taskData.name || ""), root.taskStatus)
                }
            }
        }
    }
}
