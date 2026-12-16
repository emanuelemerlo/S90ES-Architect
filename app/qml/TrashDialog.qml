import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Cestino del catalogo (ARC-45, 15/12/2026): un elemento per ogni consolidamento, con data, scadenza,
// quanti file e suoni, i percorsi. «Ripristina» rimette file, cartelle e pacchetti; «Svuota il
// cestino» cancella tutto subito (con conferma). Si cancellano da soli dopo i giorni scelti.
Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 24, 820) : 780
    height: parent ? Math.min(parent.height - 24, 680) : 620
    modal: true; focus: true; padding: 16
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: DialogFrame {}

    property var batches: []
    property bool confirmEmpty: false
    function refresh() { batches = catalog.trashBatches(); confirmEmpty = false }
    onOpened: refresh()
    Connections { target: catalog; function onTrashChanged() { if (dlg.visible) dlg.refresh() } }
    function kb(n) { return n >= 1048576 ? (n / 1048576).toFixed(1) + " MB" : n > 0 ? Math.max(1, Math.round(n / 1024)) + " KB" : "0 KB" }

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: 34
        leftPadding: 12; rightPadding: 12
        contentItem: Text { text: b.text; color: b.primary && b.enabled ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: b.enabled ? 1 : 0.45 }
        background: Rectangle { radius: 6; color: b.primary && b.enabled ? Theme.accent : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.primary && b.enabled ? Theme.accent : Theme.borderStrong }
    }

    ColumnLayout {
        anchors.fill: parent; spacing: 10
        RowLayout {
            Text { Layout.fillWidth: true; text: qsTr("Catalogue bin"); color: Theme.text; font.pixelSize: 18; font.bold: true }
            Btn { text: qsTr("Close"); onClicked: dlg.close() }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
            text: qsTr("What was taken out when consolidating the catalogue. Copies imported together are extra entries of one file stored once: taking them out frees no space, the file stays for the copy kept. Files no longer used by any entry are moved here. Everything is deleted by itself after %n day(s) (Settings › Sound catalogue); until then it can be put back, with folders and packages.", "", catalog.trashDays)
        }
        Text {
            visible: dlg.batches.length === 0; Layout.fillWidth: true; color: Theme.textSoft; topPadding: 20
            text: qsTr("The bin is empty.")
        }
        ListView {
            id: list
            Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 8
            model: dlg.batches
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                id: item
                required property var modelData
                width: list.width - 12; radius: 6; color: Theme.surface; border.color: Theme.border
                implicitHeight: icol.implicitHeight + 16
                property bool expanded: false
                ColumnLayout {
                    id: icol
                    anchors.fill: parent; anchors.margins: 8; spacing: 4
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        Column {
                            Layout.fillWidth: true
                            Text { text: qsTr("Consolidated on %1").arg(item.modelData.date); color: Theme.text; font.bold: true }
                            Text {
                                width: parent.width; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12
                                // Voci tolte dal catalogo e file spostati qui sono cose diverse: le copie importate
                                // insieme puntano allo stesso file, che resta per la copia tenuta (16/12/2026)
                                text: qsTr("%n catalogue entry(ies)", "", item.modelData.files) + " · " + qsTr("%n sound copy(ies)", "", item.modelData.sounds)
                                      + (item.modelData.packages ? " · " + qsTr("%n package(s)", "", item.modelData.packages) : "")
                                      + " · " + (item.modelData.moved > 0 ? qsTr("%n file(s) moved here", "", item.modelData.moved) + " (" + dlg.kb(item.modelData.size) + ")"
                                                                           : qsTr("no file moved: they were extra entries of files that stay"))
                                      + " · " + qsTr("deleted on %1").arg(item.modelData.expires)
                            }
                        }
                        Btn { text: item.expanded ? qsTr("Hide files") : qsTr("Show files"); onClicked: item.expanded = !item.expanded }
                        Btn { text: qsTr("Put back"); enabled: !catalog.busy; onClicked: catalog.restoreTrash(item.modelData.id) }
                    }
                    Repeater {
                        model: item.expanded ? item.modelData.paths : []
                        delegate: Text {
                            required property var modelData
                            Layout.fillWidth: true; elide: Text.ElideMiddle; color: Theme.textSoft; font.pixelSize: 12
                            text: "• " + modelData
                        }
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 12
                color: dlg.confirmEmpty ? Theme.warn : Theme.textDim
                text: dlg.confirmEmpty ? qsTr("Everything in the bin is deleted for good. Continue?") : ""
            }
            Btn { visible: dlg.confirmEmpty; text: qsTr("Cancel"); onClicked: dlg.confirmEmpty = false }
            Btn {
                text: dlg.confirmEmpty ? qsTr("Delete for good") : qsTr("Empty the bin")
                enabled: dlg.batches.length > 0
                primary: dlg.confirmEmpty
                onClicked: { if (dlg.confirmEmpty) { catalog.emptyTrash(); dlg.confirmEmpty = false } else dlg.confirmEmpty = true }
            }
        }
    }
}
