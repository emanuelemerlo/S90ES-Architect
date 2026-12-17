import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

// Impostazioni dell'applicazione (APP-01..07). Ogni scelta vale subito e si ricorda.
// Le impostazioni dello strumento (Utility/System) sono in InstrumentSettingsDialog.
Popup {
    id: dlg
    modal: true
    Overlay.modal: Rectangle { color: Theme.scrim }
    anchors.centerIn: Overlay.overlay
    // Larga e su due colonne (Interfaccia ed Editor | Catalogo e Log), così non scorre; su schermi
    // stretti torna a una colonna
    width: Math.min(1120, parent ? parent.width - 40 : 1120)
    readonly property bool twoColumns: width >= 940
    // Mai più alta della finestra: il titolo con «Chiudi» resta visibile, il contenuto scorre
    height: Math.min(implicitHeight, parent ? parent.height - 40 : implicitHeight)
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: DialogFrame {}

    component Section: Text { color: Theme.textDim; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8; font.capitalization: Font.AllUppercase; topPadding: 10 }
    component Label2: Text { color: Theme.textSoft; font.pixelSize: 13; Layout.preferredWidth: dlg.twoColumns ? 170 : 190; elide: Text.ElideRight }
    component Hint: Text { color: Theme.textDim; font.pixelSize: 12; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    component Combo: ComboBox {
        id: c
        implicitHeight: 32; Layout.preferredWidth: 260
        contentItem: Text { leftPadding: 10; text: c.displayText; color: Theme.text; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
        background: Rectangle { radius: 6; color: Theme.surface2; border.color: c.activeFocus ? Theme.accent : Theme.borderStrong }
    }
    component Seg: AbstractButton {
        id: sg
        property bool on: false
        enabled: !catalog.busy
        implicitHeight: 30; implicitWidth: Math.max(110, tx.implicitWidth + 20)
        contentItem: Text { id: tx; text: sg.text; color: sg.on ? Theme.accentText : Theme.textSoft; font.pixelSize: 12; font.bold: sg.on; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { radius: 5; color: sg.on ? Theme.accent : (sg.hovered ? Theme.borderStrong : Theme.surface2); border.color: sg.on ? Theme.accent : Theme.borderStrong }
    }
    component Btn: Button {
        id: b
        contentItem: Text { text: b.text; color: Theme.text; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { radius: 6; color: b.down ? Theme.borderStrong : Theme.surface2; border.color: Theme.borderStrong }
        implicitHeight: 32; leftPadding: 12; rightPadding: 12
    }

    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true; Layout.margins: 16; Layout.bottomMargin: 6
            Text { text: qsTr("Application settings"); color: Theme.text; font.pixelSize: 17; font.bold: true; Layout.fillWidth: true }
            Btn { text: qsTr("Close"); onClicked: dlg.close() }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

        Flickable {
            id: body
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.preferredHeight: settingsBody.implicitHeight + 20
            contentWidth: width; contentHeight: settingsBody.implicitHeight + 20
            clip: true; boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: body.contentHeight > body.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded }
        GridLayout {
            id: settingsBody
            x: 16; y: 4; width: body.width - 32
            columns: dlg.twoColumns ? 2 : 1
            columnSpacing: 32; rowSpacing: 0
        ColumnLayout {
            Layout.fillWidth: true; Layout.alignment: Qt.AlignTop
            Layout.preferredWidth: 1
            spacing: 8

            Section { text: qsTr("Interface") }
            RowLayout {
                Label2 { text: qsTr("Language") }
                Combo {
                    readonly property var values: ["", "it", "en"]
                    model: [qsTr("System (%1)").arg(appSettings.effectiveLanguage === "it" ? "italiano" : "English"), "Italiano", "English"]
                    currentIndex: Math.max(0, values.indexOf(appSettings.language))
                    onActivated: function(i) { appSettings.language = values[i] }
                }
            }
            RowLayout {
                Label2 { text: qsTr("Window") }
                Check { text: qsTr("Start maximized"); checked: appSettings.startMaximized; onToggled: appSettings.startMaximized = checked }
                Check { text: qsTr("Show the logo at start"); checked: appSettings.splash; onToggled: appSettings.splash = checked }
            }
            // Dimensione dell'interfaccia: Automatica secondo lo schermo (su un 4K al 100% diventa 150%)
            RowLayout {
                Label2 { text: qsTr("Size") }
                Combo {
                    id: scaleCombo
                    enabled: !appSettings.scaleFromEnvironment
                    readonly property var values: ["auto", "1", "1.25", "1.5", "1.75", "2", "2.5"]
                    model: [qsTr("Automatic (%1%)").arg(Math.round(appSettings.autoScale * 100)), "100%", "125%", "150%", "175%", "200%", "250%"]
                    currentIndex: Math.max(0, values.indexOf(appSettings.uiScale))
                    onActivated: function(i) { appSettings.uiScale = values[i] }
                }
                Btn {
                    readonly property real wanted: appSettings.uiScale === "auto" ? appSettings.autoScale : Number(appSettings.uiScale)
                    visible: !appSettings.scaleFromEnvironment && Math.abs(wanted - appSettings.appliedScale) > 0.01
                    text: qsTr("Restart now")
                    onClicked: { appSettings.restartPending = true; dlg.close(); Window.window.close() }
                }
            }
            Hint {
                text: appSettings.scaleFromEnvironment ? qsTr("Set by the QT_SCALE_FACTOR variable (%1%).").arg(Math.round(appSettings.appliedScale * 100))
                      : qsTr("Now %1%. A different size takes effect when the application restarts.").arg(Math.round(appSettings.appliedScale * 100))
            }
            RowLayout {
                Label2 { text: qsTr("Icons") }
                Check { text: qsTr("Show icons"); checked: appSettings.tabIcons; onToggled: appSettings.tabIcons = checked }
            }
            RowLayout {
                Label2 { text: qsTr("Click on the data dial") }
                Combo {
                    model: [qsTr("All the sounds of the bank"), qsTr("Drop-down list")]
                    currentIndex: appSettings.dialOpens === "list" ? 1 : 0
                    onActivated: function(i) { appSettings.dialOpens = i === 1 ? "list" : "grid" }
                }
            }
            Hint { text: qsTr("The other view stays available: right-click or long press on the dial.") }
            RowLayout {
                visible: magnifier.supported
                Label2 { text: qsTr("Magnifier") }
                Check { text: qsTr("On"); checked: appSettings.magnifier; onToggled: appSettings.magnifier = checked }
                Combo {
                    Layout.preferredWidth: 90
                    readonly property var values: [2, 2.5, 3]
                    model: ["2×", "2,5×", "3×"]
                    enabled: appSettings.magnifier
                    currentIndex: Math.max(0, values.indexOf(appSettings.magnifierZoom))
                    onActivated: function(i) { appSettings.magnifierZoom = values[i] }
                }
            }

            // Tema (EDC-42, APP-06)
            RowLayout {
                Label2 { text: qsTr("Theme") }
                Combo {
                    readonly property var values: ["system", "dark", "light", "contrast"]
                    model: [qsTr("Like the system"), qsTr("Dark"), qsTr("Light"), qsTr("High contrast")]
                    currentIndex: Math.max(0, values.indexOf(appSettings.theme))
                    onActivated: function(i) { appSettings.theme = values[i] }
                }
            }
            Hint { text: qsTr("The instrument panel keeps its look, like the S90 ES.") }
            RowLayout {
                Label2 { text: qsTr("Touch") }
                Check { text: qsTr("Large controls for fingers (tablet)"); checked: appSettings.touchMode; onToggled: appSettings.touchMode = checked }
            }
            RowLayout {
                Label2 { text: qsTr("Editors") }
                Check { text: qsTr("Show the SysEx address of the parameters (debug)"); checked: appSettings.showAddresses; onToggled: appSettings.showAddresses = checked }
            }

            // Aggiornamenti (specifica 13, UPD-03, UPD-04, UPD-10)
            Section { text: qsTr("Updates") }
            RowLayout {
                Label2 { text: qsTr("New versions") }
                Seg { text: qsTr("Ask"); on: updater.mode === "ask"; onClicked: updater.mode = "ask" }
                Seg { text: qsTr("Automatic"); on: updater.mode === "auto"; onClicked: updater.mode = "auto" }
                Seg { id: dontCheck; text: qsTr("Don't check"); on: updater.mode === "off"; onClicked: updater.mode = "off" }
            }
            RowLayout {
                Label2 { text: qsTr("Channel") }
                Seg { text: qsTr("Final versions"); on: updater.channel === "stable"; onClicked: updater.channel = "stable" }
                Seg { text: qsTr("Also betas"); on: updater.channel === "preview"; onClicked: updater.channel = "preview" }
                // Terza casella della griglia, sotto «Non controllare» e larga uguale
                Seg {
                    text: qsTr("Check now"); enabled: true
                    Layout.preferredWidth: dontCheck.width
                    onClicked: { dlg.close(); updateDlg.showCheck() }
                }
            }
            Hint {
                text: qsTr("Once a day the app reads the list of releases on GitHub; it sends nothing about you, your computer or how you use it.")
                    + (updater.lastCheck !== "" ? " " + qsTr("Last check: %1.").arg(updater.lastCheck) : "")
            }
            // UPD-09: tornare alla versione usata prima dell'ultimo aggiornamento
            RowLayout {
                visible: updater.previousVersion !== "" && !updater.viaPip
                Label2 { text: qsTr("Previous version") }
                Btn {
                    text: qsTr("Go back to %1…").arg(updater.previousVersion)
                    onClicked: rollbackConfirm.open()
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true; Layout.alignment: Qt.AlignTop
            Layout.preferredWidth: 1
            spacing: 8

            Section { text: qsTr("Sound catalogue") }
            Hint { text: qsTr("Imported libraries are copied into this folder, with your favourites, ratings and comments; the original files are not touched.") }
            RowLayout {
                Label2 { text: qsTr("Who can use it") }
                Seg {
                    text: qsTr("Only me"); on: catalog.archiveScope === "user"
                    onClicked: if (!on) archiveConfirm.ask(catalog.defaultArchivePath)
                    ToolTip.visible: hovered; ToolTip.text: catalog.defaultArchivePath
                }
                Seg {
                    visible: catalog.sharedArchivePath !== ""
                    text: qsTr("All users"); on: catalog.archiveScope === "shared"
                    onClicked: if (!on) archiveConfirm.ask(catalog.sharedArchivePath)
                    ToolTip.visible: hovered; ToolTip.text: catalog.sharedArchivePath
                }
                Seg { text: qsTr("Other folder…"); on: catalog.archiveScope === "custom"; onClicked: archiveFolder.open() }
            }
            Hint {
                text: catalog.archiveScope === "user" ? qsTr("In your Documents: only your user account sees it (default).")
                    : catalog.archiveScope === "shared" ? qsTr("In the computer's shared folder: every user of the computer works on the same catalogue.")
                    : qsTr("A folder you chose.")
            }
            RowLayout {
                Layout.fillWidth: true
                Label2 { text: qsTr("Folder") }
                Text { Layout.fillWidth: true; elide: Text.ElideMiddle; color: Theme.textSoft; font.pixelSize: 12; text: catalog.archivePath }
                Btn { text: qsTr("Open folder"); onClicked: catalog.openArchiveFolder() }
            }
            Hint { visible: catalog.busy && catalog.progressText !== ""; text: catalog.progressText; color: Theme.warn }
            RowLayout {
                Label2 { text: qsTr("Bin") }
                Combo {
                    readonly property var values: [30, 60, 90, 180]
                    model: [qsTr("30 days"), qsTr("60 days"), qsTr("90 days"), qsTr("180 days")]
                    currentIndex: Math.max(0, values.indexOf(catalog.trashDays))
                    onActivated: function(i) { catalog.trashDays = values[i] }
                    Accessible.name: qsTr("Keep the files taken out of the catalogue for")
                }
            }
            Hint { text: qsTr("Files taken out when consolidating the catalogue stay in its bin for this long, then they are deleted. The bin can be emptied before from the catalogue page.") }

            Section { text: qsTr("Log file") }
            RowLayout {
                Label2 { text: qsTr("Keep log files for") }
                Combo {
                    readonly property var values: [7, 14, 30, 90, 0]
                    model: [qsTr("7 days"), qsTr("14 days"), qsTr("30 days"), qsTr("90 days"), qsTr("Always")]
                    currentIndex: Math.max(0, values.indexOf(appSettings.logDays))
                    onActivated: function(i) { appSettings.logDays = values[i] }
                }
            }
            RowLayout {
                Label2 { text: qsTr("MIDI traffic") }
                Check { text: qsTr("Write every MIDI message in the log"); checked: appSettings.logMidi; onToggled: appSettings.logMidi = checked }
            }
            RowLayout {
                Label2 { text: qsTr("Detailed log") }
                Check { text: qsTr("Also write the debug messages"); checked: appSettings.logVerbose; onToggled: appSettings.logVerbose = checked }
            }
            Hint { text: qsTr("One file per session; older files are deleted when the application starts. Developer mode turns on the MIDI traffic and the detailed log, which make the file much larger.") }
            RowLayout {
                Layout.fillWidth: true
                Label2 { text: qsTr("Folder") }
                Text { text: appSettings.logFolder; color: Theme.textSoft; font.pixelSize: 12; elide: Text.ElideMiddle; Layout.fillWidth: true }
                Btn { text: qsTr("Open folder"); onClicked: appSettings.openLogFolder() }
            }
            // LOG-07: per segnalare un problema (stessa colonna dei controlli)
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                Label2 { text: qsTr("This session") }
                Btn { text: qsTr("Show the log…"); onClicked: { dlg.close(); logDlg.openProblems() } }
                Btn { text: qsTr("Copy"); onClicked: logNote.text = appSettings.copyTodayLog() ? qsTr("Copied: paste it into your report.") : qsTr("There is no log for this session yet.") }
                Btn { text: qsTr("Save…"); onClicked: logSave.open() }
                Item { Layout.fillWidth: true }
            }
            Hint { id: logNote; visible: text !== ""; text: "" }

            // Modalità sviluppatore (EDC-58): nella colonna di sinistra, che ha spazio; a destra
            // la finestra non bastava più e compariva lo scorrimento
            Section { text: qsTr("Developer") }
            RowLayout {
                Label2 { text: qsTr("Tests") }
                Check { text: qsTr("Developer mode: instrument tests in the ⚙ menu"); checked: appSettings.developerMode; onToggled: appSettings.developerMode = checked }
            }
            Hint { text: qsTr("Tests that measure how the instrument answers, with a report to send to the developer. They change mode and program for a couple of minutes, then put back what was chosen.") }
        }
        }
        }
    }

    function askArchive(p) { archiveConfirm.ask(p) }
    Dialog {
        id: rollbackConfirm
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 480
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        background: DialogFrame {}
        contentItem: Text {
            wrapMode: Text.WordWrap; color: Theme.text
            text: qsTr("Close the app and go back to version %1? Libraries, catalogue and settings stay as they are. The app will not propose %2 again until a newer version comes out.").arg(updater.previousVersion).arg(updater.currentVersion)
        }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: rollbackConfirm.close() }
            Btn { text: qsTr("Go back to %1").arg(updater.previousVersion); onClicked: { rollbackConfirm.close(); dlg.close(); updater.rollback(); updateDlg.showFound() } }
            Item { implicitWidth: 8 }
        }
    }
    FileDialog {
        id: logSave
        title: qsTr("Save this session's log")
        fileMode: FileDialog.SaveFile; defaultSuffix: "log"
        nameFilters: [qsTr("Log (*.log)")]
        onAccepted: logNote.text = appSettings.saveTodayLog(selectedFile) ? qsTr("Saved.") : qsTr("Could not save the log.")
    }
    FolderDialog {
        id: archiveFolder
        title: qsTr("Folder for the sound catalogue")
        currentFolder: "file://" + (catalog.archivePath.charAt(0) === "/" ? "" : "/") + catalog.archivePath
        onAccepted: archiveConfirm.ask(catalog.pathOf(selectedFolder))
    }

    // Conferma del cambio di cartella: le scelte dipendono da cosa c'è nella cartella
    Dialog {
        id: archiveConfirm
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        width: Math.min(560, parent ? parent.width - 40 : 560)
        title: qsTr("Sound catalogue folder")
        property string path: ""
        property string state: ""
        function ask(folder) {
            var p = typeof folder === "string" ? folder : catalog.pathOf(folder)
            var st = catalog.folderState(p)
            // Una cartella con altri file: il catalogo va in una sottocartella
            if (st === "other") { p = p + "/S90ES Catalogo suoni"; st = catalog.folderState(p) }
            path = p; state = st
            open()
        }
        background: DialogFrame {}
        header: Text { text: archiveConfirm.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4 }
        contentItem: ColumnLayout {
            spacing: 10
            Text { Layout.fillWidth: true; text: archiveConfirm.path; color: Theme.text; font.bold: true; wrapMode: Text.WrapAnywhere }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft
                text: archiveConfirm.state === "empty" ? qsTr("The folder is empty. You can move the current catalogue here (it is copied, then removed from the old folder only if the copy is complete) or start an empty catalogue, leaving the current one where it is.")
                    : archiveConfirm.state === "catalog" ? qsTr("The folder already contains a sound catalogue: the application will use it. The current catalogue stays where it is and you can go back to it later.")
                    : archiveConfirm.state === "same" ? qsTr("This is already the catalogue folder.")
                    : archiveConfirm.state === "nested" ? qsTr("The folder is inside the current catalogue, or contains it: choose another one.")
                    : archiveConfirm.path === catalog.sharedArchivePath && Qt.platform.os === "linux"
                      ? qsTr("The shared folder does not exist or you cannot write in it. An administrator has to create it once and give write permission to the users of the instrument, for example: sudo mkdir -p \"%1\" && sudo chgrp users \"%1\" && sudo chmod 2775 \"%1\"").arg(archiveConfirm.path)
                    : qsTr("The application cannot write in this folder: choose another one.")
            }
        }
        footer: DialogButtonBox {
            spacing: 8; padding: 12
            background: Rectangle { color: "transparent" }
            Btn { text: qsTr("Cancel"); DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
            Btn {
                text: qsTr("Start an empty catalogue"); visible: archiveConfirm.state === "empty"
                onClicked: { catalog.changeArchive(archiveConfirm.path, false); archiveConfirm.close() }
            }
            Btn {
                text: qsTr("Use this catalogue"); visible: archiveConfirm.state === "catalog"
                onClicked: { catalog.changeArchive(archiveConfirm.path, false); archiveConfirm.close() }
            }
            Btn {
                text: qsTr("Move the catalogue here"); visible: archiveConfirm.state === "empty"
                onClicked: { catalog.changeArchive(archiveConfirm.path, true); archiveConfirm.close() }
            }
        }
    }
}
