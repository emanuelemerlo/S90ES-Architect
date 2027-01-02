import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

// Total Librarian (specifica 02): banchi a sinistra, posizioni al centro, dettagli a destra.
Item {
    id: page
    property var selected: []      // righe selezionate
    property int anchor: -1
    property int current: -1
    property var info: ({})
    // Ascolto automatico (LIB-65): quando la posizione scelta resta ferma un attimo va nell'edit buffer
    onCurrentChanged: if (librarian.autoListen) autoListenTimer.restart()
    Timer {
        id: autoListenTimer; interval: 350
        onTriggered: if (librarian.autoListen && midi.online && !librarian.busy && page.current >= 0 && !page.info.empty && page.selected.length <= 1) librarian.sendToEditBuffer(page.current, false)
    }
    // Categorie per la scelta nei dettagli e nelle Proprietà (LIB-11)
    readonly property var catChoices: librarian.categoryChoices()
    component Combo: ComboBox {
        id: cbx
        implicitHeight: 32
        contentItem: Text { leftPadding: 10; text: cbx.displayText; color: cbx.enabled ? Theme.text : Theme.textDim; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
        background: Rectangle { radius: 6; color: Theme.surface2; border.color: cbx.activeFocus ? Theme.accent : Theme.borderStrong }
    }

    // "row" è la posizione nel banco (slot); con la vista ordinata l'intervallo Shift segue le righe mostrate
    // Editor che apre la patch della posizione (null se vuota o di un tipo senza editor)
    function editorFor(slot) {
        return voiceEditor.libraryHasMine(slot) ? voiceEditor : drumEditor.libraryHasMine(slot) ? drumEditor : perfEditor.libraryHasMine(slot) ? perfEditor
             : masterEditor.libraryHasMine(slot) ? masterEditor : multiEditor.libraryHasMine(slot) ? multiEditor : null
    }
    function rename(slot, name) { nameEdit.row = slot; nameEdit.text = name; nameEdit.open() }
    function select(row, mods) {
        if (mods & Qt.ShiftModifier && anchor >= 0) {
            var s = []
            var a = librarian.rowOf(anchor), z = librarian.rowOf(row)
            for (var i = Math.min(a, z); i <= Math.max(a, z); i++) s.push(librarian.slotAt(i))
            selected = s
        } else if (mods & Qt.ControlModifier) {
            var t = selected.slice()
            var k = t.indexOf(row)
            if (k >= 0) t.splice(k, 1); else t.push(row)
            selected = t
            anchor = row
        } else {
            selected = [row]
            anchor = row
        }
        current = row
        librarian.current = row
        info = librarian.details(row)
    }
    function rows() { return selected.length ? selected : (current >= 0 ? [current] : []) }
    // LIB-16
    function selectAll() {
        var s = []
        for (var i = 0; i < slotList.count; i++) s.push(i)
        selected = s
        if (current < 0 && s.length) { current = 0; librarian.current = 0; info = librarian.details(0) }
    }
    // Toglie la selezione multipla: resta la posizione corrente (anche Esc nella lista)
    function deselectAll() { selected = [] }
    function invertSelection() {
        var s = []
        for (var i = 0; i < slotList.count; i++) if (selected.indexOf(i) < 0) s.push(i)
        selected = s
    }
    // Va a una posizione di un altro banco (ricerca, LIB-15)
    function goTo(code, slot, doc) {
        if (doc !== undefined && doc !== librarian.activeDocument) { selected = []; librarian.switchTo(doc) }
        librarian.bank = code
        Qt.callLater(function() {
            page.select(slot, 0)
            slotList.positionViewAtIndex(librarian.rowOf(slot), ListView.Center)
            slotList.forceActiveFocus()
        })
    }
    readonly property bool sorted: librarian.sortKey !== ""
    // Solo per le prove (S90ES_UI_TEST=librarian|file|azione|argomento)
    function testAction(a, arg) {
        if (a === "sort") librarian.sortBy(arg || "name")
        if (a === "select") select(Number(arg || 0), 0)
        if (a === "find") { findField.text = arg; findField.forceActiveFocus() }
        if (a === "dup") dupDlg.openFor([])
        if (a === "props") { select(10, 0); select(12, Qt.ShiftModifier); propsDlg.openFor(rows()); catCheck.checked = true; catBox.currentIndex = 4; comCheck.checked = true; comBox.text = "Dal SysEx" }
        if (a === "swap") { select(Number(arg || 0), 0); swapPicker.openSwap(qsTr("Swap %1 with…").arg(info.label || ""), librarian.bankKind, librarian.bank, current) }
        if (a === "more") moreMenu.popup(moreBtn, 0, moreBtn.height)
        if (a === "check") checkDlg.openNow()
        if (a === "name") nameDlg.ask(-1)
        if (a === "rename") nameDlg.ask(librarian.activeDocument)
        if (a === "openlist") openList.show()
        if (a === "modify") librarian.rename(0, "Recupero")
        if (a === "fmt") {   // prova dei formati: arg = cartella di lavoro
            var log = function(t) { console.log("FMT", t, JSON.stringify(librarian.documents[librarian.activeDocument])) }
            librarian.open("file://" + arg + "/FOLKIII.S7E"); log("open S7E")
            console.log("FMT long", librarian.saveAs("file://" + arg + "/Nome troppo lungo.S7V"))
            console.log("FMT short", librarian.saveAs("file://" + arg + "/FOLK.S7V")); log("saved S7V")
            librarian.open("file://" + arg + "/POOH.S7A"); librarian.rename(0, "Cambiata")
            console.log("FMT s7a save", librarian.save()); log("saved S7A")
            console.log("FMT s7a->s7v", librarian.saveAs("file://" + arg + "/POOHV.S7V"))
            console.log("FMT newall", librarian.newNamed("Nuova"), librarian.saveAs("file://" + arg + "/NEW.S7A"))
        }
        if (a === "flow") {   // prova: nuova con nome, modifica, Salva nella cartella, rinomina
            librarian.newNamed("Prova UX"); librarian.rename(0, "Test1"); var ok = librarian.save()
            console.log("FLOW save", ok, JSON.stringify(librarian.documents[librarian.activeDocument]))
            console.log("FLOW rename", JSON.stringify(librarian.renameDocument(librarian.activeDocument, "Prova rinominata")), JSON.stringify(librarian.documents[librarian.activeDocument]))
            console.log("FLOW folder", JSON.stringify(librarian.folderLibraries().map(function(x) { return x.name + "." + x.format })))
        }
        if (a === "paste") { select(0, 0); librarian.bank = 0x40; Qt.callLater(function() { page.select(0, 0); librarian.copy([0]); librarian.newLibrary(); librarian.bank = 0x40; librarian.paste(2) }) }
        if (a === "second" || a === "blank") { if (a === "blank") { librarian.newDocument(); librarian.switchTo(0) } else librarian.open("file://" + arg); select(2, 0) }  // LIB-03
        if (a === "listen") { select(Number(arg || 0), 0); librarian.sendToEditBuffer(current) }   // ascolto di prova
        if (a === "sel") { var p = arg.split(","); selected = p.map(Number); current = selected[0]; librarian.current = current }
    }

    // Controllo della libreria (ARC-64): prima di salvare o trasmettere
    Popup {
        id: checkDlg
        property var items: []
        function openNow() { items = librarian.checkLibrary(); open() }
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent ? parent.width - 40 : 640, 640)
        height: Math.min(parent ? parent.height - 60 : 520, chk.implicitHeight + 40)
        modal: true; padding: 18
        Overlay.modal: Rectangle { color: Theme.scrim }
        background: DialogFrame {}
        ScrollView {
            anchors.fill: parent; contentWidth: availableWidth; clip: true
            ColumnLayout {
                id: chk; width: parent.width; spacing: 6
                RowLayout {
                    Text { Layout.fillWidth: true; text: qsTr("Check of “%1”").arg(librarian.fileName); color: Theme.text; font.pixelSize: 17; font.bold: true; elide: Text.ElideRight }
                    Btn { text: qsTr("Close"); onClicked: checkDlg.close() }
                }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; color: checkDlg.items.length ? Theme.textSoft : Theme.ok
                    text: checkDlg.items.length ? qsTr("Click a line to go to the position.")
                                                : qsTr("Everything is in order: the voices used by performances and multis are there, and no PLG board is needed.")
                }
                Repeater {
                    model: checkDlg.items
                    delegate: Rectangle {
                        required property var modelData
                        Layout.fillWidth: true; implicitHeight: it.implicitHeight + 10; radius: 4
                        color: ima.containsMouse ? Theme.surface2 : "transparent"
                        Text {
                            id: it; x: 6; y: 5; width: parent.width - 12; wrapMode: Text.WordWrap; font.pixelSize: 13
                            color: modelData.kind === "missing" ? Theme.bad : modelData.kind === "board" ? Theme.warn : Theme.textSoft
                            text: (modelData.kind === "missing" ? "✕ " : modelData.kind === "board" ? "▲ " : "· ") + modelData.text
                        }
                        MouseArea { id: ima; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                    onClicked: { checkDlg.close(); if (modelData.slot >= 0) page.goTo(modelData.code, modelData.slot); else librarian.bank = modelData.code } }
                    }
                }
            }
        }
    }

    Connections {
        target: librarian
        function onLibraryChanged() { if (page.current >= 0) page.info = librarian.details(page.current) }
        function onBankChanged() { page.selected = []; page.current = -1; page.info = ({}) }
    }

    component Btn: Button {
        id: b
        Accessible.name: b.text.length <= 2 && b.tip !== undefined && b.tip !== "" ? b.tip : b.text
        property bool primary: false
        property string tip: ""
        implicitHeight: 30
        leftPadding: 10; rightPadding: 10
        ToolTip.visible: hovered && tip !== ""; ToolTip.text: tip; ToolTip.delay: 500
        property string iconName: ""
        contentItem: IconText { text: b.text; icon: b.iconName; allowStack: false; dark: b.primary; iconOpacity: 1; color: b.primary ? Theme.accentText : Theme.text; bold: b.primary; fontSize: 13; opacity: b.enabled ? 1 : 0.4 }
        background: Rectangle { radius: 6; color: b.primary ? Theme.accent : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.primary ? Theme.accent : Theme.borderStrong; opacity: b.enabled ? 1 : 0.6 }
    }

    // Librerie: formato dell'app .s90es (identico al .all di ES Tools), .all a scelta
    readonly property string folderUrl: "file:///" + librarian.libraryFolder.replace(/^\/+/, "")
    // Modifiche non salvate: un pallino arancione (come la spia di un tasto acceso), uguale su ogni
    // sistema; l'asterisco di Windows non è un'abitudine di macOS, iPad e Android. La matita resta
    // per «rinomina».
    component UnsavedDot: Rectangle {
        width: 9; height: 9; radius: 4.5; color: Theme.unsaved
        HoverHandler { id: udh }
        ToolTip.visible: udh.hovered; ToolTip.delay: 300; ToolTip.text: qsTr("Changes not saved yet")
        Accessible.name: qsTr("Changes not saved yet")
    }

    // Gruppo di comandi con il suo titolo
    component ToolGroup: Rectangle {
        id: tg
        property string title: ""
        default property alias content: tgRow.data
        width: tgCol.implicitWidth + 10; height: tgCol.implicitHeight + 8
        // senza titolo, come nelle altre schede: il bordo leggero basta a raggruppare
        radius: 8; color: "transparent"; border.color: Theme.border
        Column {
            id: tgCol
            x: 5; y: 4; spacing: 3
            Row { id: tgRow; spacing: 4 }
        }
    }

    FileDialog {
        id: openDlg
        title: qsTr("Open a library")
        currentFolder: page.folderUrl
        nameFilters: [qsTr("Libraries and sound files (*.s90es *.all *.ALL *.S7A *.S7V *.S7E *.s7a *.s7v *.s7e *.W4E *.W4V *.W4A *.W2E *.W2V *.W2A *.W6E *.w4e *.w4v *.w4a *.w2e *.w2v *.w2a *.w6e *.syx *.SYX *.voi *.drm *.prf *.mix *.mst)"),
                      qsTr("S90ES Architect library (*.s90es)"), qsTr("ES Tools Total Library (*.all *.ALL)"),
                      qsTr("S90 ES files for the USB stick (*.S7A *.S7V *.S7E *.s7a *.s7v *.s7e)"), qsTr("S90 ES SysEx and ES Tools sound files (*.syx *.SYX *.voi *.drm *.prf *.mix *.mst)"), qsTr("All files (*)")]
        onAccepted: librarian.open(selectedFile)
    }
    FileDialog {
        id: saveDlg
        title: qsTr("Save the library")
        fileMode: FileDialog.SaveFile
        currentFolder: page.folderUrl
        // Formato dall'elenco: .s90es tiene tutto, commenti compresi; .S7A tutto per la penna USB;
        // .S7V e .S7E solo le voci, per la penna USB (nome in 8 caratteri)
        readonly property var suffixes: ["s90es", "all", "S7A", "S7V", "S7E"]
        defaultSuffix: suffixes[Math.max(0, selectedNameFilter.index)]
        nameFilters: [qsTr("S90ES Architect library: everything, with comments (*.s90es)"), qsTr("ES Tools Total Library (*.all)"),
                      qsTr("S90 ES All for the USB stick: everything except comments (*.S7A)"),
                      qsTr("S90 ES All Voice for the USB stick: voices only (*.S7V)"), qsTr("Yamaha Voice Editor: voices only (*.S7E)")]
        onAccepted: { if (librarian.saveAs(selectedFile)) page.proceed() ; else unsaved.pending = "" }
        onRejected: unsaved.pending = ""
        function openFor() {
            var path = (librarian.documents[librarian.activeDocument] || {}).path || ""
            var ext = path.lastIndexOf(".") > 0 ? path.substring(path.lastIndexOf(".") + 1) : "s90es"
            var i = suffixes.map(function(x) { return x.toLowerCase() }).indexOf(ext.toLowerCase())
            selectedNameFilter.index = Math.max(0, i)
            selectedFile = (path !== "" ? "file:///" + path.replace(/^\/+/, "") : page.folderUrl + "/" + librarian.fileName + ".s90es")
            open()
        }
    }
    Connections {
        target: librarian
        function onSaveAsNeeded() { saveDlg.openFor() }
        function onAllTemplateNeeded() { allTpl.open() }
    }
    // .S7A: sistema, arpeggi e catena vengono da un file All salvato dallo strumento (FILE › SAVE, tipo All)
    Dialog {
        id: allTpl
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        width: Math.min(520, page.width - 40)
        title: qsTr("All file of your instrument")
        background: DialogFrame {}
        header: Text { text: allTpl.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4 }
        contentItem: Text {
            wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 13
            text: qsTr("An All file (.S7A) also holds the instrument's settings, user arpeggios and chain, which a library does not have. Choose an All file saved by your S90 ES (FILE › SAVE, type All, for example your backup): those parts are taken unchanged from it, the rest comes from the library.")
        }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: allTpl.close() }
            Btn { text: qsTr("Choose the All file…"); primary: true; onClicked: { allTpl.close(); allTplFile.open() } }
            Item { implicitWidth: 8; implicitHeight: 52 }
        }
    }
    FileDialog {
        id: allTplFile
        title: qsTr("All file saved by the S90 ES")
        nameFilters: [qsTr("S90 ES All (*.S7A *.s7a)")]
        onAccepted: if (librarian.saveAllWithTemplate(selectedFile)) page.proceed()
    }

    // Nome di una libreria nuova, e rinomina in qualsiasi momento
    Dialog {
        id: nameDlg
        property int doc: -1          // -1: libreria nuova
        property string error: ""
        function ask(d) {
            doc = d; error = ""
            libNameField.text = d < 0 ? qsTr("New library") : librarian.documentTitle(d)
            open(); libNameField.forceActiveFocus(); libNameField.selectAll()
        }
        function done() {
            if (doc < 0) { librarian.newNamed(libNameField.text); close(); return }
            error = librarian.renameDocument(doc, libNameField.text)
            if (error === "") close()
        }
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        width: Math.min(440, page.width - 40)
        title: doc < 0 ? qsTr("New library") : qsTr("Rename the library")
        background: DialogFrame {}
        header: Text { text: nameDlg.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4 }
        contentItem: ColumnLayout {
            spacing: 6
            Text { text: qsTr("Name"); color: Theme.textSoft; font.pixelSize: 12 }
            TextField {
                id: libNameField
                Layout.fillWidth: true; color: Theme.text; font.pixelSize: 14
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: libNameField.activeFocus ? Theme.accent : Theme.borderStrong }
                onAccepted: nameDlg.done()
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 12
                color: nameDlg.error !== "" ? Theme.warn : Theme.textDim
                text: nameDlg.error !== "" ? nameDlg.error
                    : nameDlg.doc >= 0 && (librarian.documents[nameDlg.doc] || {}).path ? qsTr("The file is renamed too, in the same folder.")
                    : qsTr("It becomes the file name: Save puts it in %1.").arg(librarian.libraryFolder)
            }
        }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: nameDlg.close() }
            Btn { text: nameDlg.doc < 0 ? qsTr("Create") : qsTr("Rename"); primary: true; enabled: libNameField.text.trim() !== ""; onClicked: nameDlg.done() }
            Item { implicitWidth: 8; implicitHeight: 52 }
        }
    }

    // Apri: le librerie della cartella predefinita, più recenti prima; «Sfoglia…» per le altre
    Dialog {
        id: openList
        property var items: []
        function show() { items = librarian.folderLibraries(); open() }
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        width: Math.min(560, page.width - 40)
        height: Math.min(520, page.height - 40)
        title: qsTr("Open a library")
        background: DialogFrame {}
        header: Text { text: openList.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4 }
        contentItem: ColumnLayout {
            spacing: 6
            Text { Layout.fillWidth: true; text: librarian.libraryFolder; color: Theme.textDim; font.pixelSize: 12; elide: Text.ElideMiddle }
            Text {
                visible: openList.items.length === 0
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 13; topPadding: 12
                text: qsTr("No libraries in this folder yet. Libraries you save go here; use Browse… for files elsewhere.")
            }
            ListView {
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true; spacing: 2
                model: openList.items
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle {
                    id: li
                    required property var modelData
                    width: ListView.view.width; height: appSettings.touchMode ? 48 : 38; radius: 6
                    color: lma.containsMouse ? Theme.surface2 : "transparent"
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10; spacing: 10
                        Text { Layout.fillWidth: true; text: li.modelData.name; color: Theme.text; font.pixelSize: 14; elide: Text.ElideRight }
                        Text { text: li.modelData.open ? qsTr("open") : ""; color: Theme.accent; font.pixelSize: 12 }
                        Text { text: "." + li.modelData.format; color: Theme.textDim; font.pixelSize: 12 }
                        Text { text: li.modelData.date; color: Theme.textDim; font.pixelSize: 12 }
                    }
                    MouseArea { id: lma; anchors.fill: parent; hoverEnabled: true
                                onClicked: { openList.close(); librarian.open("file:///" + li.modelData.path.replace(/^\/+/, "")) } }
                }
            }
        }
        footer: RowLayout {
            spacing: 8
            Item { implicitWidth: 8 }
            Btn { text: qsTr("Browse…"); onClicked: { openList.close(); openDlg.open() } }
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: openList.close() }
            Item { implicitWidth: 8; implicitHeight: 52 }
        }
    }

    // Nessuna modifica si perde senza chiedere (Architettura §Sicurezza dei dati): prima di Nuova e Apri
    // Con più librerie aperte (LIB-03) Nuova e Apri aggiungono una linguetta: chiede solo la chiusura
    function guard(action, doc) {
        if (action === "close" && doc !== undefined && doc !== librarian.activeDocument) librarian.switchTo(doc)
        if (!librarian.modified) { unsaved.pending = action; proceed(); return }
        unsaved.pending = action
        unsaved.open()
    }
    function proceed() {
        var a = unsaved.pending
        unsaved.pending = ""
        if (a === "new") nameDlg.ask(-1)
        else if (a === "open") openList.show()
        else if (a === "close") { page.selected = []; page.current = -1; page.info = ({}); librarian.closeDocument(librarian.activeDocument) }
    }
    Dialog {
        id: unsaved
        property string pending: ""
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        width: Math.min(480, page.width - 40)
        title: qsTr("Unsaved changes")
        background: DialogFrame {}
        header: Text { text: unsaved.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4 }
        contentItem: Text {
            wrapMode: Text.WordWrap; color: Theme.textSoft
            text: qsTr("The library “%1” has changes that are not saved. Save them before continuing?").arg(librarian.fileName || qsTr("New library"))
        }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: { unsaved.pending = ""; unsaved.close() } }
            Btn { text: qsTr("Don't save"); onClicked: { unsaved.close(); page.proceed() } }
            Btn {
                text: qsTr("Save"); primary: true
                onClicked: {
                    unsaved.close()
                    // senza file: nella cartella delle librerie con il suo nome; se c'è già, si sceglie dove
                    if (librarian.save()) page.proceed()
                    else if (!librarian.hasPath) saveDlg.openFor()
                    else unsaved.pending = ""
                }
            }
            Item { implicitWidth: 8 }
        }
    }
    FileDialog {
        id: importDlg
        title: qsTr("Add voices from a file")
        nameFilters: [qsTr("Sound files (*.S7A *.S7V *.S7E *.W7A *.W7V *.W7E *.M7A *.w9e *.W4E *.W4V *.W4A *.W2E *.W2V *.W2A *.W6E *.w4e *.w4v *.w4a *.w2e *.w2v *.w2a *.w6e *.all *.syx *.SYX *.voi *.mid)"), qsTr("All files (*)")]
        onAccepted: librarian.importFile(selectedFile, page.current)
    }

    // ---- Librerie aperte (LIB-03) ----
    Flickable {
        id: tabBar
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
        height: 34; clip: true
        contentWidth: tabRow.width; flickableDirection: Flickable.HorizontalFlick
        Row {
            id: tabRow; spacing: 4; height: parent.height
            Repeater {
                id: tabRep
                model: librarian.documents
                delegate: Rectangle {
                    id: tab
                    required property var modelData
                    required property int index
                    readonly property bool active: index === librarian.activeDocument
                    readonly property bool dropHere: page.dragging && page.dropDoc === index && !active
                    height: appSettings.touchMode ? 40 : 30; width: Math.min(256, tabText.implicitWidth + closeX.width + 28 + (tab.modelData.modified ? 16 : 0)); radius: 6
                    color: dropHere ? Theme.okBg : (active ? Theme.surface2 : (tma.containsMouse ? Theme.surface : "transparent"))
                    border.color: dropHere ? Theme.accent : (active ? Theme.borderStrong : Theme.border)
                    MouseArea { id: tma; anchors.fill: parent; hoverEnabled: true
                                onClicked: if (!tab.active) { page.selected = []; page.current = -1; page.info = ({}); librarian.switchTo(tab.index) } }
                    Text {
                        id: tabText; anchors.verticalCenter: parent.verticalCenter; x: 10
                        width: Math.min(implicitWidth, 240 - closeX.width - 28); elide: Text.ElideMiddle
                        text: tab.modelData.name
                        color: tab.active ? Theme.text : Theme.textSoft; font.bold: tab.active
                    }
                    UnsavedDot { visible: tab.modelData.modified; anchors.verticalCenter: parent.verticalCenter; x: tabText.x + tabText.width + 7 }
                    Text {
                        id: closeX; anchors.verticalCenter: parent.verticalCenter; anchors.right: parent.right; anchors.rightMargin: 8
                        text: "×"; font.pixelSize: 16; color: cma.containsMouse ? Theme.text : Theme.textDim
                        visible: librarian.documents.length > 1 || tab.modelData.modified || tab.modelData.path !== ""
                        MouseArea { id: cma; anchors.fill: parent; anchors.margins: -4; hoverEnabled: true; onClicked: page.guard("close", tab.index)
                                    ToolTip.visible: containsMouse; ToolTip.delay: 600; ToolTip.text: qsTr("Close this library") }
                    }
                }
            }
            Rectangle {
                width: 30; height: 30; radius: 6; color: pma.containsMouse ? Theme.surface : "transparent"; border.color: Theme.border
                Text { anchors.centerIn: parent; text: "+"; color: Theme.textSoft; font.pixelSize: 16 }
                MouseArea { id: pma; anchors.fill: parent; hoverEnabled: true; onClicked: librarian.newDocument()
                            ToolTip.visible: containsMouse; ToolTip.delay: 600; ToolTip.text: qsTr("New empty library") }
            }
        }
    }

    // ---- Trascinamento delle posizioni (LIB-13) ----
    property bool dragging: false
    property var dragRows: []
    property int dropDoc: -1       // linguetta sotto il puntatore
    property int dropSlot: -1      // posizione davanti alla quale si inserisce (stessa libreria)
    function dragUpdate(item, mx, my) {
        var p = item.mapToItem(page, mx, my)
        ghost.x = p.x + 14; ghost.y = p.y + 6
        dropDoc = -1; dropSlot = -1
        var t = page.mapToItem(tabRow, p.x, p.y)
        if (p.y >= tabBar.y && p.y < tabBar.y + tabBar.height) {
            for (var i = 0; i < tabRep.count; i++) {
                var it = tabRep.itemAt(i)
                if (t.x >= it.x && t.x < it.x + it.width) { dropDoc = i; break }
            }
            return
        }
        var l = page.mapToItem(slotList, p.x, p.y)
        if (l.x < 0 || l.x > slotList.width || l.y < 0 || l.y > slotList.height) return
        var r = slotList.indexAt(l.x, l.y + slotList.contentY)
        if (r < 0) r = slotList.count
        if (r < slotList.count) {
            var row = slotList.itemAtIndex(r)
            if (row && (l.y + slotList.contentY - row.y) > row.height / 2) r++
        }
        dropSlot = r
        // scorrimento automatico vicino ai bordi
        if (l.y < 24) slotList.contentY = Math.max(0, slotList.contentY - 14)
        else if (l.y > slotList.height - 24) slotList.contentY = Math.min(Math.max(0, slotList.contentHeight - slotList.height), slotList.contentY + 14)
    }
    function dragEnd() {
        if (!dragging) return
        var rows = dragRows
        dragging = false
        if (dropDoc >= 0 && dropDoc !== librarian.activeDocument) librarian.dropRows(rows, dropDoc, -1)
        else if (dropSlot >= 0 && !page.sorted) {
            var target = dropSlot >= slotList.count ? slotList.count : librarian.slotAt(dropSlot)
            var moved = rows.filter(function(r) { return r < target }).length
            librarian.dropRows(rows, librarian.activeDocument, target)
            var s = []
            for (var k = 0; k < rows.length; k++) s.push(target - moved + k)
            selected = s; current = s[0]; anchor = s[0]; librarian.current = current; info = librarian.details(current)
        }
        dropDoc = -1; dropSlot = -1
    }
    Rectangle {
        id: ghost; z: 100; visible: page.dragging
        width: ghostText.implicitWidth + 20; height: 26; radius: 6
        color: Theme.surface2; border.color: Theme.accent; opacity: 0.92
        Text {
            id: ghostText; anchors.centerIn: parent; color: Theme.text; font.pixelSize: 12
            text: page.dropDoc >= 0 && page.dropDoc !== librarian.activeDocument
                  ? qsTr("Copy %n patch(es) into “%1”", "", page.dragRows.length).arg(librarian.documents[page.dropDoc] ? librarian.documents[page.dropDoc].name : "")
                  : (page.sorted ? qsTr("Sorted view: drop on another library's tab")
                                 : qsTr("Move %n patch(es)", "", page.dragRows.length))
        }
    }

    RowLayout {
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        anchors.top: tabBar.bottom; anchors.topMargin: 8
        spacing: 12

        // ---- Documento e banchi ----
        Rectangle {
            Layout.preferredWidth: 250; Layout.fillHeight: true
            radius: 8; color: Theme.surface; border.color: Theme.border
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 10; spacing: 8
                // Nome della libreria (* = modifiche da salvare); un clic lo rinomina
                AbstractButton {
                    id: titleBtn
                    Layout.fillWidth: true; implicitHeight: 28
                    enabled: !librarian.instrumentCopy
                    onClicked: nameDlg.ask(librarian.activeDocument)
                    ToolTip.visible: hovered; ToolTip.delay: 500
                    ToolTip.text: (librarian.documents[librarian.activeDocument] || {}).path || qsTr("Not saved yet")
                    contentItem: RowLayout {
                        spacing: 6
                        Text { Layout.fillWidth: true; Layout.maximumWidth: implicitWidth; text: librarian.fileName; color: Theme.text; font.bold: true; font.pixelSize: 15; elide: Text.ElideMiddle }
                        UnsavedDot { visible: librarian.modified }
                        Item { Layout.fillWidth: true }
                        PencilIcon { visible: titleBtn.enabled; Layout.alignment: Qt.AlignVCenter; size: 14; active: titleBtn.hovered }
                    }
                    background: Rectangle { radius: 5; color: titleBtn.hovered ? Theme.surface2 : "transparent" }
                }
                // Copia dello strumento: quando è stata letta, e la verifica a richiesta (solo le differenze)
                ColumnLayout {
                    visible: librarian.instrumentCopy
                    Layout.fillWidth: true; spacing: 4
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12
                        text: { librarian.mirrorRevision; var i = librarian.mirrorInfo(); return qsTr("The instrument's memory as last read (%1). Changes made on the instrument since then are not here until you check.").arg(i.complete || i.updated || "—") }
                    }
                    Btn {
                        Layout.fillWidth: true; iconName: "confronta"
                        text: qsTr("Check with the instrument")
                        enabled: midi.online && !librarian.busy
                        tip: qsTr("Reads the instrument's memory again (about 3 minutes) and updates only the positions that changed")
                        onClicked: librarian.verifyInstrumentCopy()
                    }
                }
                GridLayout {
                    columns: 2; columnSpacing: 6; rowSpacing: 6; Layout.fillWidth: true
                    Btn { Layout.fillWidth: true; text: qsTr("New…"); onClicked: nameDlg.ask(-1); tip: qsTr("Opens a new empty library next to the others, with the name you choose") }
                    Btn { Layout.fillWidth: true; text: qsTr("Open…"); onClicked: openList.show(); tip: qsTr("The libraries in your library folder, or any other file") }
                    Btn { Layout.fillWidth: true; text: qsTr("Save"); enabled: librarian.modified; onClicked: if (!librarian.save()) saveDlg.openFor(); tip: qsTr("A new library goes into your library folder with its name") }
                    Btn { Layout.fillWidth: true; text: qsTr("Save as…"); onClicked: saveDlg.openFor()
                          tip: qsTr("Choose name and format: .s90es keeps everything with comments; .S7A, .S7V and .S7E go on a USB stick for the instrument (FILE › LOAD)") }
                }
                Btn { Layout.fillWidth: true; text: qsTr("Add voices from a file…"); iconName: "voice"; onClicked: importDlg.open()
                      tip: qsTr("Adds to this library the voices of another file (S90 ES, Motif ES, MO, Rack ES, SysEx), from the selected USER position on. To open a file as a library of its own, use Open…") }
                Text { text: qsTr("BANKS"); color: Theme.textDim; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8; topPadding: 4 }
                ListView {
                    id: bankList
                    Layout.fillWidth: true; Layout.fillHeight: true
                    clip: true; spacing: 2
                    model: librarian.banks
                    delegate: Rectangle {
                        required property var modelData
                        width: bankList.width; height: 40; radius: 6
                        color: librarian.bank === modelData.code ? Theme.selected : (bma.containsMouse ? Theme.surface2 : "transparent")
                        MouseArea { id: bma; anchors.fill: parent; hoverEnabled: true; onClicked: librarian.bank = modelData.code }
                        Column {
                            anchors.verticalCenter: parent.verticalCenter; x: 8
                            Text { text: modelData.name; color: Theme.text; font.bold: librarian.bank === modelData.code }
                            Text { text: modelData.kind + " · " + modelData.used + "/" + modelData.size + (modelData.plg ? " · " + qsTr("needs the board") : ""); color: Theme.textDim; font.pixelSize: 12 }
                        }
                    }
                }
                Btn { Layout.fillWidth: true; text: qsTr("Receive from the instrument…"); iconName: "ricevi"; enabled: midi.online && !librarian.busy; onClicked: transferDlg.openFor("receive") }
                Btn { Layout.fillWidth: true; text: qsTr("Transmit to the instrument…"); iconName: "invia"; enabled: midi.online && !librarian.busy; onClicked: transferDlg.openFor("transmit") }
            }
        }

        // ---- Posizioni ----
        Rectangle {
            Layout.fillWidth: true; Layout.fillHeight: true
            radius: 8; color: Theme.surface; border.color: Theme.border
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 10; spacing: 8
                // Ricerca su tutti i banchi (LIB-15) ed esportazioni e opzioni
                RowLayout {
                    Layout.fillWidth: true; spacing: 6
                    TextField {
                        id: findField
                        Layout.fillWidth: true; Layout.maximumWidth: 360; Layout.minimumWidth: 140
                        placeholderText: qsTr("Find by name, category or comment (Ctrl+F)")
                        color: Theme.text; placeholderTextColor: Theme.textDim
                        background: Rectangle { radius: 6; color: Theme.surface2; border.color: findField.activeFocus ? Theme.accent : Theme.borderStrong }
                        onTextChanged: { found.results = librarian.search(text); if (text.length && !found.opened) found.open(); if (!text.length) found.close() }
                        Keys.onDownPressed: if (found.results.length) { found.open(); foundList.forceActiveFocus(); foundList.currentIndex = 0 }
                        Keys.onReturnPressed: if (found.results.length) { var r = found.results[0]; found.close(); page.goTo(r.code, r.index, r.doc) }
                        Keys.onEscapePressed: { text = ""; slotList.forceActiveFocus() }
                        Popup {
                            id: found
                            property var results: []
                            y: findField.height + 4
                            width: Math.max(findField.width, 460); height: Math.min(360, foundList.contentHeight + 40)
                            padding: 6
                            background: Rectangle { radius: 8; color: Theme.surface; border.color: Theme.borderStrong }
                            ColumnLayout {
                                anchors.fill: parent; spacing: 4
                                Text { text: found.results.length ? qsTr("%n result(s): double click or Enter to go there", "", found.results.length) : qsTr("Nothing found"); color: Theme.textDim; font.pixelSize: 12 }
                                ListView {
                                    id: foundList
                                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                                    model: found.results
                                    ScrollBar.vertical: ScrollBar { }
                                    Keys.onReturnPressed: { var r = found.results[currentIndex]; found.close(); page.goTo(r.code, r.index, r.doc) }
                                    delegate: Rectangle {
                                        required property var modelData
                                        required property int index
                                        width: foundList.width; height: 26; radius: 4
                                        color: foundList.currentIndex === index ? Theme.selected : (fma.containsMouse ? Theme.surface2 : "transparent")
                                        MouseArea {
                                            id: fma; anchors.fill: parent; hoverEnabled: true
                                            onClicked: foundList.currentIndex = index
                                            onDoubleClicked: { found.close(); page.goTo(modelData.code, modelData.index, modelData.doc) }
                                        }
                                        RowLayout {
                                            anchors.fill: parent; anchors.leftMargin: 6; spacing: 8
                                            Text { visible: librarian.documents.length > 1; Layout.preferredWidth: 110; text: modelData.docName; elide: Text.ElideMiddle; color: Theme.accent; font.pixelSize: 12 }
                                            Text { Layout.preferredWidth: 150; text: modelData.label; color: Theme.textDim; font.family: Theme.mono; font.pixelSize: 12 }
                                            Text { Layout.preferredWidth: 100; text: modelData.name; color: Theme.text; font.family: Theme.mono }
                                            Text { Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.textSoft; font.pixelSize: 12
                                                   text: modelData.field === "comment" ? modelData.comment : modelData.category }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    Item { Layout.fillWidth: true }
                    Btn { text: "↶ " + qsTr("Undo"); enabled: librarian.canUndo; onClicked: librarian.undo() }
                    Btn { text: "↷ " + qsTr("Redo"); enabled: librarian.canRedo; onClicked: librarian.redo() }
                    Btn {
                        id: moreBtn
                        text: "⋯"; tip: qsTr("Export and options")
                        onClicked: moreMenu.popup(moreBtn, 0, moreBtn.height)
                    }
                }
                // Comandi a gruppi, nell'ordine tipico: ascolto e strumento, selezione, modifica, ordine.
                // Ogni gruppo va a capo intero, così su un tablet stretto i comandi restano insieme
                Flow {
                    Layout.fillWidth: true; spacing: 8
                    ToolGroup {
                        title: qsTr("Sound and instrument")
                        Btn {
                            id: listenBtn
                            // stessa larghezza per «Ascolta» e «Stop»: la fila non si riordina quando cambia
                            TextMetrics { id: tmListen; font.pixelSize: 13; text: qsTr("Listen") }
                            TextMetrics { id: tmStop; font.pixelSize: 13; text: qsTr("Stop") }
                            implicitWidth: leftPadding + rightPadding + contentItem.implicitWidth
                                           - (librarian.listening ? tmStop.advanceWidth : tmListen.advanceWidth)
                                           + Math.max(tmStop.advanceWidth, tmListen.advanceWidth)
                            text: librarian.listening ? qsTr("Stop") : qsTr("Listen"); iconName: "onda"
                            enabled: librarian.listening || (midi.online && page.current >= 0 && !page.info.empty)
                            onClicked: librarian.listening ? librarian.stopListening() : librarian.sendToEditBuffer(page.current)
                            tip: qsTr("Puts the sound in the edit buffer (nothing is stored) and plays a short phrase suited to its category")
                        }
                        Btn {
                            text: qsTr("Select on the instrument"); enabled: midi.online && page.current >= 0 && librarian.selectable(page.current)
                            onClicked: librarian.selectOnInstrument(page.current)
                            tip: qsTr("Program Change: the instrument recalls what is stored in this position of its memory, not the library's version")
                        }
                        Check {
                            text: qsTr("Listen on selection"); checked: librarian.autoListen
                            onToggled: librarian.autoListen = checked
                            ToolTip.visible: hovered; ToolTip.delay: 500
                            ToolTip.text: qsTr("Every position you choose goes to the instrument's edit buffer, so you can play it (nothing is stored)")
                        }
                        Btn { text: qsTr("From edit buffer"); iconName: "ricevi"; enabled: midi.online && page.current >= 0; onClicked: librarian.receiveFromEditBuffer(page.current); tip: qsTr("Puts the instrument's edit buffer into the selected position of the library") }
                    }
                    ToolGroup {
                        title: qsTr("Selection")
                        Btn { text: qsTr("Select all"); onClicked: page.selectAll(); tip: qsTr("Ctrl+A") }
                        Btn { text: qsTr("Deselect all"); enabled: page.selected.length > 1; onClicked: page.deselectAll(); tip: qsTr("Keeps only the current position (Esc)") }
                        Btn { text: qsTr("Invert"); onClicked: page.invertSelection(); tip: qsTr("Invert the selection") }
                        Btn {
                            text: qsTr("Duplicates…"); iconName: "confronta"
                            tip: qsTr("Finds patches with the same data in the whole library or in the selection")
                            onClicked: dupDlg.openFor(page.rows().length > 1 ? page.rows() : [])
                        }
                    }
                    ToolGroup {
                        title: qsTr("Edit")
                        Btn {
                            text: qsTr("Open in the editor")
                            readonly property var target: page.current < 0 || page.info.empty ? null : page.editorFor(page.current)
                            enabled: target !== null
                            onClicked: target.editLibrarySlot(page.current)
                            tip: target === drumEditor ? qsTr("Opens the drum kit in the Drum Kit Editor") : target === perfEditor ? qsTr("Opens the performance in the Performance Editor") : target === masterEditor ? qsTr("Opens the master in the Master Editor") : target === multiEditor ? qsTr("Opens the multi in the Multi Editor") : qsTr("Opens the voice in the Voice Editor")
                        }
                        Btn { text: qsTr("Copy"); enabled: page.rows().length > 0; onClicked: librarian.copy(page.rows()) }
                        Btn { text: qsTr("Paste"); enabled: page.current >= 0 && librarian.hasClipboard; onClicked: librarian.paste(page.current); tip: qsTr("Overwrites from the selected position on") }
                        Btn { text: qsTr("Empty"); enabled: page.rows().length > 0; onClicked: librarian.clear(page.rows()) }
                        Btn {
                            text: qsTr("Properties…"); enabled: page.rows().length > 0 && !page.info.empty
                            tip: qsTr("Category and comment of the selected positions, all at once")
                            onClicked: propsDlg.openFor(page.rows())
                        }
                        Btn {
                            text: qsTr("Swap…"); enabled: page.current >= 0 && page.rows().length === 1
                            tip: qsTr("Swaps this position with another one, also in another bank of the same type. Performances and multis follow the voices")
                            onClicked: swapPicker.openSwap(qsTr("Swap %1 with…").arg(page.info.label || ""), librarian.bankKind, librarian.bank, page.current)
                        }
                    }
                    ToolGroup {
                        title: qsTr("Order")
                        Btn { text: "▲"; tip: qsTr("Move up"); enabled: !page.sorted && page.rows().length > 0 && Math.min.apply(null, page.rows()) > 0; onClicked: { var r = page.rows(); var m = Math.min.apply(null, r); librarian.move(r, m - 1); page.selected = r.map(function(x) { return x - 1 }); page.current = page.selected[0] } }
                        Btn { text: "▼"; tip: qsTr("Move down"); enabled: !page.sorted && page.rows().length > 0 && Math.max.apply(null, page.rows()) < slotList.count - 1; onClicked: { var r = page.rows(); var m = Math.min.apply(null, r); librarian.move(r, m + 1); page.selected = r.map(function(x) { return x + 1 }); page.current = page.selected[0] } }
                        Btn {
                            id: sortSelBtn
                            text: qsTr("Sort selection") + " ▾"; enabled: page.rows().length > 1
                            tip: qsTr("Reorders the selected positions in the library, by name, category or comment")
                            onClicked: sortMenu.popup(sortSelBtn, 0, sortSelBtn.height)
                        }
                    }
                }
                // Intestazioni: un clic ordina la vista (LIB-12), di nuovo inverte; «Posizione» torna all'ordine dello strumento
                RowLayout {
                    Layout.fillWidth: true; spacing: 0
                    Repeater {
                        model: [[qsTr("Position"), 140, ""], [qsTr("Name"), 160, "name"], [qsTr("Category"), 120, "category"], [qsTr("Comment"), -1, "comment"], ["", 90, null]]
                        delegate: Rectangle {
                            id: hd
                            required property var modelData
                            readonly property bool active: modelData[2] !== null && librarian.sortKey === modelData[2]
                            Layout.preferredWidth: modelData[1] > 0 ? modelData[1] : -1
                            Layout.fillWidth: modelData[1] < 0
                            implicitHeight: 22; radius: 4
                            color: hma.containsMouse && modelData[2] !== null ? Theme.surface2 : "transparent"
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: hd.modelData[0] + (hd.active && hd.modelData[2] !== "" ? (librarian.sortDescending ? "  ▼" : "  ▲") : "")
                                color: hd.active ? Theme.accent : Theme.textDim; font.pixelSize: 12; font.bold: true; leftPadding: 6
                            }
                            MouseArea {
                                id: hma; anchors.fill: parent; hoverEnabled: true
                                enabled: hd.modelData[2] !== null
                                cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                                onClicked: librarian.sortBy(hd.modelData[2])
                                ToolTip.visible: containsMouse && hd.modelData[2] !== null; ToolTip.delay: 600
                                ToolTip.text: hd.modelData[2] === "" ? qsTr("Show the positions in the instrument's order") : qsTr("Sort the view (the instrument's memory does not change)")
                            }
                        }
                    }
                }
                Rectangle {
                    visible: page.sorted
                    Layout.fillWidth: true; implicitHeight: sortNote.implicitHeight + 8; radius: 6; color: Theme.infoBg
                    Text {
                        id: sortNote; anchors.fill: parent; anchors.margins: 4; leftPadding: 4; wrapMode: Text.WordWrap
                        color: Theme.textSoft; font.pixelSize: 12
                        text: qsTr("Sorted view: the positions in the instrument stay as they are. To really reorder them use “Sort selection”.")
                    }
                }
                Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                ListView {
                    id: slotList
                    Layout.fillWidth: true; Layout.fillHeight: true
                    clip: true
                    model: librarian.slotList
                    focus: true
                    ScrollBar.vertical: ScrollBar { }
                    Keys.onUpPressed: function(e) { var r = librarian.rowOf(page.current); if (r > 0) { page.select(librarian.slotAt(r - 1), e.modifiers); positionViewAtIndex(r - 1, ListView.Contain) } }
                    Keys.onDownPressed: function(e) { var r = librarian.rowOf(page.current); if (r < count - 1) { page.select(librarian.slotAt(r + 1), e.modifiers); positionViewAtIndex(r + 1, ListView.Contain) } }
                    Keys.onReturnPressed: if (midi.online && page.current >= 0) librarian.sendToEditBuffer(page.current)
                    Keys.onPressed: function(e) {
                        if (e.matches(StandardKey.SelectAll)) { page.selectAll(); e.accepted = true }
                        else if (e.key === Qt.Key_Escape && page.selected.length > 1) { page.deselectAll(); e.accepted = true }
                        else if (e.matches(StandardKey.Copy)) { librarian.copy(page.rows()); e.accepted = true }
                        else if (e.matches(StandardKey.Paste)) { librarian.paste(page.current); e.accepted = true }
                        else if (e.matches(StandardKey.Find)) { findField.forceActiveFocus(); e.accepted = true }
                        else if (e.key === Qt.Key_F2 && page.current >= 0 && !page.info.empty) { page.rename(page.current, page.info.name); e.accepted = true }
                        else if (e.matches(StandardKey.Undo)) { librarian.undo(); e.accepted = true }
                        else if (e.matches(StandardKey.Redo)) { librarian.redo(); e.accepted = true }
                    }
                    delegate: Rectangle {
                        id: sl
                        required property int slot
                        required property string label
                        required property string name
                        required property string category
                        required property string comment
                        required property bool empty
                        required property bool isParent
                        required property bool isChild
                        width: slotList.width; height: appSettings.touchMode ? 36 : 28
                        HoverHandler { id: rowHover }
                        color: page.selected.indexOf(slot) >= 0 ? Theme.selected : (rowIdx % 2 ? Theme.stripe : "transparent")
                        required property int index
                        readonly property int rowIdx: index
                        // indicatore di inserimento
                        Rectangle { z: 5; width: parent.width; height: 2; color: Theme.accent; y: -1
                                    visible: page.dragging && page.dropDoc < 0 && page.dropSlot === sl.rowIdx && !page.sorted }
                        Rectangle { z: 5; width: parent.width; height: 2; color: Theme.accent; y: parent.height - 1
                                    visible: page.dragging && page.dropDoc < 0 && page.dropSlot === slotList.count && sl.rowIdx === slotList.count - 1 && !page.sorted }
                        MouseArea {
                            anchors.fill: parent
                            property point start
                            property bool armed: false
                            // Si trascina una riga già scelta, oppure qualunque riga dopo una pressione prolungata:
                            // così lo scorrimento della lista con il dito resta libero
                            preventStealing: armed
                            onPressed: function(m) { start = Qt.point(m.x, m.y); armed = !sl.empty && page.selected.indexOf(sl.slot) >= 0 && !(m.modifiers & (Qt.ShiftModifier | Qt.ControlModifier)) }
                            onPressAndHold: function(m) { if (!sl.empty && !page.dragging) { armed = true; start = Qt.point(m.x - 20, m.y) } }
                            onPositionChanged: function(m) {
                                if (!pressed || !armed) return
                                if (!page.dragging) {
                                    if (Math.abs(m.x - start.x) + Math.abs(m.y - start.y) < 10) return
                                    if (page.selected.indexOf(sl.slot) < 0) page.select(sl.slot, 0)
                                    page.dragRows = page.selected.filter(function(r) { return !librarian.details(r).empty })
                                    if (!page.dragRows.length) return
                                    page.dragging = true
                                }
                                page.dragUpdate(this, m.x, m.y)
                            }
                            onReleased: { armed = false; page.dragEnd() }
                            onCanceled: { armed = false; page.dragging = false }
                            onClicked: function(m) { if (page.dragging) return; slotList.forceActiveFocus(); page.select(sl.slot, m.modifiers) }
                            // Doppio clic: apre l'editor (segnalazione di un utente, 21/12/2026); si rinomina con la matita o F2
                            onDoubleClicked: if (!sl.empty) { var ed = page.editorFor(sl.slot); if (ed) ed.editLibrarySlot(sl.slot); else page.rename(sl.slot, sl.name) }
                        }
                        RowLayout {
                            anchors.fill: parent; spacing: 0
                            Text { Layout.preferredWidth: 140; leftPadding: 6; text: sl.label; color: Theme.textDim; font.family: Theme.mono; font.pixelSize: 12 }
                            Text { Layout.preferredWidth: 132; leftPadding: 6; text: sl.empty ? "—" : sl.name; color: sl.empty ? Theme.textDim : Theme.text; font.family: Theme.mono; elide: Text.ElideRight }
                            // Matita: rinomina, comoda anche col dito o la penna (al posto del doppio clic di prima)
                            AbstractButton {
                                id: pen
                                Layout.preferredWidth: 28; Layout.fillHeight: true
                                visible: !sl.empty
                                opacity: appSettings.touchMode || pen.hovered || pen.activeFocus || page.selected.indexOf(sl.slot) >= 0 ? 1 : (rowHover.hovered ? 0.5 : 0)
                                hoverEnabled: true
                                focusPolicy: Qt.NoFocus
                                onClicked: page.rename(sl.slot, sl.name)
                                Accessible.name: qsTr("Rename %1").arg(sl.name)
                                ToolTip.visible: pen.hovered; ToolTip.delay: 500; ToolTip.text: qsTr("Rename (F2)")
                                contentItem: Item { PencilIcon { anchors.centerIn: parent; size: appSettings.touchMode ? 20 : 16; active: pen.hovered } }
                                background: Rectangle { radius: 4; color: pen.hovered ? Theme.surface2 : "transparent" }
                            }
                            Text { Layout.preferredWidth: 120; leftPadding: 6; text: sl.category; color: Theme.textSoft; elide: Text.ElideRight }
                            Text { Layout.fillWidth: true; leftPadding: 6; text: sl.comment; color: Theme.textSoft; elide: Text.ElideRight }
                            Row {
                                Layout.preferredWidth: 90; spacing: 4
                                // Ruolo nelle dipendenze: etichetta e colore, non solo colore (LIB-32)
                                Rectangle { visible: sl.isParent; width: pl.implicitWidth + 8; height: 16; radius: 8; color: Theme.infoBg; Text { id: pl; anchors.centerIn: parent; text: qsTr("uses"); color: Theme.info; font.pixelSize: 11 } }
                                Rectangle { visible: sl.isChild; width: cl.implicitWidth + 8; height: 16; radius: 8; color: Theme.badBg; Text { id: cl; anchors.centerIn: parent; text: qsTr("used"); color: Theme.bad; font.pixelSize: 11 } }
                            }
                        }
                    }
                }
                Text {
                    Layout.fillWidth: true; color: Theme.textDim; font.pixelSize: 12; wrapMode: Text.WordWrap
                    text: qsTr("Click to select, Ctrl or Shift for several. Double click opens the editor; the pencil (or F2) renames. Enter listens. Moving a voice updates the performances and multis that use it.")
                }
            }
        }

        // ---- Dettagli ----
        Rectangle {
            Layout.preferredWidth: 300; Layout.fillHeight: true
            radius: 8; color: Theme.surface; border.color: Theme.border
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 12; spacing: 8
                visible: page.current >= 0
                Text { text: page.info.label || ""; color: Theme.textDim; font.family: Theme.mono }
                Text { Layout.fillWidth: true; text: page.info.empty ? qsTr("Empty position") : (page.info.name || ""); color: Theme.text; font.pixelSize: 20; font.bold: true; font.family: Theme.mono; elide: Text.ElideRight }
                Text { text: qsTr("Comment"); color: Theme.textDim; font.pixelSize: 12; visible: !page.info.empty }
                TextField {
                    id: commentField
                    visible: !page.info.empty
                    Layout.fillWidth: true
                    text: page.info.comment || ""
                    color: Theme.text
                    background: Rectangle { radius: 6; color: Theme.surface2; border.color: commentField.activeFocus ? Theme.accent : Theme.borderStrong }
                    onEditingFinished: if (text !== (page.info.comment || "")) librarian.setComment(page.current, text)
                }
                Text { text: qsTr("Category"); color: Theme.textDim; font.pixelSize: 12; visible: !!page.info.hasCategory }
                Combo {
                    visible: !!page.info.hasCategory
                    Layout.fillWidth: true
                    model: page.catChoices; textRole: "label"
                    currentIndex: page.info.categoryIndex || 0
                    onActivated: function(i) { librarian.setProperties([page.current], i, false, "") }
                    Accessible.name: qsTr("Category")
                }
                Text { text: qsTr("Uses"); color: Theme.textDim; font.pixelSize: 12; visible: (page.info.children || []).length > 0; topPadding: 6 }
                Repeater { model: page.info.children || []; delegate: Text { required property string modelData; text: "→ " + modelData; color: Theme.info; font.pixelSize: 12 } }
                Text { text: qsTr("Used by"); color: Theme.textDim; font.pixelSize: 12; visible: (page.info.parents || []).length > 0; topPadding: 6 }
                Repeater { model: page.info.parents || []; delegate: Text { required property string modelData; text: "← " + modelData; color: Theme.bad; font.pixelSize: 12 } }
                Item { Layout.fillHeight: true }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                    text: page.rows().length > 1 ? qsTr("Selected: %1").arg(page.rows().length) : ""
                }
                Btn {
                    Layout.fillWidth: true
                    text: qsTr("Transmit the selection…")
                    enabled: midi.online && !librarian.busy && page.rows().length > 0
                    onClicked: transferDlg.openFor("selection", page.rows())
                }
                Btn {
                    Layout.fillWidth: true
                    text: qsTr("Receive the selection")
                    enabled: midi.online && !librarian.busy && page.rows().length > 0
                    onClicked: librarian.receiveSelected(page.rows(), librarian.childCount(page.rows()) > 0)
                    tip: librarian.childCount(page.rows()) > 0 ? qsTr("Also reads the user voices that the selected patches use") : ""
                }
            }
            Text { anchors.centerIn: parent; visible: page.current < 0; text: qsTr("Choose a position"); color: Theme.textDim }
        }
    }

    // Proprietà di più posizioni (LIB-11): solo quello che spunti cambia
    Dialog {
        id: propsDlg
        property var rows: []
        function openFor(r) {
            rows = r
            catCheck.checked = false; comCheck.checked = false
            catBox.currentIndex = page.info.categoryIndex || 0
            comBox.text = r.length === 1 ? (page.info.comment || "") : ""
            open()
        }
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        width: Math.min(460, page.width - 40)
        title: qsTr("Properties of %n position(s)", "", propsDlg.rows.length)
        background: DialogFrame {}
        header: Text { text: propsDlg.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4 }
        contentItem: ColumnLayout {
            spacing: 8
            Check { id: catCheck; text: qsTr("Change the category"); enabled: librarian.anyCategory(propsDlg.rows) }
            Combo { id: catBox; Layout.fillWidth: true; enabled: catCheck.checked; model: page.catChoices; textRole: "label"; Accessible.name: qsTr("Category") }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                text: qsTr("Multis and masters have no category: they keep theirs.")
            }
            Check { id: comCheck; text: qsTr("Change the comment"); topPadding: 6 }
            TextField {
                id: comBox; Layout.fillWidth: true; enabled: comCheck.checked; color: Theme.text
                placeholderText: qsTr("Empty: removes the comment")
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: comBox.activeFocus ? Theme.accent : Theme.borderStrong }
            }
        }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: propsDlg.close() }
            Btn {
                text: qsTr("Apply"); primary: true; enabled: catCheck.checked || comCheck.checked
                onClicked: { propsDlg.close(); librarian.setProperties(propsDlg.rows, catCheck.checked ? catBox.currentIndex : -1, comCheck.checked, comBox.text) }
            }
            Item { implicitWidth: 8 }
        }
    }

    Dialog {
        id: nameEdit
        property int row: -1
        property alias text: nameField.text
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        width: 340
        title: qsTr("Rename")
        standardButtons: Dialog.Cancel | Dialog.Ok
        background: DialogFrame {}
        header: Text { text: nameEdit.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4 }
        // Il campo occupa la larghezza del riquadro, senza uscire dal bordo
        contentItem: ColumnLayout {
            spacing: 6
            TextField {
                id: nameField
                Layout.fillWidth: true; maximumLength: 10; font.family: Theme.mono; color: Theme.text
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: nameField.activeFocus ? Theme.accent : Theme.borderStrong }
                onAccepted: nameEdit.accept()
            }
            Text { text: qsTr("Up to 10 characters"); color: Theme.textDim; font.pixelSize: 12 }
        }
        onOpened: { nameField.forceActiveFocus(); nameField.selectAll() }
        onAccepted: librarian.rename(row, nameField.text)
    }

    TransferDialog { id: transferDlg }


    SlotPicker {
        id: swapPicker
        onAccepted: function(code, index) {
            var from = page.current
            librarian.swapWith(from, code, index)
            if (code === librarian.bank) { page.selected = [index]; page.current = index; librarian.current = index; page.info = librarian.details(index) }
        }
    }

    Menu {
        id: sortMenu
        MenuItem { text: qsTr("By name, A → Z"); onTriggered: librarian.sortSelected(page.rows(), "name", false) }
        MenuItem { text: qsTr("By name, Z → A"); onTriggered: librarian.sortSelected(page.rows(), "name", true) }
        MenuItem { text: qsTr("By category"); onTriggered: librarian.sortSelected(page.rows(), "category", false) }
        MenuItem { text: qsTr("By comment"); onTriggered: librarian.sortSelected(page.rows(), "comment", false) }
    }

    FileDialog {
        id: namesDlg
        title: qsTr("Export the patch names")
        fileMode: FileDialog.SaveFile; defaultSuffix: "txt"
        nameFilters: [qsTr("Text files (*.txt)")]
        onAccepted: librarian.exportNames(selectedFile)
    }
    FileDialog {
        id: insDlg
        title: qsTr("Export a Cakewalk instrument definition")
        fileMode: FileDialog.SaveFile; defaultSuffix: "ins"
        nameFilters: [qsTr("Instrument definitions (*.ins)")]
        onAccepted: librarian.exportCakewalk(selectedFile)
    }
    Menu {
        id: moreMenu
        MenuItem { text: qsTr("Check the library…"); onTriggered: checkDlg.openNow() }
        MenuSeparator { }
        // Copia dello strumento: la memoria dell'S90 ES come l'app l'ha vista l'ultima volta
        MenuItem {
            readonly property var info: { librarian.mirrorRevision; return librarian.mirrorInfo() }
            text: info.positions === 0 ? qsTr("Copy of the instrument: not read yet") : qsTr("Copy of the instrument: %1 of %2 positions, updated %3").arg(info.positions).arg(info.total).arg(info.updated)
            enabled: false
        }
        MenuItem { text: qsTr("Open the copy of the instrument as a library"); enabled: librarian.mirrorInfo().positions > 0; onTriggered: librarian.openMirrorCopy() }
        MenuItem { text: qsTr("Update the copy: read the whole memory (about 3 minutes)"); enabled: midi.online && !librarian.busy; onTriggered: librarian.refreshMirror() }
        MenuSeparator { }
        MenuItem { text: qsTr("Export the names (.txt)…"); onTriggered: namesDlg.open() }
        MenuItem { text: qsTr("Export a Cakewalk/SONAR instrument definition (.ins)…"); onTriggered: insDlg.open() }
        MenuSeparator { }
        Menu {
            title: qsTr("At start-up")
            MenuItem { text: qsTr("The instrument as last read"); checkable: true; checked: librarian.startup === "instrument"; onTriggered: librarian.startup = "instrument" }
            MenuItem { text: qsTr("New empty library"); checkable: true; checked: librarian.startup === "empty"; onTriggered: librarian.startup = "empty" }
            MenuItem { text: qsTr("Reopen the last library"); checkable: true; checked: librarian.startup === "last"; onTriggered: librarian.startup = "last" }
        }
        Menu {
            title: qsTr("Pasting a performance or multi")
            MenuItem { text: qsTr("Ask whether to add the voices it uses"); checkable: true; checked: librarian.pasteChildren === "ask"; onTriggered: librarian.pasteChildren = "ask" }
            MenuItem { text: qsTr("Always add the voices it uses"); checkable: true; checked: librarian.pasteChildren === "always"; onTriggered: librarian.pasteChildren = "always" }
            MenuItem { text: qsTr("Never add them"); checkable: true; checked: librarian.pasteChildren === "never"; onTriggered: librarian.pasteChildren = "never" }
        }
    }

    // Patch figlie all'incolla (LIB-21)
    Connections {
        target: librarian
        function onPasteChildrenNeeded(index, missing) { childDlg.index = index; childDlg.missing = missing; childDlg.open() }
    }
    Dialog {
        id: childDlg
        property int index: -1
        property int missing: 0
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        width: Math.min(500, page.width - 40)
        title: qsTr("Voices used by the copied patches")
        background: DialogFrame {}
        header: Text { text: childDlg.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4 }
        contentItem: Text {
            wrapMode: Text.WordWrap; color: Theme.textSoft
            text: qsTr("The copied patches use %n user voice(s) that are not in the same position of this library. Add them? Voices already in the library elsewhere are reused; the others go into the first free positions, and the parts are pointed to them.", "", childDlg.missing)
        }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: childDlg.close() }
            Btn { text: qsTr("Only the patches"); onClicked: { childDlg.close(); librarian.pasteWith(childDlg.index, false) } }
            Btn { text: qsTr("Add the voices too"); primary: true; onClicked: { childDlg.close(); librarian.pasteWith(childDlg.index, true) } }
            Item { implicitWidth: 8 }
        }
    }

    // Rimozione dei duplicati (LIB-24)
    Popup {
        id: dupDlg
        property var scope: []
        property bool ignoreName: false
        property var groups: []
        property var removeSet: ({})   // "code:index" -> true
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(720, page.width - 40); height: Math.min(560, page.height - 40)
        modal: true; padding: 16
        Overlay.modal: Rectangle { color: Theme.scrim }
        background: DialogFrame {}
        function key(it) { return it.code + ":" + it.index }
        function reload() {
            groups = librarian.findDuplicates(scope, ignoreName)
            var r = {}
            for (var g = 0; g < groups.length; g++) for (var i = 1; i < groups[g].items.length; i++) r[key(groups[g].items[i])] = true
            removeSet = r
        }
        function openFor(rows) { scope = rows; reload(); open() }
        function count() { var n = 0; for (var k in removeSet) if (removeSet[k]) n++; return n }
        function apply() {
            var list = []
            for (var g = 0; g < groups.length; g++) {
                var items = groups[g].items, keep = null
                for (var i = 0; i < items.length; i++) if (!removeSet[key(items[i])]) { keep = items[i]; break }
                if (!keep) continue  // tutte segnate: il gruppo resta com'è
                for (i = 0; i < items.length; i++)
                    if (removeSet[key(items[i])]) list.push({ code: items[i].code, index: items[i].index, keepCode: keep.code, keepIndex: keep.index })
            }
            librarian.removeDuplicates(list)
            close()
        }
        ColumnLayout {
            anchors.fill: parent; spacing: 8
            Text { text: qsTr("Duplicates"); color: Theme.text; font.pixelSize: 17; font.bold: true }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12
                text: (dupDlg.scope.length ? qsTr("In the %1 selected positions.").arg(dupDlg.scope.length) : qsTr("In the whole library."))
                      + " " + qsTr("Same type and same data; the comment never counts, and the empty positions of the instrument (named «Init…») are left out. Ticked positions are emptied; the first unticked one of each group is kept, and the parts that used the others point to it.")
            }
            Check { text: qsTr("The name does not count"); checked: dupDlg.ignoreName; onToggled: { dupDlg.ignoreName = checked; dupDlg.reload() } }
            ListView {
                id: dupList
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 8
                model: dupDlg.groups
                ScrollBar.vertical: ScrollBar { }
                delegate: Rectangle {
                    id: grp
                    required property var modelData
                    required property int index
                    width: dupList.width; radius: 6; color: Theme.surface2
                    implicitHeight: gcol.implicitHeight + 12
                    Column {
                        id: gcol; x: 8; y: 6; width: parent.width - 16; spacing: 2
                        Text { text: qsTr("Group %1").arg(grp.index + 1); color: Theme.textDim; font.pixelSize: 12; font.bold: true }
                        Repeater {
                            model: grp.modelData.items
                            delegate: Check {
                                required property var modelData
                                text: modelData.label + "   " + modelData.name + (modelData.comment ? "   · " + modelData.comment : "")
                                      + (modelData.used ? "   · " + qsTr("used by %n", "", modelData.used) : "")
                                checked: !!dupDlg.removeSet[dupDlg.key(modelData)]
                                onToggled: { var r = Object.assign({}, dupDlg.removeSet); r[dupDlg.key(modelData)] = checked; dupDlg.removeSet = r }
                            }
                        }
                    }
                }
            }
            Text { visible: dupDlg.groups.length === 0; text: qsTr("No duplicates."); color: Theme.textSoft }
            RowLayout {
                Layout.fillWidth: true
                Text { Layout.fillWidth: true; color: Theme.textDim; font.pixelSize: 12; text: qsTr("%n group(s)", "", dupDlg.groups.length) + " · " + qsTr("%n to empty", "", dupDlg.count()) }
                Btn { text: qsTr("Cancel"); onClicked: dupDlg.close() }
                Btn { text: qsTr("Empty the ticked positions"); primary: true; enabled: dupDlg.count() > 0; onClicked: dupDlg.apply() }
            }
        }
    }

    // L'avanzamento dei trasferimenti è in fondo alla finestra (Main.qml), su tutte le pagine
}
