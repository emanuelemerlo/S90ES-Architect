import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// File identici nella cartella da importare (ARC-79, 16/12/2026): lo stesso file in più sottocartelle.
// Di ogni gruppo l'anteprima ne propone uno (pacchetto con più documenti, poi percorso più corto);
// qui si sceglie quale o quali importare, almeno uno per gruppo. Mouse, tastiera, dito e penna.
Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 24, 880) : 840
    height: parent ? Math.min(parent.height - 24, 720) : 660
    modal: true; focus: true; padding: 16
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: DialogFrame {}

    property var groups: []
    function refresh() { groups = catalog.sourceDuplicates() }
    onOpened: refresh()
    Connections { target: catalog; function onProposalChanged() { if (dlg.visible) dlg.refresh() } }
    // L'ultimo file scelto di un gruppo non si toglie: almeno uno si importa
    function canToggle(group, f) {
        if (!f.include) return true
        var n = 0
        for (var i = 0; i < group.files.length; ++i) if (group.files[i].include) n++
        return n > 1
    }
    readonly property int chosen: { var n = 0; for (var g = 0; g < groups.length; ++g) for (var i = 0; i < groups[g].files.length; ++i) if (groups[g].files[i].include) n++; return n }
    readonly property int total: { var n = 0; for (var g = 0; g < groups.length; ++g) n += groups[g].files.length; return n }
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
            Text { Layout.fillWidth: true; text: qsTr("Identical files in the folder"); color: Theme.text; font.pixelSize: 18; font.bold: true }
            Btn { text: qsTr("Done"); primary: true; onClicked: dlg.close() }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
            text: qsTr("The same file, byte for byte, is in more than one folder. Importing it more than once only multiplies its copies in the catalogue: of each group one is proposed. Tick the ones to import; at least one of each group is imported. Documents of a package left with no files are not imported again if the same document comes with another package.")
        }
        RowLayout {
            spacing: 8
            Text { Layout.fillWidth: true; color: Theme.textSoft; text: qsTr("%n group(s)", "", dlg.groups.length) + " · " + qsTr("%1 of %2 files to import").arg(dlg.chosen).arg(dlg.total) + " · " + qsTr("groups with none selected (MIDI, audio) are at the end") }
            Btn { text: qsTr("One of each"); onClicked: catalog.proposeDuplicates(true) }
            Btn { text: qsTr("Import all"); onClicked: catalog.proposeDuplicates(false) }
        }
        ListView {
            id: list
            Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 10
            model: dlg.groups
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                id: grp
                required property var modelData
                width: list.width - 12; radius: 6; color: Theme.surface; border.color: Theme.border
                implicitHeight: gcol.implicitHeight + 16
                ColumnLayout {
                    id: gcol
                    anchors.fill: parent; anchors.margins: 8; spacing: 2
                    Text {
                        Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.text; font.bold: true
                        text: qsTr("%1 · %n identical file(s)", "", grp.modelData.files.length).arg(grp.modelData.name) + " · " + dlg.kb(grp.modelData.size)
                              + (grp.modelData.selected ? "" : " · " + qsTr("none selected"))
                    }
                    Repeater {
                        model: grp.modelData.files
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true; spacing: 8
                            Check {
                                checked: modelData.include
                                enabled: dlg.canToggle(grp.modelData, modelData)
                                onToggled: catalog.setFileIncluded(modelData.index, checked)
                                Accessible.name: qsTr("Import %1").arg(modelData.rel)
                                ToolTip.visible: hovered && !enabled; ToolTip.delay: 400
                                ToolTip.text: qsTr("At least one file of the group is imported")
                            }
                            Text {
                                Layout.fillWidth: true; elide: Text.ElideMiddle; font.pixelSize: 12
                                color: modelData.include ? Theme.text : Theme.textDim
                                text: modelData.package + " · " + modelData.rel
                            }
                            Text {
                                font.pixelSize: 12
                                color: !modelData.packageIncluded ? Theme.textDim : modelData.include ? Theme.ok : Theme.textDim
                                text: !modelData.packageIncluded ? qsTr("package not imported") : modelData.include ? qsTr("imported") : qsTr("left out")
                            }
                        }
                    }
                }
            }
        }
    }
}
