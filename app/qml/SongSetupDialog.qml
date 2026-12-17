import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Suoni del brano alla prima apertura (MPL-22, 17/12/2026): come impostare lo strumento per questo
// brano. Una scelta sola, con quella consigliata dal contenuto del file già selezionata; di solito la
// scelta si ricorda per il file. Dopo si cambia nell'area «Suoni del brano». Mouse, tastiera, dito e penna.
Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 24, 680) : 660
    height: Math.min(parent ? parent.height - 24 : 700, col.implicitHeight + 2 * padding)
    modal: true; focus: true; padding: 18
    closePolicy: Popup.CloseOnEscape
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: DialogFrame {}

    property string choice: "song"
    property int multi: 0
    property bool decided: false
    readonly property var sug: player.setupSuggestion
    readonly property var options: [
        { kind: "song", title: qsTr("The song's own sounds (S90 ES)"),
          text: qsTr("Multi mode, then the file's S90 ES data and program changes: the song plays with the voices its author chose. Your Multi memories are not changed.") },
        { kind: "gm", title: qsTr("General MIDI"),
          text: qsTr("Multi mode and GM System On: parts 1–16 on channels 1–16 with the GM voices, chosen by the file.") },
        { kind: "multi", title: qsTr("A Multi of yours"),
          text: qsTr("Multi mode and the Multi you choose: the file's program changes are ignored, the parts keep its voices.") },
        { kind: "none", title: qsTr("Leave the instrument as it is"),
          text: qsTr("Nothing is set: the file's messages play on what the instrument has now.") }
    ]

    onAboutToShow: { decided = false; choice = player.setupKind; multi = player.setupMulti; remember.checked = true; okBtn.forceActiveFocus() }
    // Esc o chiusura senza scelta: lo strumento resta com'è e la finestra torna alla prossima apertura
    onClosed: if (!decided) player.cancelSetup()
    function dismiss() { decided = true; close() }
    function confirm() { decided = true; player.decideSetup(choice, multi, remember.checked); close() }

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: 36
        leftPadding: 14; rightPadding: 14
        contentItem: Text { text: b.text; color: b.primary && b.enabled ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: b.enabled ? 1 : 0.45 }
        background: Rectangle { radius: 6; color: b.primary && b.enabled ? Theme.accent : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.visualFocus ? Theme.text : (b.primary && b.enabled ? Theme.accent : Theme.borderStrong) }
    }

    ColumnLayout {
        id: col
        anchors.fill: parent; spacing: 10
        Text { Layout.fillWidth: true; text: qsTr("Sounds of the song"); color: Theme.text; font.pixelSize: 18; font.bold: true }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim
            text: qsTr("How should the instrument be set to play «%1»? Without the right sounds a song plays with unrelated voices.").arg(player.fileName)
        }
        Repeater {
            model: dlg.options
            delegate: Rectangle {
                id: opt
                required property var modelData
                required property int index
                readonly property bool on: dlg.choice === modelData.kind
                readonly property bool best: dlg.sug.kind === modelData.kind
                Layout.fillWidth: true
                implicitHeight: oc.implicitHeight + 20
                radius: 8
                color: on ? Qt.rgba(0.36, 0.78, 1, 0.10) : Theme.surface
                border.color: activeFocus ? Theme.text : (on ? Theme.accent : Theme.border)
                border.width: on || activeFocus ? 2 : 1
                activeFocusOnTab: true
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData.title + (best ? ", " + qsTr("recommended") : "")
                Accessible.checked: on
                Keys.onSpacePressed: dlg.choice = modelData.kind
                Keys.onReturnPressed: dlg.confirm()
                Keys.onUpPressed: dlg.choice = dlg.options[Math.max(0, index - 1)].kind
                Keys.onDownPressed: dlg.choice = dlg.options[Math.min(dlg.options.length - 1, index + 1)].kind
                TapHandler { onTapped: dlg.choice = opt.modelData.kind; onDoubleTapped: { dlg.choice = opt.modelData.kind; dlg.confirm() } }
                RowLayout {
                    id: oc
                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                    spacing: 12
                    Rectangle {
                        Layout.alignment: Qt.AlignTop; Layout.topMargin: 2
                        width: 20; height: 20; radius: 10; color: "transparent"; border.color: opt.on ? Theme.accent : Theme.borderStrong; border.width: 2
                        Rectangle { anchors.centerIn: parent; width: 10; height: 10; radius: 5; color: Theme.accent; visible: opt.on }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 3
                        RowLayout {
                            spacing: 8
                            Text { text: opt.modelData.title; color: Theme.text; font.bold: true }
                            Rectangle {
                                visible: opt.best
                                radius: 4; color: Theme.accent
                                implicitWidth: tag.implicitWidth + 12; implicitHeight: tag.implicitHeight + 4
                                Text { id: tag; anchors.centerIn: parent; text: qsTr("Recommended"); color: Theme.accentText; font.pixelSize: 11; font.bold: true }
                            }
                        }
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12; text: opt.modelData.text }
                        Text { Layout.fillWidth: true; visible: opt.best; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12; font.italic: true; text: dlg.sug.why || "" }
                        RowLayout {
                            visible: opt.modelData.kind === "multi" && opt.on
                            spacing: 8
                            Text { text: "USER"; color: Theme.textSoft }
                            SpinBox {
                                from: 1; to: 128; value: dlg.multi + 1; editable: true
                                implicitHeight: 32
                                palette.text: Theme.text; palette.base: Theme.surface2; palette.button: Theme.surface2; palette.buttonText: Theme.text; palette.mid: Theme.borderStrong
                                onValueModified: dlg.multi = value - 1
                                Accessible.name: qsTr("Multi USER number")
                            }
                        }
                        // Voci utente: il brano suona come l'ha fatto l'autore solo con le sue voci in quelle posizioni
                        Text {
                            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.warn; font.pixelSize: 12
                            visible: opt.modelData.kind === "song" && (dlg.sug.userVoices || []).length > 0
                            text: qsTr("The song uses %n user voice(s) (%1): they sound as the author made them only if your instrument holds the author's voices in those positions.", "", (dlg.sug.userVoices || []).length)
                                  .arg((dlg.sug.userVoices || []).slice(0, 6).join(", ") + ((dlg.sug.userVoices || []).length > 6 ? ", …" : ""))
                        }
                        Text {
                            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.bad; font.pixelSize: 12
                            visible: opt.modelData.kind === "song" && (dlg.sug.memoryWrites || 0) > 0
                            text: qsTr("The file also writes to the instrument's user memory (%n message(s)): with this choice they are sent too and replace what is in those positions.", "", dlg.sug.memoryWrites || 0)
                        }
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true; Layout.topMargin: 4; spacing: 10
            Check { id: remember; text: qsTr("Remember for this song"); checked: true }
            Item { Layout.fillWidth: true }
            Btn { id: okBtn; text: qsTr("Use this choice"); primary: true; onClicked: dlg.confirm(); Keys.onReturnPressed: dlg.confirm() }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 11
            text: qsTr("The instrument is set at the first Play (or now, with «When the song is opened»). You can change this later in Sounds of the song.")
        }
    }
}
