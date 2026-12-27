import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Catalogo suoni (specifica 03): pacchetti a sinistra, suoni al centro, scheda a destra.
Item {
    id: page
    property int current: -1
    property var info: ({})

    property var versions: []
    // Più suoni scelti (ARC-60): Ctrl+clic e Maiusc+clic, Ctrl+A
    property var selected: []
    property int anchor: -1
    function rows() { return selected.length ? selected : (current >= 0 ? [current] : []) }
    function choose(row, mods) {
        if (mods & Qt.ShiftModifier && anchor >= 0) {
            var s = []
            for (var i = Math.min(anchor, row); i <= Math.max(anchor, row); i++) s.push(i)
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
        pick(row)
    }
    function selectAll() { var s = []; for (var i = 0; i < list.count; i++) s.push(i); selected = s }
    function refreshInfo() {
        info = current >= 0 ? catalog.details(current) : ({})
        versions = current >= 0 ? catalog.versionsOf(current) : []
    }
    function pick(row) {
        current = row
        list.currentIndex = row
        refreshInfo()
        if (catalog.previewStyle !== "off" && midi.online) catalog.auditionLater(row)
    }
    // Ascolta e barra spaziatrice: la frase scelta nell'Anteprima, senza rimandare il suono se è già
    // nell'edit buffer; con l'anteprima spenta o «solo invio» la frase della categoria
    function listen() {
        if (page.current < 0 || !midi.online) return
        var s = catalog.previewStyle
        if (s === "off" || s === "send") catalog.audition(page.current, true)
        else catalog.previewAgain(page.current)
    }

    // Dopo un aggiornamento dell'elenco (filtri, versioni aperte) resta scelto lo stesso suono
    Connections {
        target: catalog
        function onCatalogChanged() {
            var r = page.info.key ? catalog.rowOfSound(page.info.key, page.info.where) : -1
            page.current = r
            list.currentIndex = r
            page.selected = r >= 0 ? [r] : []
            page.anchor = r
            page.refreshInfo()
        }
    }

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: 32
        leftPadding: 12; rightPadding: 12
        contentItem: Text { text: b.text; color: b.primary ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: b.enabled ? 1 : 0.45 }
        background: Rectangle { radius: 6; color: b.primary ? Theme.accent : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.primary ? Theme.accent : Theme.borderStrong }
    }
    component Field: TextField {
        id: tf
        implicitHeight: 32
        color: Theme.text
        placeholderTextColor: Theme.textDim
        background: Rectangle { radius: 6; color: Theme.surface2; border.color: tf.activeFocus ? Theme.accent : Theme.borderStrong }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 12

        // ---- Pacchetti ----
        Rectangle {
            Layout.preferredWidth: 250
            Layout.fillHeight: true
            radius: 8; color: Theme.surface; border.color: Theme.border
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 10; spacing: 8
                // ARC-80: file dell'indice che non ci sono nella cartella (catalogo copiato da un altro PC)
                Rectangle {
                    Layout.fillWidth: true
                    visible: catalog.integrityProblems > 0
                    implicitHeight: ib.implicitHeight + 16
                    radius: 6; color: Theme.warnBg; border.color: Theme.warn
                    ColumnLayout {
                        id: ib
                        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 8
                        spacing: 6
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font.pixelSize: 12
                               text: qsTr("%n file(s) of the catalogue are missing or changed in its folder.", "", catalog.integrityProblems) }
                        Btn { Layout.fillWidth: true; implicitHeight: 28; text: qsTr("Check…"); onClicked: integrityDlg.open() }
                    }
                }
                Btn { Layout.fillWidth: true; text: qsTr("Import a folder…"); primary: true; enabled: !catalog.busy; onClicked: importer.start() }
                Text { text: qsTr("LIBRARIES"); color: Theme.textDim; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8; topPadding: 4 }
                // Ricerca fra le librerie, per nome (27/12/2026); «Tutti i suoni» resta sempre
                Field {
                    id: pkgSearch
                    Layout.fillWidth: true
                    placeholderText: qsTr("Find a library…")
                    Keys.onEscapePressed: text = ""
                    Accessible.name: qsTr("Find a library")
                }
                ListView {
                    id: pkgList
                    Layout.fillWidth: true; Layout.fillHeight: true
                    clip: true; spacing: 2
                    // Solo le versioni attuali; le altre stanno nella cronologia della libreria (ARC-81)
                    model: [{ id: 0, name: qsTr("All sounds"), sounds: catalog.totalSounds, documents: 0 }].concat(catalog.packages.filter(function(p) {
                        var f = pkgSearch.text.trim().toLowerCase()
                        return p.current && (f === "" || p.name.toLowerCase().indexOf(f) >= 0)
                    }))
                    delegate: Rectangle {
                        required property var modelData
                        width: pkgList.width; height: modelData.id !== 0 && (modelData.versions > 1 || modelData.variantOf) ? 62 : 44; radius: 6
                        color: catalog.packageFilter === modelData.id && catalog.collectionFilter < 0 ? Theme.selected : (pma.containsMouse ? Theme.surface2 : "transparent")
                        MouseArea { id: pma; anchors.fill: parent; hoverEnabled: true; onClicked: { catalog.collectionFilter = -1; catalog.packageFilter = modelData.id } }
                        Column {
                            anchors.verticalCenter: parent.verticalCenter; x: 8; width: parent.width - 44
                            Text { width: parent.width; text: modelData.name; color: Theme.text; elide: Text.ElideRight; font.bold: modelData.id === 0 }
                            Text {
                                text: modelData.id === 0 ? (catalog.loading ? qsTr("Reading…") : qsTr("%1 sounds, %2 different").arg(catalog.totalSounds).arg(catalog.distinctSounds))
                                                         : qsTr("%1 sounds").arg(modelData.sounds) + (modelData.documents ? " · " + qsTr("documents: %1").arg(modelData.documents) : "")
                                color: Theme.textDim; font.pixelSize: 12
                            }
                            // Versioni e varianti (ARC-81): un tocco apre la cronologia
                            Rectangle {
                                visible: modelData.id !== 0 && (modelData.versions > 1 || !!modelData.variantOf)
                                width: Math.min(parent.width, vtx.implicitWidth + 16); height: 18; radius: 9
                                color: vma.containsMouse ? Theme.borderStrong : Theme.surface2; border.color: Theme.border
                                Text {
                                    id: vtx; anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 12); elide: Text.ElideRight
                                    font.pixelSize: 11; color: Theme.textSoft
                                    text: modelData.variantOf ? qsTr("variant of “%1”").arg(modelData.variantOf)
                                                              : qsTr("%1 versions").arg(modelData.versions)
                                }
                                MouseArea { id: vma; anchors.fill: parent; anchors.margins: -4; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                                            onClicked: versionsDlg.openFor(modelData.id, modelData.name) }
                                Accessible.role: Accessible.Button
                                Accessible.name: vtx.text
                                Accessible.onPressAction: versionsDlg.openFor(modelData.id, modelData.name)
                            }
                        }
                        ToolButton {
                            visible: modelData.id !== 0 && pma.containsMouse
                            anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                            text: "✕"; Accessible.name: qsTr("Remove the library from the catalogue")
                            ToolTip.visible: hovered; ToolTip.text: qsTr("Remove the library from the catalogue")
                            onClicked: { removeConfirm.pkg = modelData; removeConfirm.open() }
                        }
                    }
                }
                // ---- Consolidamento e cestino (ARC-45) ----
                RowLayout {
                    Layout.fillWidth: true; spacing: 6
                    Btn {
                        Layout.fillWidth: true; implicitHeight: 28; text: qsTr("Consolidate…"); enabled: !catalog.busy
                        onClicked: consolidateDlg.openFor("", "")
                        ToolTip.visible: hovered; ToolTip.delay: 500
                        ToolTip.text: qsTr("Files imported more than once, identical byte for byte: choose which ones to take out")
                    }
                    Btn {
                        Layout.fillWidth: true; implicitHeight: 28; enabled: !catalog.busy
                        text: catalog.trashCount > 0 ? qsTr("Bin (%1)…").arg(catalog.trashCount) : qsTr("Bin…")
                        onClicked: trashDlg.open()
                        ToolTip.visible: hovered; ToolTip.delay: 500
                        ToolTip.text: qsTr("Files taken out when consolidating: they can be put back for %n day(s)", "", catalog.trashDays)
                    }
                }
                Btn {
                    Layout.fillWidth: true; implicitHeight: 28; text: qsTr("Check the catalogue…")
                    enabled: !catalog.loading
                    onClicked: { catalog.checkIntegrity(); integrityDlg.open() }
                    ToolTip.visible: hovered; ToolTip.delay: 500
                    ToolTip.text: qsTr("Is every file of the catalogue in its folder? Useful after copying the catalogue from another computer")
                }
                // ---- Raccolte (ARC-61) ----
                RowLayout {
                    Layout.fillWidth: true; Layout.topMargin: 4
                    Text { Layout.fillWidth: true; text: qsTr("COLLECTIONS"); color: Theme.textDim; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8 }
                    ToolButton {
                        text: "+"; implicitHeight: 24; implicitWidth: 28
                        Accessible.name: qsTr("New collection")
                        onClicked: collName.openFor(-1)
                        ToolTip.visible: hovered; ToolTip.text: qsTr("New collection: your own selection of sounds from any library, with no limit")
                    }
                }
                Text {
                    visible: catalog.collections.length === 0
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                    text: qsTr("A collection gathers sounds from different libraries, in your order. Then you can put it into a library for the instrument.")
                }
                ListView {
                    id: collList
                    Layout.fillWidth: true; Layout.preferredHeight: Math.min(contentHeight, 200)
                    clip: true; spacing: 2
                    model: catalog.collections
                    delegate: Rectangle {
                        id: cd
                        required property var modelData
                        required property int index
                        readonly property bool dropHere: page.dragging && page.dropColl === index
                        width: collList.width; height: 40; radius: 6
                        color: dropHere ? Theme.okBg : catalog.collectionFilter === index ? Theme.selected : (cma.containsMouse ? Theme.surface2 : "transparent")
                        border.color: dropHere ? Theme.accent : "transparent"
                        MouseArea { id: cma; anchors.fill: parent; hoverEnabled: true
                                    onClicked: { catalog.packageFilter = 0; catalog.collectionFilter = cd.index }
                                    onDoubleClicked: collName.openFor(cd.index) }
                        Column {
                            anchors.verticalCenter: parent.verticalCenter; x: 8; width: parent.width - 64
                            Text { width: parent.width; text: "◆ " + cd.modelData.name; color: Theme.text; elide: Text.ElideRight }
                            Text {
                                text: qsTr("%n sound(s)", "", cd.modelData.count) + (cd.modelData.missing ? " · " + qsTr("%n no longer in the catalogue", "", cd.modelData.missing) : "")
                                color: cd.modelData.missing ? Theme.warn : Theme.textDim; font.pixelSize: 12
                            }
                        }
                        Row {
                            anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                            visible: cma.containsMouse || renB.hovered || delB.hovered
                            ToolButton { id: renB; icon.source: "qrc:/qt/qml/S90ES/resources/icons/" + (Theme.darkIcons ? "scuro/" : "") + "matita.svg"; icon.color: "transparent"; Accessible.name: qsTr("Rename"); onClicked: collName.openFor(cd.index); ToolTip.visible: hovered; ToolTip.text: qsTr("Rename") }
                            ToolButton { id: delB; text: "✕"; Accessible.name: qsTr("Delete"); onClicked: { collDelete.index = cd.index; collDelete.name = cd.modelData.name; collDelete.open() }
                                         ToolTip.visible: hovered; ToolTip.text: qsTr("Delete the collection (the sounds stay in the catalogue)") }
                        }
                    }
                }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                    text: qsTr("Archive: %1").arg(catalog.archivePath)
                }
            }
        }

        // ---- Suoni ----
        Rectangle {
            Layout.fillWidth: true; Layout.fillHeight: true
            radius: 8; color: Theme.surface; border.color: Theme.border
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 10; spacing: 8
                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    Field {
                        id: searchField
                        Layout.fillWidth: true
                        placeholderText: qsTr("Search name, comment, library, category…")
                        onTextChanged: if (text !== catalog.search) searchDelay.restart()
                        Timer { id: searchDelay; interval: 250; onTriggered: catalog.search = searchField.text }
                        // Azzerata dal pannello dei filtri: il campo segue
                        Connections { target: catalog; function onFilterChanged() { if (searchField.text !== catalog.search) { searchDelay.stop(); searchField.text = catalog.search } } }
                    }
                    Btn {
                        text: catalog.hiddenCategoryCount === 0 ? qsTr("Categories: all") : qsTr("Categories: %1 of %2").arg(catalog.categories.length - catalog.hiddenCategoryCount).arg(catalog.categories.length)
                        onClicked: categoryFilter.open()
                        ToolTip.visible: hovered; ToolTip.text: qsTr("Choose which categories to see")
                    }
                    Check {
                        text: qsTr("One row per sound")
                        checked: catalog.groupCopies; onToggled: catalog.groupCopies = checked
                        ToolTip.visible: hovered; ToolTip.text: qsTr("Copies of the same sound (same parameters, any name) appear as one row")
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: catalog.loading ? qsTr("Reading…")
                              : catalog.groupCopies && catalog.shownNames !== catalog.shownSounds
                              ? qsTr("%1 names, %2 sounds").arg(catalog.shownNames).arg(catalog.shownSounds)
                              : qsTr("%1 sounds").arg(catalog.shownSounds)
                        color: Theme.textDim; font.pixelSize: 12
                    }
                    Text {
                        visible: catalog.activeFilters > 0
                        text: "· " + qsTr("active filters: %1").arg(catalog.activeFilters); color: Theme.warn; font.pixelSize: 12
                    }
                    Text {
                        visible: catalog.activeFilters > 0
                        text: qsTr("Clear all"); color: Theme.accent; font.pixelSize: 12; font.underline: clr.containsMouse
                        MouseArea { id: clr; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: catalog.resetFilters() }
                    }
                    Item { Layout.fillWidth: true }
                    // Un solo comando che si alterna: Espandi versioni / Comprimi versioni
                    Button {
                        id: verToggle
                        visible: catalog.groupCopies && catalog.collectionFilter < 0
                        implicitHeight: 26; leftPadding: 10; rightPadding: 10
                        text: catalog.versionsExpanded ? "▾ " + qsTr("Collapse versions") : "▸ " + qsTr("Expand versions")
                        onClicked: catalog.expandAll(!catalog.versionsExpanded)
                        contentItem: Text { text: verToggle.text; color: Theme.accent; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        background: Rectangle { radius: 6; color: verToggle.down ? Theme.borderStrong : verToggle.hovered ? Theme.surface2 : "transparent"; border.color: Theme.borderStrong }
                    }
                }
                // Anteprima alla scelta di un suono (18/12/2026): pulsanti, comodi anche col dito. Passa al
                // modo Voice, manda il suono e, se è una frase, la suona; cambiando tipo riparte subito.
                RowLayout {
                    id: previewRow
                    Layout.fillWidth: true; spacing: 4
                    enabled: midi.online
                    Text { text: qsTr("Preview"); color: Theme.textDim; font.pixelSize: 12; Layout.rightMargin: 4 }
                    Repeater {
                        model: [
                            { value: "off", text: qsTr("Off"), tip: qsTr("Choosing a sound sends nothing to the instrument") },
                            { value: "send", text: qsTr("Send only"), tip: qsTr("The sound goes to the instrument and you play it") },
                            { value: "category", text: qsTr("Category"), tip: qsTr("A phrase suited to the sound's category") },
                            { value: "slow", text: qsTr("Slow"), tip: qsTr("A few legato notes, the last one held") },
                            { value: "fast", text: qsTr("Fast"), tip: qsTr("One octave up and down in sixteenths") },
                            { value: "chords", text: qsTr("Chords"), tip: qsTr("C, A minor, F, G and C again") }
                        ]
                        delegate: AbstractButton {
                            id: pb
                            required property var modelData
                            readonly property bool on: catalog.previewStyle === modelData.value
                            implicitHeight: 30; implicitWidth: Math.max(58, ptx.implicitWidth + 18)
                            text: modelData.text
                            onClicked: { catalog.previewStyle = modelData.value; catalog.previewAgain(page.current) }
                            ToolTip.visible: hovered; ToolTip.delay: 500; ToolTip.text: modelData.tip
                            Accessible.role: Accessible.RadioButton; Accessible.checked: on; Accessible.name: qsTr("Preview") + ": " + text
                            contentItem: Text { id: ptx; text: pb.text; color: pb.on ? Theme.accentText : Theme.textSoft; font.pixelSize: 12; font.bold: pb.on; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: pb.enabled ? 1 : 0.45 }
                            background: Rectangle { radius: 5; color: pb.on ? Theme.accent : (pb.down ? Theme.borderStrong : pb.hovered ? Theme.surface2 : "transparent"); border.color: pb.visualFocus ? Theme.text : pb.on ? Theme.accent : Theme.borderStrong }
                        }
                    }
                    AbstractButton {
                        id: replay
                        Layout.leftMargin: 8
                        implicitHeight: 30; implicitWidth: rtx.implicitWidth + 22
                        enabled: page.current >= 0
                        text: "▶ " + qsTr("Play again")
                        onClicked: page.listen()
                        ToolTip.visible: hovered; ToolTip.delay: 500
                        ToolTip.text: midi.online ? qsTr("Plays the phrase again without sending the sound again (space bar)") : midi.offlineReason
                        Accessible.role: Accessible.Button; Accessible.name: text
                        contentItem: Text { id: rtx; text: replay.text; color: Theme.accent; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: replay.enabled ? 1 : 0.45 }
                        background: Rectangle { radius: 5; color: replay.down ? Theme.borderStrong : replay.hovered ? Theme.surface2 : "transparent"; border.color: replay.visualFocus ? Theme.text : Theme.borderStrong }
                    }
                    Item { Layout.fillWidth: true }
                }
                // Prova suoni sul brano (18/12/2026): si avvia dal pulsante «Prova» di un canale nel player.
                // Il suono scelto va alla parte del Multi di quel canale, anche mentre il brano suona,
                // senza scrivere in memoria; lo strumento passa a MULTI se serve.
                Rectangle {
                    id: partBanner
                    visible: catalog.partTarget > 0
                    Layout.fillWidth: true
                    radius: 8; color: Theme.surface2; border.color: Theme.accent
                    implicitHeight: bannerCol.implicitHeight + 16
                    component PartBtn: AbstractButton {
                        id: qb
                        property bool accent: false
                        implicitHeight: 30; implicitWidth: Math.max(34, qtx.implicitWidth + 18)
                        ToolTip.visible: hovered && ToolTip.text !== ""; ToolTip.delay: 500
                        Accessible.role: Accessible.Button; Accessible.name: text
                        contentItem: Text { id: qtx; text: qb.text; color: qb.accent ? Theme.accentText : Theme.text; font.pixelSize: 12; font.bold: qb.accent; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: qb.enabled ? 1 : 0.45 }
                        background: Rectangle { radius: 5; color: qb.accent && qb.enabled ? Theme.accent : (qb.down ? Theme.borderStrong : qb.hovered ? Theme.surface : "transparent"); border.color: qb.visualFocus ? Theme.text : qb.accent ? Theme.accent : Theme.borderStrong }
                    }
                    ColumnLayout {
                        id: bannerCol
                        x: 10; y: 8; width: parent.width - 20; spacing: 6
                        RowLayout {
                            Layout.fillWidth: true; spacing: 4
                            Text {
                                Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.text; font.bold: true
                                text: player.loaded ? qsTr("Trying sounds on channel %1 of “%2”").arg(catalog.partTarget).arg(player.fileName)
                                                    : qsTr("Trying sounds on part %1 of the Multi").arg(catalog.partTarget)
                            }
                            PartBtn { text: "‹"; enabled: catalog.partTarget > 1; onClicked: catalog.partTarget = catalog.partTarget - 1; Accessible.name: qsTr("Previous channel") }
                            PartBtn { text: "›"; enabled: catalog.partTarget < 16; onClicked: catalog.partTarget = catalog.partTarget + 1; Accessible.name: qsTr("Next channel") }
                            PartBtn { visible: player.loaded; text: qsTr("Back to the player"); onClicked: win.showPlayer() }
                            PartBtn { text: qsTr("Done"); onClicked: catalog.partTarget = 0
                                      ToolTip.text: qsTr("The catalogue goes back to the usual preview; what you tried stays on the part until you go back to the sound before or change Multi") }
                        }
                        Text {
                            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12
                            text: catalog.partTried !== "" ? qsTr("Now on the part: “%1”. Choose another sound, keep this one or go back to the sound before.").arg(catalog.partTried)
                                                           : qsTr("Choose a sound in the list: it plays on this channel of the song, without storing anything. The instrument switches to MULTI if needed. Normal voices only.")
                        }
                        RowLayout {
                            visible: catalog.partTried !== ""
                            spacing: 6
                            PartBtn {
                                text: qsTr("Keep this sound…"); accent: true
                                enabled: page.current >= 0 && player.state !== "playing"
                                onClicked: { storeDialog.keepPart = catalog.partTarget; storeDialog.openFor(page.current, page.info.name) }
                                ToolTip.text: player.state === "playing" ? qsTr("Stop the song to write the sound to the instrument's memory")
                                                                         : qsTr("Writes the sound to a USER position and the part uses it")
                            }
                            PartBtn {
                                enabled: catalog.partCanRevert
                                text: qsTr("Back to the sound before")
                                onClicked: catalog.revertPart()
                                ToolTip.text: qsTr("Sends the Multi back as it was before the tries")
                            }
                        }
                    }
                }
                Binding { target: catalog; property: "quietPhrases"; value: player.state === "playing" }
                // Azioni sui suoni scelti (ARC-60)
                RowLayout {
                    Layout.fillWidth: true; spacing: 6
                    readonly property int n: page.rows().length
                    Text {
                        text: catalog.collectionFilter >= 0 && catalog.collections[catalog.collectionFilter]
                              ? "◆ " + catalog.collections[catalog.collectionFilter].name + " · " + qsTr("%n chosen", "", parent.n)
                              : qsTr("%n chosen", "", parent.n)
                        color: Theme.textSoft; font.pixelSize: 12; Layout.rightMargin: 4
                    }
                    Btn {
                        text: qsTr("Add to a library…"); implicitHeight: 28; enabled: parent.n > 0
                        onClicked: addDialog.openFor(page.rows())
                        ToolTip.visible: hovered; ToolTip.text: qsTr("Puts the chosen sounds into a library open in the Librarian (or a new one)")
                    }
                    Btn {
                        id: toColl
                        text: qsTr("Put in a collection ▾"); implicitHeight: 28; enabled: parent.n > 0
                        onClicked: collMenu.popup(toColl, 0, toColl.height)
                        Menu {
                            id: collMenu
                            Repeater {
                                model: catalog.collections
                                delegate: MenuItem {
                                    required property var modelData
                                    required property int index
                                    text: modelData.name
                                    onTriggered: catalog.addToCollection(index, page.rows())
                                }
                            }
                            MenuSeparator { visible: catalog.collections.length > 0 }
                            MenuItem { text: qsTr("New collection…"); onTriggered: collName.openFor(-1, page.rows()) }
                        }
                    }
                    Btn {
                        visible: catalog.collectionFilter >= 0; implicitHeight: 28; enabled: parent.n > 0
                        text: qsTr("Take out of the collection")
                        onClicked: catalog.removeFromCollection(page.rows())
                    }
                    Btn {
                        visible: catalog.collectionFilter >= 0 && catalog.sortKey === ""; implicitHeight: 28; implicitWidth: 34; enabled: parent.n > 0
                        text: "▲"; Accessible.name: qsTr("Move up"); onClicked: { var r = page.rows(); catalog.moveInCollection(r, -1) }
                        ToolTip.visible: hovered; ToolTip.text: qsTr("Move up: the order of the collection is the order in the banks")
                    }
                    Btn {
                        visible: catalog.collectionFilter >= 0 && catalog.sortKey === ""; implicitHeight: 28; implicitWidth: 34; enabled: parent.n > 0
                        text: "▼"; Accessible.name: qsTr("Move down"); onClicked: { var r = page.rows(); catalog.moveInCollection(r, 1) }
                    }
                    Text {
                        Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredWidth: 0; horizontalAlignment: Text.AlignRight
                        text: qsTr("Ctrl+click, Shift+click or Ctrl+A to choose more; drag them onto a collection")
                        color: Theme.textDim; font.pixelSize: 12; elide: Text.ElideRight
                    }
                }
                // intestazione delle colonne
                RowLayout {
                    Layout.fillWidth: true; spacing: 0
                    // Un clic ordina per la colonna, il secondo inverte, il terzo torna all'ordine predefinito
                    Repeater {
                        model: [["★", 28, "favorite"], [qsTr("Name"), -1, "name"], [qsTr("Category"), 200, "category"], [qsTr("Library"), 180, "library"],
                                [qsTr("Position"), 70, "where"], [qsTr("Copies"), 56, "copies"], [qsTr("Origin"), 80, "origin"]]
                        delegate: Rectangle {
                            id: hdr
                            required property var modelData
                            readonly property bool sorted: catalog.sortKey === modelData[2]
                            Layout.preferredWidth: modelData[1] > 0 ? modelData[1] : -1
                            Layout.fillWidth: modelData[1] < 0
                            implicitHeight: 24; radius: 4
                            color: hma.containsMouse ? Theme.surface2 : "transparent"
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: hdr.modelData[0] + (hdr.sorted ? (catalog.sortDescending ? "  ▼" : "  ▲") : "")
                                color: hdr.sorted ? Theme.accent : Theme.textDim; font.pixelSize: 12; font.bold: true; leftPadding: 6
                            }
                            MouseArea { id: hma; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: catalog.sortBy(hdr.modelData[2]) }
                            Accessible.role: Accessible.ColumnHeader; Accessible.name: hdr.modelData[0]
                        }
                    }
                }
                Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                ListView {
                    id: list
                    Layout.fillWidth: true; Layout.fillHeight: true
                    clip: true
                    model: catalog.sounds
                    currentIndex: -1
                    focus: true
                    keyNavigationEnabled: true
                    highlightMoveDuration: 0
                    ScrollBar.vertical: ScrollBar { }
                    onCurrentIndexChanged: if (currentIndex !== page.current && currentIndex >= 0) page.pick(currentIndex)
                    Keys.onSpacePressed: page.listen()  // riascolta
                    Keys.onRightPressed: if (currentItem && currentItem.head && !currentItem.expanded) catalog.toggleVersions(currentIndex)
                    Keys.onLeftPressed: if (currentItem && currentItem.head && currentItem.expanded) catalog.toggleVersions(currentIndex)
                    Keys.onPressed: function(e) { if (e.matches(StandardKey.SelectAll)) { page.selectAll(); e.accepted = true } }
                    onCurrentItemChanged: if (currentIndex >= 0 && page.selected.length <= 1 && page.selected[0] !== currentIndex) { page.selected = [currentIndex]; page.anchor = currentIndex }
                    delegate: Rectangle {
                        id: row
                        required property int index
                        required property string name
                        required property string category
                        required property string categoryLong
                        required property string packageName
                        required property string where
                        required property int copies
                        required property bool favorite
                        required property bool isNative
                        required property bool converted
                        required property int depth
                        required property int versions
                        required property bool expanded
                        required property string diff
                        required property int totalCopies
                        readonly property bool head: depth === 0 && versions > 1
                        width: list.width; height: 28
                        color: index === page.current || page.selected.indexOf(index) >= 0 ? Theme.selected : depth === 1 ? Theme.stripe : (index % 2 ? Theme.stripe : "transparent")
                        // indicatore di inserimento nella raccolta (riordino con il trascinamento)
                        Rectangle { z: 5; width: parent.width; height: 2; y: -1; color: Theme.accent
                                    visible: page.dragging && page.dropColl < 0 && page.dropRow === row.index }
                        MouseArea {
                            anchors.fill: parent
                            property point start
                            property bool armed: false
                            // Si trascina una riga già scelta, o qualunque riga dopo una pressione prolungata
                            preventStealing: armed
                            onPressed: function(m) { start = Qt.point(m.x, m.y); armed = page.selected.indexOf(row.index) >= 0 && !(m.modifiers & (Qt.ShiftModifier | Qt.ControlModifier)) }
                            onPressAndHold: function(m) { if (!page.dragging) { armed = true; start = Qt.point(m.x - 20, m.y) } }
                            onPositionChanged: function(m) {
                                if (!pressed || !armed) return
                                if (!page.dragging) {
                                    if (Math.abs(m.x - start.x) + Math.abs(m.y - start.y) < 10) return
                                    if (page.selected.indexOf(row.index) < 0) page.choose(row.index, 0)
                                    page.dragRows = page.selected.slice()
                                    page.dragging = true
                                }
                                page.dragUpdate(this, m.x, m.y)
                            }
                            onReleased: { armed = false; page.dragEnd() }
                            onCanceled: { armed = false; page.dragging = false }
                            onClicked: function(m) { if (page.dragging) return; list.forceActiveFocus(); page.choose(row.index, m.modifiers) }
                        }
                        RowLayout {
                            anchors.fill: parent; spacing: 0
                            Text {
                                Layout.preferredWidth: 28; leftPadding: 6
                                text: row.favorite ? "★" : "☆"; color: row.favorite ? Theme.warn : Theme.textDim
                                MouseArea { anchors.fill: parent; onClicked: { catalog.setFavorite(row.index, !row.favorite); if (row.index === page.current) page.refreshInfo() } }
                            }
                            // Nome: con più versioni una freccia apre l'elenco; le versioni dicono in cosa differiscono
                            Item {
                                Layout.fillWidth: true; Layout.fillHeight: true
                                Text {
                                    id: arrow
                                    x: row.depth === 1 ? 18 : 2; anchors.verticalCenter: parent.verticalCenter
                                    width: 16; text: row.head ? (row.expanded ? "▾" : "▸") : (row.depth === 1 ? "└" : "")
                                    color: row.head ? Theme.accent : Theme.textDim; font.pixelSize: 13
                                    MouseArea { anchors.fill: parent; anchors.margins: -6; enabled: row.head; cursorShape: Qt.PointingHandCursor; onClicked: catalog.toggleVersions(row.index) }
                                }
                                Text {
                                    id: nm
                                    anchors.left: arrow.right; anchors.leftMargin: 2; anchors.verticalCenter: parent.verticalCenter
                                    width: Math.min(implicitWidth, parent.width - x - 20)
                                    text: row.name; color: row.depth === 1 ? Theme.textSoft : Theme.text; elide: Text.ElideRight; font.family: Theme.mono
                                }
                                Rectangle {
                                    visible: row.head
                                    anchors.left: nm.right; anchors.leftMargin: 8; anchors.verticalCenter: parent.verticalCenter
                                    width: vt.implicitWidth + 12; height: 18; radius: 9; color: Theme.warnBg; border.color: Theme.warn
                                    Text { id: vt; anchors.centerIn: parent; text: qsTr("%1 versions").arg(row.versions); color: Theme.warn; font.pixelSize: 12 }
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: catalog.toggleVersions(row.index) }
                                    ToolTip.visible: vma.containsMouse; ToolTip.text: qsTr("Sounds with this name but different parameters. This row stands for the whole group; open it to see each version: the first is the reference version (native, with most copies), the others say how they differ from it.")
                                    MouseArea { id: vma; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
                                }
                                Text {
                                    visible: row.depth === 1
                                    anchors.left: nm.right; anchors.leftMargin: 10; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                                    text: row.diff; elide: Text.ElideRight; font.pixelSize: 12; font.italic: true
                                    color: row.diff === qsTr("reference version") ? Theme.ok : Theme.warn
                                    MouseArea { id: dma2; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.NoButton }
                                    ToolTip.visible: dma2.containsMouse; ToolTip.delay: 400; ToolTip.text: row.diff
                                }
                            }
                            // Sigla e nome esteso della categoria, poi la sottocategoria (bug 10): «Ba Bass · E.BASS»
                            Text {
                                Layout.preferredWidth: 200; leftPadding: 6; elide: Text.ElideRight; textFormat: Text.StyledText
                                readonly property string code: row.category.split(":")[0]
                                readonly property string sub: row.category.indexOf(":") >= 0 ? row.category.split(":")[1] : ""
                                text: (code === "--" ? "" : "<b>" + code + "</b> ") + row.categoryLong + (sub ? " · " + sub : "")
                                color: Theme.textSoft
                            }
                            Text { Layout.preferredWidth: 180; leftPadding: 6; text: row.packageName; color: Theme.textSoft; elide: Text.ElideRight }
                            Text { Layout.preferredWidth: 70; leftPadding: 6; text: row.where; color: Theme.textDim; font.family: Theme.mono }
                            Text {
                                Layout.preferredWidth: 56; leftPadding: 6
                                text: (row.head ? row.totalCopies : row.copies) > 1 ? "×" + (row.head ? row.totalCopies : row.copies) : ""
                                color: cpm.containsMouse ? Theme.accent : Theme.textDim; font.underline: cpm.containsMouse
                                MouseArea {
                                    id: cpm; anchors.fill: parent; hoverEnabled: true; enabled: parent.text !== ""
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: { page.pick(row.index); occurrences.open() }
                                }
                                ToolTip.visible: cpm.containsMouse; ToolTip.delay: 400
                                ToolTip.text: row.head ? qsTr("Copies of all the versions: click to see where they are") : qsTr("Identical copies: click to see where they are")
                            }
                            Text {
                                Layout.preferredWidth: 80; leftPadding: 6
                                text: row.converted ? qsTr("adapted") : (row.isNative ? "S90 ES" : qsTr("adapted"))
                                color: row.isNative && !row.converted ? Theme.ok : Theme.warn; font.pixelSize: 12
                            }
                        }
                    }
                    Text {
                        anchors.centerIn: parent
                        visible: list.count === 0
                        width: parent.width * 0.7; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                        color: Theme.textDim
                        text: catalog.loading ? qsTr("Reading the sound catalogue…")
                              : catalog.busy ? catalog.progressText
                              : catalog.totalSounds === 0 ? qsTr("The catalogue is empty. Use “Import a folder…” and choose the folder with your libraries: the application finds the sounds for the S90 ES, groups them by library and shows you a proposal before copying anything.")
                              : qsTr("No sound matches the filters.")
                    }
                }
            }
        }

        // ---- Scheda del suono e, in basso, filtri di visualizzazione ----
        ColumnLayout {
        Layout.preferredWidth: 330; Layout.maximumWidth: 330; Layout.fillWidth: false; Layout.fillHeight: true
        spacing: 12
        Rectangle {
            Layout.fillWidth: true; Layout.fillHeight: true
            radius: 8; color: Theme.surface; border.color: Theme.border
            ScrollView {
                anchors.fill: parent; anchors.margins: 12
                contentWidth: availableWidth
                ColumnLayout {
                    width: parent.width
                    spacing: 8
                    visible: page.current >= 0 && page.info.name !== undefined
                    Text { Layout.fillWidth: true; text: page.info.name || ""; color: Theme.text; font.pixelSize: 20; font.bold: true; font.family: Theme.mono; elide: Text.ElideRight }
                    Text { text: page.info.category || ""; color: Theme.textSoft }
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                        text: (page.info.package || "") + " · " + (page.info.where || "") + "\n" + (page.info.file || "")
                              + (page.info.converted ? "\n" + qsTr("Adapted from %1 for the S90 ES").arg(page.info.model) : "")
                    }
                    RowLayout {
                        spacing: 8
                        Btn {
                            text: qsTr("Listen"); enabled: midi.online
                            onClicked: page.listen()
                            ToolTip.visible: hovered; ToolTip.text: midi.online ? qsTr("Puts the sound in the edit buffer (nothing is stored) and plays a short phrase suited to its category") : midi.offlineReason
                        }
                        Btn {
                            text: qsTr("Write to the instrument…"); enabled: midi.online
                            onClicked: storeDialog.openFor(page.current, page.info.name)
                            ToolTip.visible: hovered; ToolTip.text: midi.online ? qsTr("Stores the sound in a USER position, after confirmation") : midi.offlineReason
                        }
                    }
                    Btn {
                        text: qsTr("Edit")
                        readonly property var target: page.current < 0 ? null : voiceEditor.catalogHasMine(page.current) ? voiceEditor : drumEditor.catalogHasMine(page.current) ? drumEditor : null
                        enabled: target !== null
                        onClicked: target.editCatalogSound(page.current)
                        ToolTip.visible: hovered; ToolTip.text: target === drumEditor ? qsTr("Opens a copy in the Drum Kit Editor: the catalogue does not change") : qsTr("Opens a copy in the Voice Editor: the catalogue does not change")
                    }
                    RowLayout {
                        spacing: 8
                        Btn {
                            text: qsTr("Add to the library")
                            enabled: page.current >= 0
                            onClicked: slotPicker.openFor(qsTr("Add “%1” to the library").arg(page.info.name || ""), librarian.catalogKind(page.current))
                            ToolTip.visible: hovered; ToolTip.text: qsTr("Choose the position in the library open in the Librarian (the first free one is proposed)")
                        }
                    }
                    RowLayout {
                        spacing: 2
                        Text { text: qsTr("Rating"); color: Theme.textDim; rightPadding: 6 }
                        Repeater {
                            model: 5
                            delegate: Text {
                                required property int index
                                text: index < (page.info.rating || 0) ? "★" : "☆"
                                color: index < (page.info.rating || 0) ? Theme.warn : Theme.textDim; font.pixelSize: 18
                                MouseArea { anchors.fill: parent; onClicked: { catalog.setRating(page.current, page.info.rating === index + 1 ? 0 : index + 1); page.refreshInfo() } }
                            }
                        }
                        Item { width: 12 }
                        Check { text: qsTr("Favourite"); checked: !!page.info.favorite; onToggled: { catalog.setFavorite(page.current, checked); page.refreshInfo() } }
                    }
                    Text { text: qsTr("Comment"); color: Theme.textDim; font.pixelSize: 12 }
                    TextArea {
                        id: comment
                        Layout.fillWidth: true; Layout.preferredHeight: 70
                        text: page.info.comment || ""
                        wrapMode: TextEdit.Wrap; color: Theme.text
                        background: Rectangle { radius: 6; color: Theme.surface2; border.color: comment.activeFocus ? Theme.accent : Theme.borderStrong }
                        onEditingFinished: catalog.setComment(page.current, text)
                    }
                    // Copie e versioni (bug 11): copia = lo stesso identico suono in un altro posto;
                    // versione = stesso nome, parametri diversi
                    Text {
                        text: page.info.copyCount > 1 ? qsTr("Identical copies: %1").arg(page.info.copyCount) : qsTr("Only copy of this sound")
                        color: Theme.textSoft; font.pixelSize: 12; font.bold: true; topPadding: 4
                    }
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                        visible: page.info.copyCount > 1
                        text: qsTr("The same sound, with the same parameters, in other libraries or positions.")
                    }
                    Repeater {
                        model: page.info.copies || []
                        delegate: Text {
                            required property var modelData
                            Layout.fillWidth: true; elide: Text.ElideMiddle; font.pixelSize: 12
                            color: modelData.native && !modelData.converted ? Theme.textSoft : Theme.textDim
                            text: "• " + modelData.name + " — " + modelData.package + " · " + modelData.where
                        }
                    }
                    Text {
                        visible: page.versions.length > 0
                        text: qsTr("Other versions with this name: %1").arg(page.versions.length)
                        color: Theme.warn; font.pixelSize: 12; font.bold: true; topPadding: 6
                    }
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                        visible: page.versions.length > 0
                        text: qsTr("Same name, different parameters. For each: how it differs from this sound.")
                    }
                    Repeater {
                        model: page.versions
                        delegate: Text {
                            required property var modelData
                            Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 12; color: Theme.textSoft
                            text: "• " + modelData.diff + " — " + modelData.package + " · " + modelData.where
                                  + (modelData.copies > 1 ? "  ×" + modelData.copies : "")
                        }
                    }
                    Text { text: qsTr("Library documents"); color: Theme.textDim; font.pixelSize: 12; topPadding: 4; visible: docs.count > 0 }
                    Repeater {
                        id: docs
                        model: page.info.packageId ? catalog.documents(page.info.packageId) : []
                        delegate: Text {
                            required property var modelData
                            Layout.fillWidth: true; elide: Text.ElideMiddle
                            text: "📄 " + modelData.name; color: Theme.accent; font.underline: dma.containsMouse
                            MouseArea { id: dma; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: Qt.openUrlExternally(catalog.fileUrl(modelData.archived)) }
                        }
                    }
                }
            }
            Text {
                anchors.centerIn: parent; visible: page.current < 0
                text: qsTr("Choose a sound"); color: Theme.textDim
            }
        }
        FilterPanel { Layout.fillWidth: true }
        }
    }

    CategoryFilter { id: categoryFilter }
    AddToLibraryDialog { id: addDialog }

    // Nome di una raccolta: nuova (index -1, con i suoni da mettere subito) o da rinominare
    Dialog {
        id: collName
        property int index: -1
        property var pending: []
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        title: index < 0 ? qsTr("New collection") : qsTr("Rename the collection")
        standardButtons: Dialog.Cancel | Dialog.Ok
        function openFor(i, rows) {
            index = i; pending = rows || []
            nameField.text = i >= 0 && catalog.collections[i] ? catalog.collections[i].name : ""
            open(); nameField.forceActiveFocus(); nameField.selectAll()
        }
        // La casella riempie la finestra: con una larghezza sua usciva dal bordo (27/12/2026)
        width: Math.min(440, page.width - 40)
        contentItem: Field { id: nameField; placeholderText: qsTr("Name, for example “Live 2027” or “Pads”"); onAccepted: collName.accept() }
        onAccepted: {
            if (index >= 0) { catalog.renameCollection(index, nameField.text); return }
            var c = catalog.newCollection(nameField.text)
            if (pending.length) catalog.addToCollection(c, pending)
            catalog.packageFilter = 0
            catalog.collectionFilter = c
        }
    }
    Dialog {
        id: collDelete
        property int index: -1
        property string name: ""
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        title: qsTr("Delete “%1”?").arg(name)
        standardButtons: Dialog.Cancel | Dialog.Ok
        Label { width: 380; wrapMode: Text.WordWrap; text: qsTr("Only the collection is deleted: its sounds stay in the catalogue and in the libraries where you put them.") }
        onAccepted: catalog.deleteCollection(index)
    }

    // ---- Trascinamento: sulle raccolte (aggiunge) o dentro la raccolta mostrata (riordina) ----
    property bool dragging: false
    property var dragRows: []
    property int dropColl: -1
    property int dropRow: -1
    function dragUpdate(item, mx, my) {
        var p = item.mapToItem(page, mx, my)
        ghost.x = p.x + 14; ghost.y = p.y + 6
        dropColl = -1; dropRow = -1
        var c = page.mapToItem(collList, p.x, p.y)
        if (c.x >= 0 && c.x <= collList.width && c.y >= 0 && c.y <= collList.height) {
            dropColl = collList.indexAt(c.x, c.y + collList.contentY)
            return
        }
        if (catalog.collectionFilter < 0 || catalog.sortKey !== "") return
        var l = page.mapToItem(list, p.x, p.y)
        if (l.x < 0 || l.x > list.width || l.y < 0 || l.y > list.height) return
        var r = list.indexAt(l.x, l.y + list.contentY)
        if (r < 0) r = list.count
        else { var it = list.itemAtIndex(r); if (it && (l.y + list.contentY - it.y) > it.height / 2) r++ }
        dropRow = r
        if (l.y < 24) list.contentY = Math.max(0, list.contentY - 14)
        else if (l.y > list.height - 24) list.contentY = Math.min(Math.max(0, list.contentHeight - list.height), list.contentY + 14)
    }
    function dragEnd() {
        if (!dragging) return
        dragging = false
        if (dropColl >= 0) catalog.addToCollection(dropColl, dragRows)
        else if (dropRow >= 0) {
            // Riordino: tante mosse di una posizione quante servono per arrivare davanti a dropRow
            var first = Math.min.apply(null, dragRows), last = Math.max.apply(null, dragRows)
            var steps = dropRow <= first ? dropRow - first : (dropRow > last + 1 ? dropRow - last - 1 : 0)
            var cur = dragRows.slice()
            for (var k = 0; k < Math.abs(steps); k++) {
                catalog.moveInCollection(cur, steps < 0 ? -1 : 1)
                cur = cur.map(function(x) { return x + (steps < 0 ? -1 : 1) })
            }
            selected = cur
        }
        dropColl = -1; dropRow = -1
    }
    Rectangle {
        id: ghost; z: 100; visible: page.dragging
        width: ghostText.implicitWidth + 20; height: 26; radius: 6
        color: Theme.surface2; border.color: Theme.accent; opacity: 0.92
        Text {
            id: ghostText; anchors.centerIn: parent; color: Theme.text; font.pixelSize: 12
            text: page.dropColl >= 0 && catalog.collections[page.dropColl]
                  ? qsTr("Put %n sound(s) in “%1”", "", page.dragRows.length).arg(catalog.collections[page.dropColl].name)
                  : catalog.collectionFilter >= 0 && catalog.sortKey === "" ? qsTr("Move %n sound(s)", "", page.dragRows.length)
                  : qsTr("Drop %n sound(s) on a collection", "", page.dragRows.length)
        }
    }
    SlotPicker {
        id: slotPicker
        onAccepted: function(code, index) { librarian.addCatalogSoundAt(page.current, code, index) }
    }

    ConsolidateDialog { id: consolidateDlg }
    // Agganci di prova (Main.qml, "consolidate", "trash", "consolidate-apply")
    function testDialog(which) {
        if (which === "trash") { trashDlg.open(); return }
        if (which === "integrity") { integrityDlg.open(); return }
        consolidateDlg.openFor("", "")
        if (which === "consolidate-apply") { consolidateDlg.apply(); console.log("CONSOLIDATE", JSON.stringify(consolidateDlg.result)) }
    }
    TrashDialog { id: trashDlg }
    IntegrityDialog { id: integrityDlg }

    // Dove si trova il suono: copie identiche e altre versioni con lo stesso nome (bug 11)
    Popup {
        id: occurrences
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent ? parent.width - 40 : 680, 680)
        height: Math.min(parent ? parent.height - 60 : 560, occCol.implicitHeight + 40)
        modal: true; padding: 18
        Overlay.modal: Rectangle { color: Theme.scrim }
        background: DialogFrame {}
        ScrollView {
            anchors.fill: parent; contentWidth: availableWidth; clip: true
            ColumnLayout {
                id: occCol
                width: parent.width; spacing: 4
                RowLayout {
                    Text { Layout.fillWidth: true; text: qsTr("Where “%1” is").arg(page.info.name || ""); color: Theme.text; font.pixelSize: 17; font.bold: true; elide: Text.ElideRight }
                    Btn { text: qsTr("Close"); onClicked: occurrences.close() }
                }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                    text: qsTr("A copy is the same sound with the same parameters in another library or position. A version has the same name but different parameters.")
                }
                RowLayout {
                    Layout.fillWidth: true; Layout.topMargin: 8
                    readonly property int groups: occurrences.visible ? catalog.redundantGroups(page.info.key || "").length : 0
                    Text { Layout.fillWidth: true; text: qsTr("Identical copies: %1").arg(page.info.copyCount || 0); color: Theme.textSoft; font.bold: true }
                    Btn {
                        visible: parent.groups > 0; implicitHeight: 28
                        text: qsTr("Consolidate…")
                        onClicked: { occurrences.close(); consolidateDlg.openFor(page.info.key, page.info.name) }
                        ToolTip.visible: hovered; ToolTip.delay: 400
                        ToolTip.text: qsTr("Some copies come from files imported more than once, identical byte for byte")
                    }
                }
                Repeater {
                    model: page.info.copies || []
                    delegate: Text {
                        required property var modelData
                        Layout.fillWidth: true; elide: Text.ElideMiddle; font.pixelSize: 12; color: Theme.textSoft
                        text: "• " + modelData.package + " · " + modelData.where + "   " + modelData.file
                    }
                }
                Text { visible: page.versions.length > 0; text: qsTr("Other versions with this name: %1").arg(page.versions.length); color: Theme.warn; font.bold: true; topPadding: 8 }
                Repeater {
                    model: page.versions
                    delegate: Text {
                        required property var modelData
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 12; color: Theme.textSoft
                        text: "• <i>" + modelData.diff + "</i> — " + modelData.package + " · " + modelData.where + (modelData.copies > 1 ? "  ×" + modelData.copies : "")
                        textFormat: Text.StyledText
                    }
                }
            }
        }
    }

    component ClearX: Text {
        property string kind: ""
        property bool active: false
        text: "✕"; color: xma.containsMouse ? Theme.text : Theme.textDim; font.pixelSize: 13
        opacity: active ? 1 : 0; Layout.preferredWidth: 18; horizontalAlignment: Text.AlignHCenter
        MouseArea { id: xma; anchors.fill: parent; anchors.margins: -6; enabled: parent.active; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: catalog.resetFilter(parent.kind) }
        ToolTip.visible: xma.containsMouse; ToolTip.text: qsTr("Clear this filter")
    }
    component Label2: Text { Layout.preferredWidth: 92; color: Theme.textSoft; font.pixelSize: 12; elide: Text.ElideRight }
    component Seg: AbstractButton {
        id: sg
        property bool on: false
        implicitHeight: 26; Layout.fillWidth: true; Layout.preferredWidth: 1
        contentItem: Text { text: sg.text; color: sg.on ? Theme.accentText : Theme.textSoft; font.pixelSize: 12; font.bold: sg.on; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { radius: 4; color: sg.on ? Theme.accent : (sg.hovered ? Theme.borderStrong : Theme.surface2); border.color: sg.on ? Theme.accent : Theme.borderStrong }
    }

    // Pannello dei filtri: ogni riga ha il suo azzeramento (✕), in alto quello di tutti
    component FilterPanel: Rectangle {
        id: fp
        implicitHeight: fcol.implicitHeight + 20
        radius: 8; color: Theme.surface; border.color: catalog.activeFilters > 0 ? Theme.warn : Theme.border
        ColumnLayout {
            id: fcol
            anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
            spacing: 6
            RowLayout {
                Text { text: qsTr("VIEW FILTERS"); color: Theme.textDim; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8; Layout.fillWidth: true }
                Btn { text: qsTr("Clear all"); implicitHeight: 26; enabled: catalog.activeFilters > 0; onClicked: catalog.resetFilters() }
            }
            RowLayout {
                spacing: 4
                Label2 { text: qsTr("Origin") }
                Seg { text: qsTr("All"); on: catalog.origin === 0; onClicked: catalog.origin = 0 }
                Seg { text: "S90 ES"; on: catalog.origin === 1; onClicked: catalog.origin = 1 }
                Seg { text: qsTr("Adapted"); on: catalog.origin === 2; onClicked: catalog.origin = 2 }
                ClearX { kind: "origin"; active: catalog.origin !== 0 }
            }
            RowLayout {
                spacing: 4
                Label2 { text: qsTr("Rating") }
                Repeater {
                    model: 5
                    delegate: Text {
                        required property int index
                        text: index < catalog.minRating ? "★" : "☆"
                        color: index < catalog.minRating ? Theme.warn : Theme.textDim; font.pixelSize: 18
                        MouseArea { anchors.fill: parent; anchors.margins: -3; onClicked: catalog.minRating = catalog.minRating === parent.index + 1 ? 0 : parent.index + 1 }
                    }
                }
                Text { Layout.fillWidth: true; text: catalog.minRating > 0 ? qsTr("or more") : qsTr("any"); color: Theme.textDim; font.pixelSize: 12; leftPadding: 4 }
                ClearX { kind: "rating"; active: catalog.minRating > 0 }
            }
            RowLayout {
                spacing: 4
                Label2 { text: qsTr("Only") }
                Check { text: qsTr("Favourites"); checked: catalog.favoritesOnly; onToggled: catalog.favoritesOnly = checked }
                Check { text: qsTr("Commented"); checked: catalog.withComment; onToggled: catalog.withComment = checked; Layout.fillWidth: true }
                ClearX { kind: "favorites"; active: catalog.favoritesOnly || catalog.withComment
                         MouseArea { anchors.fill: parent; anchors.margins: -6; enabled: parent.active; onClicked: { catalog.resetFilter("favorites"); catalog.resetFilter("comment") } } }
            }
            RowLayout {
                spacing: 4
                Label2 { text: qsTr("Categories") }
                Text {
                    Layout.fillWidth: true; font.pixelSize: 12; elide: Text.ElideRight
                    text: catalog.hiddenCategoryCount === 0 ? qsTr("all") : qsTr("%1 of %2").arg(catalog.categories.length - catalog.hiddenCategoryCount).arg(catalog.categories.length)
                    color: catalog.hiddenCategoryCount ? Theme.warn : Theme.textDim
                }
                Btn { text: qsTr("Choose…"); implicitHeight: 26; onClicked: categoryFilter.open() }
                ClearX { kind: "categories"; active: catalog.hiddenCategoryCount > 0 }
            }
            RowLayout {
                spacing: 4
                Label2 { text: qsTr("Library") }
                Text {
                    Layout.fillWidth: true; font.pixelSize: 12; elide: Text.ElideRight
                    readonly property var pkg: catalog.packages.filter(function(p) { return p.id === catalog.packageFilter })[0]
                    text: pkg ? pkg.name + (pkg.current ? "" : " · " + qsTr("version of %1").arg(pkg.addedText)) : qsTr("all")
                    color: pkg ? Theme.warn : Theme.textDim
                }
                ClearX { kind: "library"; active: catalog.packageFilter !== 0 }
            }
            RowLayout {
                spacing: 4
                visible: catalog.collectionFilter >= 0
                Label2 { text: qsTr("Collection") }
                Text {
                    Layout.fillWidth: true; font.pixelSize: 12; elide: Text.ElideRight; color: Theme.warn
                    text: catalog.collections[catalog.collectionFilter] ? catalog.collections[catalog.collectionFilter].name : ""
                }
                ClearX { kind: "collection"; active: catalog.collectionFilter >= 0 }
            }
            RowLayout {
                spacing: 4
                Label2 { text: qsTr("Search") }
                Text {
                    Layout.fillWidth: true; font.pixelSize: 12; elide: Text.ElideRight
                    text: catalog.search.trim() !== "" ? "“" + catalog.search.trim() + "”" : qsTr("none")
                    color: catalog.search.trim() !== "" ? Theme.warn : Theme.textDim
                }
                ClearX { kind: "search"; active: catalog.search.trim() !== "" }
            }
        }
    }

    ImportDialog { id: importer }
    VersionsDialog {
        id: versionsDlg
        onShowSounds: function(id) { catalog.collectionFilter = -1; catalog.packageFilter = id }
    }
    Timer { id: importDups; interval: 9000; onTriggered: importer.showDuplicates() }  // aggancio di prova "import|<cartella>|dups"
    Timer { id: partTry; interval: 1000; onTriggered: { win.trySoundsOnChannel(1); page.pick(3) } }  // aggancio di prova "parttry"
    Timer { id: importVariant; interval: 4000; onTriggered: catalog.setVersionMode(0, "variant", "Air Live") }
    Timer { id: importRun; interval: 5000; onTriggered: { importer.phase = "importing"; catalog.runImport() } }  // "import|<cartella>|run[|variant]"

    // Prove automatiche e immagini della documentazione (S90ES_UI_TEST)
    Timer {
        interval: 300; running: appSettings.uiTest !== ""
        onTriggered: {
            var t = appSettings.uiTest.split("|")
            if (t[0] === "select") page.pick(Number(t[1] || 0))
            if (t[0] === "parttry") partTry.start()
            if (t[0] === "store") { page.pick(Number(t[1] || 0)); storeDialog.openFor(page.current, page.info.name) }
            if (t[0] === "import") { importer.phase = "reading"; importer.open(); catalog.scanFolder("file://" + t[1]); if (t[2] === "dups") importDups.start(); if (t[2] === "run") { if (t[3] === "variant") Qt.callLater(function() { importVariant.start() }); importRun.start() } }
            if (t[0] === "search") { catalog.search = t[1]; page.pick(0) }
            if (t[0] === "collname") collName.openFor(-1, [])
            if (t[0] === "pkgsearch") pkgSearch.text = t[1] || ""
            if (t[0] === "coll") {
                // Raccolta di prova con i primi suoni; "add" apre anche la finestra per la libreria
                page.choose(0, 0); page.choose(5, Qt.ShiftModifier)
                var c = catalog.newCollection("Live 2027")
                catalog.addToCollection(c, page.rows())
                catalog.collectionFilter = c
                Qt.callLater(function() { page.choose(1, 0); page.choose(2, Qt.ShiftModifier); if (t[1] === "add") { if (t[2]) librarian.open("file://" + t[2]); addDialog.openFor(page.rows()); if (t[3]) { addDialog.replace = t[4] === "replace"; addDialog.pick(Number(t[3])) } } if (t[1] === "do") console.log("ADD", librarian.addCatalogSounds(page.rows(), -1, -1, 0, true), JSON.stringify(librarian.details(0))) })
            }
            if (t[0] === "libversions") { var cur = catalog.packages.filter(function(p) { return p.current && p.versions > 1 })[0]; if (cur) versionsDlg.openFor(cur.id, cur.name) }
            if (t[0] === "versions") { catalog.search = t[1] || ""; catalog.expandAll(true); page.pick(Number(t[2] || 0)); if (t[3] === "occ") occurrences.open() }
            if (t[0] === "filters") {
                catalog.origin = Number(t[1] || 0); catalog.minRating = 0
                if (t[2]) catalog.showOnlyCategory(Number(t[2]))
                if (t[3]) catalog.sortBy(t[3])
                if (t[4] === "cats") categoryFilter.open()
                page.pick(0)
            }
        }
    }
    StoreDialog { id: storeDialog }

    Dialog {
        id: removeConfirm
        property var pkg: ({})
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        title: qsTr("Remove “%1”?").arg(pkg.name || "")
        standardButtons: Dialog.Cancel | Dialog.Ok
        Label { width: 380; wrapMode: Text.WordWrap; text: qsTr("The library's sounds and documents leave the catalogue and its copy in the archive is deleted, with its previous versions. Its variants stay. The original files in your folders are not touched.") }
        onAccepted: catalog.removePackage(pkg.id)
    }
}
