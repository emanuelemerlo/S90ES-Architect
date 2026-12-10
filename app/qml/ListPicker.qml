import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Scelta da una lista lunga in una schermata (UX-31): tutte le voci su più colonne, divise per
// categoria quando le voci la indicano («Seq|Seq:UpOct1», «Pc|Pc ElMarcs», «Misc: 3 Band EQ»),
// con ricerca. Un clic sceglie e chiude; Esc o un clic fuori chiudono senza cambiare.
// La griglia crea solo le caselle visibili: va bene anche per le 2.044 voci degli arpeggi.
Popup {
    id: picker
    modal: true
    Overlay.modal: Rectangle { color: Theme.scrim }
    parent: Overlay.overlay
    x: 20; y: 20
    width: parent ? parent.width - 40 : 1200
    height: parent ? parent.height - 40 : 760
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: DialogFrame {}

    property string title: ""
    property var labels: []          // voci della tabella
    property int current: -1         // indice della voce attuale
    property string category: ""     // "" = tutte
    property string filter: ""
    signal chosen(int index)

    function openWith(t, l, cur) {
        title = t; labels = l; current = cur; filter = ""
        category = ""
        open()
        // la categoria della voce attuale, se ce ne sono
        if (cur >= 0 && categories.length > 1) category = catOf(labels[cur])
    }
    function split(l) {
        // "Gruppo|Categoria|Nome" (wave dei Drum Kit): conta la categoria, non il gruppo
        var parts = l.split("|")
        if (parts.length > 1) return [parts[parts.length - 2], parts[parts.length - 1]]
        var i = l.indexOf(": ")
        if (i > 0) return [l.substr(0, i), l.substr(i + 2)]
        return ["", l]
    }
    function catOf(l) { return split(l)[0] }
    function nameOf(l) { return split(l)[1] }

    readonly property var categories: {
        var seen = {}, out = []
        for (var i = 0; i < labels.length; i++) {
            var c = catOf(labels[i])
            if (c !== "" && !seen[c]) { seen[c] = true; out.push(c) }
        }
        return out
    }
    // Indici delle voci mostrate
    readonly property var shown: {
        var out = [], f = filter.toLowerCase()
        for (var i = 0; i < labels.length; i++) {
            if (category !== "" && catOf(labels[i]) !== category) continue
            if (f !== "" && labels[i].toLowerCase().indexOf(f) < 0) continue
            out.push(i)
        }
        return out
    }

    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true; Layout.margins: 12
            spacing: 8
            Text { text: picker.title; color: Theme.text; font.pixelSize: 16; font.bold: true }
            Text { text: picker.current >= 0 ? "· " + picker.labels[picker.current].split("|").slice(-2).join(" · ") : ""; color: Theme.textSoft; font.pixelSize: 13; elide: Text.ElideRight; Layout.fillWidth: true }
            TextField {
                id: search
                Layout.preferredWidth: 220; implicitHeight: 32
                placeholderText: qsTr("Search")
                text: picker.filter; onTextEdited: { picker.filter = text; if (text !== "") picker.category = "" }
                color: Theme.text; placeholderTextColor: Theme.textDim
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: search.activeFocus ? Theme.accent : Theme.borderStrong }
            }
            AbstractButton {
                implicitHeight: 32; implicitWidth: 72
                onClicked: picker.close()
                contentItem: Text { text: qsTr("Close"); color: Theme.text; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: Theme.borderStrong }
            }
        }
        // Categorie
        Flow {
            visible: picker.categories.length > 1
            Layout.fillWidth: true; Layout.leftMargin: 12; Layout.rightMargin: 12; Layout.bottomMargin: 8
            spacing: 4
            Repeater {
                model: [""].concat(picker.categories)
                delegate: AbstractButton {
                    id: cb
                    required property string modelData
                    readonly property bool on: picker.category === modelData
                    implicitHeight: 28; implicitWidth: ct.implicitWidth + 16
                    onClicked: picker.category = modelData
                    contentItem: Text { id: ct; text: cb.modelData === "" ? qsTr("All") : cb.modelData; color: cb.on ? Theme.text : Theme.textSoft; font.pixelSize: 12; font.bold: cb.on; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { radius: 5; color: cb.on ? "#203543" : Theme.surface2; border.color: cb.on ? Theme.accent : Theme.borderStrong }
                }
            }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
        GridView {
            id: gv
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 12
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            cellWidth: width / Math.max(1, Math.floor(width / 190))
            cellHeight: 44
            model: picker.shown
            ScrollBar.vertical: ScrollBar { }
            delegate: Item {
                id: cell
                required property var modelData
                width: gv.cellWidth; height: gv.cellHeight
                readonly property bool cur: modelData === picker.current
                Rectangle {
                    anchors.fill: parent; anchors.margins: 2
                    radius: 5
                    color: cell.cur ? "#203543" : ma.containsMouse ? Theme.borderStrong : Theme.surface2
                    border.color: cell.cur ? Theme.accent : Theme.border
                    Text {
                        anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 6
                        verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
                        text: picker.category !== "" ? picker.nameOf(picker.labels[cell.modelData]) : picker.labels[cell.modelData].split("|").slice(-2).join(" · ")
                        color: Theme.text; font.pixelSize: 12
                    }
                    MouseArea { id: ma; anchors.fill: parent; hoverEnabled: true; onClicked: { picker.chosen(cell.modelData); picker.close() } }
                }
            }
            Text {
                visible: picker.shown.length === 0
                anchors.centerIn: parent
                text: qsTr("Nothing matches the search"); color: Theme.textDim; font.pixelSize: 13
            }
        }
    }
    onOpened: gv.positionViewAtIndex(Math.max(0, picker.shown.indexOf(picker.current)), GridView.Center)
}
