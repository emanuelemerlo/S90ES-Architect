import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Prove con lo strumento (EDC-58, modalità sviluppatore): automatiche, senza toccare lo strumento.
// Cambiano solo la selezione e alla fine rimettono quello che era scelto, edit buffer compreso.
// Il lavoro lo fa ProbeController («probe»); qui avvio, avanzamento, esiti e rapporto.
Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 24, 760) : 700
    height: parent ? Math.min(parent.height - 24, 640) : 600
    modal: true; focus: true; padding: 20
    closePolicy: probe.running ? Popup.NoAutoClose : Popup.CloseOnEscape
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: DialogFrame {}

    property string note: ""
    // Prova dell'app (S90ES_UI_TEST=probe): aspetta il collegamento al simulatore, poi avvia
    function test() { open(); testStart.start() }
    Timer { id: testStart; interval: 6000; onTriggered: dlg.note = probe.start() }

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: appSettings.touchMode ? 42 : 34
        leftPadding: 14; rightPadding: 14
        Accessible.name: text
        contentItem: Text { text: b.text; color: b.primary ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: b.enabled ? 1 : 0.45 }
        background: Rectangle { radius: 6; color: b.primary ? (b.enabled ? Theme.accent : Theme.surface2) : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.primary ? Theme.accent : Theme.borderStrong }
    }

    contentItem: ColumnLayout {
        spacing: 12
        Text { text: qsTr("Instrument tests"); color: Theme.text; font.pixelSize: 18; font.bold: true }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 13
            text: qsTr("Automatic tests that measure how the instrument answers: which edit buffer answers in each mode and how long the answers take, also right after a program change. They take about two minutes and need nothing from you: do not touch the instrument meanwhile. They write nothing in its memory; they change mode and program, and at the end put back what was chosen, edit buffer included.")
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 10
            Btn {
                primary: true
                text: probe.running ? qsTr("Running…") : qsTr("Start the tests")
                enabled: !probe.running && midi.online
                onClicked: dlg.note = probe.start()
            }
            Btn { text: qsTr("Stop"); visible: probe.running; onClicked: probe.cancel() }
            Text {
                Layout.fillWidth: true; elide: Text.ElideRight; font.pixelSize: 12
                color: dlg.note !== "" ? Theme.warn : Theme.textDim
                text: dlg.note !== "" ? dlg.note : !midi.online ? qsTr("Connect the instrument (or the simulator) first.") : probe.status
            }
        }
        ProgressBar {
            Layout.fillWidth: true
            visible: probe.running
            value: probe.progress
            Accessible.name: qsTr("Progress of the tests")
        }
        // Conclusioni: quello che ne segue per l'app
        ColumnLayout {
            Layout.fillWidth: true; spacing: 6
            visible: probe.conclusions.length > 0
            Text { text: qsTr("What follows"); color: Theme.text; font.bold: true; font.pixelSize: 14 }
            Repeater {
                model: probe.conclusions
                Text { required property var modelData; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font.pixelSize: 13; text: "• " + modelData }
            }
        }
        ListView {
            id: list
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true; spacing: 2
            model: probe.results
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                id: row
                required property var modelData
                width: list.width - 10; height: rowText.implicitHeight + 12
                radius: 4; color: Theme.surface2
                RowLayout {
                    id: rowText
                    anchors.left: parent.left; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 8; anchors.rightMargin: 8; spacing: 10
                    Text {
                        text: row.modelData.outcome === "ok" ? "✓" : row.modelData.outcome === "ko" ? "✗" : "~"
                        color: row.modelData.outcome === "ok" ? Theme.ok : row.modelData.outcome === "ko" ? Theme.bad : Theme.warn
                        font.pixelSize: 15; font.bold: true
                        Accessible.name: row.modelData.outcome
                    }
                    Text { text: row.modelData.code; color: Theme.textDim; font.family: Theme.mono; font.pixelSize: 12 }
                    Text { text: row.modelData.title; color: Theme.text; font.pixelSize: 13; Layout.preferredWidth: 220; elide: Text.ElideRight }
                    Text { text: row.modelData.summary; color: Theme.textSoft; font.pixelSize: 12; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 10
            Text {
                Layout.fillWidth: true; elide: Text.ElideMiddle; color: Theme.textDim; font.pixelSize: 12
                text: probe.reportPath !== "" ? qsTr("Report: %1").arg(probe.reportPath) : ""
            }
            Btn { text: qsTr("Open the report"); visible: probe.reportPath !== ""; onClicked: probe.openReport() }
            Btn { text: qsTr("Copy the report"); visible: probe.reportPath !== ""; onClicked: dlg.note = probe.copyReport() ? qsTr("Copied: paste it into your message.") : "" }
            Btn { text: qsTr("Close"); enabled: !probe.running; onClicked: dlg.close() }
        }
    }
}
