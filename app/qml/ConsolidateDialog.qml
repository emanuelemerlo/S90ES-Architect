import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Consolidamento del catalogo (ARC-45, 15/12/2026): file identici byte per byte presenti più volte,
// per esempio lo stesso pacchetto in due cartelle. Di ogni gruppo si propone di tenerne uno (il
// pacchetto con più documenti, poi il primo importato) e di togliere gli altri; la scelta si cambia
// con le caselle, ma almeno uno per gruppo resta. I file tolti vanno nel cestino del catalogo con le
// cartelle rimaste vuote; preferiti, valutazioni, commenti e raccolte restano sui suoni (sono gli
// stessi). Si usa con mouse, tastiera, dito o penna.
Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 24, 900) : 860
    height: parent ? Math.min(parent.height - 24, 760) : 700
    modal: true; focus: true; padding: 16
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: DialogFrame {}

    property string soundKey: ""        // vuoto: tutto il catalogo
    property string soundName: ""
    property var groups: []
    property var chosen: ({})           // id del file -> true se si toglie
    property var result: null
    readonly property int chosenCount: { var n = 0; for (var k in chosen) if (chosen[k]) n++; return n }

    function openFor(key, name) {
        soundKey = key || ""
        soundName = name || ""
        result = null
        groups = catalog.redundantGroups(soundKey)
        var c = {}
        for (var g = 0; g < groups.length; ++g)
            for (var f = 0; f < groups[g].files.length; ++f)
                c[groups[g].files[f].id] = !groups[g].files[f].keep
        chosen = c
        open()
    }
    // Nessun gruppo resta senza file: l'ultimo non scelto non si può togliere
    function canToggle(group, id) {
        if (chosen[id]) return true
        var left = 0
        for (var f = 0; f < group.files.length; ++f) if (!chosen[group.files[f].id]) left++
        return left > 1
    }
    function toggle(id) { var c = Object.assign({}, chosen); c[id] = !c[id]; chosen = c }
    function setAll(proposed) {
        var c = {}
        for (var g = 0; g < groups.length; ++g)
            for (var f = 0; f < groups[g].files.length; ++f)
                c[groups[g].files[f].id] = proposed ? !groups[g].files[f].keep : false
        chosen = c
    }
    function apply() {
        var ids = []
        for (var k in chosen) if (chosen[k]) ids.push(Number(k))
        result = catalog.consolidate(ids)
        groups = catalog.redundantGroups(soundKey)
        chosen = ({})
    }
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
            Text {
                Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.text; font.pixelSize: 18; font.bold: true
                text: dlg.soundKey ? qsTr("Identical files with “%1”").arg(dlg.soundName) : qsTr("Consolidate the catalogue")
            }
            Btn { text: qsTr("Close"); onClicked: dlg.close() }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
            text: qsTr("These files are identical byte for byte: the same file imported from more than one folder. Of each group one stays; the ticked ones leave the catalogue and go to its bin, with the folders left empty and the identical documents of a package left without files. Files that only share some sounds are never touched. Favourites, ratings, comments and collections stay: the sounds are the same.")
        }
        // Risultato dell'ultima operazione
        Rectangle {
            Layout.fillWidth: true; visible: dlg.result !== null && dlg.result.files !== undefined
            implicitHeight: resCol.implicitHeight + 16; radius: 6; color: Theme.surface2; border.color: Theme.ok
            ColumnLayout {
                id: resCol
                anchors.fill: parent; anchors.margins: 8; spacing: 2
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text
                    text: dlg.result ? qsTr("%n catalogue entry(ies) taken out", "", dlg.result.files) + " · " + qsTr("%n sound copy(ies)", "", dlg.result.sounds)
                                       + " · " + (dlg.result.moved > 0 ? qsTr("%n file(s) moved to the bin", "", dlg.result.moved) : qsTr("no file to move: the copies shared the same file"))
                                       + (dlg.result.packages ? " · " + qsTr("%n empty package(s) removed", "", dlg.result.packages) : "") : ""
                }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12
                    visible: dlg.result && dlg.result.folders && dlg.result.folders.length > 0
                    text: dlg.result && dlg.result.folders ? qsTr("Folders left empty: %1").arg(dlg.result.folders.join(", ")) : ""
                }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12
                    text: qsTr("Everything can be put back from the bin for %n day(s).", "", catalog.trashDays)
                }
            }
        }
        RowLayout {
            spacing: 8; visible: dlg.groups.length > 0
            Text { Layout.fillWidth: true; color: Theme.textSoft; text: qsTr("%n group(s) of identical files", "", dlg.groups.length) + " · " + qsTr("%n chosen to take out", "", dlg.chosenCount) }
            Btn { text: qsTr("Proposed choice"); onClicked: dlg.setAll(true) }
            Btn { text: qsTr("Keep all"); onClicked: dlg.setAll(false) }
        }
        Text {
            visible: dlg.groups.length === 0; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; topPadding: 20
            text: dlg.soundKey ? qsTr("No identical files left for this sound: its copies are in different files.") : qsTr("No identical files: the catalogue is already consolidated.")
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
                    }
                    Repeater {
                        model: grp.modelData.files
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true; spacing: 8
                            Check {
                                checked: dlg.chosen[modelData.id] === true
                                enabled: dlg.canToggle(grp.modelData, modelData.id)
                                onToggled: dlg.toggle(modelData.id)
                                Accessible.name: qsTr("Take out %1").arg(modelData.path)
                                ToolTip.visible: hovered && !enabled; ToolTip.delay: 400
                                ToolTip.text: qsTr("At least one file of the group stays")
                            }
                            Text {
                                Layout.fillWidth: true; elide: Text.ElideMiddle; font.pixelSize: 12
                                color: dlg.chosen[modelData.id] ? Theme.textDim : Theme.text
                                font.strikeout: dlg.chosen[modelData.id] === true
                                // Le copie importate insieme puntano allo stesso file del catalogo: le distingue l'origine
                                text: modelData.package + " · " + qsTr("from %1").arg(modelData.original)
                                ToolTip.visible: tma.containsMouse; ToolTip.delay: 600
                                ToolTip.text: qsTr("In the catalogue: %1").arg(modelData.path)
                                MouseArea { id: tma; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
                            }
                            Text {
                                text: dlg.chosen[modelData.id] ? qsTr("to the bin") : qsTr("stays")
                                color: dlg.chosen[modelData.id] ? Theme.warn : Theme.ok; font.pixelSize: 12
                            }
                        }
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                text: qsTr("The bin keeps them for %n day(s) (Settings › Sound catalogue).", "", catalog.trashDays)
            }
            Btn {
                text: qsTr("Move %n file(s) to the bin", "", dlg.chosenCount); primary: true
                enabled: dlg.chosenCount > 0 && !catalog.busy
                onClicked: dlg.apply()
            }
        }
    }
}
