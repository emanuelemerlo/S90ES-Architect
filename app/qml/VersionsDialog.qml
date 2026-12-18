import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Versioni di una libreria (ARC-81, 18/12/2026). Dalla più recente: data, provenienza, cosa cambia
// rispetto alla precedente (riassunto automatico, con i nomi a richiesta) e una nota dell'utente.
// Le versioni precedenti non compaiono tra i suoni: si possono guardare («Mostra i suoni»), rendere
// di nuovo attuali o eliminare. In fondo le varianti nate dalla libreria. Mouse, tastiera, dito e penna.
Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 24, 760) : 760
    height: parent ? Math.min(parent.height - 24, 640) : 600
    modal: true; focus: true; padding: 16
    closePolicy: Popup.CloseOnEscape
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: DialogFrame {}

    property int packageId: 0
    property string title: ""
    property var versions: []
    property int open_: -1          // versione con l'elenco dei nomi aperto
    signal showSounds(int id)

    function openFor(id, name) { packageId = id; title = name; open_ = -1; refresh(); open() }
    function refresh() { versions = catalog.packageVersions(packageId) }
    onOpened: closeBtn.forceActiveFocus()
    Connections { target: catalog; function onCatalogChanged() { if (dlg.visible) dlg.refresh() } }

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: 32
        leftPadding: 12; rightPadding: 12
        contentItem: Text { text: b.text; color: b.primary && b.enabled ? Theme.accentText : Theme.text; font.bold: b.primary; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: b.enabled ? 1 : 0.45 }
        background: Rectangle { radius: 6; color: b.primary && b.enabled ? Theme.accent : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.visualFocus ? Theme.text : (b.primary && b.enabled ? Theme.accent : Theme.borderStrong) }
    }

    function kindText(v) {
        return v.kind === "update" ? qsTr("Update of %1").arg(v.added)
             : v.kind === "variant" ? qsTr("Variant created on %1").arg(v.added)
             : qsTr("First import, %1").arg(v.added)
    }

    contentItem: ColumnLayout {
        spacing: 10
        Text { text: qsTr("Versions of “%1”").arg(dlg.title); color: Theme.text; font.pixelSize: 17; font.bold: true; Layout.fillWidth: true; elide: Text.ElideRight }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
            text: qsTr("Only the current version appears among the sounds. The others stay here: you can look at their sounds, make one current again or delete it. Files identical between versions are stored once.")
        }
        ListView {
            id: list
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true; spacing: 8
            model: dlg.versions
            ScrollBar.vertical: ScrollBar { }
            delegate: Rectangle {
                id: card
                required property var modelData
                required property int index
                readonly property bool link: modelData.kind === "variantLink"
                width: list.width - 12
                height: col.implicitHeight + 16
                radius: 8; color: Theme.surface2
                border.color: modelData.current && !link ? Theme.ok : Theme.border
                ColumnLayout {
                    id: col
                    x: 10; y: 8; width: parent.width - 20; spacing: 6
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        Text {
                            Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.text; font.bold: true
                            text: card.link ? qsTr("Variant “%1”, created on %2").arg(card.modelData.name).arg(card.modelData.added) : dlg.kindText(card.modelData)
                        }
                        Rectangle {
                            visible: card.modelData.current && !card.link
                            implicitWidth: cur.implicitWidth + 16; implicitHeight: 20; radius: 10; color: Theme.okBg
                            Text { id: cur; anchors.centerIn: parent; text: qsTr("current"); color: Theme.ok; font.pixelSize: 11; font.bold: true }
                        }
                    }
                    Text {
                        visible: !card.link
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12
                        text: (card.modelData.summary ? card.modelData.summary + " " : "") + qsTr("%1 sounds.").arg(card.modelData.sounds)
                              + (card.modelData.source ? " " + qsTr("From: %1").arg(card.modelData.source) : "")
                    }
                    Text {
                        visible: !card.link && (card.modelData.missing || []).length > 0
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.warn; font.pixelSize: 12
                        text: qsTr("No longer in the source folder: %1").arg((card.modelData.missing || []).join(", "))
                    }
                    // Nomi dei suoni aggiunti, modificati e tolti, a richiesta
                    Text {
                        visible: dlg.open_ === card.index
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                        text: {
                            var m = card.modelData, out = []
                            if ((m.addedNames || []).length) out.push(qsTr("Added: %1").arg(m.addedNames.join(", ")))
                            if ((m.changedNames || []).length) out.push(qsTr("Changed: %1").arg(m.changedNames.join(", ")))
                            if ((m.removedNames || []).length) out.push(qsTr("Removed: %1").arg(m.removedNames.join(", ")))
                            return out.join("\n")
                        }
                    }
                    TextField {
                        Layout.fillWidth: true
                        visible: !card.link
                        placeholderText: qsTr("Note: what this version is for (optional)")
                        text: card.modelData.note || ""
                        color: Theme.text; font.pixelSize: 12
                        background: Rectangle { radius: 5; color: Theme.surface; border.color: parent.activeFocus ? Theme.accent : Theme.border }
                        onEditingFinished: catalog.setVersionNote(card.modelData.id, text)
                        Accessible.name: qsTr("Note on this version")
                    }
                    RowLayout {
                        spacing: 6
                        Btn {
                            text: qsTr("Show the sounds")
                            onClicked: { dlg.showSounds(card.modelData.id); dlg.close() }
                        }
                        Btn {
                            visible: !card.link && ((card.modelData.addedNames || []).length + (card.modelData.changedNames || []).length + (card.modelData.removedNames || []).length) > 0
                            text: dlg.open_ === card.index ? qsTr("Hide the names") : qsTr("Show the names")
                            onClicked: dlg.open_ = dlg.open_ === card.index ? -1 : card.index
                        }
                        Btn {
                            visible: !card.modelData.current && !card.link
                            text: qsTr("Make current")
                            enabled: !catalog.busy
                            onClicked: catalog.makeVersionCurrent(card.modelData.id)
                        }
                        Btn {
                            visible: !card.modelData.current && !card.link
                            text: qsTr("Delete…")
                            enabled: !catalog.busy
                            onClicked: { delConfirm.version = card.modelData; delConfirm.open() }
                        }
                    }
                }
            }
        }
        RowLayout {
            Item { Layout.fillWidth: true }
            Btn { id: closeBtn; text: qsTr("Close"); primary: true; onClicked: dlg.close() }
        }
    }

    Dialog {
        id: delConfirm
        property var version: ({})
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        title: qsTr("Delete this version?")
        standardButtons: Dialog.Cancel | Dialog.Ok
        Label {
            width: 380; wrapMode: Text.WordWrap
            text: qsTr("“%1” goes back to how it is in the other versions. The files only this version uses are deleted from the archive; the original files in your folders are not touched.").arg(dlg.title)
        }
        onAccepted: catalog.removeVersion(version.id)
    }
}
