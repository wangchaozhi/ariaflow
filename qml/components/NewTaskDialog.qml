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
    width: Math.min(580, Overlay.overlay ? Overlay.overlay.width - 32 : 580)
    height: Math.min(implicitHeight, Overlay.overlay ? Overlay.overlay.height - 32 : 620)
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    property int selectedSplit: 16
    property var selectedMap: ({})
    property int selectedCount: 0
    property real selectedBytes: 0
    property var selectedIndicesCache: []

    readonly property bool isMagnetUrl: urlInput.text.trim().toLowerCase().startsWith("magnet:")
    readonly property bool hasPreviewFiles: Boolean(appController.previewFiles && appController.previewFiles.length > 0)

    function openFresh() {
        urlInput.text = ""
        dirInput.text = appController.activeNodeId === "local" ? appController.defaultDownloadDir : ""
        selectedSplit = 16
        selectedMap = ({})
        selectedCount = 0
        selectedBytes = 0
        selectedIndicesCache = []
        appController.clearPreview()
        open()
        urlInput.forceActiveFocus()
    }

    function openWithUrl(urlText) {
        openFresh()
        urlInput.text = String(urlText || "").trim()
        urlInput.cursorPosition = urlInput.text.length
    }

    function openWithTorrentUrl(fileUrl) {
        openFresh()
        appController.parseTorrentFile(fileUrl)
    }

    onClosed: {
        appController.clearPreview()
    }

    function recomputeStats() {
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
        selectedCount = count
        selectedBytes = bytes
        selectedIndicesCache = indices
    }

    function syncSelectedMap() {
        var next = {}
        var list = appController.previewFiles || []
        for (var i = 0; i < list.length; ++i) {
            next[String(list[i].index)] = true
        }
        selectedMap = next
        recomputeStats()
    }

    function isChecked(idx) {
        var key = String(idx)
        return selectedMap.hasOwnProperty(key) ? Boolean(selectedMap[key]) : true
    }

    function setChecked(idx, val) {
        var next = Object.assign({}, selectedMap)
        next[String(idx)] = Boolean(val)
        selectedMap = next
        recomputeStats()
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
            recomputeStats()
        } else {
            appController.notifyToast("该种子中未找到常见视频文件")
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
        recomputeStats()
    }

    function targetDownloadDir() {
        var trimmed = dirInput.text.trim()
        if (trimmed.length > 0) return trimmed
        return appController.activeNodeId === "local" ? appController.defaultDownloadDir : ""
    }

    function handlePrimaryAction() {
        if (hasPreviewFiles) {
            if (selectedIndicesCache.length === 0) return
            appController.submitPreviewDownload(targetDownloadDir(), selectedIndicesCache)
            close()
            return
        }
        var trimmedUrl = urlInput.text.trim()
        if (trimmedUrl.length === 0) {
            urlInput.forceActiveFocus()
            return
        }
        if (isMagnetUrl && trimmedUrl.indexOf("\n") < 0) {
            appController.startMagnetPreview(trimmedUrl)
            return
        }
        appController.addUris(trimmedUrl, targetDownloadDir(), selectedSplit)
        close()
    }

    Connections {
        target: appController
        function onPreviewChanged() {
            if (appController.previewFiles && appController.previewFiles.length > 0) {
                root.syncSelectedMap()
            } else {
                root.selectedCount = 0
                root.selectedBytes = 0
                root.selectedIndicesCache = []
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

    FolderDialog {
        id: saveDirDialog
        title: "选择保存目录"
        onAccepted: {
            var localPath = appController.urlToLocalPath(selectedFolder)
            if (localPath.length > 0) {
                dirInput.text = localPath
            }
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
                id: openTorrentBtn
                implicitHeight: 28
                leftPadding: 10
                rightPadding: 10
                background: Rectangle {
                    radius: Theme.radiusControl
                    color: openTorrentBtn.hovered ? Theme.surfaceHover : Theme.inputBg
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
                id: closeDialogBtn
                implicitWidth: 28
                implicitHeight: 28
                padding: 0
                background: Rectangle {
                    radius: Theme.radiusControl
                    color: closeDialogBtn.hovered ? Theme.surfaceHover : "transparent"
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
            Layout.preferredHeight: 1
            color: Theme.border
        }

        // Scrollable form body (fits cleanly even on 600px minimum window height)
        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: Math.min(formCol.implicitHeight + 36, 460)
            clip: true
            contentWidth: width
            contentHeight: formCol.implicitHeight + 36
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            ColumnLayout {
                id: formCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 18
                spacing: 12

                // URL input (shown when not yet parsed)
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    visible: !root.hasPreviewFiles

                    Label {
                        text: "下载链接 (HTTP / HTTPS / FTP / Magnet，支持每行一个链接批量提交)"
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        color: Theme.textSecondary
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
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
                            Keys.onTabPressed: dirInput.forceActiveFocus()
                            Keys.onReturnPressed: function(event) {
                                if (event.modifiers & Qt.ShiftModifier) {
                                    event.accepted = false
                                } else {
                                    event.accepted = true
                                    root.handlePrimaryAction()
                                }
                            }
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
                            id: cancelPreviewBtn
                            implicitHeight: 26
                            leftPadding: 10
                            rightPadding: 10
                            background: Rectangle {
                                radius: 6
                                color: cancelPreviewBtn.hovered ? Theme.surfaceHover : Theme.surface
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
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 8
                        text: appController.previewError
                        font.pixelSize: 12
                        color: Theme.error
                        wrapMode: Text.WordWrap
                    }
                }

                // Parsed BT File Selection List (Virtualized ListView)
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
                            id: resetPreviewBtn
                            implicitHeight: 24
                            leftPadding: 8
                            rightPadding: 8
                            background: Rectangle {
                                radius: 6
                                color: resetPreviewBtn.hovered ? Theme.surfaceHover : Theme.inputBg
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
                                id: previewQuickBtn
                                required property var modelData
                                implicitHeight: 24
                                leftPadding: 8
                                rightPadding: 8
                                background: Rectangle {
                                    radius: 6
                                    color: previewQuickBtn.hovered ? Theme.surfaceHover : Theme.inputBg
                                    border.width: 1
                                    border.color: Theme.border
                                }
                                contentItem: Label {
                                    text: previewQuickBtn.modelData.label
                                    font.pixelSize: 11
                                    color: Theme.textPrimary
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: {
                                    if (previewQuickBtn.modelData.key === "all") root.selectAll()
                                    else if (previewQuickBtn.modelData.key === "video") root.selectVideoOnly()
                                    else root.invertSelection()
                                }
                            }
                        }

                        Item { Layout.fillWidth: true }

                        Label {
                            text: "已选 " + root.selectedCount + "/" + appController.previewFiles.length
                                  + " · " + appController.formatBytes(root.selectedBytes)
                            font.pixelSize: 11
                            font.weight: Font.Medium
                            color: Theme.primary
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(220, Math.max(76, appController.previewFiles.length * 34 + 12))
                        radius: Theme.radiusControl
                        color: Theme.inputBg
                        border.width: 1
                        border.color: Theme.border
                        clip: true

                        ListView {
                            id: previewListView
                            anchors.fill: parent
                            anchors.margins: 6
                            spacing: 4
                            clip: true
                            reuseItems: true
                            boundsBehavior: Flickable.StopAtBounds
                            model: appController.previewFiles
                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                            delegate: Rectangle {
                                id: previewRow
                                required property var modelData
                                readonly property bool itemChecked: root.isChecked(modelData.index)
                                width: previewListView.width - 6
                                height: 30
                                radius: 6
                                color: itemChecked ? Qt.alpha(Theme.primary, 0.08) : "transparent"

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 6
                                    anchors.rightMargin: 6
                                    spacing: 8

                                    CheckBox {
                                        id: previewCheck
                                        checked: previewRow.itemChecked
                                        padding: 0
                                        implicitWidth: 18
                                        implicitHeight: 18
                                        indicator: Rectangle {
                                            implicitWidth: 16
                                            implicitHeight: 16
                                            anchors.centerIn: parent
                                            radius: 4
                                            color: previewCheck.checked ? Theme.primary : Theme.surface
                                            border.width: 1
                                            border.color: previewCheck.checked ? Theme.primary : Theme.border
                                            Label {
                                                anchors.centerIn: parent
                                                visible: previewCheck.checked
                                                text: "✓"
                                                font.pixelSize: 11
                                                font.bold: true
                                                color: Theme.textOnPrimary
                                            }
                                        }
                                        onToggled: root.setChecked(previewRow.modelData.index, previewCheck.checked)
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: String(previewRow.modelData.name || "")
                                        font.pixelSize: 12
                                        color: previewRow.itemChecked ? Theme.textPrimary : Theme.textSecondary
                                        elide: Text.ElideMiddle
                                    }

                                    Label {
                                        text: appController.formatBytes(Number(previewRow.modelData.length || 0))
                                        font.pixelSize: 11
                                        color: Theme.textSecondary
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
                            id: btEngineBtn
                            required property var modelData
                            readonly property bool active: appController.btEngine === modelData.key
                            implicitHeight: 28
                            leftPadding: 10
                            rightPadding: 10

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: btEngineBtn.active
                                       ? Theme.primarySubtle
                                       : (btEngineBtn.hovered ? Theme.surfaceHover : Theme.inputBg)
                                border.width: btEngineBtn.active ? 1.5 : 1
                                border.color: btEngineBtn.active ? Theme.primary : Theme.border
                            }

                            contentItem: Label {
                                text: btEngineBtn.modelData.label
                                font.pixelSize: 11
                                font.weight: btEngineBtn.active ? Font.DemiBold : Font.Normal
                                color: btEngineBtn.active ? Theme.primary : Theme.textPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            onClicked: appController.setBtEngine(btEngineBtn.modelData.key)
                        }
                    }
                }

                // Save directory + Folder Picker
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Label {
                        text: appController.activeNodeId === "local" ? "保存目录" : "远程节点保存目录（留空使用远程默认目录）"
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        color: Theme.textSecondary
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        TextField {
                            id: dirInput
                            Layout.fillWidth: true
                            implicitHeight: 36
                            text: appController.defaultDownloadDir
                            placeholderText: appController.activeNodeId === "local"
                                             ? appController.defaultDownloadDir
                                             : "留空则使用远程节点默认下载目录"
                            placeholderTextColor: Theme.textSecondary
                            color: Theme.textPrimary
                            font.pixelSize: 13
                            leftPadding: 10
                            rightPadding: 10
                            onAccepted: root.handlePrimaryAction()

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: Theme.inputBg
                                border.width: 1
                                border.color: dirInput.activeFocus ? Theme.primary : Theme.border
                            }
                        }

                        Button {
                            id: browseDirBtn
                            visible: appController.activeNodeId === "local" && !appController.isIos
                            implicitHeight: 36
                            leftPadding: 12
                            rightPadding: 12

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: browseDirBtn.hovered ? Theme.surfaceHover : Theme.inputBg
                                border.width: 1
                                border.color: Theme.border
                            }

                            contentItem: Label {
                                text: "浏览..."
                                font.pixelSize: 12
                                color: Theme.textPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }

                            onClicked: saveDirDialog.open()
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
                                id: splitBtn
                                required property int modelData
                                readonly property bool active: root.selectedSplit === modelData
                                Layout.fillWidth: true
                                implicitHeight: 34

                                background: Rectangle {
                                    radius: Theme.radiusControl
                                    color: splitBtn.active
                                           ? Theme.primarySubtle
                                           : (splitBtn.hovered ? Theme.surfaceHover : Theme.inputBg)
                                    border.width: splitBtn.active ? 1.5 : 1
                                    border.color: splitBtn.active ? Theme.primary : Theme.border
                                }

                                contentItem: Label {
                                    text: splitBtn.modelData + " 线程"
                                    font.pixelSize: 12
                                    font.weight: splitBtn.active ? Font.DemiBold : Font.Normal
                                    color: splitBtn.active ? Theme.primary : Theme.textPrimary
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }

                                onClicked: root.selectedSplit = splitBtn.modelData
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Theme.border
        }

        // Footer actions
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 18
            Layout.topMargin: 12
            spacing: 10

            Button {
                id: directMagnetBtn
                visible: root.isMagnetUrl && !root.hasPreviewFiles && !appController.previewLoading
                implicitHeight: 36
                leftPadding: 12
                rightPadding: 12
                background: Rectangle {
                    radius: Theme.radiusControl
                    color: directMagnetBtn.hovered ? Theme.surfaceHover : "transparent"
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
                id: cancelTaskBtn
                implicitHeight: 36
                implicitWidth: 84
                background: Rectangle {
                    radius: Theme.radiusControl
                    color: cancelTaskBtn.hovered ? Theme.surfaceHover : "transparent"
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
                id: submitTaskBtn
                implicitHeight: 36
                leftPadding: 16
                rightPadding: 16
                enabled: !appController.previewLoading && (
                    root.hasPreviewFiles
                    ? root.selectedCount > 0
                    : urlInput.text.trim().length > 0
                )

                background: Rectangle {
                    radius: Theme.radiusControl
                    color: !submitTaskBtn.enabled
                           ? Qt.alpha(Theme.primary, 0.4)
                           : (submitTaskBtn.hovered ? Theme.primaryHover : Theme.primary)
                }

                contentItem: Label {
                    text: root.hasPreviewFiles
                          ? ("下载选中文件 (" + root.selectedCount + ")")
                          : (root.isMagnetUrl && urlInput.text.trim().indexOf("\n") < 0 ? "解析文件列表" : "开始下载")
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
