import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AriaFlow

Rectangle {
    id: root

    property var taskData: ({})
    property bool compact: false
    signal closeRequested()

    readonly property bool hasTask: taskData && taskData.gid !== undefined && taskData.gid !== ""
    readonly property real taskProgress: hasTask ? Number(taskData.progress || 0) : 0
    readonly property string taskStatus: hasTask ? String(taskData.status || "") : ""
    readonly property string taskBitfield: hasTask ? String(taskData.bitfield || "") : ""
    readonly property var taskFiles: (hasTask && taskData.files) ? taskData.files : []
    readonly property bool canSelectFiles: hasTask && taskFiles.length > 1 && taskStatus !== "complete" && taskStatus !== "removed"

    property string draftGid: ""
    property var draftSelected: ({})
    property bool draftDirty: false

    function syncDraftFromTask(force) {
        if (!hasTask) {
            draftGid = ""
            draftSelected = ({})
            draftDirty = false
            return
        }
        var currentGid = String(taskData.gid)
        if (!force && draftDirty && draftGid === currentGid) {
            return
        }
        draftGid = currentGid
        var nextMap = {}
        for (var i = 0; i < taskFiles.length; ++i) {
            var f = taskFiles[i]
            nextMap[String(f.index)] = !!f.selected
        }
        draftSelected = nextMap
        draftDirty = false
    }

    function isFileSelected(fileIndex, fallbackSelected) {
        var key = String(fileIndex)
        if (draftSelected.hasOwnProperty(key)) {
            return !!draftSelected[key]
        }
        return !!fallbackSelected
    }

    function setFileSelected(fileIndex, checked) {
        var nextMap = Object.assign({}, draftSelected)
        nextMap[String(fileIndex)] = !!checked
        draftSelected = nextMap
        draftDirty = true
    }

    function selectAllFiles() {
        var nextMap = {}
        for (var i = 0; i < taskFiles.length; ++i) {
            nextMap[String(taskFiles[i].index)] = true
        }
        draftSelected = nextMap
        draftDirty = true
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
    }

    function selectedFileSummary() {
        var count = 0
        var bytes = 0
        for (var i = 0; i < taskFiles.length; ++i) {
            var f = taskFiles[i]
            if (isFileSelected(f.index, f.selected)) {
                count++
                bytes += Number(f.length || 0)
            }
        }
        return { count: count, bytes: bytes }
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
        appController.updateSelectedFiles(String(taskData.gid), indices)
        draftDirty = false
    }

    onTaskDataChanged: syncDraftFromTask(false)

    function pieceFilled(index) {
        if (!hasTask) return false
        if (taskStatus === "complete" || taskProgress >= 0.999) return true
        if (taskBitfield.length > 0) {
            var charIdx = Math.floor((index / 32.0) * taskBitfield.length)
            var hexChar = taskBitfield.charAt(Math.min(charIdx, taskBitfield.length - 1))
            var nibble = parseInt(hexChar, 16)
            if (!isNaN(nibble)) {
                return nibble >= 8 || (nibble > 0 && (index % 2 === 0))
            }
        }
        return index < Math.round(taskProgress * 32)
    }

    color: Theme.surface
    radius: compact ? Theme.radiusCard : 0

    // Empty state
    ColumnLayout {
        anchors.centerIn: parent
        width: parent.width - 40
        spacing: 8
        visible: !root.hasTask

        Label {
            Layout.alignment: Qt.AlignHCenter
            text: "📄"
            font.pixelSize: 28
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            text: "未选择任务"
            font.pixelSize: 15
            font.weight: Font.DemiBold
            color: Theme.textPrimary
        }

        Label {
            Layout.fillWidth: true
            text: "点击任意下载任务卡片，查看实时分片、传输速率与保存路径。"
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
                    visible: root.compact
                    implicitWidth: 28
                    implicitHeight: 28
                    padding: 0

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: parent.hovered ? Theme.surfaceHover : "transparent"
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
                    anchors.fill: parent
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
                            text: Math.round(root.taskProgress * 100) + "%"
                            font.pixelSize: 12
                            font.bold: true
                            color: Theme.statusColor(root.taskStatus)
                        }
                    }

                    // Progress bar
                    Rectangle {
                        Layout.fillWidth: true
                        height: 6
                        radius: 3
                        color: Theme.darkMode ? "#262C3A" : "#E2E8F0"
                        clip: true

                        Rectangle {
                            width: Math.max(0, Math.min(parent.width, parent.width * root.taskProgress))
                            height: parent.height
                            radius: 3
                            color: Theme.statusColor(root.taskStatus)
                        }
                    }

                    // Error reason callout (when status is error)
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
                            anchors.fill: parent
                            anchors.margins: 6
                            text: root.hasTask ? ("错误原因：" + String(root.taskData.errorMessage || "")) : ""
                            font.pixelSize: 11
                            color: Theme.error
                            wrapMode: Text.WrapAnywhere
                        }
                    }
                }
            }

            // Metrics Grid (static items — never destroyed on poll refresh)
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
                            readonly property bool filled: root.pieceFilled(index)
                            Layout.fillWidth: true
                            height: 14
                            radius: 3
                            color: filled
                                   ? Theme.statusColor(root.taskStatus)
                                   : (Theme.darkMode ? "#242A38" : "#E5EAF2")
                            opacity: filled ? 0.92 : 0.7
                        }
                    }
                }
            }

            // BT / Multi-File Selective Download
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
                        readonly property var info: root.selectedFileSummary()
                        text: info.count + "/" + root.taskFiles.length + " · " + appController.formatBytes(info.bytes)
                        font.pixelSize: 11
                        color: Theme.textSecondary
                    }
                }

                // Quick selection toolbar for multi-file BT tasks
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
                            required property var modelData
                            implicitHeight: 24
                            leftPadding: 8
                            rightPadding: 8
                            background: Rectangle {
                                radius: 6
                                color: parent.hovered ? Theme.surfaceHover : Theme.inputBg
                                border.width: 1
                                border.color: Theme.border
                            }
                            contentItem: Label {
                                text: modelData.label
                                font.pixelSize: 11
                                color: Theme.textPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            onClicked: {
                                if (modelData.key === "all") root.selectAllFiles()
                                else if (modelData.key === "video") root.selectVideoFilesOnly()
                                else root.invertFileSelection()
                            }
                        }
                    }

                    Item { Layout.fillWidth: true }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: Math.min(220, filesCol.implicitHeight + 12)
                    radius: Theme.radiusControl
                    color: Theme.inputBg
                    border.width: 1
                    border.color: Theme.border
                    clip: true

                    Flickable {
                        anchors.fill: parent
                        anchors.margins: 6
                        contentWidth: width
                        contentHeight: filesCol.implicitHeight
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        ColumnLayout {
                            id: filesCol
                            width: parent.width
                            spacing: 4

                            Repeater {
                                model: root.taskFiles
                                delegate: Rectangle {
                                    required property var modelData
                                    readonly property bool checked: root.isFileSelected(modelData.index, modelData.selected)
                                    Layout.fillWidth: true
                                    implicitHeight: fileRow.implicitHeight + 10
                                    radius: 6
                                    color: checked ? Qt.alpha(Theme.primary, 0.08) : "transparent"

                                    RowLayout {
                                        id: fileRow
                                        anchors.fill: parent
                                        anchors.margins: 5
                                        spacing: 8

                                        CheckBox {
                                            enabled: root.canSelectFiles
                                            checked: parent.parent.checked
                                            padding: 0
                                            implicitWidth: 18
                                            implicitHeight: 18
                                            onToggled: root.setFileSelected(modelData.index, checked)
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            spacing: 1

                                            Label {
                                                Layout.fillWidth: true
                                                text: String(modelData.name || "")
                                                font.pixelSize: 11
                                                color: parent.parent.parent.checked ? Theme.textPrimary : Theme.textSecondary
                                                elide: Text.ElideMiddle
                                            }

                                            Label {
                                                text: appController.formatBytes(Number(modelData.length || 0))
                                                      + " · " + Math.round(Number(modelData.progress || 0) * 100) + "%"
                                                font.pixelSize: 10
                                                color: Theme.textSecondary
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                Button {
                    Layout.fillWidth: true
                    implicitHeight: 32
                    visible: root.canSelectFiles && root.draftDirty

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: parent.hovered ? Theme.primaryHover : Theme.primary
                    }

                    contentItem: Label {
                        text: "应用文件选择"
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
                        visible: root.hasTask && String(root.taskData.dir || "").length > 0
                        implicitHeight: 22
                        leftPadding: 8
                        rightPadding: 8
                        background: Rectangle {
                            radius: 5
                            color: parent.hovered ? Theme.surfaceHover : Theme.inputBg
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
                        anchors.fill: parent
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

            // Source URI / Magnet Link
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
                        visible: root.hasTask && String(root.taskData.uri || "").length > 0
                        implicitHeight: 22
                        leftPadding: 8
                        rightPadding: 8
                        background: Rectangle {
                            radius: 5
                            color: parent.hovered ? Theme.surfaceHover : Theme.inputBg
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
                    implicitHeight: uriEdit.implicitHeight + 16
                    radius: Theme.radiusControl
                    color: Theme.inputBg
                    border.width: 1
                    border.color: Theme.border

                    TextEdit {
                        id: uriEdit
                        anchors.fill: parent
                        anchors.margins: 8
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

    // Pinned Bottom Action Bar (never displaced by list refresh or scroll)
    Rectangle {
        Layout.fillWidth: true
        height: 1
        color: Theme.border
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.margins: 14
        spacing: 10

        Button {
            Layout.fillWidth: true
            visible: root.taskStatus === "complete"
            implicitHeight: 36

            background: Rectangle {
                radius: Theme.radiusControl
                color: parent.hovered ? Theme.primaryHover : Theme.primary
            }

            contentItem: Label {
                text: "在访达中显示"
                font.pixelSize: 13
                font.weight: Font.Medium
                color: Theme.textOnPrimary
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }

            onClicked: {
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
            Layout.fillWidth: true
            visible: root.taskStatus !== "complete" && root.taskStatus !== "removed"
            implicitHeight: 36

            background: Rectangle {
                radius: Theme.radiusControl
                color: parent.hovered ? Theme.primaryHover : Theme.primary
            }

            contentItem: Label {
                text: (root.taskStatus === "active" || root.taskStatus === "waiting") ? "暂停任务" : "继续下载"
                font.pixelSize: 13
                font.weight: Font.Medium
                color: Theme.textOnPrimary
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }

            onClicked: appController.toggleTask(String(root.taskData.gid), root.taskStatus)
        }

        Button {
            Layout.fillWidth: true
            implicitHeight: 36

            background: Rectangle {
                radius: Theme.radiusControl
                color: parent.hovered ? Qt.alpha(Theme.error, 0.16) : "transparent"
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
                appController.removeTask(String(root.taskData.gid), root.taskStatus)
                if (root.compact) {
                    root.closeRequested()
                }
            }
        }
    }
    }
}
