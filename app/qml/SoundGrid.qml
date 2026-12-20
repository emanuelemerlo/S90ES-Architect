import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Tutti i suoni di un banco in una schermata (PAN-29): si apre con un clic sul data dial.
// Disposizione come sullo strumento: 8 colonne per i gruppi A-H, 16 righe per i numeri 1-16.
// La stella segna i preferiti (salvati); «Solo preferiti» li mostra tutti, di ogni banco.
// Un clic (o tocco) su un suono lo sceglie e lo manda allo strumento, e la griglia resta aperta per
// provarne altri; il doppio clic sceglie e chiude (17/12/2026). Da tastiera: frecce e Spazio per
// provare, Invio per scegliere e chiudere. Esc, Chiudi o un clic fuori chiudono e tengono l'ultimo scelto.
// Categoria (la sigla davanti al nome, «Ap:») e ricerca valgono nel banco corrente, dove attenuano gli
// altri suoni lasciandoli al loro posto, oppure in tutti i banchi, dove mostrano solo i suoni trovati.
Popup {
    id: grid
    modal: true
    Overlay.modal: Rectangle { color: Theme.scrim }
    parent: Overlay.overlay
    x: 20; y: 20
    width: parent ? parent.width - 40 : 1200
    height: parent ? parent.height - 40 : 760
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: DialogFrame {}

    property int bank: 0
    property int program: 0
    property bool favoritesOnly: false
    property string filter: ""
    property string category: ""          // sigla della categoria ("Ap"), vuota = tutte
    property bool allBanks: false          // categoria e ricerca in tutti i banchi
    signal chosen(int bank, int number)

    // PERFORM, MULTI e MASTER: le memorie del modo (128 o 64), con i nomi della copia dello strumento
    property string memMode: ""
    readonly property int memCode: memMode === "PERFORM" ? 0x40 : memMode === "MASTER" ? 0x7F : memMode === "MULTI/SEQPLAY" ? 0x41 : 0
    readonly property string memLabel: memMode === "PERFORM" ? "PERFORMANCE" : memMode === "MASTER" ? "MASTER" : "MULTI"
    function reset() { filter = ""; category = ""; allBanks = false; favoritesOnly = false }
    function openFor(b, p) { memMode = ""; bank = b; program = p; reset(); picked = ""; open() }
    function openForMode(m, p) { memMode = m; bank = -1; program = p; reset(); picked = ""; open() }
    readonly property bool drumBank: memMode === "" && bank >= 0 && presets.isDrum(bank) && !listView
    onDrumBankChanged: if (drumBank) { category = ""; allBanks = false }
    // Suono provato per ultimo: un secondo clic o il doppio clic non lo rimandano
    property string picked: ""
    property string lastCategory: ""
    function pick(b, n, andClose) {
        if (picked !== key(b, n)) { picked = key(b, n); chosen(b, n) }
        if (!listView && b >= 0) bank = b
        program = n
        if (andClose) close()
        else { lastCategory = phraseCategory(b, n); catalog.phraseFor(lastCategory) }   // anteprima come nel catalogo (20/12/2026); un secondo clic la riascolta
    }
    // Categoria per la frase di prova: dal nome della voce, ritmo per i drum kit, "perf" per le memorie dei modi
    function phraseCategory(b, n) { return b < 0 ? "perf" : presets.isDrum(b) ? "Dr" : categoryOf(nameOf(b, n)) }
    onClosed: catalog.stopPhrase()
    onOpened: keys.forceActiveFocus()
    function nameOf(b, n) {
        presets.revision; librarian.mirrorRevision; librarian.modified
        return b >= 0 ? presets.name(b, n) : librarian.instrumentName(memCode, n)
    }
    function key(b, n) { return (b >= 0 ? presets.banks[b] : memMode) + ":" + n }
    function code(n) { return "ABCDEFGH"[Math.floor(n / 16)] + String(n % 16 + 1).padStart(2, "0") }
    function categoryOf(name) { var m = /^([A-Za-z]{2}):/.exec(name); return m ? m[1] : "" }
    function matches(name) {
        return (filter === "" || name.toLowerCase().indexOf(filter.toLowerCase()) >= 0)
            && (category === "" || categoryOf(name) === category)
    }
    readonly property bool searching: filter !== "" || category !== ""
    readonly property bool listView: favoritesOnly || (allBanks && memMode === "")

    // Categorie dello strumento (sigla e nome esteso), senza «nessuna categoria»
    readonly property var categoryList: catalog.categories.filter(function(c) { return c.main !== 0 })

    // Suoni di tutti i banchi che corrispondono a categoria e ricerca (senza filtri: tutti), nell'ordine dei banchi
    readonly property var allResults: {
        if (!allBanks || memMode !== "") return []
        presets.revision; librarian.mirrorRevision; librarian.modified
        var out = []
        for (var b = 0; b < presets.banks.length; b++)
            for (var n = 0; n < presets.size(b); n++)
                if (matches(presets.name(b, n))) out.push({ bank: b, number: n })
        return out
    }
    readonly property var listModel: favoritesOnly ? favoriteList.filter(function(f) { return matches(nameOf(f.bank, f.number)) }) : allResults

    // Preferiti di tutti i banchi, nell'ordine dei banchi
    readonly property var favoriteList: {
        appSettings.favorites
        var out = []
        for (var b = 0; b < presets.banks.length; b++)
            for (var n = 0; n < presets.size(b); n++)
                if (appSettings.isFavorite(key(b, n))) out.push({ bank: b, number: n })
        return out
    }

    contentItem: ColumnLayout {
        spacing: 0
        // Barra: banchi, ricerca, preferiti, chiudi
        RowLayout {
            Layout.fillWidth: true; Layout.margins: 12
            spacing: 6
            // Nelle memorie dei modi: titolo e stato della copia dello strumento
            Text {
                visible: grid.memMode !== ""
                text: grid.memLabel; color: Theme.text; font.pixelSize: 15; font.bold: true
            }
            Text {
                visible: grid.memMode !== ""
                Layout.fillWidth: true
                readonly property var info: { librarian.mirrorRevision; return librarian.mirrorInfo() }
                text: info.positions === 0 ? qsTr("The names come from the copy of the instrument's memory, which has not been read yet.")
                      : qsTr("Names from the copy of the instrument's memory (updated %1).").arg(info.updated)
                color: Theme.textSoft; font.pixelSize: 12; elide: Text.ElideRight
            }
            AbstractButton {
                visible: grid.memMode !== ""
                enabled: midi.online && !librarian.busy
                implicitHeight: 32; implicitWidth: rt.implicitWidth + 18
                onClicked: librarian.refreshMirror()
                contentItem: Text { id: rt; text: librarian.busy ? librarian.progressText : qsTr("Read the memory from the instrument (about 3 minutes)"); color: parent.enabled ? Theme.text : Theme.textDim; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: Theme.borderStrong }
            }
            Repeater {
                model: grid.memMode === "" ? presets.banks : []
                delegate: AbstractButton {
                    id: bb
                    required property string modelData
                    required property int index
                    readonly property bool on: !grid.listView && grid.bank === index
                    implicitHeight: 32; implicitWidth: bt.implicitWidth + 18
                    onClicked: { grid.favoritesOnly = false; grid.allBanks = false; grid.bank = index }
                    Accessible.role: Accessible.PageTab; Accessible.name: modelData
                    contentItem: Text { id: bt; text: bb.modelData; color: bb.on ? Theme.text : Theme.textSoft; font.pixelSize: 12; font.bold: bb.on; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { radius: 6; color: bb.on ? Theme.selected : Theme.surface2; border.color: bb.on ? Theme.accent : Theme.borderStrong }
                }
            }
            Item { Layout.fillWidth: true }
            TextField {
                id: search
                Layout.preferredWidth: 200; implicitHeight: 32
                placeholderText: qsTr("Search a name")
                text: grid.filter; onTextEdited: grid.filter = text
                color: Theme.text; placeholderTextColor: Theme.textDim
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: search.activeFocus ? Theme.accent : Theme.borderStrong }
            }
            AbstractButton {
                id: fav
                implicitHeight: 32; implicitWidth: ft.implicitWidth + 20
                onClicked: grid.favoritesOnly = !grid.favoritesOnly
                Accessible.name: qsTr("Favourites only")
                contentItem: Text { id: ft; text: "★ " + qsTr("Favourites only") + " (" + grid.favoriteList.length + ")"; color: grid.favoritesOnly ? Theme.fav : Theme.textSoft; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 6; color: grid.favoritesOnly ? Theme.warnBg : Theme.surface2; border.color: grid.favoritesOnly ? Theme.fav : Theme.borderStrong }
            }
            AbstractButton {
                id: cl
                implicitHeight: 32; implicitWidth: 72
                onClicked: grid.close()
                contentItem: Text { text: qsTr("Close"); color: Theme.text; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: Theme.borderStrong }
            }
        }
        // Categorie e ambito della ricerca (solo per i banchi di voci: nei drum kit le categorie degli
        // strumenti non servono, 17/12/2026)
        RowLayout {
            visible: grid.memMode === "" && !grid.drumBank
            Layout.fillWidth: true; Layout.leftMargin: 12; Layout.rightMargin: 12; Layout.bottomMargin: 10
            spacing: 4
            Text { text: qsTr("Category"); color: Theme.textDim; font.pixelSize: 12; rightPadding: 4 }
            component Chip: AbstractButton {
                id: chip
                property string label: ""
                property string tip: ""
                property bool on: false
                implicitHeight: 28; implicitWidth: Math.max(36, ct.implicitWidth + 14)
                Accessible.role: Accessible.RadioButton; Accessible.name: tip !== "" ? tip : label; Accessible.checked: on
                ToolTip.visible: hovered && tip !== ""; ToolTip.text: tip; ToolTip.delay: 400
                contentItem: Text { id: ct; text: chip.label; color: chip.on ? Theme.text : Theme.textSoft; font.pixelSize: 12; font.bold: chip.on; font.family: Theme.mono; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 6; color: chip.on ? Theme.selected : chip.hovered ? Theme.borderStrong : Theme.surface2; border.color: chip.on ? Theme.accent : Theme.border }
            }
            Chip { label: qsTr("All"); on: grid.category === ""; onClicked: grid.category = "" }
            Repeater {
                model: grid.categoryList
                delegate: Chip {
                    required property var modelData
                    label: modelData.code; tip: modelData.name
                    on: grid.category === modelData.code
                    onClicked: grid.category = on ? "" : modelData.code
                }
            }
            Item { Layout.fillWidth: true }
            Text { text: qsTr("Search in"); color: Theme.textDim; font.pixelSize: 12; rightPadding: 4 }
            Chip { label: qsTr("This bank"); on: !grid.allBanks; onClicked: grid.allBanks = false }
            Chip { label: qsTr("All banks"); on: grid.allBanks; onClicked: { grid.allBanks = true; grid.favoritesOnly = false } }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
        // Tastiera nella griglia del banco: ↑↓ un suono, ←→ una colonna (16), Spazio prova, Invio sceglie e chiude
        Item {
            id: keys
            Layout.preferredHeight: 0; Layout.fillWidth: true
            focus: true
            Keys.onPressed: function(e) {
                if (grid.listView) return
                var n = grid.program, max = area.count - 1
                if (e.key === Qt.Key_Up) n = Math.max(0, n - 1)
                else if (e.key === Qt.Key_Down) n = Math.min(max, n + 1)
                else if (e.key === Qt.Key_Left) n = Math.max(0, n - 16)
                else if (e.key === Qt.Key_Right) n = Math.min(max, n + 16)
                else if (e.key === Qt.Key_Space) { grid.pick(grid.bank, n, false); e.accepted = true; return }
                else if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter) { grid.pick(grid.bank, n, true); e.accepted = true; return }
                else return
                grid.program = n
                e.accepted = true
            }
        }

        // Suoni del banco: colonne A-H, righe 1-16
        Item {
            id: area
            visible: !grid.listView
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 12
            readonly property int count: grid.memMode === "MULTI/SEQPLAY" ? 64 : grid.memMode !== "" ? 128 : Math.max(1, presets.size(grid.bank))
            readonly property int rows: Math.min(16, count)
            readonly property int cols: Math.ceil(count / 16)
            readonly property real labelW: 26
            // Caselle sempre della misura della griglia completa (8 x 16): un banco piccolo, come DR GM
            // con un solo kit, occupa le prime caselle invece di allargarle a tutta la schermata
            readonly property real cw: (width - labelW) / 8
            readonly property real ch: Math.max(40, (height - 22) / 16)
            Row {
                x: area.labelW
                Repeater {
                    model: area.cols
                    delegate: Text { required property int index; width: area.cw; text: "ABCDEFGH"[index]; color: Theme.textDim; font.pixelSize: 12; font.bold: true; horizontalAlignment: Text.AlignHCenter }
                }
            }
            Flickable {
                id: bankFlick
                y: 20; width: parent.width; height: parent.height - 20
                contentHeight: area.rows * area.ch
                clip: true; boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: bankFlick.contentHeight > bankFlick.height + 1 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
                Repeater {
                    model: area.rows
                    delegate: Text { required property int index; x: 0; y: index * area.ch; width: area.labelW - 6; height: area.ch; text: index + 1; color: Theme.textDim; font.pixelSize: 12; horizontalAlignment: Text.AlignRight; verticalAlignment: Text.AlignVCenter }
                }
                Repeater {
                    model: area.count
                    delegate: Cell {
                        required property int index
                        x: area.labelW + Math.floor(index / 16) * area.cw + 2
                        y: (index % 16) * area.ch + 2
                        width: area.cw - 4; height: area.ch - 4
                        b: grid.bank; n: index
                    }
                }
            }
            MoreBelow { view: bankFlick }
        }

        // Solo preferiti, o suoni di tutti i banchi: in colonne, con il banco davanti al codice.
        // GridView crea solo le caselle visibili: anche «tutti i banchi» senza filtri (oltre mille suoni) è leggero.
        Item {
            id: listArea
            visible: grid.listView
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 12
            Text {
                id: countText
                text: grid.listModel.length === 1 ? qsTr("1 sound") : qsTr("%1 sounds").arg(grid.listModel.length)
                color: Theme.textDim; font.pixelSize: 12
            }
            GridView {
                id: favArea
                y: 20; width: parent.width; height: parent.height - 20
                // Se i suoni non stanno tutti nella finestra, righe più basse: se ne vedono di più insieme
                // (le colonne restano larghe abbastanza per i nomi interi)
                readonly property int cols: Math.max(3, Math.floor(width / 210))
                readonly property bool dense: grid.listModel.length > Math.floor(height / 38) * cols
                cellWidth: Math.floor(width / cols); cellHeight: dense ? 31 : 38
                clip: true; boundsBehavior: Flickable.StopAtBounds
                model: grid.listModel
                ScrollBar.vertical: ScrollBar { policy: favArea.contentHeight > favArea.height + 1 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
                delegate: Cell {
                    required property var modelData
                    width: favArea.cellWidth - 4 - (favArea.contentHeight > favArea.height + 1 ? 3 : 0); height: favArea.cellHeight - 4
                    b: modelData.bank; n: modelData.number; showBank: true; inList: true
                }
            }
            MoreBelow { view: favArea }
            Text {
                visible: grid.listModel.length === 0
                anchors.centerIn: parent
                width: parent.width - 40; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                text: grid.favoritesOnly && grid.favoriteList.length === 0 ? qsTr("No favourites yet: click the star of a sound to add it.")
                      : grid.favoritesOnly ? qsTr("No favourite matches the category or the search.")
                      : qsTr("No sound matches the category or the search.")
                color: Theme.textDim; font.pixelSize: 13
            }
        }
        // Anteprima (20/12/2026): la stessa impostazione del catalogo. Il clic manda sempre il suono; con una
        // frase scelta la suona anche, così si sente il suono quando niente è in riproduzione. Mentre suona un
        // brano la frase tace. «Nessuna» corrisponde a «Spenta» e a «Solo invio» del catalogo.
        RowLayout {
            Layout.fillWidth: true; Layout.leftMargin: 12; Layout.rightMargin: 12; Layout.bottomMargin: 8
            spacing: 4
            readonly property bool noPhrase: catalog.previewStyle === "off" || catalog.previewStyle === "send"
            Text { text: qsTr("Phrase"); color: Theme.textDim; font.pixelSize: 12; Layout.rightMargin: 4 }
            Repeater {
                model: [
                    { value: "send", text: qsTr("None"), tip: qsTr("A click only sends the sound: you play it on the instrument") },
                    { value: "category", text: qsTr("Category"), tip: qsTr("A phrase suited to the sound's category") },
                    { value: "slow", text: qsTr("Slow"), tip: qsTr("A few legato notes, the last one held") },
                    { value: "fast", text: qsTr("Fast"), tip: qsTr("One octave up and down in sixteenths") },
                    { value: "chords", text: qsTr("Chords"), tip: qsTr("C, A minor, F, G and C again") }
                ]
                delegate: AbstractButton {
                    id: pb
                    required property var modelData
                    readonly property bool on: modelData.value === "send" ? parent.noPhrase : catalog.previewStyle === modelData.value
                    implicitHeight: 28; implicitWidth: Math.max(54, ptx.implicitWidth + 18)
                    text: modelData.text
                    focusPolicy: Qt.NoFocus   // le frecce restano alla griglia
                    onClicked: {
                        if (modelData.value !== "send" || !parent.noPhrase) catalog.previewStyle = modelData.value
                        if (grid.picked !== "") catalog.phraseFor(grid.lastCategory, 0)
                        keys.forceActiveFocus()
                    }
                    ToolTip.visible: hovered; ToolTip.delay: 500; ToolTip.text: modelData.tip
                    Accessible.role: Accessible.RadioButton; Accessible.checked: on; Accessible.name: qsTr("Phrase") + ": " + text
                    contentItem: Text { id: ptx; text: pb.text; color: pb.on ? Theme.accentText : Theme.textSoft; font.pixelSize: 12; font.bold: pb.on; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { radius: 5; color: pb.on ? Theme.accent : (pb.down ? Theme.borderStrong : pb.hovered ? Theme.surface2 : "transparent"); border.color: pb.on ? Theme.accent : Theme.borderStrong }
                }
            }
            AbstractButton {
                id: replay
                Layout.leftMargin: 6
                implicitHeight: 28; implicitWidth: rtx.implicitWidth + 20
                enabled: grid.picked !== "" && !parent.noPhrase && midi.online
                focusPolicy: Qt.NoFocus
                text: "▶ " + qsTr("Play again")
                onClicked: { catalog.phraseFor(grid.lastCategory, 0); keys.forceActiveFocus() }
                ToolTip.visible: hovered; ToolTip.delay: 500; ToolTip.text: qsTr("Plays the phrase again with the sound you tried")
                Accessible.role: Accessible.Button; Accessible.name: text
                contentItem: Text { id: rtx; text: replay.text; color: Theme.accent; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: replay.enabled ? 1 : 0.45 }
                background: Rectangle { radius: 5; color: replay.down ? Theme.borderStrong : replay.hovered ? Theme.surface2 : "transparent"; border.color: Theme.borderStrong }
            }
            Text {
                Layout.fillWidth: true; Layout.leftMargin: 10
                text: qsTr("Click or tap: try the sound on the instrument · double-click: choose and close · keyboard: arrows and Space to try, Enter to choose")
                color: Theme.textDim; font.pixelSize: 11; elide: Text.ElideRight
                ToolTip.visible: helpHover.hovered && truncated; ToolTip.text: text
                HoverHandler { id: helpHover }
            }
        }
    }

    // Quando non tutto sta nella finestra: sfumatura in basso con l'invito a scorrere (sparisce in fondo)
    component MoreBelow: Rectangle {
        id: more
        property Flickable view
        readonly property bool hasMore: view && view.contentHeight > view.height + 1 && view.contentY + view.height < view.contentHeight - 4
        anchors.left: view ? view.left : undefined; anchors.right: view ? view.right : undefined
        anchors.bottom: view ? view.bottom : undefined
        anchors.rightMargin: 12
        height: 46
        visible: hasMore
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(Theme.surface.r, Theme.surface.g, Theme.surface.b, 0) }
            GradientStop { position: 0.7; color: Theme.surface }
        }
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: 4
            radius: 11; height: 22; width: mt.implicitWidth + 20
            color: Theme.surface2; border.color: Theme.accent
            Text { id: mt; anchors.centerIn: parent; text: qsTr("More below: scroll") + "  ▾"; color: Theme.text; font.pixelSize: 12 }
            MouseArea { anchors.fill: parent; onClicked: more.view.contentY = Math.min(more.view.contentHeight - more.view.height, more.view.contentY + more.view.height * 0.8) }
        }
    }

    // Casella di un suono: codice (A01), nome, stella dei preferiti
    component Cell: Rectangle {
        id: cell
        property int b: 0
        property int n: 0
        property bool showBank: false
        property bool inList: false           // nelle liste si vedono solo i suoni trovati: niente attenuazione
        readonly property string name: grid.nameOf(b, n)
        readonly property bool current: (b === grid.bank && n === grid.program && !grid.listView) || grid.picked === grid.key(b, n)
        readonly property bool fav: { appSettings.favorites; return appSettings.isFavorite(grid.key(b, n)) }
        readonly property bool dim: !inList && !grid.matches(name)
        radius: 5
        color: current ? Theme.selected : ma.containsMouse ? Theme.borderStrong : Theme.surface2
        border.color: current ? Theme.accent : Theme.border
        opacity: dim ? 0.3 : 1
        Accessible.role: Accessible.Button
        Accessible.name: (showBank && b >= 0 ? presets.banks[b] + " " : "") + grid.code(n) + " " + name
        MouseArea {
            id: ma
            anchors.fill: parent; hoverEnabled: true
            onClicked: grid.pick(cell.b, cell.n, false)
            onDoubleClicked: grid.pick(cell.b, cell.n, true)
        }
        Text {
            id: codeText
            x: 6; anchors.verticalCenter: parent.verticalCenter
            width: cell.showBank ? 66 : 24   // larghezza fissa: i nomi partono tutti allo stesso punto
            text: (cell.showBank && cell.b >= 0 ? presets.banks[cell.b] + " " : "") + grid.code(cell.n)
            color: Theme.textDim; font.pixelSize: 11; font.family: Theme.mono
        }
        Text {
            anchors.left: codeText.right; anchors.leftMargin: 6; anchors.right: star.left; anchors.rightMargin: 2
            anchors.verticalCenter: parent.verticalCenter
            text: cell.name !== "" ? cell.name : cell.b < 0 ? String(cell.n + 1).padStart(3, "0") : "—"
            color: Theme.text; font.pixelSize: 12; elide: Text.ElideRight
        }
        // La stella si prende in un'area più grande del disegno (touch)
        Item {
            id: star
            width: 30; height: parent.height; anchors.right: parent.right
            Text {
                anchors.centerIn: parent
                text: cell.fav ? "★" : "☆"
                color: cell.fav ? Theme.fav : (ma.containsMouse || starMa.containsMouse ? Theme.textSoft : Theme.textDim)
                font.pixelSize: 15
            }
            MouseArea {
                id: starMa
                anchors.fill: parent; hoverEnabled: true
                onClicked: appSettings.toggleFavorite(grid.key(cell.b, cell.n))
                Accessible.role: Accessible.CheckBox
                Accessible.name: cell.fav ? qsTr("Remove from favourites") : qsTr("Add to favourites")
            }
        }
    }
}
