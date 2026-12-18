import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Scrittura di un suono in una posizione USER (ARC-66, Store guidato EDC-57).
// Sovrascrive la posizione: chiede conferma; con la comunicazione instabile serve la forzatura (OFF-08).
Popup {
    id: dlg
    modal: true
    Overlay.modal: Rectangle { color: Theme.scrim }
    anchors.centerIn: Overlay.overlay
    width: 520
    padding: 18
    background: DialogFrame {}

    property int row: -1
    property string soundName: ""
    property int bank: 0
    property int number: 0
    property bool force: false
    property int keepPart: 0   // Tieni questo suono: dopo la scrittura la parte del Multi lo usa
    readonly property string target: "USER" + (bank + 1) + ":" + String(number + 1).padStart(3, "0")
        + " (" + "ABCDEFGH"[Math.floor(number / 16)] + String(number % 16 + 1).padStart(2, "0") + ")"

    function openFor(r, name) { row = r; soundName = name; force = false; open() }
    onClosed: keepPart = 0

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: 34
        leftPadding: 14; rightPadding: 14
        contentItem: Text { text: b.text; color: b.primary && b.enabled ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: b.enabled ? 1 : 0.45 }
        background: Rectangle { radius: 6; color: b.primary ? (b.enabled ? Theme.orange : Theme.surface2) : (b.down ? Theme.borderStrong : Theme.surface2); border.color: Theme.borderStrong }
    }

    contentItem: ColumnLayout {
        spacing: 12
        Text { text: qsTr("Write “%1” to the instrument").arg(dlg.soundName); color: Theme.text; font.pixelSize: 17; font.bold: true }
        RowLayout {
            spacing: 10
            Text { text: qsTr("Position"); color: Theme.textSoft }
            ComboBox { model: ["USER1", "USER2"]; currentIndex: dlg.bank; onActivated: function(i) { dlg.bank = i } }
            NumSpin { from: 1; to: 128; value: dlg.number + 1; editable: true; onValueModified: dlg.number = value - 1 }
            Text { text: dlg.target; color: Theme.textDim; font.family: Theme.mono }
        }
        Rectangle {
            Layout.fillWidth: true; radius: 8; color: Theme.warnBg; border.color: Theme.warnEdge
            implicitHeight: warn.implicitHeight + 18
            Text {
                id: warn
                anchors.fill: parent; anchors.margins: 9; wrapMode: Text.WordWrap; color: Theme.text
                text: qsTr("The voice in %1 is replaced and cannot be recovered from the instrument. If you have no safety copy yet, the application offers to make one first. After writing, the application reads the position back and checks it.").arg(dlg.target)
                      + (dlg.keepPart > 0 ? " " + qsTr("Then part %1 of the Multi uses it.").arg(dlg.keepPart) : "")
            }
        }
        Check {
            visible: midi.state === "unstable"
            text: qsTr("The communication is unstable: write anyway, only this time")
            checked: dlg.force; onToggled: dlg.force = checked
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: dlg.close() }
            Btn {
                text: qsTr("Write to %1").arg(dlg.target); primary: true
                enabled: midi.online && (midi.canWriteMemory || dlg.force)
                onClicked: {
                    var r = dlg.row, b = dlg.bank, n = dlg.number, f = dlg.force, k = dlg.keepPart
                    dlg.close()
                    backupGate.guard(function() { if (k > 0) catalog.keepInPart(r, b, n, f); else catalog.store(r, b, n, f) })
                }
            }
        }
    }
}
