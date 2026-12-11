pragma Singleton
import QtQuick

// Colori e misure comuni. Tre temi (EDC-42, APP-06): scuro, chiaro e alto contrasto; «Come il sistema»
// sceglie tra scuro e chiaro (AppSettings.effectiveTheme, legato a `name` da Main.qml).
// Il pannello dello strumento (FullPanel e ciò che contiene) resta com'è: imita l'S90 ES.
// Contrasto del testo: almeno 4,5:1 sui fondi del tema, 7:1 nell'alto contrasto.
QtObject {
    property string name: "dark"
    readonly property bool light: name === "light"
    readonly property bool contrast: name === "contrast"
    // Icone a tratto scuro (resources/icons/scuro) sui fondi chiari
    readonly property bool darkIcons: light
    function pick(dark, light, contrast) { return name === "light" ? light : name === "contrast" ? contrast : dark }

    readonly property color bg: pick("#15171a", "#eef0f3", "#000000")
    readonly property color surface: pick("#1d2024", "#ffffff", "#000000")
    readonly property color surface2: pick("#262a2f", "#e7eaee", "#141414")
    // Finestre in primo piano: fondo un po' più chiaro, bordo netto, pagina dietro scurita
    readonly property color dialog: pick("#212529", "#ffffff", "#000000")
    readonly property color dialogBorder: pick("#56626e", "#8c96a1", "#ffffff")
    readonly property color scrim: pick("#a6000000", "#59000000", "#cc000000")
    readonly property color border: pick("#343a41", "#d3d8de", "#9a9a9a")
    readonly property color borderStrong: pick("#44505b", "#a9b2bc", "#ffffff")
    readonly property color text: pick("#f1f3f5", "#14171b", "#ffffff")
    readonly property color textDim: pick("#b9c1ca", "#4d5661", "#e8e8e8")
    readonly property color textSoft: pick("#d3d8de", "#2e353d", "#ffffff")
    readonly property color accent: pick("#5cc8ff", "#0b6aa8", "#5fd8ff")
    readonly property color accentText: pick("#0d1a22", "#ffffff", "#000000")
    readonly property color ok: pick("#6fd39a", "#1b7443", "#7dffa6")
    readonly property color warn: pick("#f2d28b", "#7f5300", "#ffe066")
    readonly property color bad: pick("#ef8a80", "#b3261e", "#ff9a90")
    readonly property color felt: "#b3161c"
    readonly property color playerTint: pick("#e8b052", "#8f5a00", "#ffc04d")
    readonly property color lcd: pick("#a8e05a", "#3c7310", "#c6ff6b")
    readonly property color lcdText: pick("#13260a", "#ffffff", "#000000")
    // Display del pannello dello strumento: uguale in tutti i temi
    readonly property color panelLcd: "#a8e05a"
    readonly property color panelLcdText: "#13260a"
    // Scelta e passaggio del puntatore (schede, pagine, righe, parametro scelto)
    readonly property color selected: pick("#203543", "#d4e8f6", "#003a5c")
    readonly property color selectedSoft: pick("#18303d", "#e4f1fa", "#002b45")
    readonly property color hover: pick(Qt.rgba(1, 1, 1, 0.04), Qt.rgba(0, 0, 0, 0.05), Qt.rgba(1, 1, 1, 0.14))
    // Fondo dei grafici (inviluppi, curve, LFO) e loro reticolo
    readonly property color graphBg: pick("#14171a", "#f7f8fa", "#000000")
    readonly property color grid: pick("#2b3137", "#dde1e6", "#5a5a5a")
    // Gruppo modificato insieme (Element, parti, tasti collegati)
    readonly property color linkedBg: pick("#2a2440", "#ece6ff", "#24104a")
    readonly property color linked: pick("#b9a8ff", "#5b3fc4", "#d2c4ff")
    // Scanalatura degli slider, righe alterne
    readonly property color track: pick("#0d0f12", "#c9cfd6", "#3a3a3a")
    readonly property color stripe: pick("#1a1d21", "#f5f6f8", "#0b0b0b")
    readonly property color graphLabel: pick("#6b7480", "#6a737d", "#cfcfcf")
    readonly property color handle: pick("#e8eaed", "#2e353d", "#ffffff")
    // Fondi e bordi di stato (riquadri di avviso, posizioni libere, compatibilità)
    readonly property color okBg: pick("#1c2a22", "#e3f4ea", "#002a12")
    readonly property color okEdge: pick("#3f8f5f", "#5fae80", "#7dffa6")
    readonly property color warnBg: pick("#2a271f", "#fdf3dc", "#2a2200")
    readonly property color warnEdge: pick("#5a4e30", "#d6b56a", "#ffe066")
    readonly property color badBg: pick("#2a1f1f", "#fbe5e3", "#3a0000")
    readonly property color infoBg: pick("#1f2a33", "#e2eefb", "#001f3a")
    readonly property color info: pick("#8fb3ff", "#1f4fb3", "#a9c6ff")
    // Colori con un significato: mute e Store (arancio), solo (verde), preferiti, non salvato, simulatore
    readonly property color orange: pick("#e8a24a", "#a85a00", "#ffb35a")
    readonly property color solo: pick("#7fd88b", "#1f7a33", "#8cff9c")
    readonly property color fav: pick("#f3d64a", "#9a7600", "#ffe24a")
    readonly property color unsaved: pick("#ff8f2a", "#c45a00", "#ff9a3a")
    readonly property color sim: pick("#c9a0ff", "#6a3fc0", "#dcc0ff")
    readonly property color ledOff: pick("#2a3a2a", "#c9d6c9", "#1a2a1a")
    readonly property string mono: "Consolas, 'DejaVu Sans Mono', monospace"
}
