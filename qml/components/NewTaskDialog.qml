import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import AriaFlow

Dialog {
    id: root

    modal: true
    dim: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(580, parent ? parent.width - 32 : 580)
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    property int selectedSplit: 16
    property var selectedMap: ({})

    readonly property bool isMagnetUrl: urlInput.text.trim().toLowerCase().startsWith("magnet:")
    readonly property bool hasPreviewFiles: appController.previewFiles && appController.previewFiles.length > 0

    function openFresh() {
        urlInput.text = ""
        dirInput.text = appController.defaultDownloadDir
        selectedSplit = 16
        selectedMap = ({})
        appController.clearPreview()
        open()
        urlInput.forceActiveFocus()
    }

    onClosed: {
        appController.clearPreview()
    }

    function syncSelectedMap() {
        var next = {}
        var list = appController.previewFiles || []
        for (var i = 0; i < list.length; ++i) {
            next[String(list[i].index)] = true
        }
        selectedMap = next
    }

    function isChecked(idx) {
        var key = String(idx)
        return selectedMap.hasOwnProperty(key) ? !!selectedMap[key] : true
    }

    function setChecked(idx, val) {
        var next = Object.assign({}, selectedMap)
        next[String(idx)] = !!val
        selectedMap = next
    }

    function selectAll() {
        syncSelectedMap()
    }

    function selectVideoOnly() {
        var exts = [".mp4", ".mkv", ".avi", ".mov", ".wmv", ".flv", ".webm", ".ts", ".m2ts", ".rmvb"]
        var list = appController.previewFiles || []
        var next = {}
        var matched = 0
        for (var i = 0; i < list.length; ++i) {
            var lower = String(list[i].name || "").toLowerCase()
            var ok = false
            for (var j = 0; j < exts.length; ++j) {
                if (lower.endsWith(exts[j])) {
                    ok = true
                    break
                }
            }
            next[String(list[i].index)] = ok
            if (ok) matched++
        }
        if (matched > 0) {
            selectedMap = next
        }
    }

    function invertSelection() {
        var list = appController.previewFiles || []
        var next = {}
        for (var i = 0; i < list.length; ++i) {
            var idx = list[i].index
            next[String(idx)] = !isChecked(idx)
        }
        selectedMap = next
    }

    function selectionStats() {
        var list = appController.previewFiles || []
        var count = 0
        var bytes = 0
        var indices = []
        for (var i = 0; i < list.length; ++i) {
            if (isChecked(list[i].index)) {
                count++
                bytes += Number(list[i].length || 0)
                indices.push(Number(list[i].index))
            }
        }
        return { count: count, bytes: bytes, indices: indices }
    }

    function targetDownloadDir() {
        return dirInput.text.trim().length > 0 ? dirInput.text.trim() : appController.defaultDownloadDir
    }

    function handlePrimaryAction() {
        if (hasPreviewFiles) {
            var stats = selectionStats()
            if (stats.indices.length === 0) return
            appController.submitPreviewDownload(targetDownloadDir(), stats.indices)
            close()
            return
        }
        var trimmedUrl = urlInput.text.trim()
        if (trimmedUrl.length === 0) {
            urlInput.forceActiveFocus()
            return
        }
        if (isMagnetUrl) {
            appController.startMagnetPreview(trimmedUrl)
            return
        }
        appController.addUri(trimmedUrl, targetDownloadDir(), selectedSplit)
        close()
    }

    Connections {
        target: appController
        function onPreviewChanged() {
            if (appController.previewFiles && appController.previewFiles.length > 0) {
                root.syncSelectedMap()
            }
        }
    }

    FileDialog {
        id: torrentFileDialog
        title: "选择 .torrent 种子文件"
        nameFilters: ["Torrent files (*.torrent)"]
        onAccepted: {
            urlInput.text = ""
            appController.parseTorrentFile(selectedFile)
        }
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
                text: root.hasPreviewFiles ? "勾选要下载的 BT 文件" : "新建下载任务"
                font.pixelSize: 16
                font.bold: true
                color: Theme.textPrimary
            }

            Button {
                implicitHeight: 28
                leftPadding: 10
                rightPadding: 10
                background: Rectangle {
                    radius: Theme.radiusControl
                    color: parent.hovered ? Theme.surfaceHover : Theme.inputBg
                    border.width: 1
                    border.color: Theme.border
                }
                contentItem: Label {
                    text: "打开 .torrent 种子"
                    font.pixelSize: 12
                    color: Theme.textPrimary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: torrentFileDialog.open()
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
                onClicked: root.close()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Theme.border
        }

        // Form body
        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: 18
            spacing: 12

            // URL input (shown when not yet parsed)
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                visible: !root.hasPreviewFiles

                Label {
                    text: "下载链接 (HTTP / HTTPS / Magnet，磁力链支持先解析再勾选文件)"
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: Theme.textSecondary
                }

                ScrollView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 76

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: Theme.inputBg
                        border.width: 1
                        border.color: urlInput.activeFocus ? Theme.primary : Theme.border
                    }

                    TextArea {
                        id: urlInput
                        placeholderText: "https://example.com/file.iso 或 magnet:?xt=urn:btih:..."
                        placeholderTextColor: Theme.textSecondary
                        color: Theme.textPrimary
                        font.pixelSize: 13
                        wrapMode: TextEdit.WrapAnywhere
                        padding: 10
                        background: null
                        enabled: !appController.previewLoading
                    }
                }
            }

            // Resolving magnet metadata indicator
            Rectangle {
                Layout.fillWidth: true
                visible: appController.previewLoading
                implicitHeight: 54
                radius: Theme.radiusControl
                color: Qt.alpha(Theme.primary, 0.08)
                border.width: 1
                border.color: Qt.alpha(Theme.primary, 0.3)

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    spacing: 10

                    BusyIndicator {
                        running: appController.previewLoading
                        implicitWidth: 22
                        implicitHeight: 22
                    }

                    Label {
                        Layout.fillWidth: true
                        text: "正在解析磁力种子文件列表（仅拉取元数据，不下载正文）..."
                        font.pixelSize: 12
                        color: Theme.textPrimary
                        wrapMode: Text.WordWrap
                    }

                    Button {
                        implicitHeight: 26
                        leftPadding: 10
                        rightPadding: 10
                        background: Rectangle {
                            radius: 6
                            color: parent.hovered ? Theme.surfaceHover : Theme.surface
                            border.width: 1
                            border.color: Theme.border
                        }
                        contentItem: Label {
                            text: "取消"
                            font.pixelSize: 11
                            color: Theme.textPrimary
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        onClicked: appController.cancelPreview()
                    }
                }
            }

            // Preview Error Banner
            Rectangle {
                Layout.fillWidth: true
                visible: appController.previewError.length > 0
                implicitHeight: errLbl.implicitHeight + 16
                radius: Theme.radiusControl
                color: Qt.alpha(Theme.error, 0.12)
                border.width: 1
                border.color: Qt.alpha(Theme.error, 0.35)

                Label {
                    id: errLbl
                    anchors.fill: parent
                    anchors.margins: 8
                    text: appController.previewError
                    font.pixelSize: 12
                    color: Theme.error
                    wrapMode: Text.WordWrap
                }
            }

            // Parsed BT File Selection List
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8
                visible: root.hasPreviewFiles

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Label {
                        Layout.fillWidth: true
                        text: appController.previewName
                        font.pixelSize: 13
                        font.bold: true
                        color: Theme.textPrimary
                        elide: Text.ElideMiddle
                    }

                    Button {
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
                            text: "重新选择"
                            font.pixelSize: 11
                            color: Theme.textSecondary
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        onClicked: appController.clearPreview()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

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
                                if (modelData.key === "all") root.selectAll()
                                else if (modelData.key === "video") root.selectVideoOnly()
                                else root.invertSelection()
                            }
                        }
                    }

                    Item { Layout.fillWidth: true }

                    Label {
                        readonly property var st: root.selectionStats()
                        text: "已选 " + st.count + "/" + appController.previewFiles.length + " · " + appController.formatBytes(st.bytes)
                        font.pixelSize: 11
                        font.weight: Font.Medium
                        color: Theme.primary
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: Math.min(230, Math.max(80, previewFilesCol.implicitHeight + 12))
                    radius: Theme.radiusControl
                    color: Theme.inputBg
                    border.width: 1
                    border.color: Theme.border
                    clip: true

                    Flickable {
                        anchors.fill: parent
                        anchors.margins: 6
                        contentWidth: width
                        contentHeight: previewFilesCol.implicitHeight
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        ColumnLayout {
                            id: previewFilesCol
                            width: parent.width
                            spacing: 4

                            Repeater {
                                model: appController.previewFiles
                                delegate: Rectangle {
                                    required property var modelData
                                    readonly property bool itemChecked: root.isChecked(modelData.index)
                                    Layout.fillWidth: true
                                    implicitHeight: itemRow.implicitHeight + 10
                                    radius: 6
                                    color: itemChecked ? Qt.alpha(Theme.primary, 0.08) : "transparent"

                                    RowLayout {
                                        id: itemRow
                                        anchors.fill: parent
                                        anchors.margins: 5
                                        spacing: 8

                                        CheckBox {
                                            checked: parent.parent.itemChecked
                                            padding: 0
                                            implicitWidth: 18
                                            implicitHeight: 18
                                            onToggled: root.setChecked(modelData.index, checked)
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            text: String(modelData.name || "")
                                            font.pixelSize: 12
                                            color: parent.parent.itemChecked ? Theme.textPrimary : Theme.textSecondary
                                            elide: Text.ElideMiddle
                                        }

                                        Label {
                                            text: appController.formatBytes(Number(modelData.length || 0))
                                            font.pixelSize: 11
                                            color: Theme.textSecondary
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // BT Engine Selector (shown for Magnet / Torrent tasks in local mode)
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                visible: (root.hasPreviewFiles || root.isMagnetUrl)
                         && appController.activeNodeId === "local"
                         && appController.libtorrentAvailable

                Label {
                    text: "BT 下载引擎"
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: Theme.textSecondary
                }

                Item { Layout.fillWidth: true }

                Repeater {
                    model: [
                        { key: "libtorrent", label: "libtorrent (uTP 推荐)" },
                        { key: "aria2", label: "aria2" }
                    ]
                    delegate: Button {
                        required property var modelData
                        readonly property bool active: appController.btEngine === modelData.key
                        implicitHeight: 28
                        leftPadding: 10
                        rightPadding: 10

                        background: Rectangle {
                            radius: Theme.radiusControl
                            color: active ? Theme.primarySubtle : (parent.hovered ? Theme.surfaceHover : Theme.inputBg)
                            border.width: active ? 1.5 : 1
                            border.color: active ? Theme.primary : Theme.border
                        }

                        contentItem: Label {
                            text: modelData.label
                            font.pixelSize: 11
                            font.weight: active ? Font.DemiBold : Font.Normal
                            color: active ? Theme.primary : Theme.textPrimary
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }

                        onClicked: appController.setBtEngine(modelData.key)
                    }
                }
            }

            // Save directory
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                Label {
                    text: "保存目录"
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: Theme.textSecondary
                }

                TextField {
                    id: dirInput
                    Layout.fillWidth: true
                    implicitHeight: 36
                    text: appController.defaultDownloadDir
                    placeholderText: appController.defaultDownloadDir
                    placeholderTextColor: Theme.textSecondary
                    color: Theme.textPrimary
                    font.pixelSize: 13
                    leftPadding: 10
                    rightPadding: 10

                    background: Rectangle {
                        radius: Theme.radiusControl
                        color: Theme.inputBg
                        border.width: 1
                        border.color: dirInput.activeFocus ? Theme.primary : Theme.border
                    }
                }
            }

            // Split threads selector (only for HTTP/HTTPS direct downloads)
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                visible: !root.hasPreviewFiles && !root.isMagnetUrl

                Label {
                    text: "分片线程数 (split)"
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: Theme.textSecondary
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Repeater {
                        model: [8, 16, 32]
                        delegate: Button {
                            required property int modelData
                            readonly property bool active: root.selectedSplit === modelData
                            Layout.fillWidth: true
                            implicitHeight: 34

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: active ? Theme.primarySubtle : (parent.hovered ? Theme.surfaceHover : Theme.inputBg)
                                border.width: active ? 1.5 : 1
                                border.color: active ? Theme.primary : Theme.border
                            }

                            contentItem: Label {
                                text: modelData + " 线程"
                                font.pixelSize: 12
                                font.weight: active ? Font.DemiBold : Font.Normal
                                color: active ? Theme.primary : Theme.textPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            onClicked: root.selectedSplit = modelData
                        }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Theme.border
        }

        // Footer actions
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 18
            Layout.topMargin: 12
            spacing: 10

            // Optional direct download bypass for magnet links
            Button {
                visible: root.isMagnetUrl && !root.hasPreviewFiles && !appController.previewLoading
                implicitHeight: 36
                leftPadding: 12
                rightPadding: 12
                background: Rectangle {
                    radius: Theme.radiusControl
                    color: parent.hovered ? Theme.surfaceHover : "transparent"
                    border.width: 1
                    border.color: Theme.border
                }
                contentItem: Label {
                    text: "直接下载全部"
                    font.pixelSize: 12
                    color: Theme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: {
                    appController.addUri(urlInput.text.trim(), root.targetDownloadDir(), root.selectedSplit)
                    root.close()
                }
            }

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
                onClicked: root.close()
            }

            Button {
                implicitHeight: 36
                leftPadding: 16
                rightPadding: 16
                enabled: !appController.previewLoading && (
                    root.hasPreviewFiles
                    ? root.selectionStats().count > 0
                    : urlInput.text.trim().length > 0
                )

                background: Rectangle {
                    radius: Theme.radiusControl
                    color: !parent.enabled
                           ? Qt.alpha(Theme.primary, 0.4)
                           : (parent.hovered ? Theme.primaryHover : Theme.primary)
                }

                contentItem: Label {
                    text: root.hasPreviewFiles
                          ? ("下载选中文件 (" + root.selectionStats().count + ")")
                          : (root.isMagnetUrl ? "解析文件列表" : "开始下载")
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    color: Theme.textOnPrimary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                onClicked: root.handlePrimaryAction()
            }
        }
    }
}
