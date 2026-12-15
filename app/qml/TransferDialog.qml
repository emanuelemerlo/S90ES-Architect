import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Ricevi e trasmetti banchi (LIB-40, LIB-41) o la selezione (LIB-42).
// La trasmissione sovrascrive la memoria utente: elenco di cosa cambia e conferma (OFF-06, OFF-08).
Popup {
    id: dlg
    modal: true
    Overlay.modal: Rectangle { color: Theme.scrim }
    anchors.centerIn: Overlay.overlay
    width: 560
    padding: 18
    background: DialogFrame {}

    property string mode: "receive"   // receive, transmit, selection
    property var rows: []
    property var chosen: ({})
    property bool force: false
    property bool withChildren: true
    readonly property int children: dlg.mode === "selection" ? librarian.childCount(dlg.rows) : 0

    property var issues: []   // controllo prima di trasmettere (ARC-64)
    function openFor(m, r) {
        mode = m; rows = r || []; force = false; withChildren = true
        issues = m === "receive" ? [] : librarian.checkLibrary().filter(function(x) { return x.kind !== "empty" })
        var c = {}
        for (var i = 0; i < librarian.banks.length; i++) {
            var b = librarian.banks[i]
            c[b.code] = !b.plg && (m === "receive" || b.used > 0)
        }
        chosen = c
        open()
    }
    function codes() {
        var l = []
        for (var k in chosen) if (chosen[k]) l.push(Number(k))
        return l
    }

    component Btn: Button {
        id: b
        property color tone: Theme.accent
        property bool primary: false
        implicitHeight: 34
        leftPadding: 14; rightPadding: 14
        contentItem: Text { text: b.text; color: b.primary && b.enabled ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: b.enabled ? 1 : 0.45 }
        background: Rectangle { radius: 6; color: b.primary ? (b.enabled ? b.tone : Theme.surface2) : (b.down ? Theme.borderStrong : Theme.surface2); border.color: Theme.borderStrong }
    }

    contentItem: ColumnLayout {
        spacing: 10
        Text {
            text: dlg.mode === "receive" ? qsTr("Receive banks from the instrument") : dlg.mode === "transmit" ? qsTr("Transmit banks to the instrument") : qsTr("Transmit the selection to the instrument")
            color: Theme.text; font.pixelSize: 17; font.bold: true
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft
            text: dlg.mode === "receive" ? qsTr("The chosen banks are read from the instrument and replace the same banks in the library (you can undo it). Nothing is written to the instrument.")
                 : dlg.mode === "transmit" ? qsTr("Each used position of the chosen banks replaces the one in the instrument, then it is read back and checked. Empty positions are not sent.")
                 : qsTr("The %1 selected positions replace the same positions in the instrument, each read back and checked.").arg(dlg.rows.length)
        }
        ColumnLayout {
            visible: dlg.mode !== "selection"
            spacing: 2
            Repeater {
                model: librarian.banks
                delegate: Check {
                    required property var modelData
                    enabled: !modelData.plg
                    text: modelData.name + "  ·  " + modelData.kind + "  ·  " + modelData.used + "/" + modelData.size
                          + (modelData.plg ? "  ·  " + qsTr("PLG voices do not answer the Dump Request") : "")
                    checked: !!dlg.chosen[modelData.code]
                    onToggled: { var c = Object.assign({}, dlg.chosen); c[modelData.code] = checked; dlg.chosen = c }
                }
            }
        }
        // Voci utente usate dalle performance e dai multi scelti (LIB-33)
        Check {
            visible: dlg.children > 0
            text: qsTr("Also the %n user voice(s) they use (sent first)", "", dlg.children)
            checked: dlg.withChildren; onToggled: dlg.withChildren = checked
        }
        // Controllo della libreria (ARC-64): voci usate che mancano, schede PLG
        Rectangle {
            visible: dlg.issues.length > 0
            Layout.fillWidth: true; radius: 8; color: Theme.badBg; border.color: Theme.bad
            implicitHeight: iss.implicitHeight + 18
            Column {
                id: iss; x: 9; y: 9; width: parent.width - 18; spacing: 2
                Text { width: parent.width; wrapMode: Text.WordWrap; color: Theme.bad; font.bold: true
                       text: qsTr("The check found %n thing(s) to look at before writing", "", dlg.issues.length) }
                Repeater {
                    model: dlg.issues.slice(0, 5)
                    delegate: Text { required property var modelData; width: iss.width; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12; text: "• " + modelData.text }
                }
                Text { visible: dlg.issues.length > 5; color: Theme.textDim; font.pixelSize: 12
                       text: qsTr("…and %n more: see “Check the library” in the ⋯ menu", "", dlg.issues.length - 5) }
            }
        }
        Rectangle {
            visible: dlg.mode !== "receive"
            Layout.fillWidth: true; radius: 8; color: Theme.warnBg; border.color: Theme.warnEdge
            implicitHeight: w.implicitHeight + 18
            Text {
                id: w
                anchors.fill: parent; anchors.margins: 9; wrapMode: Text.WordWrap; color: Theme.text
                text: qsTr("What is in those positions of the instrument is lost. If you have not saved it, receive the banks into a library and save it first, or use s90es-probe (step 7).")
            }
        }
        Check {
            visible: dlg.mode !== "receive" && midi.state === "unstable"
            text: qsTr("The communication is unstable: write anyway, only this time")
            checked: dlg.force; onToggled: dlg.force = checked
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: dlg.close() }
            Btn {
                primary: true
                tone: dlg.mode === "receive" ? Theme.accent : Theme.orange
                text: dlg.mode === "receive" ? qsTr("Receive") : qsTr("Write to the instrument")
                enabled: midi.online && (dlg.mode === "receive" || midi.canWriteMemory || dlg.force) && (dlg.mode === "selection" || dlg.codes().length > 0)
                onClicked: {
                    var codes = dlg.codes(), rows = dlg.rows, force = dlg.force, kids = dlg.children > 0 && dlg.withChildren
                    var m = dlg.mode
                    dlg.close()
                    if (m === "receive") librarian.receiveBanks(codes)
                    // Scrivere nello strumento: prima la copia di sicurezza, se non c'è
                    else backupGate.guard(function() { if (m === "transmit") librarian.transmitBanks(codes, force); else librarian.transmitSelected(rows, force, kids) })
                }
            }
        }
    }
}
