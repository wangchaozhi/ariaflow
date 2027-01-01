import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AriaFlow

Dialog {
    id: root

    modal: true
    dim: true
    padding: 0
    width: Math.min(Overlay.overlay ? Overlay.overlay.width - 32 : 460, 460)
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    property string selectedMode: appController.proxyMode
    property string validationError: ""

    function openWithCurrent() {
        selectedMode = appController.proxyMode
        manualProxyField.text = appController.manualProxyUrl
        validationError = ""
        appController.detectSystemProxyPreview()
        open()
    }

    function submitProxy() {
        if (selectedMode === "manual") {
            var err = appController.validateManualProxy(manualProxyField.text)
            if (err.length > 0) {
                validationError = err
                manualProxyField.forceActiveFocus()
                return
            }
        }
        validationError = ""
        appController.setProxyConfig(root.selectedMode, manualProxyField.text)
        root.close()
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
            Layout.bottomMargin: 10

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Label {
                    text: "下载代理设置"
                    font.pixelSize: 15
                    font.bold: true
                    color: Theme.textPrimary
                }
                Label {
                    text: "实时热更新 aria2 与 libtorrent 代理配置，无需重启引擎（仅作用于本机节点）"
                    font.pixelSize: 11
                    color: Theme.textSecondary
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }

            Button {
                id: closeProxyBtn
                implicitWidth: 28
                implicitHeight: 28
                padding: 0
                background: Rectangle {
                    radius: Theme.radiusControl
                    color: closeProxyBtn.hovered ? Theme.surfaceHover : "transparent"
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

        // Body
        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: 18
            spacing: 10

            // Option 1: Follow System Proxy
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: sysCol.implicitHeight + 20
                radius: Theme.radiusControl
                color: root.selectedMode === "system" ? Qt.alpha(Theme.primary, 0.10) : Theme.inputBg
                border.width: 1
                border.color: root.selectedMode === "system" ? Theme.primary : Theme.border

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.selectedMode = "system"
                        root.validationError = ""
                    }
                }

                ColumnLayout {
                    id: sysCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 10
                    spacing: 4

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: "自动跟随系统代理（推荐）"
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                            color: Theme.textPrimary
                            Layout.fillWidth: true
                        }
                        Button {
                            id: redetectBtn
                            implicitHeight: 24
                            leftPadding: 8
                            rightPadding: 8
                            background: Rectangle {
                                radius: 6
                                color: redetectBtn.hovered ? Theme.surfaceHover : Theme.surface
                                border.width: 1
                                border.color: Theme.border
                            }
                            contentItem: Label {
                                text: "重新检测"
                                font.pixelSize: 11
                                color: Theme.textPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            onClicked: appController.detectSystemProxyPreview()
                        }
                    }

                    Label {
                        text: appController.systemProxyPreview
                        font.pixelSize: 11
                        color: Theme.textSecondary
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }

            // Option 2: Manual Proxy
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: manCol.implicitHeight + 20
                radius: Theme.radiusControl
                color: root.selectedMode === "manual" ? Qt.alpha(Theme.primary, 0.10) : Theme.inputBg
                border.width: 1
                border.color: root.selectedMode === "manual" ? Theme.primary : Theme.border

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.selectedMode = "manual"
                }

                ColumnLayout {
                    id: manCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 10
                    spacing: 8

                    Label {
                        text: "手动指定代理地址"
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: Theme.textPrimary
                    }

                    TextField {
                        id: manualProxyField
                        Layout.fillWidth: true
                        implicitHeight: 34
                        placeholderText: "例如 http://127.0.0.1:7890 或 socks5://127.0.0.1:7891"
                        placeholderTextColor: Theme.textSecondary
                        color: Theme.textPrimary
                        font.pixelSize: 12
                        leftPadding: 10
                        rightPadding: 10
                        onActiveFocusChanged: if (activeFocus) root.selectedMode = "manual"
                        onTextChanged: root.validationError = ""
                        onAccepted: root.submitProxy()

                        background: Rectangle {
                            radius: Theme.radiusControl
                            color: Theme.surface
                            border.width: 1
                            border.color: root.validationError.length > 0
                                          ? Theme.error
                                          : (manualProxyField.activeFocus ? Theme.primary : Theme.border)
                        }
                    }

                    Label {
                        visible: root.validationError.length > 0
                        text: root.validationError
                        font.pixelSize: 11
                        color: Theme.error
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }

                    Label {
                        text: "提示：HTTP/混合端口同时支持 aria2 与 libtorrent；SOCKS5 代理仅作用于 libtorrent。"
                        font.pixelSize: 11
                        color: Theme.textSecondary
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }

            // Option 3: Direct (Disabled)
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: dirCol.implicitHeight + 20
                radius: Theme.radiusControl
                color: root.selectedMode === "none" ? Qt.alpha(Theme.primary, 0.10) : Theme.inputBg
                border.width: 1
                border.color: root.selectedMode === "none" ? Theme.primary : Theme.border

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.selectedMode = "none"
                        root.validationError = ""
                    }
                }

                ColumnLayout {
                    id: dirCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 10
                    spacing: 2

                    Label {
                        text: "直连（关闭代理）"
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        color: Theme.textPrimary
                    }
                    Label {
                        text: "忽略系统代理设置，所有任务直接连接目标服务器"
                        font.pixelSize: 11
                        color: Theme.textSecondary
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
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
                id: cancelProxyBtn
                implicitHeight: 36
                implicitWidth: 84
                background: Rectangle {
                    radius: Theme.radiusControl
                    color: cancelProxyBtn.hovered ? Theme.surfaceHover : "transparent"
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
                id: saveProxyBtn
                implicitHeight: 36
                implicitWidth: 104
                background: Rectangle {
                    radius: Theme.radiusControl
                    color: saveProxyBtn.hovered ? Theme.primaryHover : Theme.primary
                }
                contentItem: Label {
                    text: "保存并生效"
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    color: Theme.textOnPrimary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: root.submitProxy()
            }
        }
    }
}
