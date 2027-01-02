import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1440
    height: 820
    minimumWidth: 1100
    minimumHeight: 600
    // Avvio massimizzato (su Windows di default, APP-03): la finestra nasce già massimizzata.
    // Le immagini della documentazione usano sempre la misura fissa.
    visibility: appSettings.startMaximized && appSettings.uiTest === "" ? Window.Maximized : Window.Windowed
    visible: true
    title: "S90ES Architect"
    color: Theme.bg
    // Tema (EDC-42): scuro, chiaro, alto contrasto o come il sistema; i controlli standard (menu,
    // suggerimenti, tendine, barre di scorrimento) prendono i colori dalla tavolozza della finestra
    Binding { target: Theme; property: "name"; value: appSettings.effectiveTheme }
    palette {
        window: Theme.bg; windowText: Theme.text; base: Theme.surface2; alternateBase: Theme.surface
        text: Theme.text; button: Theme.surface2; buttonText: Theme.text; brightText: Theme.text
        highlight: Theme.accent; highlightedText: Theme.accentText; link: Theme.accent; linkVisited: Theme.accent
        toolTipBase: Theme.dialog; toolTipText: Theme.text; placeholderText: Theme.textDim
        light: Theme.surface2; midlight: Theme.border; mid: Theme.borderStrong; dark: Theme.borderStrong; shadow: "#000000"
    }

    header: Rectangle {
        height: 52
        color: Theme.surface
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }
        RowLayout {
            anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 16
            spacing: 14
            // Il marchio, come nella schermata di avvio: simbolo, firma S90ES e ARCHITECT in linea
            Row {
                spacing: 6
                Layout.rightMargin: 10
                Accessible.role: Accessible.StaticText; Accessible.name: "S90ES Architect"
                Image {
                    anchors.verticalCenter: parent.verticalCenter
                    source: "qrc:/qt/qml/S90ES/resources/brand/symbol_glow.png"
                    sourceSize.width: 96; sourceSize.height: 80; width: 38; height: 32
                    fillMode: Image.PreserveAspectFit; mipmap: true
                }
                BrandWord { anchors.verticalCenter: parent.verticalCenter; stacked: false; u: 0.78; onLight: Theme.light }
            }
            Repeater {
                model: [qsTr("Keyboard"), "Editor", "Librarian", qsTr("Sound catalogue"), "MIDI Player"]
                delegate: AbstractButton {
                    id: tab
                    required property string modelData
                    required property int index
                    implicitHeight: 52
                    implicitWidth: tl.implicitWidth + 24
                    checked: pages.currentIndex === index
                    onClicked: pages.currentIndex = index
                    Accessible.role: Accessible.PageTab
                    Accessible.name: modelData
                    contentItem: IconText {
                        id: tl
                        text: tab.modelData; checked: tab.checked
                        icon: ["strumento", "slider", "librarian", "catalogo", "player"][tab.index]
                        color: tab.checked ? Theme.text : Theme.textDim; fontSize: 14
                    }
                    background: Rectangle { color: "transparent"; Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 3; color: tab.checked ? Theme.accent : "transparent" } }
                }
            }
            Item { Layout.fillWidth: true }
            TransferBadge {}
            Check {
                checked: midi.workingOffline
                onToggled: midi.workingOffline = checked
                text: qsTr("Work offline")
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Nothing is sent to the instrument, even when it is connected.")
            }
            ModeIndicator { onClicked: conn.openWithCurrent() }
            // Panic sempre a portata (MPL-21): note appese, code di effetti, controller rimasti dal brano
            AbstractButton {
                id: panicBtn
                implicitWidth: 34; implicitHeight: 34
                contentItem: Text { text: "!"; color: Theme.bad; font.pixelSize: 18; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 6; color: panicBtn.pressed ? Theme.surface2 : panicBtn.hovered ? Theme.surface2 : "transparent"; border.color: Theme.bad; border.width: 1; opacity: panicBtn.hovered ? 1 : 0.6 }
                Accessible.name: qsTr("Panic")
                Accessible.description: qsTr("Silences everything on the 16 channels")
                ToolTip.visible: hovered; ToolTip.delay: 400
                ToolTip.text: qsTr("Panic: silences everything on the 16 channels (%1)").arg(win.keyText("Ctrl+."))
                onClicked: player.panic()
            }
            AbstractButton {
                id: menuBtn
                implicitWidth: 34; implicitHeight: 34
                contentItem: Text { text: "⚙"; color: Theme.text; font.pixelSize: 18; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 6; color: menuBtn.hovered ? Theme.surface2 : "transparent" }
                Accessible.name: qsTr("Settings")
                ToolTip.visible: hovered; ToolTip.text: qsTr("Settings")
                onClicked: settingsMenu.open()
                Menu {
                    id: settingsMenu
                    y: menuBtn.height
                    // Largo quanto la voce più lunga; i tasti rapidi allineati a destra
                    width: Math.max(300, entriesWidth + 24)
                    property real entriesWidth: 0
                    padding: 6
                    background: Rectangle { implicitWidth: 300; color: Theme.dialog; border.color: Theme.dialogBorder; radius: 8 }
                    // Solo comandi: lingua e lente stanno nelle Impostazioni (la lente anche sul pannello);
                    // qui si cambiavano per sbaglio
                    MenuEntry { text: qsTr("Manual"); keys: "F1"; onTriggered: win.openManual() }
                    MenuSeparator { contentItem: Rectangle { implicitHeight: 1; color: Theme.border } }
                    MenuEntry { text: qsTr("Application settings…"); keys: win.keyText("Ctrl+,"); onTriggered: settingsDlg.open() }
                    MenuEntry { text: qsTr("Instrument settings…"); keys: win.keyText("Ctrl+U"); onTriggered: instrDlg.open() }
                    MenuEntry { text: qsTr("MIDI connection…"); keys: win.keyText("Ctrl+Shift+M"); onTriggered: conn.openWithCurrent() }
                    MenuEntry { text: qsTr("Panic"); keys: win.keyText("Ctrl+."); onTriggered: player.panic() }
                    MenuSeparator { contentItem: Rectangle { implicitHeight: 1; color: Theme.border } }
                    MenuEntry { text: qsTr("Check for updates…"); onTriggered: updateDlg.showCheck() }
                    MenuEntry { text: qsTr("Report a problem…"); onTriggered: bugReport.open() }
                    // EDC-59: con il numero di avvisi ed errori di oggi, se ce ne sono
                    MenuEntry { text: qsTr("Instrument tests…"); visible: appSettings.developerMode; height: visible ? implicitHeight : 0; onTriggered: probeDlg.open() }
                    // Il log è uno strumento tecnico (23/12/2026): nel menu solo in modalità sviluppatore e senza il
                    // conteggio degli avvisi, che allarmava senza motivo. Resta nelle impostazioni e in «Segnala un problema»
                    MenuEntry { text: qsTr("Log…"); visible: appSettings.developerMode; height: visible ? implicitHeight : 0; onTriggered: logDlg.openProblems() }
                    MenuEntry { text: qsTr("Project on GitHub"); onTriggered: Qt.openUrlExternally(appSettings.repositoryUrl) }
                    MenuEntry { text: qsTr("About S90ES Architect"); onTriggered: about.open() }
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 10

        // Offline: il motivo, sempre visibile (OFF-04)
        Rectangle {
            Layout.fillWidth: true
            visible: !midi.online
            implicitHeight: off.implicitHeight + 16
            radius: 8
            color: Theme.surface2; border.color: Theme.border
            RowLayout {
                id: off
                anchors.fill: parent; anchors.margins: 8; anchors.leftMargin: 12
                Text {
                    Layout.fillWidth: true
                    text: (pages.currentIndex === pages.tabPanel ? qsTr("Offline: the keys light up but do not play. %1") : qsTr("Offline: you can import and organise sounds; to listen and write you need the instrument. %1")).arg(midi.stateText)
                    color: Theme.textSoft; wrapMode: Text.WordWrap
                }
                // Un solo comando per il collegamento (bug 19): l'indicatore di stato in alto
                Text {
                    visible: !midi.workingOffline
                    text: qsTr("To connect, click the status indicator at the top right.")
                    color: Theme.textDim; font.pixelSize: 12
                }
            }
        }

        StackLayout {
            id: pages
            Layout.fillWidth: true
            Layout.fillHeight: true
            // Ordine delle schede: Tastiera (pannello dello strumento), Editor, Librarian, Catalogo suoni
            readonly property int tabPanel: 0
            readonly property int tabEditor: 1
            readonly property int tabLibrarian: 2
            readonly property int tabCatalog: 3
            readonly property int tabPlayer: 4
            currentIndex: tabPanel
            // Le prove automatiche del catalogo partono dalla sua scheda
            Component.onCompleted: if (/^(select|store|import|search|filters|versions|coll|collname|pkgsearch)\|/.test(appSettings.uiTest)) currentIndex = tabCatalog
            ColumnLayout {
                id: panelColumn
                spacing: 10
                Item {
                    id: panelBox
                    Layout.fillWidth: true
                    implicitWidth: panel.implicitWidth   // come il pannello: senza, il layout parte da una larghezza sbagliata
                    Layout.preferredHeight: width * 0.3
                    FullPanel {
                        id: panel
                        anchors.fill: parent
                    }
                    // Lente sulla parte alta del pannello (pulsanti e scritte), non sulla tastiera
                    Magnifier {
                        id: magnifier
                        target: panel
                        active: appSettings.magnifier
                        zoom: appSettings.magnifierZoom
                        limitY: 0.68
                    }
                }
                RowLayout {
                    visible: magnifier.supported
                    spacing: 12
                    Check {
                        text: qsTr("Magnifying glass"); checked: appSettings.magnifier
                        onToggled: appSettings.magnifier = checked
                        ToolTip.visible: hovered; ToolTip.text: qsTr("Enlarges the buttons and writings under the mouse")
                    }
                    Repeater {
                        model: [2, 2.5, 3]
                        delegate: AbstractButton {
                            id: zb
                            required property real modelData
                            enabled: appSettings.magnifier
                            implicitWidth: 44; implicitHeight: 26
                            onClicked: appSettings.magnifierZoom = modelData
                            Accessible.name: qsTr("Magnification %1×").arg(modelData)
                            contentItem: Text { text: String(zb.modelData).replace(".", ",") + "×"; color: zb.enabled ? Theme.text : Theme.textDim; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            background: Rectangle { radius: 5; color: appSettings.magnifierZoom === zb.modelData ? Theme.selected : Theme.surface2; border.color: appSettings.magnifierZoom === zb.modelData ? Theme.accent : Theme.borderStrong }
                        }
                    }
                }
                Item { Layout.fillHeight: true }
            }
            // Editor: le schede dei tipi (Voice, Drum Kit, Performance, Master, Multi). Linguette vere
            // (23/12/2026): la scheda scelta si salda alla cornice che racchiude tutto l'editor, le altre
            // restano più tenui, così non hanno lo stesso peso dei comandi
            ColumnLayout {
                spacing: 0
                Row {
                    id: kindTabs
                    z: 2
                    spacing: 2
                    leftPadding: 10
                    Repeater {
                        model: ["Voice", "Drum Kit", "Performance", "Master", "Multi"]
                        delegate: AbstractButton {
                            id: et
                            required property string modelData
                            required property int index
                            implicitHeight: Math.max(36, etl.implicitHeight + 14); implicitWidth: etl.implicitWidth + 32
                            checked: editorStack.currentIndex === index
                            onClicked: editorStack.currentIndex = index
                            Accessible.role: Accessible.PageTab
                            Accessible.name: modelData + " Editor"
                            opacity: checked ? 1 : (hovered ? 0.9 : 0.6)
                            Behavior on opacity { NumberAnimation { duration: 120 } }
                            contentItem: IconText {
                                id: etl
                                text: et.modelData; checked: et.checked
                                icon: ["voice", "drum", "performance", "master", "multi"][et.index]
                                color: et.checked ? Theme.text : Theme.textSoft; fontSize: 14
                            }
                            background: Item {
                                // linguetta: bordo su tre lati, il lato in basso si apre sulla cornice. Il
                                // rettangolo arrotondato è più alto e tagliato all'altezza della riga della
                                // cornice: i lati la toccano senza oltrepassarla
                                Item {
                                    visible: et.checked
                                    width: parent.width; height: parent.height
                                    clip: true
                                    Rectangle { width: parent.width; height: parent.height + 12; radius: 8; color: Theme.bg; border.color: Theme.borderStrong }
                                }
                                // copre la riga della cornice sotto la linguetta: con la scala al 125% restava una
                                // linea sottile che la staccava dal riquadro (23/12/2026)
                                Rectangle { visible: et.checked; x: 1; width: parent.width - 2; y: parent.height - 2; height: 4; color: Theme.bg }
                                Rectangle { visible: et.checked; x: 10; width: parent.width - 20; y: 0; height: 3; radius: 1.5; color: Theme.accent }
                                Rectangle { visible: !et.checked && et.hovered; anchors.fill: parent; anchors.bottomMargin: 4; radius: 8; color: Theme.surface2 }
                            }
                        }
                    }
                }
                Rectangle {
                    id: editorFrame
                    Layout.fillWidth: true; Layout.fillHeight: true
                    Layout.topMargin: -1
                    radius: 10; color: Theme.bg; border.color: Theme.borderStrong
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 8
                        spacing: 8
                // Barra di ritorno (PRF-12, MIX-14, MST-02): si sta modificando la patch di una parte o zona
                Rectangle {
                    Layout.fillWidth: true
                    visible: win.returnTo !== null && editorStack.currentIndex === win.returnTo.target
                    implicitHeight: retRow.implicitHeight + 12
                    radius: 6; color: Theme.surface2; border.color: Theme.accent
                    RowLayout {
                        id: retRow
                        anchors.fill: parent; anchors.margins: 6; anchors.leftMargin: 12
                        spacing: 10
                        Text {
                            Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.text; font.pixelSize: 13
                            text: !win.returnTo ? "" : win.returnTo.name !== ""
                                  ? qsTr("You are editing what %1 «%2» uses (%3). Store it to keep it, then go back.").arg(win.returnTo.kindName).arg(win.returnTo.name).arg(win.returnTo.label)
                                  : qsTr("You are editing what the %1 uses (%2). Store it to keep it, then go back.").arg(win.returnTo.kindName).arg(win.returnTo.label)
                        }
                        Button {
                            id: retBtn
                            text: win.returnTo ? qsTr("Back to %1").arg(win.returnTo.kindName) : ""
                            onClicked: win.goBackFromPatch()
                            implicitHeight: appSettings.touchMode ? 40 : 30
                            contentItem: Text { text: retBtn.text; color: Theme.accentText; font.bold: true; leftPadding: 12; rightPadding: 12; verticalAlignment: Text.AlignVCenter }
                            background: Rectangle { radius: 6; color: Theme.accent }
                        }
                    }
                }
                // Ritorno al MIDI Player (17/12/2026): il mixer è stato aperto dal player
                Rectangle {
                    Layout.fillWidth: true
                    visible: win.fromPlayer >= 0 && editorStack.currentIndex === win.fromPlayer
                    implicitHeight: fpRow.implicitHeight + 12
                    radius: 6; color: Theme.surface2; border.color: Theme.accent
                    RowLayout {
                        id: fpRow
                        anchors.fill: parent; anchors.margins: 6; anchors.leftMargin: 12
                        spacing: 10
                        Text {
                            Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.text; font.pixelSize: 13
                            text: player.loaded ? qsTr("Mixer of the song «%1»: the changes are heard at once, also while the song plays.").arg(player.fileName)
                                                : qsTr("Opened from the MIDI Player.")
                        }
                        Button {
                            id: fpBtn
                            text: qsTr("Back to the MIDI Player")
                            onClicked: { win.fromPlayer = -1; pages.currentIndex = pages.tabPlayer }
                            implicitHeight: appSettings.touchMode ? 40 : 30
                            contentItem: Text { text: fpBtn.text; color: Theme.accentText; font.bold: true; leftPadding: 12; rightPadding: 12; verticalAlignment: Text.AlignVCenter }
                            background: Rectangle { radius: 6; color: Theme.accent }
                        }
                    }
                }
                // EDC-32: i controller della tastiera esterna vanno all'editor in vista, se ha un suono
                Binding {
                    target: midi; property: "editorControls"
                    value: {
                        var e = [voiceEditor, drumEditor, perfEditor, masterEditor, multiEditor][editorStack.currentIndex]
                        return midi.auxControlsEditor && pages.currentIndex === pages.tabEditor && !!e && e.hasVoice
                    }
                }
                Connections {
                    target: midi
                    function onControlIn(ch, cc, v) { var e = [voiceEditor, drumEditor, perfEditor, masterEditor, multiEditor][editorStack.currentIndex]; if (e) e.applyControl(ch, cc, v) }
                }
                StackLayout {
                    id: editorStack
                    Layout.fillWidth: true; Layout.fillHeight: true
                    // Pagine create quando servono (LazyPage); gli editor C++ esistono sempre
                    LazyPage { id: voicePageL; sourceComponent: Component { PatchEditorPage { editor: voiceEditor; onCatalogRequested: win.chooseFromCatalog(); onChooseVoiceRequested: soundGrid.openForEditor(voiceEditor) } } }
                    LazyPage { id: drumPageL; sourceComponent: Component { PatchEditorPage { editor: drumEditor; onCatalogRequested: win.chooseFromCatalog(); onChooseVoiceRequested: soundGrid.openForEditor(drumEditor) } } }
                    LazyPage { id: perfPageL; sourceComponent: Component { PatchEditorPage { editor: perfEditor; onCatalogRequested: win.chooseFromCatalog(); onChoosePartVoiceRequested: function(id, i, b, n) { soundGrid.openForPart(perfEditor, id, i, b, n) }; onOpenPatchRequested: function(k, b, n, l) { win.openPatchFrom(perfEditor, k, b, n, l) } } } }
                    LazyPage { id: masterPageL; sourceComponent: Component { PatchEditorPage { editor: masterEditor; onCatalogRequested: win.chooseFromCatalog(); onChoosePartVoiceRequested: function(id, i, b, n) { soundGrid.openForPart(masterEditor, id, i, b, n) }; onOpenPatchRequested: function(k, b, n, l) { win.openPatchFrom(masterEditor, k, b, n, l) } } } }
                    LazyPage { id: multiPageL; sourceComponent: Component { PatchEditorPage { editor: multiEditor; onCatalogRequested: win.chooseFromCatalog(); onChoosePartVoiceRequested: function(id, i, b, n) { soundGrid.openForPart(multiEditor, id, i, b, n) }; onOpenPatchRequested: function(k, b, n, l) { win.openPatchFrom(multiEditor, k, b, n, l) } } } }
                }
                    }
                }
            }
            LazyPage { id: librarianPageL; sourceComponent: Component { LibrarianPage { } } }   // tabLibrarian
            LazyPage { id: catalogPageL; sourceComponent: Component { CatalogPage { } } }         // tabCatalog
            LazyPage { id: playerPageL; sourceComponent: Component { PlayerPage { } } }           // tabPlayer
        }
        // Le altre pagine si preparano in sottofondo una alla volta, senza saturare il thread dell'interfaccia
        // (E. Merlo, 22/12/2026: con la build Debug di Windows prepararle tutte insieme lasciava la finestra
        // senza risposta per secondi). La successiva parte quando la precedente è pronta.
        Timer {
            id: preload
            interval: 500; repeat: true
            running: appSettings.uiTest === ""
            // Non «pages»: è già l'id della pila delle schede
            property var queue: [voicePageL, librarianPageL, drumPageL, perfPageL, multiPageL, masterPageL, catalogPageL, playerPageL]
            property int next: 0
            readonly property double t0: Date.now()
            onTriggered: {
                if (next > 0 && queue[next - 1].status === Loader.Loading) return
                if (next >= queue.length) { stop(); console.log("startup.preload done", Date.now() - t0, "ms"); return }
                queue[next].wanted = true
                next++
            }
        }

        // Trasferimento del Librarian in corso (27/12/2026): in fondo a ogni pagina
        TransferBar { Layout.fillWidth: true }
        RowLayout {
            Layout.fillWidth: true
            // Un clic apre il monitor MIDI (MIDI-09)
            Text {
                text: "MIDI ▸ " + midi.lastMidi; color: lma.containsMouse ? Theme.text : Theme.textDim; font.family: Theme.mono; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight
                MouseArea { id: lma; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: midiMonitor.open() }
                ToolTip.visible: lma.containsMouse; ToolTip.delay: 700; ToolTip.text: qsTr("Open the MIDI monitor")
            }
            // Aggiornamento scaricato in automatico: lo si dice, un clic apre i dettagli
            Text {
                visible: updater.state === "ready" || updater.state === "downloading"
                text: updater.state === "downloading" ? qsTr("Downloading version %1… %2%").arg(updater.latestVersion).arg(Math.round(updater.progress * 100))
                    : qsTr("Version %1 is ready: it is installed when you close the app").arg(updater.latestVersion)
                color: Theme.accent; font.pixelSize: 12
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: updateDlg.showFound() }
            }
            Text {
                id: notice; text: panel.hint; color: Theme.textSoft; font.pixelSize: 12; elide: Text.ElideRight; Layout.maximumWidth: 760
                onTextChanged: if (notice.text !== "") console.info("Avviso: " + notice.text)   // anche nel log su file
            }
            Text { text: qsTr("Channel %1").arg(midi.keyboardChannel); color: Theme.textDim; font.pixelSize: 12 }
        }
    }

    component DlgBtn: Button {
        id: db
        property bool primary: false
        implicitHeight: 32
        contentItem: Text { text: db.text; color: db.primary ? Theme.accentText : Theme.text; font.bold: db.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; leftPadding: 12; rightPadding: 12; opacity: db.enabled ? 1 : 0.4 }
        background: Rectangle { radius: 6; color: db.primary ? Theme.accent : (db.down ? Theme.borderStrong : Theme.surface2); border.color: db.primary ? Theme.accent : Theme.borderStrong }
    }

    // Uscita con librerie non salvate: si chiede per ciascuna, una alla volta
    property bool closeConfirmed: false
    property var quitSkipped: []
    function nextUnsaved() {
        var docs = librarian.documents
        for (var i = 0; i < docs.length; i++)
            if (docs[i].modified && win.quitSkipped.indexOf(i) < 0) return i
        return -1
    }
    function askNextUnsaved() {
        var d = nextUnsaved()
        if (d < 0) { win.closeConfirmed = true; quitDlg.close(); win.close(); return }
        librarian.switchTo(d)
        quitDlg.doc = d
        quitDlg.open()
    }
    onClosing: function(close) {
        if (!closeConfirmed && appSettings.uiTest === "" && nextUnsaved() >= 0) {
            close.accepted = false
            quitSkipped = []
            pages.currentIndex = pages.tabLibrarian
            askNextUnsaved()
            return
        }
        librarian.cleanExit()   // uscita regolare: le copie di recupero non servono più
    }
    Dialog {
        id: quitDlg
        property int doc: -1
        property string error: ""
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        width: Math.min(500, win.width - 40)
        title: qsTr("Unsaved changes")
        onOpened: error = ""
        background: DialogFrame {}
        header: Text { text: quitDlg.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4 }
        contentItem: Text {
            wrapMode: Text.WordWrap; color: quitDlg.error !== "" ? Theme.warn : Theme.textSoft
            text: quitDlg.error !== "" ? quitDlg.error
                : qsTr("The library “%1” has changes that are not saved: if you close without saving, they are lost. Save them before closing?").arg(librarian.documentTitle(quitDlg.doc))
        }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            DlgBtn { text: qsTr("Cancel"); onClicked: { appSettings.restartPending = false; quitDlg.close() } }
            DlgBtn { text: qsTr("Close without saving"); onClicked: { win.quitSkipped = win.quitSkipped.concat([quitDlg.doc]); win.askNextUnsaved() } }
            DlgBtn {
                text: qsTr("Save"); primary: true
                onClicked: {
                    if (librarian.save()) win.askNextUnsaved()
                    else quitDlg.error = qsTr("“%1” could not be saved here: use Save as… in the Librarian, then close again.").arg(librarian.documentTitle(quitDlg.doc))
                }
            }
            Item { implicitWidth: 6; implicitHeight: 52 }
        }
    }

    // Copie di recupero di una sessione chiusa male (crash, spegnimento): si propone di riaprirle
    Dialog {
        id: recoveryDlg
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        width: Math.min(520, win.width - 40)
        title: qsTr("Recover unsaved libraries")
        closePolicy: Popup.NoAutoClose
        background: DialogFrame {}
        header: Text { text: recoveryDlg.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4 }
        contentItem: ColumnLayout {
            spacing: 6
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft
                text: qsTr("The app did not close normally last time. These libraries had changes that were not saved:")
            }
            Repeater {
                model: librarian.recoveryItems
                delegate: Text {
                    required property var modelData
                    Layout.fillWidth: true; elide: Text.ElideMiddle; color: Theme.text
                    text: "• " + modelData.title + "  —  " + qsTr("copy of %1").arg(modelData.saved)
                }
            }
        }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            DlgBtn { text: qsTr("Discard"); onClicked: { librarian.discardRecovery(); recoveryDlg.close() } }
            DlgBtn { text: qsTr("Reopen"); primary: true; onClicked: { librarian.restoreRecovery(); recoveryDlg.close(); pages.currentIndex = pages.tabLibrarian } }
            Item { implicitWidth: 6; implicitHeight: 52 }
        }
    }
    Timer {
        interval: 1200; running: true
        onTriggered: if (librarian.recoveryItems.length > 0 && (appSettings.uiTest === "" || appSettings.uiTest.indexOf("recovery") >= 0)) recoveryDlg.open()
    }

    ConnectionDialog { id: conn }

    Connections {
        target: panel
        function onHintChanged() { notice.text = panel.hint }
    }
    Connections {
        target: catalog
        function onMessage(text) { notice.text = text }
    }
    Connections {
        target: librarian
        function onMessage(text) { notice.text = text }
    }
    Connections {
        target: voiceEditor
        function onMessage(text) { notice.text = text }
        function onStoreRequested() { pages.currentIndex = pages.tabEditor; editorStack.currentIndex = 0 }
        function onOpened() { pages.currentIndex = pages.tabEditor; editorStack.currentIndex = 0 }
    }
    Connections {
        target: masterEditor
        function onMessage(text) { notice.text = text }
        function onStoreRequested() { pages.currentIndex = pages.tabEditor; editorStack.currentIndex = 3 }
        function onOpened() { pages.currentIndex = pages.tabEditor; editorStack.currentIndex = 3 }
    }
    Connections {
        target: multiEditor
        function onMessage(text) { notice.text = text }
        function onStoreRequested() { pages.currentIndex = pages.tabEditor; editorStack.currentIndex = 4 }
        function onOpened() { pages.currentIndex = pages.tabEditor; editorStack.currentIndex = 4 }
    }
    Connections {
        target: perfEditor
        function onMessage(text) { notice.text = text }
        function onStoreRequested() { pages.currentIndex = pages.tabEditor; editorStack.currentIndex = 2 }
        function onOpened() { pages.currentIndex = pages.tabEditor; editorStack.currentIndex = 2 }
    }
    Connections {
        target: drumEditor
        function onMessage(text) { notice.text = text }
        function onStoreRequested() { pages.currentIndex = pages.tabEditor; editorStack.currentIndex = 1 }
        function onOpened() { pages.currentIndex = pages.tabEditor; editorStack.currentIndex = 1 }
    }
    Timer { id: catalogImport; interval: 4000; onTriggered: { catalog.runImport(); console.log("CATALOG import started") } }
    Timer { id: catalogDialogs; interval: 1500; property string which: ""; onTriggered: if (catalogPageL.item) catalogPageL.item.testDialog(which) }
    Timer { id: playerStart; interval: 2500; property int stopAfter: 3000
            onTriggered: { player.play(); playerStop.interval = stopAfter; playerStop.start(); playerPanic.start() } }
    Timer { id: playerPanic; interval: playerStart.stopAfter + 1500; onTriggered: { player.panic(); console.log("PLAYER panic done") } }
    Timer { id: playerStop; onTriggered: { console.log("PLAYER", player.positionText, player.timeText, player.state, "chain", player.chainIndex, player.setupKind); player.stop(); console.log("PLAYER stopped", player.state) } }
    Timer {
        id: instrUndoTest; interval: 1500
        onTriggered: {
            var v = function() { return instrumentSettings.pages()[0].rows[0].value }
            var a = v(); instrumentSettings.setValue(instrumentSettings.pages()[0].rows[0].id, 90)
            var b = v(); instrDlg.undo(); var c = v(); instrDlg.redo(); var d = v(); instrDlg.undo()
            console.log("UNDO", a, b, c, d, v(), instrumentSettings.redoText)
        }
    }
    // Immagini della documentazione: S90ES_UI_TEST="librarian|<file .all>"
    Timer {
        interval: 200; running: appSettings.uiTest.indexOf("librarian") === 0 || appSettings.uiTest.indexOf("consolidate") === 0 || appSettings.uiTest.indexOf("trash") === 0 || appSettings.uiTest.indexOf("integrity") === 0 || appSettings.uiTest.indexOf("editor") === 0 || appSettings.uiTest.indexOf("drum") === 0 || appSettings.uiTest.indexOf("perf") === 0 || appSettings.uiTest.indexOf("panel-edit") === 0 || appSettings.uiTest.indexOf("panel-mute") === 0 || appSettings.uiTest.indexOf("panel-act") === 0 || appSettings.uiTest.indexOf("instr") === 0 || appSettings.uiTest.indexOf("mirror") === 0 || appSettings.uiTest.indexOf("conn") === 0 || appSettings.uiTest.indexOf("lens") === 0 || appSettings.uiTest.indexOf("ab") === 0 || appSettings.uiTest.indexOf("settings") === 0 || appSettings.uiTest.indexOf("grid") === 0 || appSettings.uiTest.indexOf("gridcat") === 0 || appSettings.uiTest.indexOf("partvoice") === 0 || appSettings.uiTest.indexOf("master-new") === 0 || appSettings.uiTest.indexOf("multi-new") === 0 || appSettings.uiTest.indexOf("voice-new") === 0 || appSettings.uiTest.indexOf("catsearch") === 0 || appSettings.uiTest.indexOf("about") === 0 || appSettings.uiTest.indexOf("menu") === 0 || appSettings.uiTest.indexOf("editops") === 0 || appSettings.uiTest.indexOf("monitor") === 0 || appSettings.uiTest.indexOf("player") === 0 || appSettings.uiTest.indexOf("page") === 0 || appSettings.uiTest.indexOf("catalog-import") === 0 || appSettings.uiTest.indexOf("log") === 0 || appSettings.uiTest.indexOf("backup") === 0 || appSettings.uiTest.indexOf("probe") === 0 || appSettings.uiTest.indexOf("coverage") === 0
        onTriggered: {
            var t = appSettings.uiTest.split("|")
            // MIDI Player: "player|<file .mid>|play|<ms>" apre il brano, suona per <ms> e si ferma
            if (t[0] === "player") {
                pages.currentIndex = pages.tabPlayer
                if (t[1]) player.open("file://" + t[1])
                // Suoni del brano (MPL-22): la finestra resta solo con "ask"; altrimenti vale la scelta consigliata
                // «firstplay»: impostazione al primo Play (non all'apertura), poi Play
                if (t[2] === "firstplay") { player.setupOnOpen = false; player.decideSetup(player.setupKind, player.setupMulti, false); playerStart.stopAfter = 5000; playerStart.start() }
                if (t[2] !== "ask" && player.setupPending) player.decideSetup(player.setupKind, player.setupMulti, false)
                if (t[2] === "chain") player.addToChain(["file://" + t[1], "file://" + t[1]])
                if (t[2] === "chainplay") {
                    player.addToChain(["file://" + t[1], "file://" + t[1]]); player.openChainEntry(0); player.setSetup("multi", 4); player.keyboardChannel = 0; player.clockOut = true; player.play()
                    playerStop.interval = Number(t[3] || 9000); playerStop.start()
                }
                if (t[2] === "close") player.closeSong()
                if (t[2] === "mixer") Qt.callLater(function() { win.openMixerFromPlayer("multi") })
                if (t[2] === "demos") player.addDemoSongs()
                if (t[2] === "chainremove") { player.addToChain(["file://" + t[1], "file://" + t[1]]); player.openChainEntry(0); player.removeFromChain(0) }
                if (t[2] === "ab-near") player.setLoop(Number(t[3] || 1), Number(t[3] || 1) + 1)
                if (t[2] === "play") { player.setLoop(2, 4); player.loopOn = true; player.setMute(9, true); player.play(); playerStop.interval = Number(t[3] || 3000); playerStop.start() }
                // Ripristino allo Stop (MPL-21): GM, lettura del multi, Play, Stop, poi Panic da fermo
                if (t[2] === "setupplay") { player.setSetup("gm", 0); player.applySetup(); playerStart.stopAfter = Number(t[3] || 3000); playerStart.start() }
            }
            // Schermate del manuale: "page|<scheda>" apre una scheda; "catalog-import|<cartella>" riempie il Catalogo
            if (t[0] === "page") pages.currentIndex = Number(t[1] || 0)
            // "page|1|goal:space": l'editor Voice su una pagina o vista (prova del ciclo di polish del 22/12/2026)
            if (t[0] === "page" && t[2]) Qt.callLater(function() { voiceEditor.page = t[2] })
            // «coverage»: ogni gruppo di ogni pagina deve stare in almeno un'area (senza «Per pagina» non ci sarebbe
            // altro modo di arrivarci). Stampa UNCOVERED per quelli che mancano, poi COVERAGE done.
            if (t[0] === "coverage") {
                [voiceEditor, drumEditor, perfEditor, multiEditor, masterEditor].forEach(function(ed) {
                    ed.newVoice()
                    var seen = {}
                    // per parametro: un'area può prendere solo alcuni parametri di un gruppo
                    var pid = function(pr) { return pr.id || (pr.low && pr.low.id) || pr.name }
                    ed.goals().forEach(function(g) { if (g.key === "goal:custom") return; ed.groups(g.key, 0).forEach(function(gr) { gr.params.forEach(function(pr) { seen[pid(pr)] = true }) }) })
                    ed.pages.forEach(function(p) { ed.groups(p.key, 0).forEach(function(gr) { gr.params.forEach(function(pr) { if (!seen[pid(pr)]) console.log("UNCOVERED", ed.kind, p.key, gr.title, pr.name) }) }) })
                })
                console.log("COVERAGE done")
            }
            // Visualizzatore dei log: "log" (avvisi ed errori) o "log|day" (tutto il giorno)
            // Copia di sicurezza: "backup" apre il dialogo come prima di uno Store
            if (t[0] === "backup") {
                backupGate.guard(function() { console.log("BACKUP proceed") })
                if (t[1] === "read") { backupGate.reading = true; librarian.refreshMirror() }
            }
            if (t[0] === "log") { logDlg.openProblems(); if (t[1] === "day") logDlg.problemsView = false }
            // Consolidamento e cestino del catalogo: "consolidate" | "trash" | "consolidate-apply" (applica la scelta proposta)
            if (t[0] === "consolidate" || t[0] === "trash" || t[0] === "integrity" || t[0] === "consolidate-apply") { pages.currentIndex = pages.tabCatalog; catalogDialogs.which = t[0]; catalogDialogs.start() }
            if (t[0] === "catalog-import") { pages.currentIndex = pages.tabCatalog; catalog.scanFolder("file://" + t[1]); catalogImport.start() }
            if (t[0] === "librarian" && t[1]) librarian.open("file://" + t[1])
            if (t[0] === "librarian-receive") librarian.receiveBanks([8, 64])
            if (t[0].indexOf("librarian") === 0) pages.currentIndex = pages.tabLibrarian
            if (t[0] === "librarian" && t[2]) librarianPageL.item.testAction(t[2], t[3] || "")
            if (t[0] === "editor") {
                librarian.open("file://" + t[1]); voiceEditor.editLibrarySlot(Number(t[2] || 0))
                if (t[3]) { voiceEditor.page = t[3]; voiceEditor.instanceIndex = Number(t[4] || 0) }
                if (t[5] && t[5].indexOf("sel:") === 0) {
                    voiceEditor.selected = t[5].substring(4)
                    if (t[6]) console.log("TYPE", t[6], voiceEditor.setFromText(voiceEditor.selected, Number(t[4] || 0), t[6]), JSON.stringify(voiceEditor.paramInfo(voiceEditor.selected, Number(t[4] || 0), "it").text))
                } else if (t[5] === "recon") {
                    voicePageL.item.testRecon()
                } else if (t[5] === "learn") {
                    voicePageL.item.testLearn()
                } else if (t[5] && t[5].indexOf("find:") === 0) {
                    voicePageL.item.testFind(t[5].substring(5))
                } else if (t[5] === "newundo") {
                    // EDC-19: Nuovo suono e un Undo riportano la voce di prima
                    var before = voiceEditor.name; voiceEditor.newVoice(); var mid = voiceEditor.name; voiceEditor.undo()
                    console.log("NEWUNDO", before, mid, voiceEditor.name, voiceEditor.canUndo)
                } else if (t[5] === "tableopen") {
                    Qt.callLater(function() { voicePageL.item.testTableOpen(Number(t[6] || 0), Number(t[7] || 0)) })
                } else if (t[5] === "tablepop") {
                    Qt.callLater(function() { voicePageL.item.testTablePop(Number(t[6] || 0), Number(t[7] || 0)) })
                } else if (t[5]) voicePageL.item.testPick(t[5], t[6] || "", Number(t[7] || 0))
            }
            if (t[0] === "editor-groups") {
                // Elenco dei gruppi di ogni pagina (per progettare le viste): editor-groups|file|slot[|drum|perf|multi|master]
                var ge = ({ drum: drumEditor, perf: perfEditor, multi: multiEditor, master: masterEditor })[t[3] || ""] || voiceEditor
                if (ge === voiceEditor) { librarian.open("file://" + t[1]); voiceEditor.editLibrarySlot(Number(t[2] || 0)) } else ge.newVoice()
                for (var gi = 0; gi < ge.pages.length; gi++) {
                    var gp = ge.pages[gi], gl = ge.groups(gp.key, 0)
                    console.log("PAGE", gp.key, gp.title, gp.element ? "EL" : "", gl.map(function(g) { return g.title + "(" + g.params.map(function(q) { return q.id + ":" + q.name }).join(",") + ")" }).join(" | "))
                }
            }
            if (t[0] === "drum") {
                librarian.open("file://" + t[1]); librarian.bank = 0x28; drumEditor.editLibrarySlot(Number(t[2] || 0))
                if (t[3] === "keys") { drumPageL.item.mixer = true; drumEditor.instanceIndex = Number(t[4] || 0); drumEditor.linkRange(Number(t[4] || 0), Number(t[4] || 0) + 3) }
                else if (t[3]) { drumEditor.page = t[3]; drumEditor.instanceIndex = Number(t[4] || 0) }
            }
            if (t[0] === "perf") {
                librarian.open("file://" + t[1]); librarian.bank = 0x40; perfEditor.editLibrarySlot(Number(t[2] || 0))
                pages.currentIndex = pages.tabEditor; editorStack.currentIndex = 2
                if (t[3]) { perfEditor.page = t[3]; perfEditor.instanceIndex = Number(t[4] || 0) }
                // "perf|…|voice|0|openpart": apre nel Voice Editor la voce PRE1 001 come dalla parte 1
                if (t[5] === "new" || t[5] === "openpart" || t[5] === "uservoice") { perfEditor.newVoice(); perfEditor.page = t[3]; perfEditor.instanceIndex = Number(t[4] || 0) }
                // PRF-11: parte 1 su USER1:001
                if (t[5] === "uservoice") { perfEditor.setValue("31xx00", 0, 63); perfEditor.setValue("31xx01", 0, 8); perfEditor.setValue("31xx02", 0, 0); perfEditor.setValue("31xx1F.0", 0, 1) }
                if (t[5] === "openpart") openPartTest.start()
                // Solo su più parti: "perf|…|<pagina>|0|solo" mette S sulle parti 1 e 3
                if (t[5] === "solo") { if (!perfEditor.hasVoice) perfEditor.newVoice(); perfPageL.item.mixer = true; perfEditor.solo(0); perfEditor.solo(2); console.log("SOLO", JSON.stringify(perfEditor.soloed), JSON.stringify(perfEditor.silenced)) }
                // Scelta della performance su cui lavorare
                if (t[5] === "choose") chooseMemoryTest.start()
                // MIX-12 inverso: un multi con la parte 6 a volume 77 e pan 20, copiato dalle parti 5–8
                // EDC-32: CC 7 sulla parte scelta della performance, CC 10 sul canale 5 del multi, CC 74 sulla voce
                if (t[5] === "cc") {
                    perfEditor.newVoice(); perfEditor.instanceIndex = 1; perfEditor.applyControl(1, 7, 55)
                    multiEditor.newVoice(); multiEditor.applyControl(5, 10, 30)
                    voiceEditor.newVoice(); voiceEditor.applyControl(1, 74, 90)
                    console.log("CC perf", perfEditor.partSummary()[1].volume, "multi", multiEditor.partSummary()[4].pan, multiEditor.partSummary()[0].pan,
                                "voice", JSON.stringify(voiceEditor.paramInfo("407047", 0, "en").value))
                }
                if (t[5] === "mfcopy") {
                    multiEditor.newVoice(); multiEditor.setValue("37xx0D", 5, 77); multiEditor.setValue("37xx0E", 5, 20); multiEditor.saveToLibrary(0x41, 0)
                    perfEditor.newVoice(); perfEditor.setValue("31xx1F.0", 1, 0)
                    console.log("MFCOPY", perfEditor.copyMultiParts(0, 4), JSON.stringify(perfEditor.partSummary().slice(0, 4)))
                }
            }
            if (t[0] === "editops") {
                // Prova degli appunti degli editor: copia, incolla, scambio, gruppi, modifica insieme
                librarian.open("file://" + t[1]); voiceEditor.editLibrarySlot(Number(t[2] || 0))
                var lvl = "41xx20"
                function vals() { var r = []; for (var e = 0; e < 4; e++) { var g = voiceEditor.groups("amp", e); var f = ""; for (var a = 0; a < g.length; a++) for (var b = 0; b < g[a].params.length; b++) if (g[a].params[b].id === lvl) f = g[a].params[b].value; r.push(f) } return r.join(",") }
                console.log("EDITOPS start", vals())
                voiceEditor.setValue(lvl, 0, 100); voiceEditor.setValue(lvl, 1, 50); voiceEditor.setValue(lvl, 2, 20); voiceEditor.setValue(lvl, 3, 10)
                console.log("EDITOPS set", vals())
                voiceEditor.copyInstances([0]); console.log("EDITOPS paste", voiceEditor.pasteInstances(2), vals())
                voiceEditor.swapInstances(1, 3); console.log("EDITOPS swap", vals())
                voiceEditor.undo(); console.log("EDITOPS undo", vals())
                voiceEditor.instanceIndex = 0; voiceEditor.toggleLinked(1); voiceEditor.setValue(lvl, 0, 90); console.log("EDITOPS linked", JSON.stringify(voiceEditor.linked), vals())
                voiceEditor.clearLinked()
                var gs = voiceEditor.groups("amp", 0); var titles = []; for (var q = 0; q < gs.length; q++) titles.push(gs[q].title)
                console.log("EDITOPS groups", titles.join("/"))
                voiceEditor.copyGroup("amp", 0, "AEG"); console.log("EDITOPS clip", voiceEditor.groupClip, voiceEditor.canPasteGroup("amp", "AEG"), voiceEditor.pasteGroup("amp", "AEG", [1, 2, 3]))
                console.log("EDITOPS pegcross", voiceEditor.canPasteGroup("pitch", "PEG"), voiceEditor.pasteGroup("pitch", "PEG", [0]))
                Qt.quit()
            }
            if (t[0] === "monitor") {
                for (var q = 0; q < 6; q++) { midi.noteOn(60 + q, 100); midi.noteOff(60 + q) }
                midi.programChange(4, "test"); midiMonitor.open()
            }
            if (t[0] === "about") about.open()
            if (t[0] === "menu") settingsMenu.open()
            if (t[0] === "catsearch") panel.categorySearchRequested(t[1] || "Pd")
            if (t[0] === "lens") { pages.currentIndex = pages.tabPanel; magnifier.testPoint = Qt.point(Number(t[1]), Number(t[2])) }
            if (t[0] === "settings") { if (t[3]) height = Number(t[3]); if (t[1] && t[1] !== "ask") catalog.changeArchive(t[1], t[2] === "move"); settingsDlg.open(); if (t[1] === "ask") settingsDlg.askArchive(t[2] === "shared" ? catalog.sharedArchivePath : t[2]) }
            // Frase di prova dalla griglia: "gridphrase|<stile>" (prova il quarto suono di PRE1)
            // Frase a tempo con l'arpeggio acceso (senza cambio di programma): "gridarp"
            if (t[0] === "gridarp") {
                catalog.previewStyle = "chords"
                var at = Qt.createQmlObject('import QtQuick; Timer { interval: 4000 }', win)
                at.triggered.connect(function() { console.log("ARP", midi.setArpeggio(true)); catalog.phraseFor("Ap", 0) })
                at.start()
            }
            if (t[0] === "gridphrase") { pages.currentIndex = pages.tabPanel; catalog.previewStyle = t[1] || "slow"; soundGrid.openFor(0, 0); soundGrid.pick(0, 3, false) }
            if (t[0] === "grid") {
                pages.currentIndex = pages.tabPanel
                var gb = presets.banks.indexOf(t[1] || "PRE1")
                for (var f = 3; f < t.length; f++) if (!appSettings.isFavorite(t[1] + ":" + t[f])) appSettings.toggleFavorite(t[1] + ":" + t[f])
                soundGrid.openFor(gb, Number(t[2] || 0))
                if (t[3] === "fav") soundGrid.favoritesOnly = true
            }
            // Voce di una parte del Multi dalla griglia: "partvoice|<parte>|<banco>|<numero>"
            if (t[0] === "partvoice") {
                pages.currentIndex = pages.tabEditor; editorStack.currentIndex = 4; multiEditor.newVoice()
                multiPageL.item.mixer = true
                if (t[1] === "led") { midi.noteOn(60, 100); return }   // LED della parte sul canale della tastiera
                if (t[1] === "page") { multiPageL.item.mixer = false; multiEditor.instanceIndex = 0; multiEditor.page = multiEditor.pages.filter(function(pg) { return pg.element })[0].key; console.log("PAGES", JSON.stringify(multiEditor.pages)); return }
                var pi = Number(t[1] || 0)
                soundGrid.openForPart(multiEditor, "37xx00", pi, 0, 0)
                if (t[2]) {
                    soundGrid.chosen(presets.banks.indexOf(t[2]), Number(t[3] || 0)); soundGrid.close()
                    var ps = multiEditor.partSummary().filter(function(p) { return p.index === pi })[0]
                    console.log("PARTVOICE", ps.bank, ps.number, ps.voice)
                }
            }
            // Selettore per categoria: "gridcat|<banco>|<sigla>|all|<testo>"
            if (t[0] === "gridcat") {
                pages.currentIndex = pages.tabPanel
                soundGrid.openFor(presets.banks.indexOf(t[1] || "PRE1"), 0)
                soundGrid.category = t[2] || ""
                soundGrid.allBanks = t[3] === "all"
                soundGrid.filter = t[4] || ""
            }
            if (t[0] === "ab") {
                // A/B con fotografia: +5, fotografia, +5, A/B acceso (deve mostrare il valore della fotografia)
                librarian.open("file://" + t[1]); voiceEditor.editLibrarySlot(0)
                voiceEditor.page = "general"; voiceEditor.moveSelection(1)
                var id = voiceEditor.selected
                voiceEditor.abSnapshot(); voiceEditor.nudge(5); voiceEditor.abSelect("B"); voiceEditor.abSnapshot(); voiceEditor.nudge(5)
                if (t[2] === "reset") voiceEditor.reset(); else if (t[2] === "a") voiceEditor.abSelect("A")
                console.log("AB", id, JSON.stringify(voiceEditor.editFocus.value), voiceEditor.abLoaded, voiceEditor.abDirty, voiceEditor.hasA, voiceEditor.hasB)
            }
            // «conn|replug»: lo strumento (simulato) si spegne e si riaccende; l'app deve ricollegarsi da sola
            if (t[0] === "conn" && t[1] === "replug") {
                var rp = Qt.createQmlObject('import QtQuick; Timer { interval: 2000; repeat: true; running: true; property int step: 0 }', win)
                rp.triggered.connect(function() {
                    rp.step++
                    // il simulatore è già scelto nelle impostazioni della prova; qui solo un controllo in più
                    if (rp.step === 1 && !midi.online) midi.tryPorts("S90 ES Simulator", "S90 ES Simulator", 1)
                    if (rp.step === 3) { console.log("REPLUG online", midi.online); midi.simulateUnplug(true); midi.noteOn(60, 1); midi.noteOff(60); midi.syncWithInstrument() }
                    if (rp.step === 5) { console.log("REPLUG offline", !midi.online); midi.simulateUnplug(false) }
                    // appena di nuovo in linea (al più 14 s dopo la riaccensione)
                    // Esito anche nel codice di uscita: su Windows console.log di un'app grafica non arriva al log del test
                    if (rp.step > 5 && (midi.online || rp.step === 12)) { console.log("REPLUG back", midi.online); rp.stop(); if (!midi.online) Qt.exit(3) }
                })
            } else if (t[0] === "conn") { if (t[1]) height = Number(t[1]); conn.openWithCurrent() }
            if (t[0] === "mirror") {
                // Copia dello strumento: «read» la legge, «grid» mostra la griglia delle performance
                pages.currentIndex = pages.tabPanel
                if (t[1] === "read") librarian.refreshMirror()
                if (t[1] === "verify") { pages.currentIndex = pages.tabLibrarian; librarian.verifyInstrumentCopy() }
                if (t[1] === "lib") pages.currentIndex = pages.tabLibrarian
                if (t[1] === "grid") { panel.act("mode:PERFORM", ""); soundGrid.openForMode("PERFORM", 2) }
                if (t[1] === "master") panel.act("mode:MASTER", "")
                if (t[1] === "timing") {
                    var t1 = Date.now(); masterEditor.newVoice(); perfEditor.newVoice(); voiceEditor.newVoice(); console.log("TIMING new", Date.now() - t1)
                    var modes = ["MASTER", "PERFORM", "MULTI/SEQPLAY", "VOICE", "MASTER"]
                    for (var mi = 0; mi < modes.length; mi++) { var t0 = Date.now(); panel.act("mode:" + modes[mi], ""); console.log("TIMING mode", modes[mi], Date.now() - t0) }
                }
                if (t[1] === "perform") { panel.act("mode:PERFORM", ""); panel.act("group:ARP FX", ""); midiMonitor.open() }
                if (t[1] === "slide") { midi.moveSlider("ARP FX", 0, 100); midi.moveSlider("VOLUME", 1, 30); midi.moveSlider("TONE", 0, 90); midiMonitor.open() }
            }
            if (t[0] === "panel-mute") {
                // PERFORM, MUTE e parte 2 zittita (dopo la lettura della performance)
                pages.currentIndex = pages.tabPanel
                panel.act("mode:PERFORM", ""); perfEditor.newVoice(); panel.act("mute", ""); panel.act("number#1", "")
                midiMonitor.open()
            }
            // Impostazioni dello strumento: "instr|<pagina>"
            if (t[0] === "instr") {
                instrDlg.pageKey = t[1] || "all"; instrDlg.open()
                // Annulla/Ripeti: "instr|all|undo" cambia il volume, annulla e ripete dopo la lettura
                if (t[2] === "undo") instrUndoTest.start()
                if (t[2] === "help") instrDlg.pages.forEach(function(pg) { pg.rows.forEach(function(r) { console.log("HELP", r.id, r.name, "|", instrumentSettings.help(r.id, "it") !== "" ? "ok" : "MANCA") }) })
            }
            // Azioni del pannello in fila: "panel-act|mode:UTILITY|app:EDIT"
            if (t[0] === "probe") { appSettings.developerMode = true; probeDlg.autoAnswer = true; probeDlg.test(t[1] ? t[1].split(",") : []) }
            if (t[0] === "panel-act") { pages.currentIndex = pages.tabPanel; panelActs.todo = t.slice(1); panelActs.next() }
            if (t[0] === "panel-edit") {
                // Pannello in modo EDIT sulla voce aperta dal Librarian
                librarian.open("file://" + t[1]); voiceEditor.editLibrarySlot(0)
                pages.currentIndex = pages.tabPanel
                panel.act("app:EDIT", "EDIT"); panel.act("number#8", ""); panel.act("app:F3", "")
                panel.act("cursor:1", ""); panel.act("cursor:1", ""); panel.act("inc", ""); panel.act("inc", "")
                if (t[2] === "editor") pages.currentIndex = pages.tabEditor
                if (t[2] === "info") panel.act("app:INFORMATION", "INFORMATION")
                if (t[2] === "arpinfo" || t[2] === "arpinfo2") { panel.act("common", "COMMON"); panel.act("app:F2", "F2"); panel.act("app:SF1", "SF1"); panel.act("app:INFORMATION", "INFORMATION"); if (t[2] === "arpinfo2") panel.act("inc", "INC") }
                if (t[2] === "pages") { panel.act("common", "COMMON"); panel.act("app:F5", "F5") }
                if (t[2] === "arptype") { panel.act("common", "COMMON"); panel.act("app:F2", "F2"); panel.act("app:SF1", "SF1") }   // valore lungo: Main Type
                if (t[2] === "sf") { panel.act("app:EXIT", "EXIT"); voiceEditor.setValue("40702A", 0, 3); voiceEditor.setValue("40702C", 0, 120); voiceEditor.setValue("407030", 0, 8195); panel.act("app:SF2", "SF2") }   // fuori da EDIT, tre tipi assegnati, poi ARP2
            }
                        if (t[0] === "drum-new") { drumEditor.newVoice(); pages.currentIndex = pages.tabEditor; editorStack.currentIndex = 1 }
            if (t[0] === "master-new" || t[0] === "multi-new" || t[0] === "voice-new") {
                var ed = t[0] === "master-new" ? masterEditor : t[0] === "multi-new" ? multiEditor : voiceEditor
                pages.currentIndex = pages.tabEditor; editorStack.currentIndex = t[0] === "master-new" ? 3 : t[0] === "multi-new" ? 4 : 0; ed.newVoice()
                if (t[1] === "mixer") {
                    (t[0] === "multi-new" ? multiPageL : voicePageL).item.mixer = true
                    if (t[2] === "gm") { multiEditor.resetMulti(true); multiEditor.setMute(2, true); multiEditor.toggleLinked(4); multiEditor.toggleLinked(5) }
                    if (t[3]) { librarian.open("file://" + t[3]); console.log("COPY", multiEditor.copyVoice(8, 5, 1, false, true, true)) }
                    return
                }
                if (t[1]) { ed.page = t[1]; ed.instanceIndex = Number(t[2] || 0) }
                // "multi-new|<pagina>|0|set|<id>=<testo>,…": valori di prova, scritti come dall'utente
                if (t[3] === "set") t[4].split(",").forEach(function(a) { var kv = a.split("="); ed.setFromText(kv[0], Number(t[2] || 0), kv[1]) })
                // "multi-new|goal:space|0|insw": accende le insertion di nove parti; lo strumento ne tiene otto
                if (t[3] === "insw") {
                    for (var k = 0; k < 9; k++) ed.setInsertionPart(k, true)
                    var on = ed.insertionParts().filter(function(x) { return x.on }).length
                    console.log("INSW on", on)
                }
                // "multi-new|goal:time|0|tableopen|<parte>|<colonna>": apre sotto la riga la cella della tabella
                if (t[3] === "tableopen" && t[0] !== "voice-new") {
                    var pl = t[0] === "multi-new" ? multiPageL : masterPageL
                    Qt.callLater(function() { pl.item.testTableOpen(Number(t[4] || 0), Number(t[5] || 0)) })
                }
            }
            if (t[0] === "perf-new") {
                pages.currentIndex = pages.tabEditor; editorStack.currentIndex = 2; perfEditor.newVoice()
                if (t[1] === "mixer") { perfPageL.item.mixer = true; return }
                if (t[1] === "readask") {
                    // dopo l'allineamento con lo strumento (simulatore), che dice in che modo è
                    var rt = Qt.createQmlObject('import QtQuick; Timer { interval: 2500; running: true }', win)
                    rt.triggered.connect(function() { perfPageL.item.readFromInstrument() })
                    return
                }
                if (t[1]) { perfEditor.page = t[1]; perfEditor.instanceIndex = Number(t[2] || 0) }
            }
        }
    }
    Connections {
        target: midi
        function onTransferFinished(what, error) { notice.text = error === "" ? what : what + ": " + error }
    }

    // Informazioni (bug 20): marchio, dedica, che cosa fa, collegamenti
    AboutDialog { id: about }

    // Avvisi dell'avvio del catalogo (spostamento nella nuova cartella predefinita, cartella illeggibile)
    // Nella barra in basso solo la prima riga del resoconto: le righe seguenti salivano sopra la pagina
    Timer { interval: 400; running: catalog.lastResult !== ""; onTriggered: notice.text = catalog.lastResult.split("\n")[0] }
    Component.onCompleted: if (midi.inPort === "" && midi.outPort === "" && catalog.totalSounds > 0 && appSettings.uiTest === "") conn.openWithCurrent()
    // Manuale: F1 apre la pagina della scheda in uso (o delle finestre aperte)
    function openManual() {
        var page = settingsDlg.opened ? "impostazioni" : instrDlg.opened ? "impostazioni"
                 : ["pannello", "editor", "librarian", "catalogo", "player"][pages.currentIndex] || ""
        if (!appSettings.openManual(page)) panel.say(qsTr("The manual could not be opened"))
    }
    Shortcut { sequence: "F1"; context: Qt.ApplicationShortcut; onActivated: win.openManual() }
    // Tasti rapidi delle voci del menu ⚙ (Cmd al posto di Ctrl su macOS); Ctrl+1…5 per le schede
    Shortcut { sequence: "Ctrl+,"; context: Qt.ApplicationShortcut; onActivated: settingsDlg.open() }
    Shortcut { sequence: "Ctrl+U"; context: Qt.ApplicationShortcut; onActivated: instrDlg.open() }
    Shortcut { sequence: "Ctrl+Shift+M"; context: Qt.ApplicationShortcut; onActivated: conn.openWithCurrent() }
    Shortcut { sequence: "Ctrl+."; context: Qt.ApplicationShortcut; onActivated: player.panic() }
    Repeater {
        model: 5
        delegate: Item {
            required property int index
            Shortcut { sequence: "Ctrl+" + (index + 1); context: Qt.ApplicationShortcut; onActivated: pages.currentIndex = index }
        }
    }
    // Nome dei tasti come li scrive il sistema (Cmd su macOS)
    function keyText(k) { return Qt.platform.os === "osx" ? k.replace("Ctrl+", "⌘").replace("Shift+", "⇧") : k }
    component MenuEntry: MenuItem {
        id: me
        property string keys: ""
        implicitHeight: appSettings.touchMode ? 44 : 34
        Component.onCompleted: settingsMenu.entriesWidth = Math.max(settingsMenu.entriesWidth, meLabel.implicitWidth + meKeys.implicitWidth + 48)
        contentItem: RowLayout {
            spacing: 24
            Text { id: meLabel; text: me.text; color: me.enabled ? Theme.text : Theme.textDim; font.pixelSize: 14; Layout.fillWidth: true; leftPadding: 4 }
            Text { id: meKeys; text: me.keys; visible: me.keys !== ""; color: Theme.textDim; font.pixelSize: 13; rightPadding: 4 }
        }
        background: Rectangle { color: me.highlighted ? Theme.surface2 : "transparent"; radius: 5 }
    }
    SettingsDialog { id: settingsDlg }
    BugReportDialog { id: bugReport }
    ProbeDialog { id: probeDlg }
    LicenseDialog { id: licenseDlg }
    // Aggiornamenti (specifica 13): controllo all'avvio, al più una volta al giorno, in background
    UpdateDialog { id: updateDlg }

    // ---- Aprire la patch di una parte o zona e tornare (PRF-12, MIX-14, MST-02) ----
    property var returnTo: null    // {editor, index, target, name, kindName, label}
    property int fromPlayer: -1    // editor aperto dal player per il mixer (indice in editorStack)
    // Dal MIDI Player al mixer del modo in cui suona il brano (Multi, o Performance se lo strumento è lì)
    // Prova suoni dal player (18/12/2026): il canale del brano diventa la parte del Multi su cui vanno
    // i suoni scelti nel catalogo; lo strumento passa a MULTI se serve (lo fa il catalogo al primo suono)
    function trySoundsOnChannel(ch) {
        catalog.partTarget = ch + 1
        player.keyboardChannel = ch
        pages.currentIndex = pages.tabCatalog
    }
    function showPlayer() { pages.currentIndex = pages.tabPlayer }
    function openMixerFromPlayer(kind) {
        var idx = kind === "performance" ? 2 : 4
        var ed = [voiceEditor, drumEditor, perfEditor, masterEditor, multiEditor][idx]
        var pg = editorPages[idx]
        pg.wanted = true
        fromPlayer = idx
        pages.currentIndex = pages.tabEditor
        editorStack.currentIndex = idx
        if (!ed.hasVoice) ed.receive()   // niente di aperto: l'edit buffer dello strumento
        var show = function() { if (pg.item) pg.item.mixer = true; else Qt.callLater(show) }
        show()
    }
    readonly property var editorPages: [voicePageL, drumPageL, perfPageL, masterPageL, multiPageL]
    function openPatchFrom(src, kind, bank, number, label) {
        var idx = ({ voice: 0, drum: 1, performance: 2, multi: 4 })[kind]
        var target = [voiceEditor, drumEditor, perfEditor, masterEditor, multiEditor][idx]
        var srcIdx = editorStack.currentIndex
        var go = function() {
            var why = target.openPatch(bank, number)
            if (why !== "") { notice.text = why; return }
            win.returnTo = { editor: src, index: srcIdx, target: idx, name: src.name,
                             kindName: ["Voice", "Drum Kit", "Performance", "Master", "Multi"][srcIdx], label: label }
            pages.currentIndex = pages.tabEditor
            editorStack.currentIndex = idx
        }
        var pg = editorPages[idx]
        pg.wanted = true
        if (pg.item) pg.item.guardClose(go); else go()
    }
    // Azioni del pannello in fila per le prove; "wait:5000" aspetta prima della successiva
    QtObject {
        id: panelActs
        property var todo: []
        function next() {
            while (todo.length > 0) {
                var a = todo.shift()
                if (a.indexOf("wait:") === 0) { panelActsTimer.interval = Number(a.substring(5)); panelActsTimer.start(); return }
                panel.act(a, a.replace("app:", ""))
            }
        }
    }
    Timer { id: panelActsTimer; onTriggered: panelActs.next() }
    Timer { id: chooseMemoryTest; interval: 3000; onTriggered: { perfEditor.newVoice(); perfEditor.saveToLibrary(0x40, 3); perfPageL.item.testChooseMemory() } }
    Timer { id: openPartTest; interval: 1200; onTriggered: win.openPatchFrom(perfEditor, "voice", 0, 0, "Part 1 · " + presets.name(0, 0)) }
    // Nuovo suono › Dal Catalogo suoni (EDC-19): il Catalogo, dove «Modifica» apre il suono nell'editor
    function chooseFromCatalog() {
        pages.currentIndex = pages.tabCatalog
        notice.text = qsTr("Choose a sound in the Catalogue and press Edit: it opens in the editor. Undo there goes back to the previous one.")
    }
    function goBackFromPatch() {
        if (!returnTo) return
        var r = returnTo
        returnTo = null
        editorStack.currentIndex = r.index
        r.editor.resumeOnInstrument()   // lo strumento torna nel modo della performance, del multi o del master
    }
    Connections {
        target: editorStack
        // Tornati a mano all'editor di partenza: la barra non serve più
        function onCurrentIndexChanged() {
            if (win.returnTo && editorStack.currentIndex === win.returnTo.index) win.returnTo = null
            if (win.fromPlayer >= 0 && editorStack.currentIndex !== win.fromPlayer) win.fromPlayer = -1
        }
    }
    LogDialog { id: logDlg }
    BackupGate { id: backupGate }
    // Un contatore, non una lettura del file: costa niente (prima il log del giorno si rileggeva ogni minuto)
    Timer {
        interval: 8000; running: appSettings.uiTest === ""
        onTriggered: {
            if (updater.whatsNew !== "") updateDlg.showWhatsNew()   // prima partenza dopo un aggiornamento
            updater.checkAtStartup()
        }
    }
    Timer { interval: 800; running: appSettings.uiTest.indexOf("update") === 0; onTriggered: updateDlg.showCheck() }
    Connections {
        target: updater
        function onUpdateFound(manual) {
            if (manual && appSettings.uiTest === "update-download") updater.download(false)   // prova dello scaricamento
            if (manual) return                                     // la finestra è già aperta
            if (updater.mode === "auto" && updater.inPlace) updater.download(false)   // installa alla chiusura
            else if (!updateDlg.visible && !licenseDlg.visible) updateDlg.showFound()
        }
        function onQuitRequested() { win.close() }               // chiede delle librerie non salvate, poi installa
    }
    // Primo avvio: la licenza, una volta (dopo la schermata iniziale)
    Timer {
        interval: 2500; running: !appSettings.licenseNoticeSeen && (appSettings.uiTest === "" || appSettings.uiTest === "license")
        onTriggered: licenseDlg.showNotice()
    }
    Timer {
        interval: 800; running: appSettings.uiTest === "bug"
        onTriggered: bugReport.open()
    }
    InstrumentSettingsDialog { id: instrDlg }
    // Tutti i suoni del banco, dal clic sul data dial del pannello
    MidiMonitor { id: midiMonitor }
    // Rete di sicurezza alla riconnessione (MIDI-13): l'editor in primo piano ricontrolla lo strumento
    Connections {
        target: midi
        function onReconnected() {
            var eds = [voiceEditor, drumEditor, perfEditor, masterEditor, multiEditor]
            var ed = eds[editorStack.currentIndex]
            if (ed && ed.hasVoice) Qt.callLater(function() { ed.checkAfterReconnect() })
        }
    }

    SoundGrid {
        id: soundGrid
        // Dal pannello: seleziona; da un editor: seleziona in modo VOICE e legge nell'editor
        property var targetEditor: null
        function openForEditor(ed) {
            targetEditor = ed
            var b = 0
            if (ed.kind === "drum") for (var i = 0; i < presets.banks.length; i++) if (presets.isDrum(i)) { b = i; break }
            openFor(b, 0)
        }
        // Da una parte (Performance, Multi) o zona (Master): la voce scelta va in quella parte
        property var targetPart: null
        function openForPart(ed, id, index, b, n) {
            targetPart = { editor: ed, id: id, index: index }
            openFor(b >= 0 ? b : 0, b >= 0 ? n : 0)
        }
        onClosed: { targetEditor = null; targetPart = null }
        // La griglia resta aperta finché non si chiude: ogni suono provato va alla stessa destinazione
        onChosen: function(b, n) {
            if (targetPart) { if (b >= 0) targetPart.editor.setPartVoice(targetPart.id, targetPart.index, b, n) }
            else if (targetEditor) targetEditor.pickAndRead(b, n)
            else panel.select(b < 0 ? panel.bank : b, n)
        }
    }
    Connections {
        target: panel
        function onBrowseRequested() {
            if (panel.mode === "VOICE") soundGrid.openFor(panel.bank, panel.program)
            else soundGrid.openForMode(panel.mode, panel.program)
        }
        // CATEGORY SEARCH apre la stessa griglia del data dial, già filtrata sulla categoria del suono scelto
        // e su tutti i banchi (decisione dell'11 dicembre: più pratica della ricerca a tasti dello strumento)
        function onCategorySearchRequested(c) {
            if (panel.mode === "VOICE") soundGrid.openFor(panel.bank, panel.program)
            else soundGrid.openForMode(panel.mode, panel.program)
            if (panel.mode !== "VOICE") return
            if (/^[A-Za-z]{2}$/.test(c)) soundGrid.category = c
            soundGrid.allBanks = true
        }
        function onInstrumentSettingsRequested() { instrDlg.open() }
    }
    CategorySearch {
        id: categorySearch
        // Dal pannello: seleziona; da un editor: seleziona in modo VOICE e legge nell'editor
        property var targetEditor: null
        function openForEditor(ed) {
            targetEditor = ed
            var b = 0
            if (ed.kind === "drum") for (var i = 0; i < presets.banks.length; i++) if (presets.isDrum(i)) { b = i; break }
            openFor(b, 0)
        }
        onClosed: targetEditor = null
        onChosen: function(b, n) {
            if (targetEditor) { var ed = targetEditor; targetEditor = null; ed.pickAndRead(b, n) }
            else panel.select(b < 0 ? panel.bank : b, n)
        }
    }

    // Schermata iniziale con il logo (si spegne nelle Impostazioni); "splash" nelle prove la tiene aperta
    Loader {
        parent: Overlay.overlay      // sopra anche la barra delle schede
        anchors.fill: parent; z: 10000
        active: appSettings.uiTest === "splash" || (appSettings.splash && appSettings.uiTest === "")
        sourceComponent: Splash {
            hold: appSettings.uiTest === "splash"
            onFinished: parent.active = false
        }
    }
}
