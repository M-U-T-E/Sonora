pragma Singleton
import QtQuick

// Sonora design system: skin palettes, accent derivation, radii, motion tokens.
QtObject {
    id: theme

    // Active skin: "nebula" | "ember" | "glacier" | "void"
    property string skin: "nebula"
    property color accent: "#8B5CF6"

    // ---- Surface palette (driven by skin) ---------------------------------
    readonly property color bgWindow: {
        switch (skin) {
        case "ember":   return "#0C0807"
        case "glacier": return "#060B11"
        case "void":    return "#000000"
        default:        return "#070812"
        }
    }
    readonly property color bgSidebar: {
        switch (skin) {
        case "ember":   return "#130D0B"
        case "glacier": return "#0A1119"
        case "void":    return "#060606"
        default:        return "#0C0D1C"
        }
    }
    readonly property color bgSurface: {
        switch (skin) {
        case "ember":   return "#1B1310"
        case "glacier": return "#101A24"
        case "void":    return "#0C0C0C"
        default:        return "#121428"
        }
    }
    readonly property color bgCard: {
        switch (skin) {
        case "ember":   return "#221813"
        case "glacier": return "#16222E"
        case "void":    return "#121212"
        default:        return "#191C36"
        }
    }
    readonly property color bgCardHover: {
        switch (skin) {
        case "ember":   return "#2E211A"
        case "glacier": return "#1E2E3D"
        case "void":    return "#1B1B1B"
        default:        return "#232848"
        }
    }
    readonly property color bgElevated: {
        switch (skin) {
        case "ember":   return "#2A1E18"
        case "glacier": return "#1B2937"
        case "void":    return "#181818"
        default:        return "#20244A"
        }
    }
    readonly property color borderSubtle: {
        switch (skin) {
        case "ember":   return "#3A2A22"
        case "glacier": return "#223242"
        case "void":    return "#242424"
        default:        return "#2B3058"
        }
    }
    readonly property color borderStrong: {
        switch (skin) {
        case "ember":   return "#543C30"
        case "glacier": return "#33495F"
        case "void":    return "#363636"
        default:        return "#3F467A"
        }
    }

    // ---- Typography --------------------------------------------------------
    readonly property color textPrimary:   "#F4F6FC"
    readonly property color textSecondary: "#A5ACC4"
    readonly property color textMuted:     "#6B7391"

    // ---- Accent derivation -------------------------------------------------
    readonly property color accentSoft:   Qt.rgba(accent.r, accent.g, accent.b, 0.14)
    readonly property color accentMedium: Qt.rgba(accent.r, accent.g, accent.b, 0.32)
    readonly property color accentGlow:   Qt.rgba(accent.r, accent.g, accent.b, 0.55)
    readonly property color textOnAccent: "#07090D"

    // ---- Semantic ----------------------------------------------------------
    readonly property color danger:     "#FF4D6A"
    readonly property color dangerSoft: Qt.rgba(1.0, 0.30, 0.42, 0.16)
    readonly property color warning:    "#FFB020"
    readonly property color scrim:      Qt.rgba(0.02, 0.02, 0.05, 0.74)
    readonly property color trackInactive: Qt.rgba(1.0, 1.0, 1.0, 0.10)
    readonly property color sheen:      Qt.rgba(1.0, 1.0, 1.0, 0.055)

    // ---- Geometry ----------------------------------------------------------
    readonly property int radiusXs: 6
    readonly property int radiusSm: 10
    readonly property int radiusMd: 16
    readonly property int radiusLg: 24
    readonly property int radiusXl: 32

    readonly property int iconXs: 13
    readonly property int iconSm: 15
    readonly property int iconMd: 18
    readonly property int iconLg: 22

    readonly property string fontFamily: Qt.application.font.family

    // ---- Motion ------------------------------------------------------------
    readonly property int durFast: 120
    readonly property int durMed: 220
    readonly property int durSlow: 420

    // ---- Helpers -----------------------------------------------------------
    function accentA(a) {
        return Qt.rgba(accent.r, accent.g, accent.b, a)
    }

    function withAlpha(c, a) {
        return Qt.rgba(c.r, c.g, c.b, a)
    }

    // Harmonious secondary color derived from the accent hue
    function accentShift(hueShift, alpha, light) {
        var h = accent.hslHue + hueShift
        if (h > 1.0) h -= 1.0
        if (h < 0.0) h += 1.0
        var s = Math.min(1.0, accent.hslSaturation + 0.12)
        var l = light === undefined ? 0.62 : light
        return Qt.hsla(h, s, l, alpha)
    }

    function secondaryA(alpha) {
        return accentShift(0.42, alpha)
    }
}
