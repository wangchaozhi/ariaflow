import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AriaFlow

Rectangle {
    id: root

    property string gid: ""
    property string taskName: ""
    property string protocol: "HTTP"
    property string status: "waiting"
    property real totalLength: 0
    property real completedLength: 0
    property real downloadSpeed: 0
    property real uploadSpeed: 0
    property int connections: 0
    property real progress: 0
    property string taskDir: ""
    property string primaryFilePath: ""
    property string errorMessage: ""
    property bool isSelected: false

    signal selected(string gid)
    signal removeRequested(string gid, string taskName, string status)

    clip: true
    implicitHeight: contentColumn.implicitHeight + 28
    radius: Theme.radiusCard
    color: isSelected
           ? Theme.surfaceActive
           : (cardHover.hovered ? Theme.surfaceHover : Theme.surface)
    border.width: isSelected ? 1.5 : 1
    border.color: isSelected ? Theme.primary : Theme.border

    Behavior on color { ColorAnimation { duration: 120 } }
    Behavior on border.color { ColorAnimation { duration: 120 } }

    HoverHandler {
        id: cardHover
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: root.selected(root.gid)
    }

    ColumnLayout {
        id: contentColumn
        anchors.fill: parent
        anchors.margins: 14
        spacing: 10

        // Top row: protocol badge + task name + action buttons
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            // Protocol badge
            Rectangle {
                implicitWidth: protocolText.implicitWidth + 14
                implicitHeight: 22
                radius: 6
                color: Qt.alpha(Theme.protocolColor(root.protocol), Theme.darkMode ? 0.22 : 0.12)
                border.width: 1
                border.color: Qt.alpha(Theme.protocolColor(root.protocol), 0.35)

                Label {
                    id: protocolText
                    anchors.centerIn: parent
                    text: root.protocol || "HTTP"
                    font.pixelSize: 11
                    font.bold: true
                    color: Theme.protocolColor(root.protocol)
                }
            }

            // Task name
            Label {
                Layout.fillWidth: true
                Layout.minimumWidth: 40
                text: root.taskName || "未命名任务"
                font.pixelSize: 14
                font.weight: Font.DemiBold
                color: Theme.textPrimary
                elide: Text.ElideMiddle
                maximumLineCount: 1
            }

            // Status pill
            Rectangle {
                implicitWidth: statusLabelText.implicitWidth + 14
                implicitHeight: 22
                radius: Theme.radiusPill
                color: Qt.alpha(Theme.statusColor(root.status), Theme.darkMode ? 0.2 : 0.12)

                Label {
                    id: statusLabelText
                    anchors.centerIn: parent
                    text: Theme.statusLabel(root.status)
                    font.pixelSize: 11
                    font.weight: Font.Medium
                    color: Theme.statusColor(root.status)
                }
            }

            // Open folder button (local node tasks with a directory)
            Button {
                id: openFolderBtn
                visible: appController.activeNodeId === "local"
                         && root.status === "complete"
                         && (root.taskDir.length > 0 || root.primaryFilePath.length > 0)
                implicitWidth: 30
                implicitHeight: 30
                padding: 0
                ToolTip.visible: hovered
                ToolTip.delay: 400
                ToolTip.text: Theme.revealLabel()

                background: Rectangle {
                    radius: Theme.radiusControl
                    color: openFolderBtn.down
                           ? Qt.alpha(Theme.success, 0.22)
                           : (openFolderBtn.hovered ? Qt.alpha(Theme.success, 0.14) : "transparent")
                    border.width: 1
                    border.color: openFolderBtn.hovered ? Qt.alpha(Theme.success, 0.45) : Theme.border
                }

                contentItem: Label {
                    text: "↗"
                    font.pixelSize: 14
                    font.bold: true
                    color: Theme.success
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                onClicked: appController.openTaskLocation(root.taskDir, root.primaryFilePath)
            }

            // Pause / Resume / Retry toggle button
            Button {
                id: toggleBtn
                visible: root.status !== "complete" && root.status !== "removed"
                implicitWidth: 30
                implicitHeight: 30
                padding: 0
                ToolTip.visible: hovered
                ToolTip.delay: 400
                ToolTip.text: root.status === "error"
                              ? "重试下载"
                              : ((root.status === "active" || root.status === "waiting") ? "暂停任务" : "继续下载")

                background: Rectangle {
                    radius: Theme.radiusControl
                    color: toggleBtn.down
                           ? Qt.alpha(Theme.primary, 0.22)
                           : (toggleBtn.hovered ? Qt.alpha(Theme.primary, 0.12) : "transparent")
                    border.width: 1
                    border.color: toggleBtn.hovered ? Qt.alpha(Theme.primary, 0.35) : Theme.border
                }

                contentItem: Label {
                    text: root.status === "error"
                          ? "↻"
                          : ((root.status === "active" || root.status === "waiting") ? "⏸" : "▶")
                    font.pixelSize: 12
                    color: root.status === "error" ? Theme.warning : Theme.textPrimary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                onClicked: appController.toggleTask(root.gid, root.status)
            }

            // Remove button
            Button {
                id: removeBtn
                implicitWidth: 30
                implicitHeight: 30
                padding: 0
                ToolTip.visible: hovered
                ToolTip.delay: 400
                ToolTip.text: "移除任务"

                background: Rectangle {
                    radius: Theme.radiusControl
                    color: removeBtn.down
                           ? Qt.alpha(Theme.error, 0.22)
                           : (removeBtn.hovered ? Qt.alpha(Theme.error, 0.12) : "transparent")
                    border.width: 1
                    border.color: removeBtn.hovered ? Qt.alpha(Theme.error, 0.4) : Theme.border
                }

                contentItem: Label {
                    text: "✕"
                    font.pixelSize: 12
                    color: removeBtn.hovered ? Theme.error : Theme.textSecondary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                onClicked: root.removeRequested(root.gid, root.taskName, root.status)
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
                width: Math.max(0, Math.min(parent.width, parent.width * root.progress))
                height: parent.height
                radius: 3
                color: Theme.statusColor(root.status)
            }
        }

        // Inline error preview on errored tasks
        Label {
            Layout.fillWidth: true
            visible: root.status === "error" && root.errorMessage.length > 0
            text: root.errorMessage
            font.pixelSize: 11
            color: Theme.error
            elide: Text.ElideRight
            maximumLineCount: 1
        }

        // Bottom metrics row
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Label {
                text: appController.formatBytes(root.completedLength) + " / " + appController.formatBytes(root.totalLength)
                font.pixelSize: 12
                color: Theme.textSecondary
                elide: Text.ElideRight
                Layout.maximumWidth: root.width * 0.52
            }

            Label {
                text: Theme.formatPercent(root.progress, root.status)
                font.pixelSize: 12
                font.weight: Font.Medium
                color: Theme.statusColor(root.status)
            }

            Item { Layout.fillWidth: true }

            Label {
                visible: root.status === "active" && root.connections > 0 && root.width >= 380
                text: root.connections + " 连接"
                font.pixelSize: 12
                color: Theme.textSecondary
            }

            Label {
                visible: root.status === "active"
                text: "↓ " + appController.formatSpeed(root.downloadSpeed)
                font.pixelSize: 12
                font.weight: Font.DemiBold
                color: Theme.primary
            }

            Label {
                visible: root.status === "active" && root.uploadSpeed > 0 && root.width >= 440
                text: "↑ " + appController.formatSpeed(root.uploadSpeed)
                font.pixelSize: 12
                color: Theme.success
            }
        }
    }
}
