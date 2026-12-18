import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

// Controllo del catalogo (ARC-80, 18/12/2026): l'indice e la cartella vanno d'accordo? Serve quando il
// catalogo si apre da un'altra cartella o da un altro PC (copia incompleta, file spostati a mano).
// File mancanti o cambiati: si cercano per contenuto in una cartella (per esempio la copia originale)
// e si rimettono al loro posto, oppure si tolgono dall'indice (nel cestino, ripristinabili).
// I file in più si elencano soltanto. Mouse, tastiera, dito e penna.
Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 24, 820) : 780
    height: parent ? Math.min(parent.height - 24, 640) : 600
    modal: true; focus: true; padding: 16
    closePolicy: Popup.CloseOnEscape
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: DialogFrame {}

    property var report: ({ missing: [], changed: [], strays: [] })
    property string note: ""
    function refresh() { report = catalog.integrity() }
    onOpened: { note = ""; refresh(); okBtn.forceActiveFocus() }
    Connections { target: catalog; function onIntegrityChanged() { if (dlg.visible) dlg.refresh() } }
    Connections { target: catalog; function onResultChanged() { if (dlg.visible && catalog.lastResult !== "") dlg.note = catalog.lastResult } }

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: 34
        leftPadding: 12; rightPadding: 12
        contentItem: Text { text: b.text; color: b.primary && b.enabled ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: b.enabled ? 1 : 0.45 }
        background: Rectangle { radius: 6; color: b.primary && b.enabled ? Theme.accent : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.visualFocus ? Theme.text : (b.primary && b.enabled ? Theme.accent : Theme.borderStrong) }
    }
    FolderDialog {
        id: folderDlg
        title: qsTr("Folder with the original files")
        onAccepted: catalog.relinkFrom(selectedFolder)
    }

    ColumnLayout {
        anchors.fill: parent; spacing: 10
        Text { text: qsTr("Check the catalogue"); color: Theme.text; font.pixelSize: 18; font.bold: true }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim
            text: catalog.integrityChecking ? qsTr("Checking the files in %1…").arg(catalog.archivePath)
                : catalog.integrityProblems === 0 ? qsTr("Every file of the catalogue is in its folder (%1).").arg(catalog.archivePath)
                : qsTr("Some files of the catalogue are not in its folder (%1), or have changed. It happens when the catalogue is copied from another computer or folder and the copy is incomplete. Their sounds cannot be listened to or sent.").arg(catalog.archivePath)
        }
        ScrollView {
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true
            ColumnLayout {
                width: dlg.availableWidth - 16; spacing: 4
                Repeater {
                    model: [
                        { title: qsTr("Missing (%1)").arg(dlg.report.missing.length), rows: dlg.report.missing, color: Theme.bad },
                        { title: qsTr("Changed size (%1)").arg(dlg.report.changed.length), rows: dlg.report.changed, color: Theme.warn }
                    ]
                    delegate: ColumnLayout {
                        required property var modelData
                        visible: modelData.rows.length > 0
                        Layout.fillWidth: true; spacing: 2
                        Text { text: modelData.title; color: modelData.color; font.bold: true; topPadding: 6 }
                        Repeater {
                            model: modelData.rows.slice(0, 200)
                            delegate: Text {
                                required property var modelData
                                Layout.fillWidth: true; elide: Text.ElideMiddle; color: Theme.textSoft; font.pixelSize: 12
                                text: modelData.file + (modelData.package ? "  ·  " + modelData.package : "")
                            }
                        }
                        Text { visible: modelData.rows.length > 200; text: qsTr("… and %n more", "", modelData.rows.length - 200); color: Theme.textDim; font.pixelSize: 12 }
                    }
                }
                Text { visible: dlg.report.strays.length > 0; text: qsTr("Not in the catalogue (%1)").arg(dlg.report.strays.length); color: Theme.textSoft; font.bold: true; topPadding: 6 }
                Text {
                    visible: dlg.report.strays.length > 0
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                    text: qsTr("Files in the folder that the catalogue does not know. They are left as they are; to add them, import them.")
                }
                Repeater {
                    model: dlg.report.strays.slice(0, 100)
                    delegate: Text { required property string modelData; Layout.fillWidth: true; elide: Text.ElideMiddle; color: Theme.textSoft; font.pixelSize: 12; text: modelData }
                }
            }
        }
        Text { Layout.fillWidth: true; visible: catalog.busy && catalog.progressText !== ""; text: catalog.progressText; color: Theme.warn; elide: Text.ElideRight }
        Text { Layout.fillWidth: true; visible: dlg.note !== "" && !catalog.busy; text: dlg.note; color: Theme.textSoft; wrapMode: Text.WordWrap }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Btn {
                text: qsTr("Look in a folder…"); enabled: !catalog.busy && catalog.integrityProblems > 0
                onClicked: folderDlg.open()
                ToolTip.visible: hovered; ToolTip.delay: 500
                ToolTip.text: qsTr("For example the original copy of the catalogue: files are recognised by their content, also with other names")
            }
            Btn {
                text: qsTr("Take out of the catalogue…"); enabled: !catalog.busy && dlg.report.missing.length > 0
                onClicked: forgetConfirm.open()
            }
            Btn { text: qsTr("Open folder"); onClicked: catalog.openArchiveFolder() }
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Check again"); enabled: !catalog.busy && !catalog.integrityChecking; onClicked: catalog.checkIntegrity() }
            Btn { id: okBtn; text: qsTr("Close"); primary: true; onClicked: dlg.close() }
        }
    }
    Dialog {
        id: forgetConfirm
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 480
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        background: DialogFrame {}
        contentItem: Text {
            wrapMode: Text.WordWrap; color: Theme.text
            text: qsTr("Take the %n missing file(s) out of the catalogue, with their sounds? The entries go to the catalogue's bin and can be put back from there.", "", dlg.report.missing.length)
        }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: forgetConfirm.close() }
            Btn { text: qsTr("Take out"); primary: true; onClicked: { forgetConfirm.close(); catalog.forgetMissing() } }
            Item { implicitWidth: 8 }
        }
    }
}
