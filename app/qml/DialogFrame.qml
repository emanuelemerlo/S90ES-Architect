import QtQuick

// Cornice delle finestre in primo piano: un fondo un po' più chiaro della pagina, un bordo netto,
// un filo di luce in alto e un'ombra morbida intorno. Con lo sfondo scurito (Theme.scrim) i confini
// si vedono subito anche nero su nero.
Item {
    // ombra: tre aloni sempre più larghi e trasparenti
    Repeater {
        model: [{ g: 18, a: 0.10 }, { g: 10, a: 0.16 }, { g: 4, a: 0.28 }]
        delegate: Rectangle {
            required property var modelData
            x: -modelData.g; y: -modelData.g + 4
            width: parent.width + 2 * modelData.g; height: parent.height + 2 * modelData.g
            radius: 12 + modelData.g; color: Qt.rgba(0, 0, 0, modelData.a)
        }
    }
    Rectangle {
        anchors.fill: parent; radius: 12
        color: Theme.dialog
        border.color: Theme.dialogBorder
        // filo di luce sul bordo alto
        Rectangle { x: 12; width: parent.width - 24; height: 1; y: 1; color: Qt.rgba(1, 1, 1, 0.10) }
    }
}
