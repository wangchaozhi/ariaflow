import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AriaFlow

Dialog {
    id: root

    modal: true
    dim: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(520, parent ? parent.width - 32 : 520)
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    property int selectedSplit: 16

    function openFresh() {
        urlInput.text = ""
        dirInput.text = appController.defaultDownloadDir
        selectedSplit = 16
        open()
        urlInput.forceActiveFocus()
    }

    function submitTask() {
        var trimmedUrl = urlInput.text.trim()
        if (trimmedUrl.length === 0) {
            urlInput.forceActiveFocus()
            return
        }
        var targetDir = dirInput.text.trim().length > 0
                ? dirInput.text.trim()
                : appController.defaultDownloadDir
        appController.addUri(trimmedUrl, targetDir, selectedSplit)
        close()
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
                text: "新建下载任务"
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
            spacing: 14

            // URL input
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                Label {
                    text: "下载链接 (HTTP / HTTPS / Magnet)"
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    color: Theme.textSecondary
                }

                ScrollView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 84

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
                        Keys.onReturnPressed: function(event) {
                            if (event.modifiers & Qt.ControlModifier || event.modifiers & Qt.MetaModifier) {
                                root.submitTask()
                                event.accepted = true
                            }
                        }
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
                    implicitHeight: 38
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

            // Split threads selector
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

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
                            implicitHeight: 36

                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: active
                                       ? Theme.primarySubtle
                                       : (parent.hovered ? Theme.surfaceHover : Theme.inputBg)
                                border.width: active ? 1.5 : 1
                                border.color: active ? Theme.primary : Theme.border
                            }

                            contentItem: Label {
                                text: modelData + " 线程"
                                font.pixelSize: 13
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

            Item { Layout.fillWidth: true }

            Button {
                implicitHeight: 36
                implicitWidth: 88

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
                implicitWidth: 112
                enabled: urlInput.text.trim().length > 0

                background: Rectangle {
                    radius: Theme.radiusControl
                    color: !parent.enabled
                           ? Qt.alpha(Theme.primary, 0.4)
                           : (parent.hovered ? Theme.primaryHover : Theme.primary)
                }

                contentItem: Label {
                    text: "开始下载"
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    color: Theme.textOnPrimary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                onClicked: root.submitTask()
            }
        }
    }
}
