import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AriaFlow

Dialog {
    id: root

    modal: true
    dim: true
    padding: 0
    width: Math.min(Overlay.overlay ? Overlay.overlay.width - 28 : 520, 520)
    height: Math.min(implicitHeight, Overlay.overlay ? Overlay.overlay.height - 36 : 640)
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    function openWithCurrent() {
        globalDownField.text = String(appController.globalDownLimitKbps)
        globalUpField.text = String(appController.globalUpLimitKbps)
        scheduleCheck.checked = appController.scheduleLimitEnabled
        startTimeField.text = appController.scheduleStartTime
        endTimeField.text = appController.scheduleEndTime
        schedDownField.text = String(appController.scheduledDownLimitKbps)
        schedUpField.text = String(appController.scheduledUpLimitKbps)
        open()
    }

    function parseNonNegInt(str, fallback) {
        var n = parseInt(String(str || "").trim(), 10)
        return isNaN(n) || n < 0 ? fallback : n
    }

    function saveSettings() {
        appController.setSpeedLimitConfig(
            parseNonNegInt(globalDownField.text, 0),
            parseNonNegInt(globalUpField.text, 0),
            scheduleCheck.checked,
            startTimeField.text.trim(),
            endTimeField.text.trim(),
            parseNonNegInt(schedDownField.text, 2048),
            parseNonNegInt(schedUpField.text, 512)
        )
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
            Layout.bottomMargin: 12

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Label {
                    text: "限速与高级设置"
                    font.pixelSize: 16
                    font.bold: true
                    color: Theme.textPrimary
                }
                Label {
                    text: "全局限速、定时限速、剪贴板监听与浏览器接管"
                    font.pixelSize: 11
                    color: Theme.textSecondary
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }

            Button {
                id: closeAdvBtn
                implicitWidth: 28
                implicitHeight: 28
                padding: 0
                background: Rectangle {
                    radius: Theme.radiusControl
                    color: closeAdvBtn.hovered ? Theme.surfaceHover : "transparent"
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

        // Scrollable Body
        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: Math.min(bodyCol.implicitHeight + 32, 480)
            clip: true
            contentWidth: width
            contentHeight: bodyCol.implicitHeight + 32
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            ColumnLayout {
                id: bodyCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 16
                spacing: 12

                // 1. Global Speed Limits
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: globalLimitCol.implicitHeight + 20
                    radius: Theme.radiusControl
                    color: Theme.inputBg
                    border.width: 1
                    border.color: Theme.border

                    ColumnLayout {
                        id: globalLimitCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 10
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                Layout.fillWidth: true
                                text: "全局速度限制（KB/s，填 0 表示不限速）"
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                                color: Theme.textPrimary
                            }
                            Label {
                                text: appController.speedLimitBadge
                                font.pixelSize: 11
                                font.weight: Font.Medium
                                color: Theme.primary
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4
                                Label {
                                    text: "最大下载 (KB/s)"
                                    font.pixelSize: 11
                                    color: Theme.textSecondary
                                }
                                TextField {
                                    id: globalDownField
                                    Layout.fillWidth: true
                                    implicitHeight: 34
                                    inputMethodHints: Qt.ImhDigitsOnly
                                    color: Theme.textPrimary
                                    font.pixelSize: 12
                                    leftPadding: 10
                                    rightPadding: 10
                                    background: Rectangle {
                                        radius: Theme.radiusControl
                                        color: Theme.surface
                                        border.width: 1
                                        border.color: globalDownField.activeFocus ? Theme.primary : Theme.border
                                    }
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4
                                Label {
                                    text: "最大上传 (KB/s)"
                                    font.pixelSize: 11
                                    color: Theme.textSecondary
                                }
                                TextField {
                                    id: globalUpField
                                    Layout.fillWidth: true
                                    implicitHeight: 34
                                    inputMethodHints: Qt.ImhDigitsOnly
                                    color: Theme.textPrimary
                                    font.pixelSize: 12
                                    leftPadding: 10
                                    rightPadding: 10
                                    background: Rectangle {
                                        radius: Theme.radiusControl
                                        color: Theme.surface
                                        border.width: 1
                                        border.color: globalUpField.activeFocus ? Theme.primary : Theme.border
                                    }
                                }
                            }
                        }

                        // Quick presets
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Repeater {
                                model: [
                                    { label: "不限速", kbps: 0 },
                                    { label: "2 MB/s", kbps: 2048 },
                                    { label: "5 MB/s", kbps: 5120 },
                                    { label: "10 MB/s", kbps: 10240 }
                                ]
                                delegate: Button {
                                    id: presetBtn
                                    required property var modelData
                                    Layout.fillWidth: true
                                    implicitHeight: 26
                                    padding: 0
                                    background: Rectangle {
                                        radius: 6
                                        color: presetBtn.hovered ? Theme.surfaceHover : Theme.surface
                                        border.width: 1
                                        border.color: Theme.border
                                    }
                                    contentItem: Label {
                                        text: presetBtn.modelData.label
                                        font.pixelSize: 11
                                        color: Theme.textPrimary
                                        horizontalAlignment: Text.AlignHCenter
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                    onClicked: globalDownField.text = String(presetBtn.modelData.kbps)
                                }
                            }
                        }
                    }
                }

                // 2. Scheduled Speed Limit
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: schedCol.implicitHeight + 20
                    radius: Theme.radiusControl
                    color: Theme.inputBg
                    border.width: 1
                    border.color: scheduleCheck.checked ? Theme.primary : Theme.border

                    ColumnLayout {
                        id: schedCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 10
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            CheckBox {
                                id: scheduleCheck
                                padding: 0
                                text: "启用定时限速计划（支持跨零点时段，如 23:00-07:00）"
                                indicator: Rectangle {
                                    implicitWidth: 16
                                    implicitHeight: 16
                                    y: (scheduleCheck.height - height) / 2
                                    radius: 4
                                    color: scheduleCheck.checked ? Theme.primary : Theme.surface
                                    border.width: 1
                                    border.color: scheduleCheck.checked ? Theme.primary : Theme.border
                                    Label {
                                        anchors.centerIn: parent
                                        visible: scheduleCheck.checked
                                        text: "✓"
                                        font.pixelSize: 11
                                        font.bold: true
                                        color: Theme.textOnPrimary
                                    }
                                }
                                contentItem: Label {
                                    leftPadding: scheduleCheck.indicator.width + 8
                                    text: scheduleCheck.text
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: Theme.textPrimary
                                    verticalAlignment: Text.AlignVCenter
                                    wrapMode: Text.WordWrap
                                }
                                Layout.fillWidth: true
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            visible: scheduleCheck.checked
                            spacing: 10

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4
                                Label { text: "开始时间 (HH:MM)"; font.pixelSize: 11; color: Theme.textSecondary }
                                TextField {
                                    id: startTimeField
                                    Layout.fillWidth: true
                                    implicitHeight: 34
                                    placeholderText: "09:00"
                                    color: Theme.textPrimary
                                    font.pixelSize: 12
                                    leftPadding: 10
                                    rightPadding: 10
                                    background: Rectangle {
                                        radius: Theme.radiusControl
                                        color: Theme.surface
                                        border.width: 1
                                        border.color: startTimeField.activeFocus ? Theme.primary : Theme.border
                                    }
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4
                                Label { text: "结束时间 (HH:MM)"; font.pixelSize: 11; color: Theme.textSecondary }
                                TextField {
                                    id: endTimeField
                                    Layout.fillWidth: true
                                    implicitHeight: 34
                                    placeholderText: "23:00"
                                    color: Theme.textPrimary
                                    font.pixelSize: 12
                                    leftPadding: 10
                                    rightPadding: 10
                                    background: Rectangle {
                                        radius: Theme.radiusControl
                                        color: Theme.surface
                                        border.width: 1
                                        border.color: endTimeField.activeFocus ? Theme.primary : Theme.border
                                    }
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            visible: scheduleCheck.checked
                            spacing: 10

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4
                                Label { text: "时段下载上限 (KB/s)"; font.pixelSize: 11; color: Theme.textSecondary }
                                TextField {
                                    id: schedDownField
                                    Layout.fillWidth: true
                                    implicitHeight: 34
                                    inputMethodHints: Qt.ImhDigitsOnly
                                    color: Theme.textPrimary
                                    font.pixelSize: 12
                                    leftPadding: 10
                                    rightPadding: 10
                                    background: Rectangle {
                                        radius: Theme.radiusControl
                                        color: Theme.surface
                                        border.width: 1
                                        border.color: schedDownField.activeFocus ? Theme.primary : Theme.border
                                    }
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4
                                Label { text: "时段上传上限 (KB/s)"; font.pixelSize: 11; color: Theme.textSecondary }
                                TextField {
                                    id: schedUpField
                                    Layout.fillWidth: true
                                    implicitHeight: 34
                                    inputMethodHints: Qt.ImhDigitsOnly
                                    color: Theme.textPrimary
                                    font.pixelSize: 12
                                    leftPadding: 10
                                    rightPadding: 10
                                    background: Rectangle {
                                        radius: Theme.radiusControl
                                        color: Theme.surface
                                        border.width: 1
                                        border.color: schedUpField.activeFocus ? Theme.primary : Theme.border
                                    }
                                }
                            }
                        }
                    }
                }

                // 3. Clipboard Monitor & WebSocket Push
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: miscCol.implicitHeight + 20
                    radius: Theme.radiusControl
                    color: Theme.inputBg
                    border.width: 1
                    border.color: Theme.border

                    ColumnLayout {
                        id: miscCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 10
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label {
                                    text: "剪贴板链接自动监听"
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: Theme.textPrimary
                                }
                                Label {
                                    text: "复制磁力链或文件直链时在顶部弹出快捷新建提示"
                                    font.pixelSize: 11
                                    color: Theme.textSecondary
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }
                            Switch {
                                checked: appController.clipboardMonitorEnabled
                                onToggled: appController.clipboardMonitorEnabled = checked
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: Theme.border
                            visible: appController.isAndroid
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            visible: appController.isAndroid
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label {
                                    text: "Android 前台服务后台保活"
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: Theme.textPrimary
                                }
                                Label {
                                    text: "有活跃任务时在通知栏常驻速度显示，防止切后台被系统回收"
                                    font.pixelSize: 11
                                    color: Theme.textSecondary
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }
                            Switch {
                                checked: appController.keepAliveEnabled
                                onToggled: appController.keepAliveEnabled = checked
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: Theme.border
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Label {
                                Layout.fillWidth: true
                                text: "aria2 WebSocket 事件推送"
                                font.pixelSize: 12
                                color: Theme.textPrimary
                            }
                            Rectangle {
                                implicitWidth: wsStatusLbl.implicitWidth + 14
                                implicitHeight: 22
                                radius: Theme.radiusPill
                                color: appController.wsConnected ? Theme.successSubtle : Theme.badgeMutedBg
                                Label {
                                    id: wsStatusLbl
                                    anchors.centerIn: parent
                                    text: appController.wsConnected
                                          ? "WS 实时推送中"
                                          : (appController.wsSupported ? "HTTP 轮询" : "未启用 WS")
                                    font.pixelSize: 10
                                    font.weight: Font.DemiBold
                                    color: appController.wsConnected ? Theme.success : Theme.textSecondary
                                }
                            }
                        }
                    }
                }

                // 4. Desktop Browser Extension Bridge
                Rectangle {
                    Layout.fillWidth: true
                    visible: !appController.isMobilePlatform
                    implicitHeight: bridgeCol.implicitHeight + 20
                    radius: Theme.radiusControl
                    color: Theme.inputBg
                    border.width: 1
                    border.color: Theme.border

                    ColumnLayout {
                        id: bridgeCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 10
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Label {
                                    text: "浏览器扩展本地桥接 (Chrome / Edge / Firefox)"
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: Theme.textPrimary
                                }
                                Label {
                                    text: appController.bridgeRunning
                                          ? ("监听中：http://127.0.0.1:" + appController.bridgePort)
                                          : "已关闭本地监听"
                                    font.pixelSize: 11
                                    color: appController.bridgeRunning ? Theme.success : Theme.textSecondary
                                }
                            }
                            Switch {
                                checked: appController.bridgeEnabled
                                onToggled: appController.bridgeEnabled = checked
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            visible: appController.bridgeEnabled
                            spacing: 6

                            TextField {
                                Layout.fillWidth: true
                                implicitHeight: 32
                                readOnly: true
                                text: appController.bridgeToken
                                color: Theme.textPrimary
                                font.pixelSize: 11
                                font.family: "monospace"
                                leftPadding: 8
                                rightPadding: 8
                                background: Rectangle {
                                    radius: 6
                                    color: Theme.surface
                                    border.width: 1
                                    border.color: Theme.border
                                }
                            }

                            Button {
                                id: copyTokenBtn
                                implicitHeight: 32
                                leftPadding: 10
                                rightPadding: 10
                                background: Rectangle {
                                    radius: 6
                                    color: copyTokenBtn.hovered ? Theme.primaryHover : Theme.primary
                                }
                                contentItem: Label {
                                    text: "复制令牌"
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                    color: Theme.textOnPrimary
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: appController.copyToClipboard(appController.bridgeToken, "浏览器配对令牌")
                            }

                            Button {
                                id: regenTokenBtn
                                implicitHeight: 32
                                leftPadding: 8
                                rightPadding: 8
                                background: Rectangle {
                                    radius: 6
                                    color: regenTokenBtn.hovered ? Theme.surfaceHover : Theme.surface
                                    border.width: 1
                                    border.color: Theme.border
                                }
                                contentItem: Label {
                                    text: "重置"
                                    font.pixelSize: 11
                                    color: Theme.textPrimary
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: appController.regenerateBridgeToken()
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

        // Footer
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 16
            Layout.topMargin: 12
            spacing: 10

            Item { Layout.fillWidth: true }

            Button {
                id: cancelAdvBtn
                implicitHeight: 36
                implicitWidth: 84
                background: Rectangle {
                    radius: Theme.radiusControl
                    color: cancelAdvBtn.hovered ? Theme.surfaceHover : "transparent"
                    border.width: 1
                    border.color: Theme.border
                }
                contentItem: Label {
                    text: "关闭"
                    font.pixelSize: 13
                    color: Theme.textPrimary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: root.close()
            }

            Button {
                id: saveAdvBtn
                implicitHeight: 36
                implicitWidth: 114
                background: Rectangle {
                    radius: Theme.radiusControl
                    color: saveAdvBtn.hovered ? Theme.primaryHover : Theme.primary
                }
                contentItem: Label {
                    text: "保存限速配置"
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    color: Theme.textOnPrimary
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: root.saveSettings()
            }
        }
    }
}
