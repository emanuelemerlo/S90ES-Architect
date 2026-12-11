import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Scelta delle categorie da vedere nel Catalogo suoni (ARC-21): una casella per categoria,
// con sigla, nome esteso, sottocategorie e numero di suoni. Le modifiche valgono subito.
Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent ? parent.width - 40 : 920, 920)
    height: Math.min(parent ? parent.height - 40 : 600, content.implicitHeight + 32)
    modal: true
    Overlay.modal: Rectangle { color: Theme.scrim }
    focus: true
    padding: 16
    background: DialogFrame {}

    component SmallBtn: Button {
        id: sbtn
        implicitHeight: 30
        leftPadding: 12; rightPadding: 12
        contentItem: Text { text: sbtn.text; color: Theme.text; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: sbtn.enabled ? 1 : 0.45 }
        background: Rectangle { radius: 6; color: sbtn.down ? Theme.borderStrong : Theme.surface2; border.color: Theme.borderStrong }
    }

    ColumnLayout {
        id: content
        anchors.fill: parent
        spacing: 10
        RowLayout {
            Layout.fillWidth: true
            Text { text: qsTr("Categories to show"); color: Theme.text; font.pixelSize: 17; font.bold: true }
            Text {
                Layout.fillWidth: true; leftPadding: 8
                text: catalog.hiddenCategoryCount === 0 ? qsTr("all shown") : qsTr("%1 of %2 shown").arg(catalog.categories.length - catalog.hiddenCategoryCount).arg(catalog.categories.length)
                color: Theme.textDim
            }
            SmallBtn { text: qsTr("All"); enabled: catalog.hiddenCategoryCount > 0; onClicked: catalog.showAllCategories() }
            SmallBtn { text: qsTr("None"); enabled: catalog.hiddenCategoryCount < catalog.categories.length; onClicked: catalog.hideAllCategories() }
            SmallBtn { text: qsTr("Close"); onClicked: dlg.close() }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
            text: qsTr("The number is how many sounds each category has with the other filters. “Only” shows that category alone.")
        }
        ScrollView {
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.preferredHeight: grid.implicitHeight
            contentWidth: availableWidth
            clip: true
        GridLayout {
            id: grid
            width: parent.width
            columns: dlg.width > 600 ? 2 : 1
            columnSpacing: 8; rowSpacing: 4
            Repeater {
                model: catalog.categories
                delegate: Rectangle {
                    id: cell
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: modelData.subList.length > 0 ? 48 + subFlow.implicitHeight + 8 : 48
                    radius: 6
                    color: cma.containsMouse ? Theme.surface2 : "transparent"
                    border.color: modelData.shown ? Theme.borderStrong : Theme.border
                    opacity: modelData.count === 0 && !modelData.shown ? 0.6 : 1
                    MouseArea { id: cma; anchors.fill: parent; hoverEnabled: true; onClicked: catalog.setCategoryShown(cell.modelData.main, !cell.modelData.shown) }
                    RowLayout {
                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 48
                        anchors.leftMargin: 8; anchors.rightMargin: 6; spacing: 8
                        CheckBox {
                            checked: cell.modelData.shown
                            onToggled: catalog.setCategoryShown(cell.modelData.main, checked)
                            Accessible.name: cell.modelData.name
                        }
                        Rectangle {
                            implicitWidth: 34; implicitHeight: 24; radius: 4
                            color: cell.modelData.shown ? Theme.selected : Theme.surface2
                            Text { anchors.centerIn: parent; text: cell.modelData.code; color: cell.modelData.shown ? Theme.accent : Theme.textDim; font.bold: true; font.family: Theme.mono }
                        }
                        Text { Layout.fillWidth: true; text: cell.modelData.name; color: cell.modelData.shown ? Theme.text : Theme.textSoft; elide: Text.ElideRight }
                        Text { text: cell.modelData.count; color: Theme.textDim; font.pixelSize: 12 }
                        Button {
                            id: only
                            implicitHeight: 26; implicitWidth: 52
                            onClicked: catalog.showOnlyCategory(cell.modelData.main)
                            contentItem: Text { text: qsTr("Only"); color: Theme.text; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            background: Rectangle { radius: 5; color: only.down ? Theme.borderStrong : Theme.surface; border.color: Theme.borderStrong }
                        }
                    }
                    // Sottocategorie, compresa «non compilata»: un sound senza sottocategoria può
                    // comunque essere, per esempio, un pad «BRIGHT» (bug 10a)
                    Flow {
                        id: subFlow
                        visible: cell.modelData.subList.length > 0
                        y: 46
                        anchors.left: parent.left; anchors.right: parent.right
                        anchors.leftMargin: 52; anchors.rightMargin: 6
                        spacing: 4
                        Repeater {
                            model: cell.modelData.subList
                            delegate: AbstractButton {
                                id: chip
                                required property var modelData
                                readonly property bool on: chip.modelData.shown && cell.modelData.shown
                                implicitHeight: 24; implicitWidth: ct.implicitWidth + 16
                                onClicked: catalog.setSubShown(cell.modelData.main, chip.modelData.sub, !on)
                                Accessible.role: Accessible.CheckBox; Accessible.name: cell.modelData.name + " " + chip.modelData.name; Accessible.checked: on
                                contentItem: Text { id: ct; text: chip.modelData.name + "  " + chip.modelData.count; color: chip.on ? Theme.text : Theme.textDim; font.pixelSize: 12; font.italic: chip.modelData.sub === 0; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 12; color: chip.on ? Theme.selected : "transparent"; border.color: chip.on ? Theme.accent : Theme.border }
                            }
                        }
                    }
                }
            }
        }
        }
    }
}
