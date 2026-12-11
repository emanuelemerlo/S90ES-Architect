import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Scelta della posizione nella libreria aperta nel Librarian (revisione 3/12, bug 9 e 14).
// Posizioni libere e occupate con colori diversi; la prima libera è proposta; una posizione
// occupata chiede conferma prima di essere sovrascritta.
Popup {
    id: picker
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent ? parent.width - 40 : 980, 980)
    height: Math.min(parent ? parent.height - 40 : 640, 640)
    modal: true; focus: true; padding: 16
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: DialogFrame {}

    property string title: ""
    property string kind: "voice"
    property var banks: []          // {code, name, size}
    property int bankIndex: 0
    property int chosen: -1
    property var slots: []
    // Scambio (LIB-22): nessuna sostituzione, le due patch si scambiano di posto
    property bool swapMode: false
    property int fromCode: -1
    property int fromIndex: -1
    signal accepted(int code, int index)

    readonly property var bank: banks[bankIndex] || ({ code: 0, name: "", size: 0 })
    function firstEmpty() { for (var i = 0; i < slots.length; i++) if (slots[i].empty) return i; return -1 }
    function reload() {
        slots = bank.code ? librarian.bankSlots(bank.code) : []
        chosen = firstEmpty()
    }
    function openSwap(t, k, code, index) {
        swapMode = true; fromCode = code; fromIndex = index
        openFor(t, k, true)
        for (var b = 0; b < banks.length; b++) if (banks[b].code !== code) { bankIndex = b; reload(); break }
    }
    function openFor(t, k) {
        title = t; kind = k
        if (arguments.length < 3) swapMode = false
        banks = librarian.targetBanks(k)
        bankIndex = 0
        reload()
        // Se il primo banco è pieno si propone il primo con posizioni libere
        for (var b = 0; chosen < 0 && b < banks.length; b++) { bankIndex = b; reload() }
        if (chosen < 0) { bankIndex = 0; reload() }
        open()
    }
    function code3(i) { return String(i + 1).padStart(3, "0") + (bank.size === 128 ? " " + String.fromCharCode(65 + Math.floor(i / 16)) + String(i % 16 + 1).padStart(2, "0") : "") }

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: 32
        contentItem: Text { text: b.text; color: b.primary ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; leftPadding: 10; rightPadding: 10; opacity: b.enabled ? 1 : 0.4 }
        background: Rectangle { radius: 6; color: b.primary ? Theme.accent : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.primary ? Theme.accent : Theme.borderStrong; opacity: b.enabled ? 1 : 0.6 }
    }

    contentItem: ColumnLayout {
        spacing: 10
        RowLayout {
            Text { Layout.fillWidth: true; text: picker.title; color: Theme.text; font.pixelSize: 17; font.bold: true; elide: Text.ElideRight }
            Text { text: librarian.fileName || qsTr("New library"); color: Theme.textDim; font.pixelSize: 12 }
        }
        RowLayout {
            spacing: 6
            Repeater {
                model: picker.banks
                delegate: AbstractButton {
                    id: bt
                    required property var modelData
                    required property int index
                    readonly property bool on: index === picker.bankIndex
                    implicitHeight: 30; implicitWidth: btt.implicitWidth + 24
                    onClicked: { picker.bankIndex = index; picker.reload() }
                    contentItem: Text { id: btt; text: bt.modelData.name; color: bt.on ? Theme.accentText : Theme.textSoft; font.bold: bt.on; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { radius: 6; color: bt.on ? Theme.accent : Theme.surface2; border.color: bt.on ? Theme.accent : Theme.borderStrong }
                }
            }
            Item { Layout.fillWidth: true }
            // Legenda: non solo colore
            Rectangle { width: 14; height: 14; radius: 3; color: Theme.okBg; border.color: Theme.ok }
            Text { text: qsTr("free"); color: Theme.textSoft; font.pixelSize: 12 }
            Rectangle { width: 14; height: 14; radius: 3; color: Theme.surface2; border.color: Theme.borderStrong }
            Text { text: qsTr("taken (name shown)"); color: Theme.textSoft; font.pixelSize: 12 }
        }
        GridView {
            id: grid
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true
            readonly property int cols: picker.bank.size >= 128 ? 8 : 4
            cellWidth: Math.floor(width / cols); cellHeight: 36
            flow: GridView.FlowTopToBottom   // come sullo strumento: A01..A16 in colonna
            model: picker.slots.length
            ScrollBar.horizontal: ScrollBar { }
            delegate: AbstractButton {
                id: cell
                required property int index
                readonly property var slot: picker.slots[index] || ({ empty: true, name: "" })
                readonly property bool sel: index === picker.chosen
                width: grid.cellWidth - 4; height: grid.cellHeight - 4
                onClicked: picker.chosen = index
                onDoubleClicked: { picker.chosen = index; confirmBtn.clicked() }
                Accessible.name: picker.code3(index) + " " + (slot.empty ? qsTr("free") : slot.name)
                background: Rectangle {
                    radius: 5
                    color: cell.sel ? Theme.selected : cell.slot.empty ? Theme.okBg : Theme.surface2
                    border.color: cell.sel ? Theme.accent : cell.slot.empty ? Theme.ok : Theme.borderStrong
                    border.width: cell.sel ? 2 : 1
                }
                contentItem: RowLayout {
                    spacing: 6
                    Text { text: picker.code3(cell.index); color: Theme.textDim; font.pixelSize: 11; font.family: Theme.mono; leftPadding: 6 }
                    Text { Layout.fillWidth: true; text: cell.slot.empty ? "—" : cell.slot.name; color: cell.slot.empty ? Theme.ok : Theme.text; font.family: Theme.mono; font.pixelSize: 12; elide: Text.ElideRight }
                }
            }
        }
        RowLayout {
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 12
                readonly property var s: picker.slots[picker.chosen]
                text: picker.chosen < 0 ? qsTr("Choose a position.")
                     : picker.swapMode ? (picker.bank.code === picker.fromCode && picker.chosen === picker.fromIndex ? qsTr("This is the position you started from.")
                        : s && !s.empty ? qsTr("“%1” in %2 %3 takes the place of the selected patch, and the other way round.").arg(s.name).arg(picker.bank.name).arg(picker.code3(picker.chosen))
                        : qsTr("The selected patch moves to %1 %2, which is free.").arg(picker.bank.name).arg(picker.code3(picker.chosen)))
                     : s && !s.empty ? qsTr("%1 %2 holds “%3”: it will be replaced.").arg(picker.bank.name).arg(picker.code3(picker.chosen)).arg(s.name)
                     : qsTr("%1 %2 is free.").arg(picker.bank.name).arg(picker.code3(picker.chosen))
                color: s && !s.empty && !picker.swapMode ? Theme.warn : Theme.textSoft
            }
            Btn { text: qsTr("Cancel"); onClicked: picker.close() }
            Btn {
                id: confirmBtn
                primary: true
                readonly property bool taken: picker.chosen >= 0 && picker.slots[picker.chosen] && !picker.slots[picker.chosen].empty
                text: picker.swapMode ? qsTr("Swap") : taken ? qsTr("Replace") : qsTr("Put it here")
                enabled: picker.chosen >= 0 && !(picker.swapMode && picker.bank.code === picker.fromCode && picker.chosen === picker.fromIndex)
                onClicked: {
                    if (taken && !picker.swapMode && !replaceConfirm.visible) { replaceConfirm.open(); return }
                    picker.accepted(picker.bank.code, picker.chosen)
                    picker.close()
                }
            }
        }
    }

    Dialog {
        id: replaceConfirm
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        width: 420
        title: qsTr("Replace the sound?")
        background: DialogFrame {}
        header: Text { text: replaceConfirm.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4 }
        contentItem: Text {
            wrapMode: Text.WordWrap; color: Theme.textSoft
            text: picker.chosen >= 0 && picker.slots[picker.chosen] ? qsTr("“%1” in %2 %3 will be replaced in the library (Undo in the Librarian brings it back).").arg(picker.slots[picker.chosen].name).arg(picker.bank.name).arg(picker.code3(picker.chosen)) : ""
        }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: replaceConfirm.close() }
            Btn { text: qsTr("Replace"); primary: true; onClicked: { replaceConfirm.close(); picker.accepted(picker.bank.code, picker.chosen); picker.close() } }
            Item { implicitWidth: 6; implicitHeight: 50 }
        }
    }
}
