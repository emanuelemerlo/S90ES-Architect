import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Category Search (revisione 3/12, bug 2): come il tasto CATEGORY SEARCH dello strumento, ma con
// tutte le voci della categoria in tutti i banchi (PRE1-4, USER1-2, GM) in una sola vista.
// I nomi dei preset portano la sigla della categoria; le USER la prendono dalla lettura dallo strumento.
Popup {
    id: cs
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(parent ? parent.width - 40 : 1100, 1100)
    height: Math.min(parent ? parent.height - 40 : 700, 700)
    modal: true; focus: true; padding: 16
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: DialogFrame {}

    signal chosen(int bank, int number)
    property string category: "Ap"
    property string filter: ""
    readonly property var codes: ["Ap", "Kb", "Or", "Gt", "Ba", "St", "Br", "Rp", "Ld", "Pd", "Sc", "Cp", "Dr", "Se", "Me", "Co"]
    readonly property var names: [qsTr("Acoustic piano"), qsTr("Keyboard"), qsTr("Organ"), qsTr("Guitar / plucked"), qsTr("Bass"), qsTr("Strings"),
                                  qsTr("Brass"), qsTr("Reed / pipe"), qsTr("Synth lead"), qsTr("Synth pad / choir"), qsTr("Synth comp"),
                                  qsTr("Chromatic percussion"), qsTr("Drum / percussion"), qsTr("Sound effects"), qsTr("Musical effects"), qsTr("Combination")]

    // Tutte le voci normali con la loro categoria: [{b, n, cat, name}]
    readonly property var all: {
        presets.revision
        var l = []
        for (var b = 0; b < presets.banks.length; b++) {
            if (presets.isDrum(b)) continue
            for (var n = 0; n < presets.size(b); n++) {
                var full = presets.name(b, n), i = full.indexOf(":")
                l.push({ b: b, n: n, cat: i === 2 ? full.substring(0, 2) : "", name: i === 2 ? full.substring(3) : full })
            }
        }
        return l
    }
    function count(c) { var k = 0; for (var i = 0; i < all.length; i++) if (all[i].cat === c) k++; return k }
    readonly property var shown: {
        var f = filter.trim().toLowerCase(), l = []
        for (var i = 0; i < all.length; i++)
            if (all[i].cat === category && (f === "" || all[i].name.toLowerCase().indexOf(f) >= 0)) l.push(all[i])
        return l
    }
    readonly property int unknown: { var k = 0; for (var i = 0; i < all.length; i++) if (all[i].cat === "") k++; return k }

    function openFor(cat) { if (cat) category = cat; filter = ""; open() }

    contentItem: ColumnLayout {
        spacing: 10
        RowLayout {
            Text { text: "CATEGORY SEARCH"; color: Theme.text; font.pixelSize: 17; font.bold: true }
            Text { Layout.fillWidth: true; leftPadding: 10; color: Theme.textDim; font.pixelSize: 12; elide: Text.ElideRight
                   text: qsTr("%1 voices in %2").arg(cs.shown.length).arg(cs.names[cs.codes.indexOf(cs.category)] || "") }
            TextField {
                id: search
                Layout.preferredWidth: 220
                placeholderText: qsTr("Filter by name…"); color: Theme.text
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: search.activeFocus ? Theme.accent : Theme.borderStrong }
                onTextChanged: cs.filter = text
            }
            Button {
                id: closeB
                text: qsTr("Close"); onClicked: cs.close()
                contentItem: Text { text: closeB.text; color: Theme.text; leftPadding: 10; rightPadding: 10; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: Theme.borderStrong }
            }
        }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 12
            // Categorie: sigla e nome esteso, con il numero di voci
            ListView {
                Layout.preferredWidth: 230; Layout.fillHeight: true
                clip: true; spacing: 3
                model: cs.codes
                delegate: AbstractButton {
                    id: cb
                    required property string modelData
                    required property int index
                    readonly property bool on: modelData === cs.category
                    width: ListView.view.width; height: 34
                    onClicked: cs.category = modelData
                    Accessible.name: cs.names[index]
                    background: Rectangle { radius: 6; color: cb.on ? Theme.selected : (cb.hovered ? Theme.surface2 : "transparent"); border.color: cb.on ? Theme.accent : "transparent" }
                    contentItem: RowLayout {
                        spacing: 8
                        Text { text: cb.modelData; color: cb.on ? Theme.accent : Theme.textSoft; font.bold: true; font.family: Theme.mono; leftPadding: 8 }
                        Text { Layout.fillWidth: true; text: cs.names[cb.index]; color: cb.on ? Theme.text : Theme.textSoft; elide: Text.ElideRight }
                        Text { text: cs.count(cb.modelData); color: Theme.textDim; font.pixelSize: 12; rightPadding: 8 }
                    }
                }
            }
            GridView {
                id: grid
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                cellWidth: Math.floor(width / Math.max(1, Math.floor(width / 200))); cellHeight: 44
                model: cs.shown
                ScrollBar.vertical: ScrollBar { }
                delegate: AbstractButton {
                    id: v
                    required property var modelData
                    width: grid.cellWidth - 6; height: grid.cellHeight - 6
                    onClicked: { cs.chosen(modelData.b, modelData.n); cs.close() }
                    Accessible.name: presets.banks[modelData.b] + " " + (modelData.n + 1) + " " + modelData.name
                    background: Rectangle { radius: 6; color: v.hovered ? Theme.borderStrong : Theme.surface2; border.color: Theme.border }
                    contentItem: Column {
                        leftPadding: 8; topPadding: 4
                        Text { text: v.modelData.name; color: Theme.text; font.family: Theme.mono; font.pixelSize: 13; width: v.width - 16; elide: Text.ElideRight }
                        Text {
                            text: presets.banks[v.modelData.b] + " " + String(v.modelData.n + 1).padStart(3, "0")
                                  + "  " + String.fromCharCode(65 + Math.floor(v.modelData.n / 16)) + String(v.modelData.n % 16 + 1).padStart(2, "0")
                            color: Theme.textDim; font.pixelSize: 11
                        }
                    }
                }
            }
        }
        Text {
            visible: cs.unknown > 0
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
            text: qsTr("%1 positions without a known category (USER positions not yet read from the instrument) are not listed.").arg(cs.unknown)
        }
    }
    onOpened: search.forceActiveFocus()
}
