import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Segnalare un problema. L'app non apre issue da sola (servirebbe una chiave segreta nel programma):
// prepara il rapporto e lo porta su GitHub già compilato (serve un account), per email se il rilascio
// ha un indirizzo, oppure negli appunti. Il registro di oggi si allega a parte (dalla cartella dei log).
Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 24, 760) : 720
    height: parent ? Math.min(parent.height - 24, 760) : 700
    modal: true; focus: true; padding: 18
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: DialogFrame {}

    property string notice: ""
    onOpened: { notice = ""; what.text = ""; steps.text = ""; expected.text = ""; what.forceActiveFocus() }

    function report(withLog) {
        var t = "## " + qsTr("What happened") + "\n" + what.text.trim() + "\n\n"
        if (steps.text.trim() !== "") t += "## " + qsTr("Steps to reproduce") + "\n" + steps.text.trim() + "\n\n"
        if (expected.text.trim() !== "") t += "## " + qsTr("What I expected") + "\n" + expected.text.trim() + "\n\n"
        t += "## " + qsTr("System") + "\n" + appSettings.systemReport() + "\n" + qsTr("MIDI") + ": " + midi.stateText + "\n"
        if (withLog && includeLog.checked) {
            var tail = appSettings.logTail(40)
            if (tail !== "") t += "\n## " + qsTr("Last lines of the log") + "\n```\n" + tail + "\n```\n"
        }
        return t
    }
    function title() {
        var line = what.text.trim().split("\n")[0]
        return line.length > 80 ? line.substring(0, 77) + "…" : line
    }
    // Il link di GitHub ha un limite di lunghezza: il rapporto si accorcia se serve
    function githubUrl() {
        var body = report(true)
        if (body.length > 5500) body = body.substring(0, 5500) + "\n…"
        return appSettings.repositoryUrl + "/issues/new?labels=bug&title=" + encodeURIComponent(title()) + "&body=" + encodeURIComponent(body)
    }
    function mailUrl() {
        var body = report(true)
        if (body.length > 1800) body = body.substring(0, 1800) + "\n…"
        return "mailto:" + appSettings.reportEmail + "?subject=" + encodeURIComponent("S90ES Architect: " + title()) + "&body=" + encodeURIComponent(body)
    }

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: appSettings.touchMode ? 40 : 32
        contentItem: Text { text: b.text; color: b.primary ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; leftPadding: 10; rightPadding: 10; opacity: b.enabled ? 1 : 0.4 }
        background: Rectangle { radius: 6; color: b.primary ? Theme.accent : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.primary ? Theme.accent : Theme.borderStrong; opacity: b.enabled ? 1 : 0.6 }
    }
    component Field: ColumnLayout {
        property alias text: area.text
        property alias placeholder: area.placeholderText
        property string label
        property real minH: 70
        spacing: 4
        Text { text: parent.label; color: Theme.textSoft; font.pixelSize: 13 }
        ScrollView {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: parent.minH
            TextArea {
                id: area
                wrapMode: TextArea.Wrap; color: Theme.text; placeholderTextColor: Theme.textDim; font.pixelSize: 13
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: area.activeFocus ? Theme.accent : Theme.borderStrong }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent; spacing: 10
        Text { text: qsTr("Report a problem"); color: Theme.text; font.pixelSize: 17; font.bold: true }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12
            text: appSettings.reportEmail !== ""
                  ? qsTr("Describe the problem: the report goes to the project on GitHub (you need a GitHub account) or by e-mail. Version, system and the last lines of the log are added for you.")
                  : qsTr("Describe the problem: the report goes to the project on GitHub (you need a GitHub account), or you can copy it. Version, system and the last lines of the log are added for you.")
        }
        Field { id: what; Layout.fillWidth: true; Layout.fillHeight: true; label: qsTr("What happened?"); minH: 90; placeholder: qsTr("For example: choosing a voice for part 5 in the Multi mixer, the instrument kept the piano") }
        Field { id: steps; Layout.fillWidth: true; Layout.preferredHeight: 110; label: qsTr("How to make it happen again (optional)"); placeholder: qsTr("1. …\n2. …") }
        Field { id: expected; Layout.fillWidth: true; Layout.preferredHeight: 80; label: qsTr("What you expected (optional)") }
        Check { id: includeLog; text: qsTr("Add the last lines of this session's log (no personal data: MIDI messages and app events)"); checked: true }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
            text: qsTr("For a problem with the instrument, also attach today's whole log: Open the log folder shows it, and you can drag it into the GitHub page or the e-mail.")
        }
        Text { visible: dlg.notice !== ""; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.ok; text: dlg.notice }
        Flow {
            Layout.fillWidth: true; spacing: 8
            Btn { text: qsTr("Open the log folder"); onClicked: appSettings.openLogFolder() }
            Btn { text: qsTr("Copy the report"); enabled: what.text.trim() !== ""
                  onClicked: { panelCopy.text = dlg.report(true); panelCopy.selectAll(); panelCopy.copy(); dlg.notice = qsTr("Report copied: paste it where you prefer.") } }
            Btn { visible: appSettings.reportEmail !== ""; text: qsTr("Send by e-mail"); enabled: what.text.trim() !== ""
                  onClicked: { Qt.openUrlExternally(dlg.mailUrl()); dlg.notice = qsTr("Your e-mail program opens with the report: attach the log if you saved it.") } }
            Btn { text: qsTr("Open on GitHub"); primary: true; enabled: what.text.trim() !== ""
                  onClicked: { Qt.openUrlExternally(dlg.githubUrl()); dlg.notice = qsTr("The GitHub page opens in your browser with the report filled in: check it and press Submit new issue.") } }
            Btn { text: qsTr("Close"); onClicked: dlg.close() }
        }
    }
    TextEdit { id: panelCopy; visible: false }
}
