import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Visualizzatore dei log (EDC-59). Si apre sulla sezione «Avvisi ed errori» di tutti i giorni
// conservati, così i problemi si vedono senza cercarli; «Tutto il giorno» mostra un giorno intero,
// con la ricerca e, a richiesta, il traffico MIDI. Le righe si scelgono e si copiano.
Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 24, 1100) : 1000
    height: parent ? Math.min(parent.height - 24, 760) : 700
    modal: true; focus: true; padding: 16
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: DialogFrame {}

    property bool problemsView: true
    property string day: ""       // sessione (o giorno, per i file di prima)
    property var ids: []
    property var rows: []
    property var picked: []        // indici scelti
    readonly property int rowH: appSettings.touchMode ? 44 : 26

    function reload() {
        picked = []
        if (problemsView) rows = logViewer.problems(1000)
        else rows = day === "" ? [] : logViewer.entries(day, levelBox.currentIndex === 1 ? "warning" : "", midiCheck.checked, search.text, 3000)
    }
    function openProblems() { problemsView = true; open() }
    onOpened: {
        var d = logViewer.days()
        ids = d
        // «2026-12-17_09-22-47» → «2026-12-17 09:22:47» (i file di prima hanno solo il giorno)
        dayBox.model = d.map(function(s) { return s.length > 10 ? s.substring(0, 10) + " " + s.substring(11).replace(/-/g, ":") : s })
        day = d.length ? d[0] : ""
        dayBox.currentIndex = 0
        reload()
    }
    onProblemsViewChanged: if (opened) reload()

    function levelName(l) {
        return l === "error" ? qsTr("Error") : l === "warning" ? qsTr("Warning") : l === "debug" ? qsTr("Detail") : qsTr("Info")
    }
    function levelColor(l) { return l === "error" ? Theme.bad : l === "warning" ? Theme.warn : Theme.textDim }
    function togglePick(i, add, range) {
        var p = add ? picked.slice() : []
        if (range && picked.length) {
            var a = picked[picked.length - 1], lo = Math.min(a, i), hi = Math.max(a, i)
            for (var k = lo; k <= hi; k++) if (p.indexOf(k) < 0) p.push(k)
        } else {
            var at = p.indexOf(i)
            if (at >= 0 && add) p.splice(at, 1); else p.push(i)
        }
        picked = p
    }
    function pickedRows() {
        var src = picked.length ? picked.slice().sort(function(a, b) { return a - b }) : rows.map(function(_, i) { return i })
        return src.map(function(i) { return rows[i] })
    }

    component Combo: ComboBox {
        id: c
        implicitHeight: appSettings.touchMode ? 40 : 30
        contentItem: Text { leftPadding: 10; text: c.displayText; color: Theme.text; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
        background: Rectangle { radius: 6; color: Theme.surface2; border.color: c.activeFocus ? Theme.accent : Theme.borderStrong }
    }
    component Btn: Button {
        id: b
        property bool on: false
        implicitHeight: appSettings.touchMode ? 40 : 30
        contentItem: Text { text: b.text; color: b.on ? Theme.accentText : Theme.text; font.bold: b.on; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; leftPadding: 12; rightPadding: 12; opacity: b.enabled ? 1 : 0.4 }
        background: Rectangle { radius: 6; color: b.on ? Theme.accent : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.on ? Theme.accent : Theme.borderStrong }
    }

    contentItem: ColumnLayout {
        spacing: 10
        RowLayout {
            spacing: 8
            Text { text: qsTr("Log"); color: Theme.text; font.pixelSize: 18; font.bold: true; Layout.rightMargin: 12 }
            Btn { text: qsTr("Warnings and errors"); on: dlg.problemsView; onClicked: dlg.problemsView = true }
            Btn { text: qsTr("Whole session"); on: !dlg.problemsView; onClicked: dlg.problemsView = false }
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Open folder"); onClicked: appSettings.openLogFolder() }
            Btn { text: qsTr("Close"); onClicked: dlg.close() }
        }
        // Filtri del giorno
        RowLayout {
            visible: !dlg.problemsView
            spacing: 8
            Combo {
                id: dayBox
                implicitWidth: 190
                onActivated: function(i) { dlg.day = dlg.ids[i]; dlg.reload() }
                Accessible.name: qsTr("Session")
            }
            Combo {
                id: levelBox
                implicitWidth: 200
                model: [qsTr("All messages"), qsTr("Warnings and errors")]
                onActivated: dlg.reload()
                Accessible.name: qsTr("Level")
            }
            TextField {
                id: search
                Layout.fillWidth: true; implicitHeight: appSettings.touchMode ? 40 : 30
                placeholderText: qsTr("Search")
                color: Theme.text; placeholderTextColor: Theme.textDim; selectByMouse: true
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: search.activeFocus ? Theme.accent : Theme.borderStrong }
                onTextChanged: searchDelay.restart()
                Timer { id: searchDelay; interval: 300; onTriggered: dlg.reload() }
            }
            Check { id: midiCheck; text: qsTr("MIDI traffic"); onToggled: dlg.reload() }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12
            text: dlg.problemsView
                  ? (dlg.rows.length ? qsTr("%n warning(s) and error(s) in the days kept, newest first.", "", dlg.rows.length)
                                     : qsTr("No warnings or errors in the days kept."))
                  : qsTr("%n message(s), newest first. Click a row to choose it, Ctrl+click or Shift+click for more.", "", dlg.rows.length)
        }
        // Righe
        Rectangle {
            Layout.fillWidth: true; Layout.fillHeight: true
            radius: 8; color: Theme.surface; border.color: Theme.border
            ListView {
                id: list
                anchors.fill: parent; anchors.margins: 4
                clip: true
                model: dlg.rows
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle {
                    id: r
                    required property var modelData
                    required property int index
                    readonly property bool chosen: dlg.picked.indexOf(index) >= 0
                    width: list.width - 10
                    height: Math.max(dlg.rowH, txt.implicitHeight + 8)
                    radius: 4
                    color: chosen ? Theme.surface2 : (rma.containsMouse ? Theme.hover : "transparent")
                    border.color: chosen ? Theme.accent : "transparent"
                    MouseArea {
                        id: rma; anchors.fill: parent; hoverEnabled: true
                        onClicked: function(m) { dlg.togglePick(r.index, (m.modifiers & Qt.ControlModifier) !== 0, (m.modifiers & Qt.ShiftModifier) !== 0) }
                    }
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 6; anchors.rightMargin: 6
                        spacing: 8
                        Text { visible: dlg.problemsView; text: r.modelData.day || ""; color: Theme.textDim; font.family: Theme.mono; font.pixelSize: 11; Layout.preferredWidth: 76; Layout.alignment: Qt.AlignTop; topPadding: 4 }
                        Text { text: r.modelData.time; color: Theme.textDim; font.family: Theme.mono; font.pixelSize: 11; Layout.preferredWidth: 84; Layout.alignment: Qt.AlignTop; topPadding: 4 }
                        // livello: parola e colore, non il solo colore
                        Rectangle {
                            Layout.preferredWidth: 72; Layout.preferredHeight: 18; Layout.alignment: Qt.AlignTop; Layout.topMargin: 3
                            radius: 3; color: "transparent"; border.color: dlg.levelColor(r.modelData.level)
                            Text { anchors.centerIn: parent; text: dlg.levelName(r.modelData.level); color: dlg.levelColor(r.modelData.level); font.pixelSize: 11; font.bold: r.modelData.level === "error" }
                        }
                        Text { text: r.modelData.category + " · " + r.modelData.event; color: Theme.text; font.pixelSize: 12; Layout.preferredWidth: 220; elide: Text.ElideRight; Layout.alignment: Qt.AlignTop; topPadding: 4 }
                        Text {
                            id: txt
                            Layout.fillWidth: true; Layout.alignment: Qt.AlignTop; topPadding: 4
                            text: r.modelData.text + (r.modelData.truncated ? "\n" + qsTr("(%n older message(s) not shown)", "", r.modelData.truncated) : "")
                            color: Theme.textSoft; font.pixelSize: 12; font.family: Theme.mono
                            wrapMode: Text.WrapAnywhere; maximumLineCount: r.chosen ? 40 : 2; elide: Text.ElideRight
                        }
                    }
                }
            }
        }
        RowLayout {
            spacing: 8
            Btn {
                text: dlg.picked.length ? qsTr("Copy the chosen rows") : qsTr("Copy all")
                enabled: dlg.rows.length > 0
                onClicked: { logViewer.copy(dlg.pickedRows()); note.text = qsTr("Copied: paste it into your report.") }
            }
            Btn { text: qsTr("Report a problem…"); visible: typeof bugReport !== "undefined"; onClicked: { dlg.close(); bugReport.open() } }
            Text { id: note; color: Theme.textSoft; font.pixelSize: 12; Layout.fillWidth: true }
            Btn { text: qsTr("Refresh"); onClicked: dlg.reload() }
        }
    }
}
