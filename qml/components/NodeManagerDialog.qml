import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AriaFlow

Dialog {
    id: root

    modal: true
    dim: true
    padding: 0
    width: Math.min(Overlay.overlay ? Overlay.overlay.width - 28 : 500, 500)
    height: Math.min(implicitHeight, Overlay.overlay ? Overlay.overlay.height - 36 : 620)
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    property string editingId: ""

    function openWithCurrent() {
        editingId = ""
        nodeNameInput.text = ""
        nodeUrlInput.text = appController.remoteRpcUrl
        nodeSecretInput.text = ""
        open()
    }

    function editNode(item) {
        editingId = String(item.id || "")
        nodeNameInput.text = String(item.name || "")
        nodeUrlInput.text = String(item.url || "")
        nodeSecretInput.text = String(item.secret || "")
        nodeNameInput.forceActiveFocus()
    }

    function saveAndOptionallyConnect(shouldConnect) {
        var url = nodeUrlInput.text.trim()
        if (url.length === 0) return
        var savedId = appController.saveRemoteNode(
            editingId,
            nodeNameInput.text.trim(),
            url,
            nodeSecretInput.text.trim()
        )
        if (savedId && savedId.length > 0) {
            editingId = ""
            nodeNameInput.text = ""
            nodeSecretInput.text = ""
            if (shouldConnect) {
                appController.switchToNodeById(savedId)
                root.close()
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

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Label {
                    text: "多节点 RPC 管理"
                    font.pixelSize: 16
                    font.bold: true
                    color: Theme.textPrimary
                }
                Label {
                    text: "在本机引擎与多台远程 NAS / Docker aria2 节点之间一键切换"
                    font.pixelSize: 11
                    color: Theme.textSecondary
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }

            Button {
                id: closeNodeBtn
                implicitWidth: 28
                implicitHeight: 28
                padding: 0
                background: Rectangle {
                    radius: Theme.radiusControl
                    color: closeNodeBtn.hovered ? Theme.surfaceHover : "transparent"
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

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: Math.min(nodeBodyCol.implicitHeight + 32, 460)
            clip: true
            contentWidth: width
            contentHeight: nodeBodyCol.implicitHeight + 32
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            ColumnLayout {
                id: nodeBodyCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 16
                spacing: 10

                // Local node card
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 54
                    radius: Theme.radiusControl
                    color: appController.activeNodeId === "local" ? Theme.primarySubtle : Theme.inputBg
                    border.width: 1
                    border.color: appController.activeNodeId === "local" ? Theme.primary : Theme.border

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 8

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Label {
                                text: "本机节点"
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                color: Theme.textPrimary
                            }
                            Label {
                                text: appController.localNodeDescription
                                font.pixelSize: 11
                                color: Theme.textSecondary
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        Button {
                            id: localUseBtn
                            implicitHeight: 30
                            leftPadding: 10
                            rightPadding: 10
                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: appController.activeNodeId === "local"
                                       ? Theme.primary
                                       : (localUseBtn.hovered ? Theme.surfaceHover : Theme.surface)
                                border.width: 1
                                border.color: appController.activeNodeId === "local" ? Theme.primary : Theme.border
                            }
                            contentItem: Label {
                                text: appController.activeNodeId === "local" ? "当前使用" : "切换"
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                color: appController.activeNodeId === "local" ? Theme.textOnPrimary : Theme.textPrimary
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            onClicked: {
                                appController.switchToLocalNode()
                                root.close()
                            }
                        }
                    }
                }

                // Saved Remote Nodes
                Label {
                    visible: appController.remoteNodes.length > 0
                    text: "已保存的远程节点 (" + appController.remoteNodes.length + ")"
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    color: Theme.textSecondary
                    Layout.topMargin: 2
                }

                Repeater {
                    model: appController.remoteNodes
                    delegate: Rectangle {
                        id: nodeRow
                        required property var modelData
                        readonly property bool isActive: appController.activeNodeId === String(modelData.id)
                        Layout.fillWidth: true
                        implicitHeight: 58
                        radius: Theme.radiusControl
                        color: isActive ? Theme.primarySubtle : Theme.inputBg
                        border.width: 1
                        border.color: isActive ? Theme.primary : Theme.border

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 10
                            spacing: 6

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    Label {
                                        text: String(nodeRow.modelData.name || "远程节点")
                                        font.pixelSize: 13
                                        font.weight: Font.DemiBold
                                        color: Theme.textPrimary
                                        elide: Text.ElideRight
                                    }
                                    Label {
                                        visible: Boolean(nodeRow.modelData.hasSecret)
                                        text: "🔑"
                                        font.pixelSize: 11
                                    }
                                }
                                Label {
                                    text: String(nodeRow.modelData.url || "")
                                    font.pixelSize: 11
                                    color: Theme.textSecondary
                                    elide: Text.ElideMiddle
                                    Layout.fillWidth: true
                                }
                            }

                            Button {
                                id: editProfileBtn
                                implicitHeight: 28
                                leftPadding: 8
                                rightPadding: 8
                                background: Rectangle {
                                    radius: 6
                                    color: editProfileBtn.hovered ? Theme.surfaceHover : Theme.surface
                                    border.width: 1
                                    border.color: Theme.border
                                }
                                contentItem: Label {
                                    text: "编辑"
                                    font.pixelSize: 11
                                    color: Theme.textSecondary
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: root.editNode(nodeRow.modelData)
                            }

                            Button {
                                id: delProfileBtn
                                implicitHeight: 28
                                leftPadding: 8
                                rightPadding: 8
                                background: Rectangle {
                                    radius: 6
                                    color: delProfileBtn.hovered ? Theme.errorSubtle : Theme.surface
                                    border.width: 1
                                    border.color: Theme.border
                                }
                                contentItem: Label {
                                    text: "删"
                                    font.pixelSize: 11
                                    color: Theme.error
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: appController.deleteRemoteNode(String(nodeRow.modelData.id))
                            }

                            Button {
                                id: connectProfileBtn
                                implicitHeight: 28
                                leftPadding: 10
                                rightPadding: 10
                                background: Rectangle {
                                    radius: 6
                                    color: nodeRow.isActive
                                           ? Theme.primary
                                           : (connectProfileBtn.hovered ? Theme.primaryHover : Theme.primary)
                                }
                                contentItem: Label {
                                    text: nodeRow.isActive ? "已连接" : "切换"
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                    color: Theme.textOnPrimary
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: {
                                    appController.switchToNodeById(String(nodeRow.modelData.id))
                                    root.close()
                                }
                            }
                        }
                    }
                }

                // Add / Edit Form
                Rectangle {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    implicitHeight: addFormCol.implicitHeight + 20
                    radius: Theme.radiusControl
                    color: Theme.inputBg
                    border.width: 1
                    border.color: Theme.border

                    ColumnLayout {
                        id: addFormCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 12
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                Layout.fillWidth: true
                                text: root.editingId.length > 0 ? "编辑远程节点" : "添加新远程 NAS / aria2 节点"
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                                color: Theme.textPrimary
                            }
                            Button {
                                visible: root.editingId.length > 0
                                implicitHeight: 22
                                leftPadding: 8
                                rightPadding: 8
                                background: Rectangle { radius: 6; color: Theme.surface; border.width: 1; border.color: Theme.border }
                                contentItem: Label {
                                    text: "取消编辑"
                                    font.pixelSize: 10
                                    color: Theme.textSecondary
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: {
                                    root.editingId = ""
                                    nodeNameInput.text = ""
                                    nodeUrlInput.text = ""
                                    nodeSecretInput.text = ""
                                }
                            }
                        }

                        TextField {
                            id: nodeNameInput
                            Layout.fillWidth: true
                            implicitHeight: 36
                            placeholderText: "节点名称（例如：家庭 NAS / 办公室服务器）"
                            placeholderTextColor: Theme.textSecondary
                            color: Theme.textPrimary
                            font.pixelSize: 12
                            leftPadding: 10
                            rightPadding: 10
                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: Theme.surface
                                border.width: 1
                                border.color: nodeNameInput.activeFocus ? Theme.primary : Theme.border
                            }
                        }

                        TextField {
                            id: nodeUrlInput
                            Layout.fillWidth: true
                            implicitHeight: 36
                            placeholderText: "http://192.168.1.100:6800/jsonrpc"
                            placeholderTextColor: Theme.textSecondary
                            color: Theme.textPrimary
                            font.pixelSize: 12
                            leftPadding: 10
                            rightPadding: 10
                            onAccepted: root.saveAndOptionallyConnect(true)
                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: Theme.surface
                                border.width: 1
                                border.color: nodeUrlInput.activeFocus ? Theme.primary : Theme.border
                            }
                        }

                        TextField {
                            id: nodeSecretInput
                            Layout.fillWidth: true
                            implicitHeight: 36
                            echoMode: TextInput.Password
                            placeholderText: "RPC Secret Token（未设置密钥可留空）"
                            placeholderTextColor: Theme.textSecondary
                            color: Theme.textPrimary
                            font.pixelSize: 12
                            leftPadding: 10
                            rightPadding: 10
                            onAccepted: root.saveAndOptionallyConnect(true)
                            background: Rectangle {
                                radius: Theme.radiusControl
                                color: Theme.surface
                                border.width: 1
                                border.color: nodeSecretInput.activeFocus ? Theme.primary : Theme.border
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Item { Layout.fillWidth: true }

                            Button {
                                id: saveOnlyBtn
                                implicitHeight: 34
                                leftPadding: 12
                                rightPadding: 12
                                enabled: nodeUrlInput.text.trim().length > 0
                                background: Rectangle {
                                    radius: Theme.radiusControl
                                    color: saveOnlyBtn.hovered ? Theme.surfaceHover : Theme.surface
                                    border.width: 1
                                    border.color: Theme.border
                                }
                                contentItem: Label {
                                    text: "仅保存"
                                    font.pixelSize: 12
                                    color: Theme.textPrimary
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: root.saveAndOptionallyConnect(false)
                            }

                            Button {
                                id: saveConnectBtn
                                implicitHeight: 34
                                leftPadding: 14
                                rightPadding: 14
                                enabled: nodeUrlInput.text.trim().length > 0
                                background: Rectangle {
                                    radius: Theme.radiusControl
                                    color: !saveConnectBtn.enabled
                                           ? Qt.alpha(Theme.primary, 0.4)
                                           : (saveConnectBtn.hovered ? Theme.primaryHover : Theme.primary)
                                }
                                contentItem: Label {
                                    text: "保存并连接"
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: Theme.textOnPrimary
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: root.saveAndOptionallyConnect(true)
                            }
                        }
                    }
                }
            }
        }
    }
}
