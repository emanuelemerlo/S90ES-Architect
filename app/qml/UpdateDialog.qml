import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Aggiornamenti (specifica 13): versione nuova con le sue note, scaricamento verificato e installazione.
// Anche «già aggiornata», errori e, dopo un aggiornamento, le novità della versione installata (UPD-12).
Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 24, 720) : 680
    height: parent ? Math.min(parent.height - 24, showNotes ? 620 : implicitHeight) : 560
    modal: true; focus: true; padding: 20
    Overlay.modal: Rectangle { color: Theme.scrim }
    closePolicy: busy ? Popup.NoAutoClose : (Popup.CloseOnEscape | Popup.CloseOnPressOutside)
    background: DialogFrame {}

    property bool whatsNew: false   // novità della versione appena installata
    readonly property string st: updater.state
    readonly property bool busy: st === "checking" || st === "downloading"
    readonly property bool showNotes: whatsNew || st === "available" || st === "downloading" || st === "ready"
    // UPD-05: niente installazione mentre lo strumento lavora o il player suona
    readonly property string blocker: librarian.busy ? qsTr("A transfer with the instrument is running: wait for it to finish.")
        : player.state === "playing" ? qsTr("The MIDI Player is playing: stop it first.") : ""

    function showWhatsNew() { whatsNew = true; open() }
    function showCheck() { whatsNew = false; open(); if (!busy) updater.check() }
    function showFound() { whatsNew = false; open() }
    onClosed: if (whatsNew) { updater.whatsNewSeen(); whatsNew = false }

    function size(b) { return b >= 1048576 ? qsTr("%1 MB").arg((b / 1048576).toFixed(1)) : qsTr("%1 KB").arg(Math.max(1, Math.round(b / 1024))) }

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: appSettings.touchMode ? 40 : 32
        contentItem: Text { text: b.text; color: b.primary ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; leftPadding: 12; rightPadding: 12; opacity: b.enabled ? 1 : 0.4 }
        background: Rectangle { radius: 6; color: b.primary ? Theme.accent : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.primary ? Theme.accent : Theme.borderStrong; opacity: b.enabled ? 1 : 0.5 }
    }

    ColumnLayout {
        anchors.fill: parent; spacing: 12
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font.pixelSize: 18; font.bold: true
            text: dlg.whatsNew ? qsTr("What's new in version %1").arg(updater.currentVersion)
                : dlg.st === "checking" ? qsTr("Checking for updates…")
                : dlg.st === "uptodate" ? qsTr("S90ES Architect is up to date")
                : dlg.st === "error" ? qsTr("Update")
                : updater.rollingBack ? qsTr("Going back to version %1").arg(updater.latestVersion)
                : qsTr("Version %1 is available").arg(updater.latestVersion)
        }
        Text {
            visible: !dlg.whatsNew
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: dlg.st === "error" ? Theme.warn : Theme.textSoft; font.pixelSize: 14
            text: dlg.st === "uptodate" ? qsTr("You have version %1, the newest for the channel you chose (%2).").arg(updater.currentVersion).arg(updater.channel === "preview" ? qsTr("including betas") : qsTr("final versions only"))
                : dlg.st === "error" ? updater.error
                : dlg.st === "checking" ? qsTr("The app only reads the list of releases on GitHub: it sends nothing about you or your computer.")
                : dlg.st === "ready" ? (Qt.platform.os === "windows" ? qsTr("The update is downloaded and verified. It is installed when you close the app.") : qsTr("The update is installed. It starts the next time you open the app."))
                : qsTr("You have version %1.").arg(updater.currentVersion) + (updater.assetSize > 0 ? " " + qsTr("Package: %1 (%2).").arg(updater.assetName).arg(dlg.size(updater.assetSize)) : "")
        }
        // Note della release (Markdown di GitHub)
        Rectangle {
            visible: dlg.showNotes
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 120
            radius: 8; color: Theme.surface2; border.color: Theme.border
            ScrollView {
                anchors.fill: parent; anchors.margins: 10
                contentWidth: availableWidth; clip: true
                Text {
                    width: parent.width; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 13
                    textFormat: Text.MarkdownText; linkColor: Theme.accent
                    onLinkActivated: function(l) { Qt.openUrlExternally(l) }
                    text: dlg.whatsNew ? updater.whatsNew : (updater.notes !== "" ? updater.notes : qsTr("No release notes."))
                }
            }
        }
        ProgressBar {
            visible: dlg.st === "downloading"
            Layout.fillWidth: true; from: 0; to: 1; value: updater.progress
        }
        Text {
            visible: dlg.st === "available" && dlg.blocker !== ""
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.warn; font.pixelSize: 13; text: dlg.blocker
        }
        Text {
            visible: dlg.st === "available" && !updater.inPlace
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
            text: updater.viaPip ? qsTr("Installed with pip: update from a terminal with “pipx upgrade s90es-architect” (or “pip install -U s90es-architect”).")
                : Qt.platform.os === "osx" ? qsTr("On macOS the new version is downloaded by the browser: open the disk image and drag the app into Applications.")
                : Qt.platform.os === "windows" ? qsTr("This copy of the app is the portable version: the new one is downloaded by the browser. With the installer, the app can update itself.")
                : qsTr("The new version is downloaded by the browser. With the AppImage, the app can update itself.")
        }
        Check {
            visible: dlg.st === "available" && updater.inPlace
            text: qsTr("From now on, update automatically (download now, install when the app closes)")
            checked: updater.mode === "auto"
            onToggled: updater.mode = checked ? "auto" : "ask"
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Btn { visible: dlg.st === "available"; text: qsTr("Skip this version"); onClicked: { updater.skipVersion(); dlg.close() } }
            Btn { visible: dlg.st === "downloading"; text: qsTr("Cancel"); onClicked: updater.cancelDownload() }
            Btn { visible: dlg.st === "available" && updater.pageUrl !== ""; text: qsTr("Release page"); onClicked: Qt.openUrlExternally(updater.pageUrl) }
            Item { Layout.fillWidth: true }
            Btn {
                visible: dlg.st === "available" || dlg.st === "uptodate" || dlg.st === "error" || dlg.st === "ready" || dlg.whatsNew
                enabled: !dlg.busy
                text: dlg.st === "available" && !dlg.whatsNew ? qsTr("Later") : qsTr("Close")
                onClicked: dlg.close()
            }
            Btn {
                visible: dlg.st === "available" && !dlg.whatsNew && !updater.viaPip
                enabled: dlg.blocker === ""
                primary: true
                text: updater.inPlace ? qsTr("Update now") : qsTr("Download")
                onClicked: updater.download(true)
            }
            Btn {
                visible: dlg.st === "ready" && Qt.platform.os === "windows"
                primary: true; text: qsTr("Close and install now")
                onClicked: updater.download(true)
            }
        }
    }
}
