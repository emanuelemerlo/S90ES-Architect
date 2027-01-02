import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Pannello «Collegamento MIDI» (MIDI-15). OK salva e usa le porte; Annulla torna a quelle di prima.
Popup {
    id: dlg
    modal: true
    Overlay.modal: Rectangle { color: Theme.scrim }
    anchors.centerIn: Overlay.overlay
    width: Math.min(720, parent ? parent.width - 40 : 720)
    // Mai più alta della finestra: intestazione e pulsanti restano visibili, il contenuto scorre
    height: Math.min(implicitHeight, parent ? parent.height - 40 : implicitHeight)
    padding: 0
    closePolicy: Popup.CloseOnEscape
    background: DialogFrame {}

    property string inPort: ""
    property string outPort: ""
    property int device: 1
    property int channel: 1
    property int gap: 20
    property bool autoReconnect: true
    property bool follow: true
    property string auxIn: ""
    property string auxOut: ""
    property bool auxThru: true
    property bool auxToInstrument: true
    property bool auxControls: false

    function openWithCurrent() {
        midi.refreshPorts()
        inPort = midi.inPort; outPort = midi.outPort; device = midi.deviceNumber
        channel = midi.channel; gap = midi.sysexGap; autoReconnect = midi.autoReconnect; follow = midi.follow
        auxIn = midi.auxIn; auxOut = midi.auxOut; auxThru = midi.auxThru; auxToInstrument = midi.auxToInstrument
        auxControls = midi.auxControlsEditor
        open()
    }
    onClosed: if (!accepted) midi.restore()
    property bool accepted: false
    onAboutToShow: accepted = false

    Connections {
        target: midi
        function onSettingsChanged() { if (midi.searching === false && dlg.opened) { dlg.inPort = midi.inPort; dlg.outPort = midi.outPort } }
    }

    component Label2: Text { color: Theme.textSoft; font.pixelSize: 13 }
    component Section: Text { color: Theme.textDim; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8; font.capitalization: Font.AllUppercase; topPadding: 6 }
    component Hint: Text { color: Theme.textDim; font.pixelSize: 12; wrapMode: Text.WordWrap }
    component Btn: Button {
        id: b
        Accessible.name: b.text.length <= 2 && b.tip !== undefined && b.tip !== "" ? b.tip : b.text
        property bool primary: false
        property string tip: ""
        ToolTip.visible: tip !== "" && hovered
        ToolTip.text: tip
        ToolTip.delay: 600
        contentItem: Text { text: b.text; color: b.primary ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: b.enabled ? 1 : 0.5 }
        background: Rectangle { radius: 6; color: b.primary ? Theme.accent : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.primary ? Theme.accent : Theme.borderStrong }
        implicitHeight: 34
        leftPadding: 12; rightPadding: 12
    }
    component Combo: ComboBox {
        id: c
        implicitHeight: 34
        contentItem: Text { leftPadding: 10; text: c.displayText; color: Theme.text; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
        background: Rectangle { radius: 6; color: Theme.surface2; border.color: c.activeFocus ? Theme.accent : Theme.borderStrong }
    }

    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true; Layout.margins: 16
            Text { text: qsTr("MIDI connection"); color: Theme.text; font.pixelSize: 17; font.bold: true }
            Item { Layout.fillWidth: true }
            ModeIndicator { enabled: false }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

        Flickable {
            id: body
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.preferredHeight: grid.implicitHeight + 36
            contentWidth: width; contentHeight: grid.implicitHeight + 36
            clip: true; boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: body.contentHeight > body.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded }
        GridLayout {
            id: grid
            x: 18; y: 18; width: body.width - 36   // la barra di scorrimento sta nel margine destro
            columns: 2; columnSpacing: 14; rowSpacing: 10

            Section { text: qsTr("S90 ES instrument"); Layout.columnSpan: 2 }
            Label2 { text: qsTr("From the S90 ES (MIDI IN)") }
            Combo {
                Layout.fillWidth: true
                model: [qsTr("— none —")].concat(midi.inputPorts)
                currentIndex: Math.max(0, midi.inputPorts.indexOf(dlg.inPort) + 1)
                onActivated: function(i) { dlg.inPort = i > 0 ? midi.inputPorts[i - 1] : "" }
            }
            Label2 { text: qsTr("To the S90 ES (MIDI OUT)") }
            Combo {
                Layout.fillWidth: true
                model: [qsTr("— none —")].concat(midi.outputPorts)
                currentIndex: Math.max(0, midi.outputPorts.indexOf(dlg.outPort) + 1)
                onActivated: function(i) { dlg.outPort = i > 0 ? midi.outputPorts[i - 1] : "" }
            }
            Label2 { text: qsTr("Device Number") }
            // Selettore e nota: misure esplicite, così la nota che va a capo non spinge la riga sotto
            Item {
                Layout.fillWidth: true
                implicitHeight: Math.max(34, devHint.implicitHeight)
                Combo {
                    width: 90; anchors.verticalCenter: parent.verticalCenter
                    model: 16
                    displayText: String(dlg.device)
                    currentIndex: dlg.device - 1
                    delegate: ItemDelegate { text: String(index + 1); width: 90 }
                    onActivated: function(i) { dlg.device = i + 1 }
                }
                Hint { id: devHint; x: 100; width: parent.width - 100; anchors.verticalCenter: parent.verticalCenter
                       text: qsTr("Must match the instrument's: [UTILITY] → [F5] MIDI → [SF1] CH → DeviceNo.") }
            }
            Item { width: 1; height: 1 }
            Flow {   // i pulsanti vanno a capo se lo spazio non basta
                id: connButtons
                Layout.fillWidth: true
                Layout.preferredHeight: connButtons.childrenRect.height
                spacing: 8
                Btn { text: midi.searching ? qsTr("Searching…") : qsTr("Find the S90 ES"); enabled: !midi.searching; onClicked: midi.findInstrument(dlg.device) }
                Btn { text: qsTr("Test connection"); enabled: !midi.searching && dlg.inPort !== "" && dlg.outPort !== ""; onClicked: midi.tryPorts(dlg.inPort, dlg.outPort, dlg.device) }
                Btn { text: qsTr("Refresh list"); onClicked: midi.refreshPorts() }
                Btn { text: qsTr("Align with the instrument"); enabled: midi.online; onClicked: midi.syncWithInstrument()
                      tip: qsTr("Reads what is chosen on the instrument (mode, program) and shows it on the panel and in the editor") }
            }
            Item { width: 1; height: 1 }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: st.implicitHeight + 18
                radius: 8
                color: midi.state === "online" ? Theme.okBg : (midi.state === "unstable" || midi.state === "checking") ? Theme.warnBg : Theme.surface2
                border.color: midi.state === "online" ? Theme.okEdge : (midi.state === "unstable" || midi.state === "checking") ? Theme.warnEdge : Theme.border
                Text { id: st; anchors.fill: parent; anchors.margins: 9; text: midi.stateText; color: Theme.text; wrapMode: Text.WordWrap }
            }

            Section { text: qsTr("Channel"); Layout.columnSpan: 2 }
            Label2 { text: qsTr("Keyboard and program channel") }
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 34   // la nota a fianco va a capo: la riga resta alta come il selettore
                spacing: 10
                Combo {
                    Layout.preferredWidth: 90
                    model: 16
                    displayText: String(dlg.channel)
                    currentIndex: dlg.channel - 1
                    delegate: ItemDelegate { text: String(index + 1); width: 90 }
                    onActivated: function(i) { dlg.channel = i + 1 }
                }
                Hint { Layout.fillWidth: true; text: qsTr("In Voice and Performance the instrument listens on one channel (BasicRcvCh), in Multi on sixteen.") }
            }

            // Tastiera o controller esterno (MIDI-10)
            Section { text: qsTr("External keyboard or controller (optional)"); Layout.columnSpan: 2 }
            Label2 { text: qsTr("Auxiliary input") }
            Combo {
                Layout.fillWidth: true
                readonly property var ports: [""].concat(midi.inputPorts.filter(function(p) { return p !== dlg.inPort && p !== "S90 ES Simulator" }))
                model: ports.map(function(p) { return p === "" ? qsTr("None") : p })
                currentIndex: Math.max(0, ports.indexOf(dlg.auxIn))
                onActivated: function(i) { dlg.auxIn = ports[i] }
            }
            Label2 { text: qsTr("Auxiliary output") }
            Combo {
                Layout.fillWidth: true
                readonly property var ports: [""].concat(midi.outputPorts.filter(function(p) { return p !== dlg.outPort && p !== "S90 ES Simulator" }))
                model: ports.map(function(p) { return p === "" ? qsTr("None") : p })
                currentIndex: Math.max(0, ports.indexOf(dlg.auxOut))
                onActivated: function(i) { dlg.auxOut = ports[i] }
            }
            Check { Layout.columnSpan: 2; enabled: dlg.auxIn !== ""; text: qsTr("Play the S90 ES on its channel with the external keyboard"); checked: dlg.auxToInstrument; onToggled: dlg.auxToInstrument = checked }
            Check { Layout.columnSpan: 2; enabled: dlg.auxIn !== "" && dlg.auxOut !== ""; text: qsTr("Forward everything to the auxiliary output (MIDI Thru)"); checked: dlg.auxThru; onToggled: dlg.auxThru = checked }
            // EDC-32: come i cursori di ES Tools che seguono i controller della tastiera esterna
            Check {
                Layout.columnSpan: 2; enabled: dlg.auxIn !== ""
                text: qsTr("Its knobs and sliders move the parameters of the editor in view (volume, pan, reverb, chorus, cutoff, resonance, attack, release)")
                checked: dlg.auxControls; onToggled: dlg.auxControls = checked
                ToolTip.visible: hovered; ToolTip.delay: 500
                ToolTip.text: qsTr("Control Change 7, 10, 91, 93, 74, 71, 73 and 72. In a multi, the part on the controller's channel. With an editor in view these controllers do not go to the instrument as they are: the editor sends the parameter.")
            }
            Hint { Layout.columnSpan: 2; Layout.fillWidth: true; visible: midi.auxError !== ""; color: Theme.warn; text: midi.auxError }

            Section { text: qsTr("Options"); Layout.columnSpan: 2 }
            Check { Layout.columnSpan: 2; text: qsTr("Reconnect when the application starts"); checked: dlg.autoReconnect; onToggled: dlg.autoReconnect = checked }
            Check { Layout.columnSpan: 2; text: qsTr("Follow the instrument: programs and notes played show in the application"); checked: dlg.follow; onToggled: dlg.follow = checked }
            Label2 { text: qsTr("Interval between SysEx messages") }
            RowLayout {
                Layout.fillWidth: true
                Combo {
                    Layout.preferredWidth: 100
                    readonly property var values: [0, 10, 20, 50, 100]
                    model: values.map(function(v) { return v + " ms" })
                    currentIndex: Math.max(0, values.indexOf(dlg.gap))
                    onActivated: function(i) { dlg.gap = values[i] }
                }
                Hint { Layout.fillWidth: true; text: qsTr("increase it if the instrument loses data") }
            }

            Rectangle { Layout.columnSpan: 2; Layout.fillWidth: true; height: 1; color: Theme.border }
            Hint {
                Layout.columnSpan: 2; Layout.fillWidth: true
                text: qsTr("<b>USB cable</b>: from the instrument's USB TO HOST socket to the computer. <b>MIDI interface</b>: instrument MIDI OUT → interface input, interface output → instrument MIDI IN; the ports then carry the interface's name. The instrument uses one path at a time: [UTILITY] → [F5] MIDI → [SF4] OTHER → MIDI IN/OUT. Choose “S90 ES Simulator” to try the application without the instrument.")
                textFormat: Text.StyledText
            }
        }
        }

        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
        RowLayout {
            Layout.fillWidth: true; Layout.margins: 14
            Hint { text: qsTr("Ports are remembered by name, even if Windows changes their order."); Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: dlg.close() }
            Btn {
                text: qsTr("OK"); primary: true
                onClicked: {
                    dlg.accepted = true
                    midi.apply(dlg.inPort, dlg.outPort, dlg.device, dlg.channel, dlg.gap, dlg.autoReconnect, dlg.follow)
                    midi.setAux(dlg.auxIn, dlg.auxOut, dlg.auxThru, dlg.auxToInstrument)
                    midi.auxControlsEditor = dlg.auxControls
                    dlg.close()
                }
            }
        }
    }
}
