import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Suoni del catalogo in una libreria (ARC-60, ARC-62), scelti sulla griglia delle posizioni.
// Posizioni libere in verde; i suoni vanno nelle libere dalla posizione toccata in avanti (o di seguito,
// sostituendo, se lo si sceglie); con un solo suono si tocca la posizione voluta. Le sostituzioni si
// confermano. Si usa con mouse, tastiera, dito o penna: le caselle hanno la misura di un tocco.
Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 24, 1040) : 1000
    height: parent ? Math.min(parent.height - 24, 820) : 760
    modal: true; focus: true; padding: 16
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: DialogFrame {}

    property var rows: []
    property string kind: "voice"
    property var banks: []
    property int doc: 0                 // indice nella lista: le librerie aperte, poi «Libreria nuova»
    property int bankIndex: 0           // banco mostrato nella griglia
    property int startCode: -1          // -1: prime posizioni libere
    property int startIndex: 0
    property bool replace: false        // più suoni: di seguito sostituendo invece che nelle libere
    property var preview: ({})
    property var slots: []
    readonly property int docIndex: doc < librarian.documents.length ? doc : -1
    readonly property bool single: rows.length === 1
    readonly property var bank: banks[bankIndex] || ({ code: 0x08, name: "USER1", size: 128 })

    // Con molti suoni la prima lettura dall'archivio può durare (un file per suono): la finestra si apre
    // subito con «Lettura dei suoni…», e il calcolo parte dopo che è comparsa (27/12/2026)
    property bool reading: false
    readonly property string targetName: docIndex >= 0 && librarian.documents[docIndex] ? librarian.documents[docIndex].name : ""
    function openFor(r) {
        rows = r
        kind = r.length ? librarian.catalogKind(r[0]) : "voice"
        banks = librarian.targetBanks(kind)
        doc = librarian.activeDocument
        startCode = -1; startIndex = 0; replace = false
        preview = ({}); slots = []
        reading = true
        open()
        readLater.start()
    }
    Timer {
        id: readLater
        interval: 80
        onTriggered: { dlg.prepare(); dlg.reading = false }
    }
    function prepare() {
        update()
        // la griglia mostra il banco della prima destinazione (USER1 se ha posti liberi, altrimenti USER2)
        var p = preview.places || []
        bankIndex = 0
        if (p.length > 0) for (var i = 0; i < banks.length; i++) if (banks[i].code === p[0].code) bankIndex = i
        refreshSlots()
    }
    function update() {
        var freeOnly = single ? (startCode < 0 || isFree(startCode, startIndex)) : !replace
        preview = librarian.planCatalogAdd(rows, docIndex, startCode, startIndex, freeOnly)
    }
    function refreshSlots() { slots = librarian.slotNames(docIndex, bank.code) }
    function isFree(code, i) {
        if (docIndex < 0) return true
        var s = librarian.slotNames(docIndex, code)
        return !s[i] || s[i].empty
    }
    function placeAt(i) {
        var p = preview.places || []
        for (var k = 0; k < p.length; k++) if (p[k].code === bank.code && p[k].index === i) return p[k]
        return null
    }
    function freeIn(code) {
        if (docIndex < 0) return -1
        var s = librarian.slotNames(docIndex, code), n = 0
        for (var i = 0; i < s.length; i++) if (s[i].empty) n++
        return n
    }
    function pick(i) {
        startCode = bank.code; startIndex = i
        update()
    }
    function add() {
        var freeOnly = single ? (startCode < 0 || isFree(startCode, startIndex)) : !replace
        librarian.addCatalogSounds(rows, docIndex, startCode, startIndex, origin.checked, freeOnly)
        close()
    }

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: appSettings.touchMode ? 40 : 32
        contentItem: Text { text: b.text; color: b.primary ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; leftPadding: 10; rightPadding: 10; opacity: b.enabled ? 1 : 0.4 }
        background: Rectangle { radius: 6; color: b.primary ? Theme.accent : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.primary ? Theme.accent : Theme.borderStrong; opacity: b.enabled ? 1 : 0.6 }
    }
    component Seg: AbstractButton {
        id: sg
        property bool on: false
        implicitHeight: appSettings.touchMode ? 40 : 30; implicitWidth: tx.implicitWidth + 22
        contentItem: Text { id: tx; text: sg.text; color: sg.on ? Theme.accentText : Theme.text; font.bold: sg.on; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { radius: 6; color: sg.on ? Theme.accent : (sg.hovered ? Theme.borderStrong : Theme.surface2); border.color: sg.on ? Theme.accent : Theme.borderStrong }
    }
    component Swatch: Row {
        property color fill
        property color edge
        property string text
        spacing: 5
        Rectangle { width: 14; height: 14; radius: 3; color: parent.fill; border.color: parent.edge; anchors.verticalCenter: parent.verticalCenter }
        Text { text: parent.text; color: Theme.textSoft; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter }
    }

    readonly property color freeFill: Theme.okBg
    readonly property color freeEdge: Theme.okEdge
    readonly property color overFill: Theme.unsaved

    ColumnLayout {
        anchors.fill: parent; spacing: 10
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: dlg.targetName !== "" ? qsTr("Add %n sound(s) to “%1”", "", dlg.rows.length).arg(dlg.targetName)
                                        : qsTr("Add %n sound(s) to a new library", "", dlg.rows.length)
            color: Theme.text; font.pixelSize: 17; font.bold: true
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Text { text: qsTr("Into the library"); color: Theme.text; font.bold: true }
            ComboBox {
                id: docBox
                Layout.preferredWidth: 380
                implicitHeight: appSettings.touchMode ? 44 : 36
                font.bold: true
                // la libreria attiva nel Librarian è segnata; * = modifiche da salvare
                model: librarian.documents.map(function(d, i) {
                    return d.name + (d.modified ? " *" : "") + (i === librarian.activeDocument ? "  — " + qsTr("active") : "")
                }).concat(["+ " + qsTr("A new library")])
                currentIndex: dlg.doc
                onActivated: function(i) { dlg.doc = i; dlg.startCode = -1; dlg.update(); dlg.refreshSlots() }
                contentItem: Text { leftPadding: 10; text: docBox.displayText; color: Theme.text; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                // la destinazione si vede: bordo del colore d'accento, sempre
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: Theme.accent; border.width: docBox.activeFocus ? 3 : 2 }
            }
            Item { Layout.fillWidth: true }
            // Banco mostrato nella griglia
            Repeater {
                model: dlg.banks
                delegate: Seg {
                    required property var modelData
                    required property int index
                    readonly property int free: { librarian.documents; dlg.doc; return dlg.freeIn(modelData.code) }
                    text: modelData.name + (free >= 0 ? "  ·  " + qsTr("%n free", "", free) : "")
                    on: dlg.bankIndex === index
                    onClicked: { dlg.bankIndex = index; dlg.refreshSlots() }
                }
            }
        }
        // Più suoni: nelle libere (predefinito) oppure di seguito sostituendo
        RowLayout {
            visible: !dlg.single
            Layout.fillWidth: true; spacing: 6
            Text { text: qsTr("Sounds go"); color: Theme.textSoft }
            Seg { text: qsTr("Into free positions"); on: !dlg.replace; onClicked: { dlg.replace = false; dlg.update() } }
            Seg { text: qsTr("One after another, replacing"); on: dlg.replace; onClicked: { dlg.replace = true; if (dlg.startCode < 0) { dlg.startCode = dlg.bank.code; dlg.startIndex = 0 } dlg.update() } }
            Item { Layout.fillWidth: true }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12
            text: dlg.single ? qsTr("Touch the position where the sound goes: green ones are free; an occupied one is replaced after you confirm.")
                             : qsTr("Touch the position to start from: the sounds take the free positions from there on. The numbers show where each one goes.")
        }

        // Griglia del banco: 16 colonne, una riga per gruppo (A01…A16, B01…)
        GridView {
            id: grid
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true
            readonly property int cols: 16
            cellWidth: Math.floor(width / cols); cellHeight: Math.max(appSettings.touchMode ? 52 : 44, Math.min(58, Math.floor(height / Math.ceil(dlg.bank.size / cols))))
            model: dlg.slots
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: grid.contentHeight > grid.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded }
            delegate: Item {
                id: cell
                required property var modelData
                required property int index
                width: grid.cellWidth; height: grid.cellHeight
                readonly property var place: { dlg.preview; return dlg.placeAt(index) }
                readonly property bool start: dlg.startCode === dlg.bank.code && dlg.startIndex === index
                Rectangle {
                    anchors.fill: parent; anchors.margins: 2; radius: 5
                    color: cell.place ? (cell.place.overwrite ? dlg.overFill : Theme.accent)
                         : cell.modelData.empty ? dlg.freeFill : (cma.containsMouse ? Theme.borderStrong : Theme.surface2)
                    border.color: cell.start ? Theme.text : cell.place ? "transparent" : cell.modelData.empty ? dlg.freeEdge : Theme.border
                    border.width: cell.start ? 2 : 1
                    Column {
                        anchors.fill: parent; anchors.margins: 4; spacing: 0
                        Row {
                            width: parent.width; spacing: 4
                            Text {
                                text: { var l = cell.modelData.label; var m = l.match(/\(([A-H]\d\d)\)/); return m ? m[1] : String(cell.index + 1).padStart(3, "0") }
                                color: cell.place ? Theme.accentText : Theme.textDim; font.pixelSize: 10; font.family: Theme.mono
                            }
                            Text {
                                visible: !!cell.place; text: cell.place ? "#" + cell.place.n : ""
                                color: Theme.accentText; font.pixelSize: 10; font.bold: true
                            }
                        }
                        Text {
                            width: parent.width; elide: Text.ElideRight; font.pixelSize: 11
                            text: cell.place ? cell.place.name : cell.modelData.name
                            color: cell.place ? Theme.accentText : Theme.text
                            font.bold: !!cell.place
                        }
                    }
                }
                MouseArea {
                    id: cma; anchors.fill: parent; hoverEnabled: true
                    onClicked: dlg.pick(cell.index)
                    ToolTip.visible: containsMouse && !!cell.modelData.name; ToolTip.delay: 500
                    ToolTip.text: cell.modelData.label + "  " + cell.modelData.name
                }
            }
        }
        Flow {
            Layout.fillWidth: true; spacing: 16
            Swatch { fill: dlg.freeFill; edge: dlg.freeEdge; text: qsTr("free (empty or Init Voice)") }
            Swatch { fill: Theme.surface2; edge: Theme.border; text: qsTr("occupied") }
            Swatch { fill: Theme.accent; edge: Theme.accent; text: qsTr("a sound goes here") }
            Swatch { fill: dlg.overFill; edge: dlg.overFill; text: qsTr("replaces what is there") }
        }
        // Riepilogo
        Column {
            Layout.fillWidth: true; spacing: 2
            Text {
                width: parent.width; wrapMode: Text.WordWrap; color: Theme.text
                text: dlg.preview.fits > 0 ? qsTr("%n sound(s) go from %1 to %2", "", dlg.preview.fits).arg(dlg.preview.first).arg(dlg.preview.last)
                                           : qsTr("No sound can go there")
            }
            Text { visible: dlg.preview.overwrite > 0; width: parent.width; wrapMode: Text.WordWrap; color: Theme.warn
                   text: qsTr("%n position(s) already in use will be replaced (Undo in the Librarian brings them back)", "", dlg.preview.overwrite || 0) }
            Text { visible: dlg.preview.left > 0; width: parent.width; wrapMode: Text.WordWrap; color: Theme.warn
                   text: qsTr("%n sound(s) do not fit and stay out", "", dlg.preview.left || 0) }
            Text { visible: dlg.preview.wrongKind > 0; width: parent.width; wrapMode: Text.WordWrap; color: Theme.textSoft
                   text: qsTr("%n sound(s) of another kind stay out: add them separately", "", dlg.preview.wrongKind || 0) }
            Text { visible: dlg.preview.adapted > 0; width: parent.width; wrapMode: Text.WordWrap; color: Theme.textSoft
                   text: qsTr("%n sound(s) adapted from another model: the conversion is already applied", "", dlg.preview.adapted || 0) }
            Text { visible: dlg.preview.unreadable > 0; width: parent.width; wrapMode: Text.WordWrap; color: Theme.bad
                   text: qsTr("%n sound(s) cannot be read from the archive", "", dlg.preview.unreadable || 0) }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Check {
                id: origin
                Layout.fillWidth: true
                text: qsTr("Write where each sound comes from in its comment (library, position, file)")
                checked: true
            }
            Btn { text: qsTr("Cancel"); onClicked: dlg.close() }
            Btn {
                text: qsTr("Add"); primary: true; enabled: dlg.preview.fits > 0
                onClicked: dlg.preview.overwrite > 0 ? confirm.open() : dlg.add()
            }
        }
    }

    // Lettura dei suoni in corso: copre la finestra finché il calcolo non è pronto
    Rectangle {
        anchors.fill: parent; visible: dlg.reading; color: Theme.surface; radius: 8; z: 10
        MouseArea { anchors.fill: parent }   // niente clic sotto
        Column {
            anchors.centerIn: parent; spacing: 12
            BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; running: dlg.reading }
            Text { anchors.horizontalCenter: parent.horizontalCenter; color: Theme.text; font.pixelSize: 15
                   text: qsTr("Reading %n sound(s) from the catalogue…", "", dlg.rows.length) }
        }
    }

    // Sostituire posizioni occupate si conferma (niente sovrascritture per sbaglio)
    Dialog {
        id: confirm
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        width: Math.min(460, dlg.width - 40)
        title: qsTr("Replace sounds in the library?")
        background: DialogFrame {}
        header: Text { text: confirm.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4 }
        contentItem: Text {
            wrapMode: Text.WordWrap; color: Theme.textSoft
            text: qsTr("%n position(s) already in use will be replaced. Undo in the Librarian brings them back.", "", dlg.preview.overwrite || 0)
        }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: confirm.close() }
            Btn { text: qsTr("Replace"); primary: true; onClicked: { confirm.close(); dlg.add() } }
            Item { implicitWidth: 8; implicitHeight: 52 }
        }
    }
}
