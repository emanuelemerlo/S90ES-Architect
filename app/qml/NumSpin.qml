import QtQuick
import QtQuick.Controls

// Campo numerico con − e +, nei colori dell'app. Con lo stile di base di Qt su Windows il campo del
// numero restava nero e stretto tra i pulsanti, con le cifre tagliate (Editor Multi › Voice, 8/12/2026).
SpinBox {
    id: sp
    editable: true
    implicitHeight: 30
    implicitWidth: Math.max(118, implicitContentWidth + leftPadding + rightPadding)
    palette.text: Theme.text
    palette.base: Theme.surface2
    palette.window: Theme.surface2
    palette.button: Theme.surface2
    palette.buttonText: Theme.text
    palette.mid: Theme.borderStrong
    palette.highlight: Theme.accent
    palette.highlightedText: Theme.accentText
    font.pixelSize: 13
}
