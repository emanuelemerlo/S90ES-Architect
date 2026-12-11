import QtQuick

// Testo con l'icona del set S90 ES (Impostazioni › Icone › Mostra le icone): schede, editor e pulsanti.
// Nelle schede, in modalità touch, l'icona sta sopra il nome, più grande: è il formato per il tablet.
// Sui pulsanti l'icona sta sempre accanto al testo (allowStack: false).
Item {
    id: tl
    property string text: ""
    property string icon: ""              // nome del file in resources/icons, senza .svg
    property bool checked: false
    property int fontSize: 14
    property color color: Theme.text
    property bool bold: checked
    property bool allowStack: true
    property bool dark: false              // tratto scuro, per i pulsanti principali su fondo chiaro
    property real iconOpacity: checked ? 1 : 0.62
    readonly property bool showIcon: appSettings.tabIcons && icon !== ""
    readonly property bool stacked: showIcon && allowStack && appSettings.touchMode
    readonly property int iconSize: stacked ? 24 : Math.round(fontSize * 1.45)

    implicitWidth: stacked ? Math.max(ic.width, label.implicitWidth)
                           : (showIcon ? ic.width + 7 : 0) + label.implicitWidth
    implicitHeight: stacked ? ic.height + 2 + label.implicitHeight : Math.max(showIcon ? ic.height : 0, label.implicitHeight)

    Image {
        id: ic
        visible: tl.showIcon
        source: tl.showIcon ? "qrc:/qt/qml/S90ES/resources/icons/" + (tl.dark !== Theme.darkIcons ? "scuro/" : "") + tl.icon + ".svg" : ""
        width: tl.iconSize; height: tl.iconSize
        sourceSize.width: tl.iconSize * 2; sourceSize.height: tl.iconSize * 2   // nitide anche ad alta densità
        smooth: true
        opacity: tl.iconOpacity
        x: tl.stacked ? (tl.width - width) / 2 : (tl.width - tl.implicitWidth) / 2
        y: tl.stacked ? (tl.height - tl.implicitHeight) / 2 : (tl.height - height) / 2
    }
    Text {
        id: label
        text: tl.text
        color: tl.color
        font.pixelSize: tl.stacked ? Math.max(10, tl.fontSize - 3) : tl.fontSize
        font.bold: tl.bold
        x: tl.stacked ? (tl.width - implicitWidth) / 2 : ic.x + (tl.showIcon ? ic.width + 7 : 0)
        y: tl.stacked ? ic.y + ic.height + 2 : (tl.height - implicitHeight) / 2
    }
}
