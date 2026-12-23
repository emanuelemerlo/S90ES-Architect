import QtQuick

// Matita per «Rinomina»: un disegno invece del carattere ✎, che con molti font si legge male
// (prova del 23/12/2026). Si vede sempre, anche con le icone delle schede spente.
Image {
    id: pi
    property int size: 16
    property bool active: false            // in evidenza (puntatore sopra, riga scelta)
    width: size; height: size
    sourceSize.width: size * 2; sourceSize.height: size * 2
    source: "qrc:/qt/qml/S90ES/resources/icons/" + (Theme.darkIcons ? "scuro/" : "") + "matita.svg"
    opacity: active ? 1 : 0.7
    fillMode: Image.PreserveAspectFit
}
