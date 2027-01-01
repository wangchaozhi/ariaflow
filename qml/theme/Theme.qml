pragma Singleton
import QtQuick

QtObject {
    id: theme

    property bool darkMode: false

    // Surface & background tokens
    readonly property color bg: darkMode ? "#0F1117" : "#F5F7FA"
    readonly property color surface: darkMode ? "#181B24" : "#FFFFFF"
    readonly property color surfaceHover: darkMode ? "#1F2430" : "#F0F4F9"
    readonly property color surfaceActive: darkMode ? "#252B3B" : "#E8F0FE"
    readonly property color sidebar: darkMode ? "#13161E" : "#EEF2F7"
    readonly property color border: darkMode ? "#282E3D" : "#E2E8F0"
    readonly property color inputBg: darkMode ? "#12151D" : "#F8FAFC"
    readonly property color progressTrack: darkMode ? "#262C3A" : "#E5EAF2"
    readonly property color pieceEmpty: darkMode ? "#242A38" : "#E5EAF2"
    readonly property color badgeMutedBg: darkMode ? "#232836" : "#E2E8F0"
    readonly property color tooltipBg: darkMode ? "#262D3F" : "#1E293B"
    readonly property color tooltipText: "#F8FAFC"

    // Text tokens
    readonly property color textPrimary: darkMode ? "#F1F5F9" : "#0F172A"
    readonly property color textSecondary: darkMode ? "#94A3B8" : "#64748B"
    readonly property color textOnPrimary: "#FFFFFF"

    // Semantic accent tokens
    readonly property color primary: darkMode ? "#3B82F6" : "#2563EB"
    readonly property color primaryHover: darkMode ? "#60A5FA" : "#1D4ED8"
    readonly property color primarySubtle: darkMode ? "#1E293B" : "#EFF6FF"
    readonly property color success: darkMode ? "#22C55E" : "#16A34A"
    readonly property color successSubtle: darkMode ? "#143023" : "#DCFCE7"
    readonly property color warning: darkMode ? "#F59E0B" : "#D97706"
    readonly property color warningSubtle: darkMode ? "#332611" : "#FEF3C7"
    readonly property color error: darkMode ? "#EF4444" : "#DC2626"
    readonly property color errorSubtle: darkMode ? "#36181A" : "#FEE2E2"
    readonly property color btAccent: darkMode ? "#A78BFA" : "#7C3AED"

    // Geometry tokens
    readonly property int radiusCard: 12
    readonly property int radiusControl: 8
    readonly property int radiusPill: 999

    function revealLabel() {
        if (Qt.platform.os === "osx") return "在访达中显示"
        if (Qt.platform.os === "windows") return "在资源管理器中显示"
        if (Qt.platform.os === "ios") return "在「文件」App 查看"
        if (Qt.platform.os === "android") return "打开 / 查看路径"
        return "打开所在目录"
    }

    function statusColor(status) {
        if (status === "active") return primary
        if (status === "complete") return success
        if (status === "paused" || status === "waiting") return warning
        if (status === "error") return error
        return textSecondary
    }

    function statusLabel(status) {
        if (status === "active") return "下载中"
        if (status === "waiting") return "等待中"
        if (status === "paused") return "已暂停"
        if (status === "complete") return "已完成"
        if (status === "error") return "错误"
        if (status === "removed") return "已移除"
        return status || "未知"
    }

    function protocolColor(protocol) {
        if (protocol === "BT") return btAccent
        if (protocol === "HTTPS") return success
        return primary
    }

    function formatPercent(progress, status) {
        if (status === "complete") return "100%"
        var pct = Math.floor(Math.max(0, Math.min(1, Number(progress || 0))) * 100)
        if (pct >= 100) pct = 99
        return pct + "%"
    }
}
