import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

// Monitor MIDI (MIDI-09): gli ultimi 5000 messaggi inviati e ricevuti, anche dalle porte ausiliarie.
// Filtri per direzione e tipo, pausa, copia delle righe scelte, salvataggio in un file di testo.
Popup {
    id: mon
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(1100, parent ? parent.width - 40 : 1100)
    height: Math.min(680, parent ? parent.height - 40 : 680)
    modal: false
    padding: 14
    closePolicy: Popup.CloseOnEscape
    background: DialogFrame {}
    readonly property var m: midi.monitor
    property var picked: []
    property bool follow: true

    component Chip: AbstractButton {
        id: ch
        property bool on: false
        checkable: false
        implicitHeight: 28; leftPadding: 10; rightPadding: 10
        contentItem: Text { text: ch.text; color: ch.on ? Theme.accentText : Theme.textSoft; font.pixelSize: 12; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { radius: 14; color: ch.on ? Theme.accent : Theme.surface2; border.color: ch.on ? Theme.accent : Theme.borderStrong }
    }
    component Btn: Button {
        id: b
        implicitHeight: 28; leftPadding: 10; rightPadding: 10
        contentItem: Text { text: b.text; color: Theme.text; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: b.enabled ? 1 : 0.4 }
        background: Rectangle { radius: 6; color: b.down ? Theme.borderStrong : Theme.surface2; border.color: Theme.borderStrong }
    }

    FileDialog {
        id: saveDlg
        title: qsTr("Save the MIDI monitor")
        fileMode: FileDialog.SaveFile; defaultSuffix: "txt"
        nameFilters: [qsTr("Text files (*.txt)")]
        onAccepted: mon.m.save(selectedFile)
    }

    ColumnLayout {
        anchors.fill: parent; spacing: 10
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Text { text: qsTr("MIDI monitor"); color: Theme.text; font.pixelSize: 17; font.bold: true }
            Text { text: qsTr("%n message(s)", "", mon.m.total); color: Theme.textDim; font.pixelSize: 12 }
            Item { Layout.fillWidth: true }
            Btn { text: mon.m.paused ? "▶ " + qsTr("Resume") : "❚❚ " + qsTr("Pause"); onClicked: mon.m.paused = !mon.m.paused }
            Btn { text: qsTr("Copy"); enabled: mon.picked.length > 0; onClicked: mon.m.copy(mon.picked) }
            Btn { text: qsTr("Save…"); onClicked: saveDlg.open() }
            Btn { text: qsTr("Clear"); onClicked: { mon.m.clear(); mon.picked = [] } }
            Btn { text: qsTr("Close"); onClicked: mon.close() }
        }
        Flow {
            Layout.fillWidth: true; spacing: 6
            Chip { text: "→ " + qsTr("Sent"); on: mon.m.showOut; onClicked: mon.m.showOut = !mon.m.showOut }
            Chip { text: "← " + qsTr("Received"); on: mon.m.showIn; onClicked: mon.m.showIn = !mon.m.showIn }
            Chip { text: qsTr("Auxiliary ports"); on: mon.m.showAux; onClicked: mon.m.showAux = !mon.m.showAux }
            Item { width: 16; height: 1 }
            Chip { text: qsTr("SysEx"); on: mon.m.showSysex; onClicked: mon.m.showSysex = !mon.m.showSysex }
            Chip { text: qsTr("Notes, controllers, programs"); on: mon.m.showChannel; onClicked: mon.m.showChannel = !mon.m.showChannel }
            Item { width: 16; height: 1 }
            Chip { text: qsTr("Follow the last one"); on: mon.follow; onClicked: mon.follow = !mon.follow }
        }
        Rectangle {
            Layout.fillWidth: true; Layout.fillHeight: true
            radius: 8; color: Theme.graphBg; border.color: Theme.border
            ListView {
                id: list
                anchors.fill: parent; anchors.margins: 4
                clip: true
                model: mon.m
                ScrollBar.vertical: ScrollBar { }
                onCountChanged: if (mon.follow) Qt.callLater(function() { list.positionViewAtEnd() })
                delegate: Rectangle {
                    id: row
                    required property int index
                    required property string time
                    required property string dir
                    required property string kind
                    required property string text
                    required property string hex
                    width: list.width; height: 22
                    color: mon.picked.indexOf(index) >= 0 ? Theme.selected : index % 2 ? Theme.stripe : "transparent"
                    MouseArea {
                        anchors.fill: parent
                        onClicked: function(e) {
                            var p = mon.picked.slice()
                            if (e.modifiers & Qt.ShiftModifier && p.length) {
                                var a = p[p.length - 1]
                                for (var i = Math.min(a, row.index); i <= Math.max(a, row.index); i++) if (p.indexOf(i) < 0) p.push(i)
                            } else if (e.modifiers & Qt.ControlModifier) {
                                var k = p.indexOf(row.index)
                                if (k >= 0) p.splice(k, 1); else p.push(row.index)
                            } else {
                                p = [row.index]
                            }
                            mon.picked = p
                        }
                    }
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 6; spacing: 10
                        Text { Layout.preferredWidth: 72; text: row.time; color: Theme.textDim; font.family: Theme.mono; font.pixelSize: 12 }
                        Text {
                            Layout.preferredWidth: 78
                            text: row.dir === "out" ? "→ OUT" : row.dir === "in" ? "← IN" : row.dir === "aux-in" ? "← AUX" : "→ AUX"
                            color: row.dir === "out" ? Theme.accent : row.dir === "in" ? Theme.solo : Theme.linked
                            font.family: Theme.mono; font.pixelSize: 12
                        }
                        Text {
                            Layout.preferredWidth: 330; elide: Text.ElideRight; text: row.text; font.pixelSize: 12
                            color: row.kind === "sysex" ? Theme.playerTint : Theme.text
                        }
                        Text { Layout.fillWidth: true; elide: Text.ElideRight; text: row.hex; color: Theme.textSoft; font.family: Theme.mono; font.pixelSize: 12 }
                    }
                }
            }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
            text: qsTr("Click a row to choose it, Ctrl+click or Shift+click for more, then Copy. Active Sensing and MIDI Clock are not shown. The monitor keeps the last 5000 messages.")
        }
    }
}
