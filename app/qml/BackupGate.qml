import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Copia di sicurezza prima di scrivere nello strumento (punto aperto della pubblicazione: avviso più
// evidente). Si apre prima del primo Store o della prima trasmissione, finché non c'è una copia salvata
// in un file o l'utente non dice di non chiederlo più. La copia è la memoria utente letta dallo strumento
// (la stessa del Librarian), salvata in un file della cartella delle librerie che poi non cambia.
// Uso: backupGate.guard(function() { ... scrivi ... })
Popup {
    id: gate
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 24, 620) : 600
    modal: true; focus: true; padding: 20
    closePolicy: Popup.CloseOnEscape
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: DialogFrame {}

    property var pending: null
    property bool reading: false      // la lettura è partita da qui: alla fine si salva la copia
    property string saved: ""
    readonly property var mirror: { librarian.mirrorRevision; return librarian.mirrorInfo() }
    readonly property bool complete: mirror.positions > 0 && (mirror.complete || "") !== ""

    function needed() {
        return !appSettings.value("backup/dontAsk", false) && !librarian.safetyCopyInfo().file
    }
    function guard(fn) {
        if (!needed()) { fn(); return }
        pending = fn; saved = ""; reading = false
        open()
    }
    function proceed() {
        var fn = pending
        pending = null
        close()
        if (fn) fn()
    }
    function saveNow() {
        var f = librarian.saveSafetyCopy()
        saved = f !== "" ? f : "!"
    }
    // Finita la lettura partita da qui: si salva subito la copia
    Connections {
        target: librarian
        function onBusyChanged() {
            if (gate.opened && gate.reading && !librarian.busy) {
                gate.reading = false
                var m = librarian.mirrorInfo()
                if (m.positions > 0 && (m.complete || "") !== "") gate.saveNow()
            }
        }
    }
    onClosed: if (pending) pending = null

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: appSettings.touchMode ? 42 : 34
        leftPadding: 14; rightPadding: 14
        contentItem: Text { text: b.text; color: b.primary && b.enabled ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: b.enabled ? 1 : 0.45; wrapMode: Text.WordWrap }
        background: Rectangle { radius: 6; color: b.primary ? (b.enabled ? Theme.accent : Theme.surface2) : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.primary && b.enabled ? Theme.accent : Theme.borderStrong }
    }

    contentItem: ColumnLayout {
        spacing: 12
        Text { text: qsTr("Before writing to the instrument"); color: Theme.text; font.pixelSize: 18; font.bold: true }
        Rectangle {
            Layout.fillWidth: true; radius: 8; color: Theme.warnBg; border.color: Theme.warnEdge
            implicitHeight: warnText.implicitHeight + 20
            Text {
                id: warnText
                anchors.fill: parent; anchors.margins: 10; wrapMode: Text.WordWrap; color: Theme.text
                text: qsTr("Writing replaces sounds in the user memory of the S90 ES. What was there cannot be recovered from the instrument: keep a safety copy first. It takes one reading of the memory (about 3 minutes) and is saved as a library file that does not change afterwards.")
            }
        }
        // Stato della copia della memoria
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft
            text: gate.saved !== "" && gate.saved !== "!" ? qsTr("Safety copy saved in the library folder: %1. You can open it from the Librarian at any time.").arg(gate.saved.split("/").pop())
                : gate.saved === "!" ? qsTr("The copy could not be saved: see ⚙ › Log….")
                : librarian.busy ? qsTr("Reading the instrument's memory… %1").arg(librarian.progressText)
                : gate.complete ? qsTr("The memory was read completely on %1: save it as a safety copy, or read it again if you changed sounds on the instrument since then.").arg(gate.mirror.complete)
                : qsTr("The instrument's memory has not been read completely yet.")
        }
        ProgressBar { Layout.fillWidth: true; visible: librarian.busy; value: librarian.progress }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Btn {
                text: gate.complete ? qsTr("Read the memory again") : qsTr("Read the memory (about 3 minutes)")
                enabled: midi.online && !librarian.busy
                onClicked: { gate.reading = true; librarian.refreshMirror() }
            }
            Btn {
                text: qsTr("Save the safety copy")
                enabled: gate.complete && !librarian.busy && (gate.saved === "" || gate.saved === "!")
                primary: gate.complete && gate.saved === ""
                onClicked: gate.saveNow()
            }
        }
        Check { id: dontAsk; text: qsTr("I keep my own copies: do not ask again") }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: gate.close() }
            Btn {
                text: gate.saved !== "" && gate.saved !== "!" ? qsTr("Continue") : qsTr("Continue without a copy")
                primary: gate.saved !== "" && gate.saved !== "!"
                enabled: !librarian.busy
                onClicked: { if (dontAsk.checked) appSettings.setValue("backup/dontAsk", true); gate.proceed() }
            }
        }
    }
}
