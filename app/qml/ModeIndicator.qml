import QtQuick
import QtQuick.Controls

// Modalità online/offline sempre visibile (OFF-03). Un clic apre Collegamento MIDI.
AbstractButton {
    id: root
    // Margini espliciti e uguali: quelli predefiniti dello stile non sono simmetrici
    padding: 0
    leftPadding: 12
    rightPadding: 12
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: 30
    readonly property color dot: midi.state === "online" && midi.simulated ? "#c9a0ff"
                               : midi.state === "online" ? Theme.ok
                               : midi.state === "unstable" ? Theme.warn
                               : midi.state === "checking" ? Theme.warn : Theme.textDim
    readonly property string label: midi.state === "online" && midi.simulated ? qsTr("Simulator")
                                  : midi.state === "online" ? qsTr("Online · S90 ES")
                                  : midi.state === "unstable" ? qsTr("Online · unstable")
                                  : midi.state === "checking" ? qsTr("Checking…")
                                  : midi.state === "workingOffline" ? qsTr("Working offline") : qsTr("Offline")
    ToolTip.visible: hovered
    ToolTip.text: midi.stateText + "\n" + qsTr("Click to set up the MIDI connection.")
    Accessible.name: label
    background: Rectangle { radius: 15; color: root.hovered ? Theme.borderStrong : Theme.surface2; border.color: midi.simulated && midi.state === "online" ? "#c9a0ff" : Theme.border }
    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight
        Row {
            id: row
            spacing: 8
            anchors.centerIn: parent
            Rectangle { width: 9; height: 9; radius: 4.5; color: root.dot; anchors.verticalCenter: parent.verticalCenter }
            // Il tipo di collegamento: simulatore o porta MIDI (icone del set S90 ES)
            Image {
                visible: appSettings.tabIcons
                anchors.verticalCenter: parent.verticalCenter
                source: visible ? "qrc:/qt/qml/S90ES/resources/icons/" + (midi.simulated ? "simulatore" : "midi") + ".svg" : ""
                width: 18; height: 18; sourceSize.width: 36; sourceSize.height: 36
                opacity: midi.state === "online" ? 1 : 0.6
            }
            Text {
                text: root.label; color: Theme.text; font.pixelSize: 13
                height: 18; verticalAlignment: Text.AlignVCenter
                anchors.verticalCenter: parent.verticalCenter
            }
            // È anche il comando del collegamento MIDI (bug 19)
            Text { text: "▾"; color: Theme.textDim; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter }
        }
    }
}
