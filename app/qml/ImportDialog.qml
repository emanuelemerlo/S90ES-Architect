import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

// Importazione guidata (ARC-70...ARC-78): cartella → lettura → proposta per pacchetti → copia → resoconto.
Popup {
    id: dlg
    modal: true
    Overlay.modal: Rectangle { color: Theme.scrim }
    anchors.centerIn: Overlay.overlay
    width: Math.min(980, parent ? parent.width - 40 : 980)
    height: Math.min(720, parent ? parent.height - 40 : 720)
    padding: 0
    // A lavoro finito Esc chiude, come il pulsante Chiudi; durante lettura, scelta e copia no
    closePolicy: phase === "done" ? Popup.CloseOnEscape : Popup.NoAutoClose
    onClosed: if (phase === "done") phase = "idle"
    background: DialogFrame {}

    property string phase: "idle"   // reading, proposal, importing, done

    // Differenze per file con la versione nel catalogo (ARC-81)
    function fileChanges(m) {
        var parts = []
        if (m.changedFiles) parts.push(qsTr("%n file(s) changed", "", m.changedFiles))
        if (m.newFiles) parts.push(qsTr("%n new", "", m.newFiles))
        if ((m.missing || []).length) parts.push(qsTr("%n no longer in the folder", "", m.missing.length))
        return parts.length ? parts.join(", ") + "." : ""
    }
    component ModeSeg: AbstractButton {
        id: sg
        property bool on: false
        implicitHeight: 30; implicitWidth: Math.max(96, tx.implicitWidth + 20)
        ToolTip.visible: hovered; ToolTip.delay: 400
        Accessible.role: Accessible.RadioButton; Accessible.checked: on; Accessible.name: text
        contentItem: Text { id: tx; text: sg.text; color: sg.on ? Theme.accentText : Theme.textSoft; font.pixelSize: 12; font.bold: sg.on; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { radius: 5; color: sg.on ? Theme.accent : (sg.hovered ? Theme.borderStrong : Theme.surface2); border.color: sg.activeFocus ? Theme.text : sg.on ? Theme.accent : Theme.borderStrong }
    }
    property int expanded: -1

    function start() { folder.open() }
    function showDuplicates() { dupDlg.open() }

    FolderDialog {
        id: folder
        title: qsTr("Folder with your sound libraries")
        onAccepted: { dlg.phase = "reading"; dlg.open(); catalog.scanFolder(selectedFolder) }
    }

    Connections {
        target: catalog
        function onProposalChanged() { if (dlg.phase === "reading" && catalog.proposal.length > 0) dlg.phase = "proposal" }
        function onResultChanged() { if (dlg.phase === "importing") dlg.phase = "done" }
        function onBusyChanged() { if (!catalog.busy && dlg.phase === "reading" && catalog.proposal.length === 0) dlg.phase = "done" }
    }

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: 34
        leftPadding: 14; rightPadding: 14
        contentItem: Text { text: b.text; color: b.primary ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: b.enabled ? 1 : 0.45 }
        background: Rectangle { radius: 6; color: b.primary ? Theme.accent : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.primary ? Theme.accent : Theme.borderStrong }
    }

    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true; Layout.margins: 16
            Text { text: qsTr("Import sound libraries"); color: Theme.text; font.pixelSize: 17; font.bold: true }
            Item { Layout.fillWidth: true }
            Text {
                text: dlg.phase === "reading" ? qsTr("1 · Reading the folder") : dlg.phase === "proposal" ? qsTr("2 · Choose what to import")
                    : dlg.phase === "importing" ? qsTr("3 · Copying into the catalogue") : qsTr("Done")
                color: Theme.textDim
            }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

        // Lettura e copia: avanzamento
        ColumnLayout {
            visible: dlg.phase === "reading" || dlg.phase === "importing"
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 30
            spacing: 12
            Item { Layout.fillHeight: true }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft
                text: dlg.phase === "reading" ? qsTr("The application reads every file and recognises its content: nothing is copied yet. Large folders take a few minutes.")
                                              : qsTr("Copying the chosen files into the catalogue's archive. The original files are not touched.")
            }
            ProgressBar { Layout.fillWidth: true; value: catalog.progress }
            Text { Layout.fillWidth: true; elide: Text.ElideMiddle; text: catalog.progressText; color: Theme.textDim; font.pixelSize: 12 }
            Item { Layout.fillHeight: true }
        }

        // Proposta
        ColumnLayout {
            visible: dlg.phase === "proposal"
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 14
            spacing: 8
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft
                text: qsTr("Each library becomes a package with its sounds and documents. Sounds for the S90 ES and those that can be adapted are selected; files already in the catalogue, MIDI files and audio are not. You can rename a package or change the selection.")
            }
            // File identici nella cartella (ARC-79): se ne importa uno per gruppo, si sceglie quale
            Rectangle {
                Layout.fillWidth: true; visible: catalog.sourceDuplicateGroups > 0
                implicitHeight: dupRow.implicitHeight + 12; radius: 6; color: Theme.warnBg; border.color: Theme.warnEdge
                RowLayout {
                    id: dupRow
                    anchors.fill: parent; anchors.margins: 6; anchors.leftMargin: 10; spacing: 10
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font.pixelSize: 12
                        text: qsTr("%n file(s) are in the folder more than once, identical byte for byte: only one copy of each is selected.", "", catalog.sourceDuplicateGroups)
                    }
                    Btn { text: qsTr("Choose…"); onClicked: dupDlg.open() }
                }
            }
            ListView {
                id: pk
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true; spacing: 4
                model: catalog.proposal
                ScrollBar.vertical: ScrollBar { }
                delegate: Rectangle {
                    id: card
                    required property var modelData
                    required property int index
                    width: pk.width - 12
                    height: col.implicitHeight + 12
                    radius: 8; color: Theme.surface2; border.color: modelData.include ? Theme.borderStrong : Theme.border
                    opacity: modelData.include ? 1 : 0.6
                    ColumnLayout {
                        id: col
                        x: 8; y: 6; width: parent.width - 16
                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            Check { checked: card.modelData.include; onToggled: catalog.setPackageIncluded(card.modelData.index, checked) }
                            TextField {
                                Layout.preferredWidth: 280
                                text: card.modelData.name; color: Theme.text; font.bold: true
                                background: Rectangle { color: "transparent"; border.color: parent.activeFocus ? Theme.accent : "transparent"; radius: 4 }
                                onEditingFinished: catalog.setPackageName(card.modelData.index, text)
                            }
                            Text {
                                Layout.fillWidth: true; color: Theme.textDim; font.pixelSize: 12; elide: Text.ElideRight
                                text: qsTr("%1 sounds · sound files: %2").arg(card.modelData.sounds).arg(card.modelData.soundFiles)
                                      + (card.modelData.documents ? " · " + qsTr("documents: %1").arg(card.modelData.documents) : "")
                                      + (card.modelData.known ? " · " + qsTr("already in the catalogue: %1").arg(card.modelData.known) : "")
                                      + " · " + (card.modelData.folder || "/")
                            }
                            AbstractButton {
                                implicitWidth: 30; implicitHeight: 30
                                Accessible.name: qsTr("Show the files")
                                onClicked: dlg.expanded = dlg.expanded === card.index ? -1 : card.index
                                contentItem: Text { text: dlg.expanded === card.index ? "▾" : "▸"; color: Theme.text; font.pixelSize: 16; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 6; color: parent.hovered ? Theme.borderStrong : "transparent" }
                            }
                        }
                        // Versioni (ARC-81): la libreria è già nel catalogo
                        ColumnLayout {
                            visible: card.modelData.base !== undefined
                            Layout.fillWidth: true; Layout.leftMargin: 34; spacing: 6
                            Text {
                                Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 12
                                color: card.modelData.unchanged ? Theme.textDim : Theme.text
                                text: card.modelData.unchanged
                                      ? qsTr("Already in the catalogue as “%1” (imported %2), identical: nothing to import.").arg(card.modelData.baseName).arg(card.modelData.baseAdded)
                                      : qsTr("Already in the catalogue as “%1” (imported %2).").arg(card.modelData.baseName || "").arg(card.modelData.baseAdded || "")
                                        + " " + dlg.fileChanges(card.modelData)
                            }
                            Text {
                                Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 12; color: Theme.warn
                                visible: !card.modelData.unchanged && (card.modelData.missing || []).length > 0
                                text: qsTr("No longer in the folder, so not part of the new version: %1").arg((card.modelData.missing || []).join(", "))
                            }
                            RowLayout {
                                visible: !card.modelData.unchanged
                                spacing: 6
                                ModeSeg { text: qsTr("New version"); on: card.modelData.mode === "update"; onClicked: catalog.setVersionMode(card.index, "update")
                                          ToolTip.text: qsTr("Replaces the version in the catalogue, which stays in the library's history") }
                                ModeSeg { text: qsTr("Variant"); on: card.modelData.mode === "variant"; onClicked: catalog.setVersionMode(card.index, "variant", variantName.text)
                                          ToolTip.text: qsTr("A library of its own next to the original, with its own name (for example a set for live)") }
                                ModeSeg { text: qsTr("Separate library"); on: card.modelData.mode === "new"; onClicked: catalog.setVersionMode(card.index, "new")
                                          ToolTip.text: qsTr("Not related to the library in the catalogue: only the files that are not in the catalogue yet are imported") }
                                TextField {
                                    id: variantName
                                    visible: card.modelData.mode === "variant"
                                    Layout.preferredWidth: 200
                                    placeholderText: qsTr("Name of the variant")
                                    text: card.modelData.variant || (card.modelData.baseName + " " + qsTr("(variant)"))
                                    color: Theme.text
                                    onEditingFinished: catalog.setVersionMode(card.index, "variant", text)
                                    Accessible.name: qsTr("Name of the variant")
                                }
                            }
                        }
                        Repeater {
                            model: dlg.expanded === card.index ? card.modelData.files : []
                            delegate: RowLayout {
                                required property var modelData
                                Layout.fillWidth: true; spacing: 6
                                Item { width: 26 }
                                Check { checked: modelData.include; onToggled: catalog.setFileIncluded(modelData.index, checked) }
                                Rectangle {
                                    width: 70; height: 18; radius: 9
                                    color: modelData.compat === "native" ? Theme.okBg : modelData.compat === "adaptable" ? Theme.warnBg : Theme.surface2
                                    Text {
                                        anchors.centerIn: parent; font.pixelSize: 11
                                        color: modelData.compat === "native" ? Theme.ok : modelData.compat === "adaptable" ? Theme.warn : Theme.textDim
                                        text: modelData.role === "document" ? qsTr("document") : modelData.role === "midi" ? "MIDI"
                                            : modelData.compat === "native" ? "S90 ES" : modelData.compat === "adaptable" ? qsTr("adaptable")
                                            : modelData.compat === "notCompatible" ? qsTr("not usable") : qsTr("unknown")
                                    }
                                }
                                Text { Layout.fillWidth: true; text: modelData.rel; color: Theme.text; elide: Text.ElideMiddle; font.pixelSize: 12 }
                                Text {
                                    Layout.maximumWidth: 330; elide: Text.ElideRight; font.pixelSize: 12; color: Theme.textDim
                                    text: modelData.already ? qsTr("already in the catalogue")
                                        : modelData.dups > 0 && !modelData.include ? qsTr("identical to %n other file(s): left out", "", modelData.dups)
                                        : modelData.dups > 0 ? qsTr("identical to %n other file(s)", "", modelData.dups) + (modelData.sounds > 0 ? " · " + qsTr("%1 sounds").arg(modelData.sounds) : "")
                                        : modelData.sounds > 0 ? qsTr("%1 sounds").arg(modelData.sounds) + (modelData.model ? " · " + modelData.model : "")
                                        : modelData.note
                                }
                            }
                        }
                    }
                }
            }
            Text { text: catalog.proposalSummary; color: Theme.text; font.bold: true }
            // Dove vanno le copie (APP-08): la cartella si cambia nelle impostazioni
            Text {
                Layout.fillWidth: true; elide: Text.ElideMiddle; color: Theme.textDim; font.pixelSize: 12
                text: qsTr("Copies go to: %1 (change it in the application settings)").arg(catalog.archivePath)
            }
        }

        // Fine. Il resoconto può essere lungo (molte librerie): scorre dentro la finestra e il pulsante
        // Chiudi resta sempre visibile (30/12/2026: con 13 versioni usciva dalla finestra)
        ScrollView {
            id: doneView
            visible: dlg.phase === "done"
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 30
            clip: true
            // Larghezza fissa, con il posto della barra di scorrimento già tolto: se dipendesse dalla barra,
            // la barra dall'altezza e l'altezza dalla larghezza, Qt segnalerebbe un ciclo di binding
            readonly property real textWidth: width - leftPadding - rightPadding - 14
            contentWidth: textWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            Text {
                width: doneView.textWidth
                wrapMode: Text.WordWrap; color: Theme.text; font.pixelSize: 15
                text: catalog.lastResult !== "" ? catalog.lastResult : qsTr("No libraries for the S90 ES were found in the folder.")
            }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
        RowLayout {
            Layout.fillWidth: true; Layout.margins: 14
            Item { Layout.fillWidth: true }
            Btn {
                text: qsTr("Stop"); visible: catalog.busy
                onClicked: catalog.cancel()
            }
            Btn {
                text: qsTr("Cancel"); visible: dlg.phase === "proposal"
                onClicked: { catalog.discardProposal(); dlg.phase = "idle"; dlg.close() }
            }
            Btn {
                text: qsTr("Import"); primary: true; visible: dlg.phase === "proposal"
                onClicked: { dlg.phase = "importing"; catalog.runImport() }
            }
            Btn {
                id: closeBtn
                text: qsTr("Close"); primary: true; visible: dlg.phase === "done"
                onClicked: { dlg.phase = "idle"; dlg.close() }
                onVisibleChanged: if (visible) forceActiveFocus()  // Invio e Spazio chiudono, la rotella scorre il resoconto
            }
        }
    }
    ImportDuplicatesDialog { id: dupDlg }
}
