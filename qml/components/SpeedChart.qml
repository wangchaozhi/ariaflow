import QtQuick
import QtQuick.Controls
import AriaFlow

Item {
    id: root

    property var downHistory: []
    property var upHistory: []
    property real peakSpeed: 0
    property bool showPeakLabel: true

    implicitWidth: 180
    implicitHeight: 56

    onDownHistoryChanged: chartCanvas.requestPaint()
    onUpHistoryChanged: chartCanvas.requestPaint()
    onPeakSpeedChanged: chartCanvas.requestPaint()

    Connections {
        target: Theme
        function onDarkModeChanged() {
            chartCanvas.requestPaint()
        }
    }

    Canvas {
        id: chartCanvas
        anchors.fill: parent
        antialiasing: true

        onPaint: {
            var ctx = getContext("2d")
            var w = width
            var h = height
            ctx.clearRect(0, 0, w, h)
            if (w <= 4 || h <= 4) return

            var down = root.downHistory || []
            var up = root.upHistory || []
            var n = Math.max(down.length, up.length)
            if (n < 2) return

            var maxVal = Math.max(Number(root.peakSpeed || 0), 1024 * 64)
            var padTop = 6
            var padBottom = 3
            var plotH = Math.max(4, h - padTop - padBottom)

            // Subtle horizontal grid lines
            ctx.strokeStyle = Qt.alpha(Theme.border, 0.7)
            ctx.lineWidth = 1
            ctx.beginPath()
            ctx.moveTo(0, padTop + plotH * 0.5)
            ctx.lineTo(w, padTop + plotH * 0.5)
            ctx.moveTo(0, h - padBottom)
            ctx.lineTo(w, h - padBottom)
            ctx.stroke()

            function yFor(val) {
                var ratio = Math.max(0, Math.min(1, Number(val || 0) / maxVal))
                return padTop + plotH * (1.0 - ratio)
            }

            function drawSeries(series, strokeColor, fillAlpha) {
                if (!series || series.length < 2) return
                var stepX = w / (series.length - 1)

                if (fillAlpha > 0) {
                    var grad = ctx.createLinearGradient(0, padTop, 0, h - padBottom)
                    grad.addColorStop(0, Qt.alpha(strokeColor, fillAlpha))
                    grad.addColorStop(1, Qt.alpha(strokeColor, 0.02))
                    ctx.beginPath()
                    ctx.moveTo(0, h - padBottom)
                    for (var i = 0; i < series.length; ++i) {
                        ctx.lineTo(i * stepX, yFor(series[i]))
                    }
                    ctx.lineTo((series.length - 1) * stepX, h - padBottom)
                    ctx.closePath()
                    ctx.fillStyle = grad
                    ctx.fill()
                }

                ctx.beginPath()
                for (var j = 0; j < series.length; ++j) {
                    var px = j * stepX
                    var py = yFor(series[j])
                    if (j === 0) ctx.moveTo(px, py)
                    else ctx.lineTo(px, py)
                }
                ctx.strokeStyle = strokeColor
                ctx.lineWidth = 1.6
                ctx.stroke()
            }

            drawSeries(up, Theme.success, 0.0)
            drawSeries(down, Theme.primary, Theme.darkMode ? 0.30 : 0.22)
        }
    }

    Label {
        visible: root.showPeakLabel && root.peakSpeed > 0
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: 2
        anchors.rightMargin: 2
        text: "峰值 " + appController.formatSpeed(root.peakSpeed)
        font.pixelSize: 9
        color: Theme.textSecondary
    }
}
