pragma Singleton
import QtQuick

// Colori e misure comuni (tema scuro; chiaro e alto contrasto previsti da UX-01).
QtObject {
    readonly property color bg: "#15171a"
    readonly property color surface: "#1d2024"
    readonly property color surface2: "#262a2f"
    // Finestre in primo piano: fondo un po' più chiaro, bordo netto, pagina dietro scurita
    readonly property color dialog: "#212529"
    readonly property color dialogBorder: "#56626e"
    readonly property color scrim: "#a6000000"
    readonly property color border: "#343a41"
    readonly property color borderStrong: "#44505b"
    readonly property color text: "#f1f3f5"
    readonly property color textDim: "#b9c1ca"     // più chiari dalla 0.41: il grigio su grigio era poco leggibile
    readonly property color textSoft: "#d3d8de"
    readonly property color accent: "#5cc8ff"
    readonly property color accentText: "#0d1a22"
    readonly property color ok: "#6fd39a"
    readonly property color warn: "#f2d28b"
    readonly property color bad: "#ef8a80"
    readonly property color felt: "#b3161c"
    readonly property color playerTint: "#e8b052"
    readonly property color lcd: "#a8e05a"
    readonly property color lcdText: "#13260a"
    readonly property string mono: "Consolas, 'DejaVu Sans Mono', monospace"
}
