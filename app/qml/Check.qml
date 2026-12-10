import QtQuick
import QtQuick.Controls

// Casella di scelta con lo stile dell'applicazione.
CheckBox {
    id: cb
    spacing: 8
    indicator: Rectangle {
        x: cb.leftPadding
        y: (cb.height - height) / 2
        implicitWidth: 18; implicitHeight: 18; radius: 4
        color: cb.checked ? Theme.accent : Theme.surface2
        border.color: cb.checked ? Theme.accent : Theme.borderStrong
        Text { anchors.centerIn: parent; text: "✓"; visible: cb.checked; color: Theme.accentText; font.bold: true; font.pixelSize: 13 }
    }
    contentItem: Text {
        leftPadding: cb.indicator.width + cb.spacing
        text: cb.text
        color: Theme.text
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.WordWrap
    }
}
