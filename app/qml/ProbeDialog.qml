import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Prove con lo strumento (EDC-58, modalità sviluppatore). Il lavoro lo fa ProbeController («probe»):
// qui la scelta delle prove, le domande e gli ascolti delle prove guidate, gli esiti e i risultati.
// Nelle prove dell'app (G) la finestra si fa piccola e non blocca l'app.
Popup {
    id: dlg
    parent: Overlay.overlay
    readonly property bool compact: probe.running && (probe.prompt.compact || false)
    x: compact ? parent.width - width - 16 : (parent.width - width) / 2
    y: compact ? parent.height - height - 40 : (parent.height - height) / 2
    width: compact ? Math.min(parent.width - 24, 520) : Math.min(parent.width - 24, 860)
    height: compact ? Math.min(implicitHeight, parent.height - 24) : Math.min(parent.height - 24, 720)
    modal: !compact
    focus: true; padding: 18
    closePolicy: probe.running ? Popup.NoAutoClose : Popup.CloseOnEscape
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: DialogFrame {}

    property string note: ""
    property var chosen: ({})       // id -> bool
    property bool writes: false
    property bool showPlan: true

    function setAll(pred) {
        var c = {}
        for (var i = 0; i < probe.plan.length; i++)
            for (var j = 0; j < probe.plan[i].tests.length; j++) {
                var t = probe.plan[i].tests[j]
                c[t.id] = pred(t)
            }
        chosen = c
    }
    function ids() {
        var l = []
        for (var k in chosen) if (chosen[k]) l.push(k)
        return l
    }
    readonly property int minutes: {
        var m = 0
        for (var i = 0; i < probe.plan.length; i++)
            for (var j = 0; j < probe.plan[i].tests.length; j++) {
                var t = probe.plan[i].tests[j]
                if (chosen[t.id] && (!t.writes || writes)) m += t.minutes
            }
        return m
    }
    function begin() {
        dlg.note = probe.start(ids(), writes)
        if (dlg.note === "") showPlan = false
    }
    Component.onCompleted: setAll(function(t) { return !t.writes })
    onOpened: if (!probe.running && probe.results.length === 0) showPlan = true

    // Prova dell'app (S90ES_UI_TEST=probe|<prove separate da virgole>): aspetta il collegamento al
    // simulatore, poi avvia con le scritture consentite
    property var testIds: []
    property bool autoAnswer: false   // nelle prove dell'app: prima scelta e ascolti chiusi da soli
    Timer { id: autoTimer; interval: 400; onTriggered: { if (probe.prompt.kind === "ask") probe.answer(0, ""); else if (probe.prompt.kind === "listen") probe.listenDone() } }
    Connections { target: probe; enabled: dlg.autoAnswer; function onPromptChanged() { if ((probe.prompt.kind || "") !== "") autoTimer.restart() } }
    function test(list) { open(); testIds = list; testStart.start() }
    Timer { id: testStart; interval: 6000; onTriggered: { dlg.note = probe.start(dlg.testIds, true); dlg.showPlan = false } }

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: appSettings.touchMode ? 42 : 34
        leftPadding: 14; rightPadding: 14
        Accessible.name: text
        contentItem: Text { text: b.text; color: b.primary && b.enabled ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: b.enabled ? 1 : 0.45 }
        background: Rectangle { radius: 6; color: b.primary ? (b.enabled ? Theme.accent : Theme.surface2) : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.primary && b.enabled ? Theme.accent : Theme.borderStrong }
    }

    contentItem: ColumnLayout {
        spacing: 10
        RowLayout {
            Layout.fillWidth: true
            Text { text: qsTr("Instrument tests"); color: Theme.text; font.pixelSize: dlg.compact ? 15 : 18; font.bold: true; Layout.fillWidth: true }
            Text { visible: probe.running; text: Math.round(probe.progress * 100) + "%"; color: Theme.textDim; font.pixelSize: 12 }
        }

        // ---- Scelta delle prove ----
        ColumnLayout {
            visible: !probe.running && dlg.showPlan
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 8
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 13
                text: qsTr("A complete session of tests with the instrument: connection, readings, selection, panel, settings, non-regression of the app and performance. Automatic tests run by themselves; guided ones (✋) ask you to do something on the instrument or in the app. Nothing is written in the memory unless you allow the writes (✎), and each write asks again and puts back what was there. At the end what was chosen on the instrument is put back, and everything goes into a folder and a zip to send.")
            }
            RowLayout {
                spacing: 8
                Btn { text: qsTr("All"); onClicked: dlg.setAll(function(t) { return true }) }
                Btn { text: qsTr("Automatic only"); onClicked: dlg.setAll(function(t) { return !t.guided }) }
                Btn { text: qsTr("None"); onClicked: dlg.setAll(function(t) { return false }) }
                Check { text: qsTr("Allow the writes (F, H2)"); checked: dlg.writes; onToggled: dlg.writes = checked }
            }
            ListView {
                id: planList
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true; spacing: 6
                model: probe.plan
                ScrollBar.vertical: ScrollBar {}
                delegate: ColumnLayout {
                    id: ph
                    required property var modelData
                    width: planList.width - 12; spacing: 2
                    Text { text: ph.modelData.phase + " — " + ph.modelData.name; color: Theme.text; font.bold: true; font.pixelSize: 13; topPadding: 4 }
                    Repeater {
                        model: ph.modelData.tests
                        RowLayout {
                            id: trow
                            required property var modelData
                            Layout.fillWidth: true; spacing: 8
                            opacity: trow.modelData.writes && !dlg.writes ? 0.45 : 1
                            Check {
                                checked: !!dlg.chosen[trow.modelData.id] && (!trow.modelData.writes || dlg.writes)
                                enabled: !trow.modelData.writes || dlg.writes
                                text: trow.modelData.id + "  " + trow.modelData.title + (trow.modelData.guided ? "  ✋" : "") + (trow.modelData.writes ? "  ✎" : "")
                                onToggled: { var c = Object.assign({}, dlg.chosen); c[trow.modelData.id] = checked; dlg.chosen = c }
                            }
                            Text { text: trow.modelData.why; color: Theme.textDim; font.pixelSize: 12; elide: Text.ElideRight; Layout.fillWidth: true }
                            Text { text: trow.modelData.minutes + "′"; color: Theme.textDim; font.pixelSize: 12 }
                        }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 10
                Btn { primary: true; text: qsTr("Start the tests"); enabled: midi.online; onClicked: dlg.begin() }
                Text {
                    Layout.fillWidth: true; elide: Text.ElideRight; font.pixelSize: 12
                    color: dlg.note !== "" ? Theme.warn : Theme.textDim
                    text: dlg.note !== "" ? dlg.note : !midi.online ? qsTr("Connect the instrument (or the simulator) first.") : qsTr("About %n minute(s)", "", dlg.minutes)
                }
                Btn { text: qsTr("Results"); visible: probe.results.length > 0; onClicked: dlg.showPlan = false }
                Btn { text: qsTr("Close"); onClicked: dlg.close() }
            }
        }

        // ---- Prove in corso e risultati ----
        ColumnLayout {
            visible: probe.running || !dlg.showPlan
            Layout.fillWidth: true; Layout.fillHeight: !dlg.compact; spacing: 8
            RowLayout {
                Layout.fillWidth: true; spacing: 10
                Text { Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.text; font.pixelSize: 13; text: probe.status }
                Btn { text: qsTr("Stop"); visible: probe.running && !dlg.compact; onClicked: probe.cancel() }
            }
            ProgressBar { Layout.fillWidth: true; visible: probe.running; value: probe.progress; Accessible.name: qsTr("Progress of the tests") }

            // Domanda o ascolto della prova guidata
            Rectangle {
                visible: (probe.prompt.kind || "") !== ""
                Layout.fillWidth: true
                implicitHeight: promptCol.implicitHeight + 24
                radius: 8; color: Theme.infoBg; border.color: Theme.accent
                ColumnLayout {
                    id: promptCol
                    anchors.fill: parent; anchors.margins: 12; spacing: 8
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font.pixelSize: 14
                        text: (probe.prompt.kind === "listen" ? "👂 " : "✋ ") + (probe.prompt.text || "")
                    }
                    TextField {
                        id: answerText
                        visible: probe.prompt.kind === "ask" && (probe.prompt.input || false)
                        Layout.fillWidth: true
                        placeholderText: probe.prompt.placeholder || ""
                        onAccepted: probe.answer(0, text)
                        Accessible.name: placeholderText
                    }
                    Connections { target: probe; function onPromptChanged() { answerText.text = ""; if (answerText.visible) answerText.forceActiveFocus() } }
                    Text {
                        visible: probe.prompt.kind === "listen"
                        text: qsTr("Listening… %n message(s) received", "", probe.prompt.heard || 0)
                        color: Theme.textSoft; font.pixelSize: 12
                    }
                    Flow {
                        Layout.fillWidth: true; spacing: 8
                        Repeater {
                            model: probe.prompt.kind === "ask" ? (probe.prompt.choices || []) : []
                            Btn { required property int index; required property var modelData; text: modelData; primary: index === 0; onClicked: probe.answer(index, answerText.text) }
                        }
                        Btn { visible: probe.prompt.kind === "listen"; primary: true; text: qsTr("Done"); onClicked: probe.listenDone() }
                        Btn { visible: probe.prompt.kind === "listen"; text: qsTr("Listen again"); onClicked: probe.listenRestart() }
                    }
                }
            }

            // Conclusioni ed esiti
            ColumnLayout {
                Layout.fillWidth: true; spacing: 4
                visible: !dlg.compact && probe.conclusions.length > 0
                Text { text: qsTr("What follows"); color: Theme.text; font.bold: true; font.pixelSize: 14 }
                Repeater {
                    model: probe.conclusions
                    Text { required property var modelData; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font.pixelSize: 13; text: "• " + modelData }
                }
            }
            ListView {
                id: list
                visible: !dlg.compact
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true; spacing: 2
                model: probe.results
                ScrollBar.vertical: ScrollBar {}
                onCountChanged: positionViewAtEnd()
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
                            text: row.modelData.outcome === "ok" ? "✓" : row.modelData.outcome === "ko" ? "✗" : row.modelData.outcome === "partial" ? "~" : row.modelData.outcome === "skipped" ? "–" : "i"
                            color: row.modelData.outcome === "ok" ? Theme.ok : row.modelData.outcome === "ko" ? Theme.bad : row.modelData.outcome === "partial" ? Theme.warn : Theme.textDim
                            font.pixelSize: 15; font.bold: true; Layout.preferredWidth: 14
                            Accessible.name: row.modelData.outcome
                        }
                        Text { text: row.modelData.id; color: Theme.textDim; font.family: Theme.mono; font.pixelSize: 12; Layout.preferredWidth: 30 }
                        Text { text: row.modelData.title; color: Theme.text; font.pixelSize: 13; Layout.preferredWidth: 230; elide: Text.ElideRight }
                        Text { text: row.modelData.summary; color: Theme.textSoft; font.pixelSize: 12; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                visible: !dlg.compact
                Text {
                    Layout.fillWidth: true; elide: Text.ElideMiddle; color: dlg.note !== "" ? Theme.warn : Theme.textDim; font.pixelSize: 12
                    text: dlg.note !== "" ? dlg.note : probe.zipPath !== "" ? qsTr("To send: %1").arg(probe.zipPath) : probe.folder !== "" ? qsTr("Results: %1").arg(probe.folder) : ""
                }
                Btn { text: qsTr("Open the folder"); visible: probe.folder !== "" && !probe.running; onClicked: probe.openFolder() }
                Btn { text: qsTr("Copy the summary"); visible: probe.folder !== "" && !probe.running; onClicked: dlg.note = probe.copyReport() ? qsTr("Copied: paste it into your message.") : "" }
                Btn { text: qsTr("New session"); visible: !probe.running; onClicked: { dlg.note = ""; dlg.showPlan = true } }
                Btn { text: qsTr("Close"); enabled: !probe.running; onClicked: dlg.close() }
            }
        }
    }
}
