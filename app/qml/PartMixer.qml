import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Mixer delle parti per Performance e Multi (revisione 3/12, bug 5; linee guida §5.12, §6.3).
// Una striscia per parte: voce, canale, volume (fader verticale), pan e mandate. Un clic
// sull'intestazione sceglie la parte, il doppio clic la apre. Le strisce stanno su una sola riga,
// alte quanto la pagina; se non entrano in larghezza la riga scorre (rotella, barra o trascinamento).
Item {
    id: mixer
    required property var editor
    signal openPart(int index)
    signal chooseVoice(string id, int index, int bank, int number)   // apre la griglia dei suoni per la voce della parte
    readonly property var parts: { editor.revision; return editor.partSummary() }
    readonly property real stripW: Math.max(138, Math.min(170, (width - 6 * parts.length) / Math.max(1, parts.length)))
    // Poco spazio in altezza (1080p con ridimensionamento, finestre basse): strisce compatte,
    // e se non basta ancora la riga scorre anche in verticale.
    readonly property bool compact: strips.height < 470
    property real stripNeed: 0

    component Knob: GridLayout {
        id: kn
        columns: mixer.compact ? 2 : 1; columnSpacing: 4; rowSpacing: 0
        property string label
        property string valueText
        property int value
        property int from: 0
        property int to: 127
        property bool bipolar: false
        signal moved(int v)
        // Il cursore segue i dati solo fuori dal trascinamento
        onValueChanged: if (!sl.pressed) sl.value = value
        Layout.fillWidth: true
        Text { text: kn.label + "  " + kn.valueText; color: Theme.textDim; font.pixelSize: 11; elide: Text.ElideRight
               Layout.fillWidth: !mixer.compact; Layout.preferredWidth: mixer.compact ? 58 : -1 }
        Slider {
            id: sl
            Layout.fillWidth: true; implicitHeight: appSettings.touchMode ? 36 : (mixer.compact ? 18 : 22)
            from: kn.from; to: kn.to; stepSize: 1
            Component.onCompleted: value = kn.value
            onPressedChanged: if (!pressed) value = kn.value
            onMoved: kn.moved(Math.round(value))
            WheelStep { onStep: function(n) { kn.moved(Math.max(kn.from, Math.min(kn.to, Math.round(kn.value) + n))) } }
            readonly property real zero: kn.bipolar ? 0.5 : 0
            background: Rectangle { x: sl.leftPadding; y: sl.topPadding + sl.availableHeight / 2 - 2; width: sl.availableWidth; height: 4; radius: 2; color: Theme.track
                Rectangle { x: Math.min(sl.zero, sl.visualPosition) * parent.width; width: Math.abs(sl.visualPosition - sl.zero) * parent.width; height: 4; radius: 2; color: Theme.accent } }
            handle: Rectangle { x: sl.leftPadding + sl.visualPosition * (sl.availableWidth - width); y: sl.topPadding + sl.availableHeight / 2 - 6; width: 12; height: 12; radius: 6; color: sl.pressed ? Theme.text : Theme.textSoft }
        }
    }

    // Comandi del mixer: Voice Copier, PF Copy, reset, tutte udibili
    Flow {
        id: tools
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
        spacing: 6
        component TB: Button {
            id: tb
            property string tip: ""
            implicitHeight: 28; leftPadding: 10; rightPadding: 10
            ToolTip.visible: hovered && tip !== ""; ToolTip.text: tip; ToolTip.delay: 500
            contentItem: Text { text: tb.text; color: Theme.text; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: tb.enabled ? 1 : 0.4 }
            background: Rectangle { radius: 6; color: tb.down ? Theme.borderStrong : Theme.surface2; border.color: Theme.borderStrong }
        }
        TB { text: qsTr("Voice Copier…"); tip: qsTr("Puts a user voice or drum kit of the open library into a part, with the settings that make it sound as in Voice mode"); onClicked: copier.openFor(mixer.editor.instanceIndex) }
        TB { visible: mixer.editor.kind === "multi"; text: qsTr("Copy a performance…"); tip: qsTr("PF Copy: the four parts of a performance of the open library into four parts of the multi"); onClicked: pfCopy.open() }
        TB { visible: mixer.editor.kind === "multi"; text: qsTr("Reset"); tip: qsTr("Starting values for every part (Undo brings the multi back)"); onClicked: mixer.editor.resetMulti(false) }
        TB { visible: mixer.editor.kind === "multi"; text: qsTr("GM Reset"); tip: qsTr("Part n on channel n with GM 001, part 10 on the GM drum kit, volume 100, reverb 40 (to be checked on the instrument)"); onClicked: mixer.editor.resetMulti(true) }
        // Sempre presente (disattivato se tutte si sentono): comparendo mandava a capo la barra e il mixer
        // passava alla forma compatta a ogni S
        TB { enabled: mixer.editor.silenced.length > 0; text: qsTr("All audible"); tip: qsTr("Removes every M and S"); onClicked: mixer.editor.allAudible() }
        Text {
            height: 28; verticalAlignment: Text.AlignVCenter; color: Theme.textDim; font.pixelSize: 12
            text: mixer.editor.linked.length > 1 ? qsTr("Parts %1 move together").arg(mixer.editor.linked.map(function(i) { return mixer.editor.instanceLabels[i] }).join(", "))
                                                : qsTr("Ctrl+click a part name to move several together. M mutes; S on one or more parts plays only those. Only the instrument hears it, the data does not change.")
        }
    }

    Flickable {
        id: strips
        anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
        anchors.top: tools.bottom; anchors.topMargin: 8
        readonly property real hbar: contentWidth > width ? 12 : 0
        contentWidth: flow.implicitWidth; contentHeight: Math.max(height, mixer.stripNeed + hbar)
        flickableDirection: Flickable.AutoFlickIfNeeded
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.horizontal: ScrollBar { policy: strips.contentWidth > strips.width ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
        ScrollBar.vertical: ScrollBar { policy: strips.contentHeight > strips.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
        // la rotella del mouse scorre la riga (in verticale se è la riga a essere troppo bassa)
        WheelHandler {
            acceptedDevices: PointerDevice.Mouse
            onWheel: function(e) {
                if (strips.contentWidth > strips.width && !(e.modifiers & Qt.ShiftModifier && strips.contentHeight > strips.height))
                    strips.contentX = Math.max(0, Math.min(strips.contentWidth - strips.width, strips.contentX - e.angleDelta.y))
                else
                    strips.contentY = Math.max(0, Math.min(strips.contentHeight - strips.height, strips.contentY - e.angleDelta.y))
            }
        }
        Row {
            id: flow
            height: Math.max(strips.height - strips.hbar, mixer.stripNeed)
            spacing: 6
            Repeater {
                model: mixer.parts.length
                delegate: Rectangle {
                    id: strip
                    required property int index
                    readonly property var modelData: mixer.parts[index] || ({})
                    readonly property bool current: mixer.editor.instanceIndex === modelData.index
                    readonly property bool linked: mixer.editor.linked.indexOf(modelData.index) >= 0
                    readonly property bool isMuted: mixer.editor.muted.indexOf(modelData.index) >= 0
                    readonly property bool isSolo: mixer.editor.soloed.indexOf(modelData.index) >= 0
                    // Non si sente: M, oppure altre parti in solo (la striscia si attenua)
                    readonly property bool isSilent: mixer.editor.silenced.indexOf(modelData.index) >= 0
                    readonly property bool isOn: mixer.editor.instanceSwitches.length === 0 || mixer.editor.instanceSwitches[modelData.index] === true
                    width: mixer.stripW; height: flow.height
                    readonly property real need: col.implicitHeight + 12
                    onNeedChanged: if (index === 0) mixer.stripNeed = need
                    Component.onCompleted: if (index === 0) mixer.stripNeed = need
                    radius: 8; color: current ? Theme.selectedSoft : linked ? Theme.linkedBg : Theme.surface2
                    border.color: current ? Theme.accent : linked ? Theme.linked : Theme.border; border.width: current || linked ? 2 : 1
                    opacity: !isOn ? 0.6 : isSilent ? 0.75 : 1
                    ColumnLayout {
                        id: col
                        anchors.fill: parent; anchors.margins: 6; spacing: mixer.compact ? 3 : 4
                        // Intestazione: numero della parte e voce; un clic apre la parte
                        AbstractButton {
                            Layout.fillWidth: true; implicitHeight: mixer.compact ? 32 : 46
                            MouseArea {
                                anchors.fill: parent
                                onClicked: function(m) {
                                    if (m.modifiers & Qt.ControlModifier) mixer.editor.toggleLinked(strip.modelData.index)
                                    else if (m.modifiers & Qt.ShiftModifier) mixer.editor.linkRange(mixer.editor.instanceIndex, strip.modelData.index)
                                    else mixer.editor.instanceIndex = strip.modelData.index
                                }
                                onDoubleClicked: mixer.openPart(strip.modelData.index)
                            }
                            Accessible.name: qsTr("Part %1: %2").arg(strip.modelData.label).arg(strip.modelData.voice)
                            contentItem: Column {
                                Item {
                                    width: parent.width; height: partTitle.implicitHeight
                                    Text { id: partTitle; text: qsTr("Part %1").arg(strip.modelData.label) + (strip.modelData.channel ? "  · " + qsTr("ch %1").arg(strip.modelData.channel) : ""); color: strip.current ? Theme.accent : Theme.textSoft; font.pixelSize: 12; font.bold: true; width: parent.width - 16; elide: Text.ElideRight }
                                    // LED: la parte riceve note sul suo canale (Multi: canale di ricezione della
                                    // parte; Performance: il canale di base). Note in uscita verso lo strumento
                                    // (player, tastiera, controller) o suonate sullo strumento.
                                    Rectangle {
                                        readonly property int ch: strip.modelData.channel ? Number(strip.modelData.channel) : midi.channel
                                        readonly property bool lit: ch >= 1 && ch <= 16 && strip.isOn && (midi.activeChannels & (1 << (ch - 1))) !== 0
                                        anchors.right: parent.right; anchors.verticalCenter: partTitle.verticalCenter
                                        width: 11; height: 11; radius: 5.5
                                        color: lit ? "#7CFF6B" : Theme.ledOff
                                        border.color: lit ? "#B8FFB0" : Theme.borderStrong
                                        Accessible.role: Accessible.Indicator; Accessible.name: lit ? qsTr("Playing") : qsTr("Silent")
                                    }
                                }
                                Text { width: parent.width; text: strip.modelData.voice; color: Theme.text; font.family: Theme.mono; font.pixelSize: 12; elide: Text.ElideRight }
                                Text { visible: !mixer.compact; text: strip.modelData.bank ? strip.modelData.bank + " " + String(strip.modelData.number + 1).padStart(3, "0") : ""; color: Theme.textDim; font.pixelSize: 11 }
                            }
                            background: Rectangle { radius: 5; color: parent.hovered ? Theme.borderStrong : "transparent" }
                            ToolTip.visible: mixer.compact && hovered && strip.modelData.bank !== undefined; ToolTip.delay: 500
                            ToolTip.text: strip.modelData.bank ? strip.modelData.voice + " · " + strip.modelData.bank + " " + String(strip.modelData.number + 1).padStart(3, "0") : ""
                        }
                        // Voce… sopra Mute/Solo; nelle strisce compatte sulla stessa riga
                        GridLayout {
                        Layout.fillWidth: true
                        columns: mixer.compact ? 2 : 1; columnSpacing: 4; rowSpacing: 4
                        // Cambia la voce della parte: la griglia dei suoni, con categorie e ricerca
                        AbstractButton {
                            id: vbtn
                            Layout.fillWidth: true; implicitHeight: mixer.compact ? 22 : 24
                            Accessible.name: qsTr("Choose the voice of part %1").arg(strip.modelData.label)
                            ToolTip.visible: hovered; ToolTip.delay: 500; ToolTip.text: qsTr("Choose the voice of the part")
                            onClicked: mixer.chooseVoice(strip.modelData.voiceId, strip.modelData.index, strip.modelData.bankIndex, strip.modelData.number)
                            contentItem: IconText { text: qsTr("Voice…"); icon: "dial"; allowStack: false; iconOpacity: 1; color: Theme.text; bold: false; fontSize: 12 }
                            background: Rectangle { radius: 4; color: vbtn.hovered ? Theme.borderStrong : Theme.surface; border.color: Theme.borderStrong }
                        }
                        // Accesa (Performance: Layer Switch), Mute e Solo
                        RowLayout {
                            Layout.alignment: mixer.compact ? Qt.AlignRight : Qt.AlignHCenter; spacing: mixer.compact ? 2 : 4
                            component MS: AbstractButton {
                                id: ms
                                property bool on: false
                                property color tone: Theme.accent
                                implicitWidth: 26; implicitHeight: 22; checkable: false
                                contentItem: Text { text: ms.text; color: ms.on ? "#111" : Theme.textSoft; font.pixelSize: 12; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 4; color: ms.on ? ms.tone : Theme.surface; border.color: Theme.borderStrong }
                            }
                            MS {
                                visible: mixer.editor.kind === "performance"
                                implicitWidth: 34; text: strip.isOn ? qsTr("ON") : qsTr("OFF"); on: strip.isOn; tone: Theme.ok
                                onClicked: mixer.editor.setPartOn(strip.modelData.index, !strip.isOn)
                                Accessible.name: qsTr("Part %1 on").arg(strip.modelData.label)
                            }
                            MS { text: "M"; on: strip.isMuted; tone: Theme.orange; onClicked: mixer.editor.setMute(strip.modelData.index, !strip.isMuted); Accessible.name: qsTr("Mute part %1").arg(strip.modelData.label) }
                            MS { text: "S"; on: strip.isSolo; tone: Theme.solo; onClicked: mixer.editor.solo(strip.modelData.index); Accessible.name: qsTr("Solo part %1").arg(strip.modelData.label) }
                        }
                        }
                        Knob { label: qsTr("Pan"); valueText: strip.modelData.panText; value: strip.modelData.pan; from: strip.modelData.panMin; to: strip.modelData.panMax; bipolar: true
                               onMoved: function(v) { mixer.editor.setValue(strip.modelData.panId, strip.modelData.index, v) } }
                        Knob { label: qsTr("Rev"); valueText: strip.modelData.reverb; value: strip.modelData.reverb
                               onMoved: function(v) { mixer.editor.setValue(strip.modelData.revId, strip.modelData.index, v) } }
                        Knob { label: qsTr("Cho"); valueText: strip.modelData.chorus; value: strip.modelData.chorus
                               onMoved: function(v) { mixer.editor.setValue(strip.modelData.choId, strip.modelData.index, v) } }
                        // Volume: fader verticale centrato, con la scala e il valore modificabile
                        Item {
                            Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: mixer.compact ? 80 : 120
                            Item {
                                id: faderBox
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.top: parent.top; anchors.bottom: parent.bottom
                                width: 30 + (appSettings.touchMode ? 44 : 30)
                                // Scala: 0, 32, 64, 96, 127, allineata alla corsa del cursore
                                Repeater {
                                    model: [127, 96, 64, 32, 0]
                                    delegate: Item {
                                        required property int modelData
                                        x: 0; width: 30; height: 1
                                        y: fader.y + fader.topPadding + 6 + (1 - modelData / 127) * (fader.availableHeight - 12)
                                        Rectangle { anchors.right: parent.right; anchors.rightMargin: 2; width: 5; height: 1; color: Theme.textDim }
                                        Text { anchors.right: parent.right; anchors.rightMargin: 9; anchors.verticalCenter: parent.verticalCenter; text: modelData; color: Theme.textDim; font.pixelSize: 10 }
                                    }
                                }
                                Slider {
                                    id: fader
                                    x: 30; width: parent.width - 30
                                    anchors.top: parent.top; anchors.bottom: parent.bottom
                                    orientation: Qt.Vertical
                                    from: 0; to: 127; stepSize: 1
                                    readonly property int target: strip.modelData.volume || 0
                                    onTargetChanged: if (!pressed) value = target
                                    Component.onCompleted: value = target
                                    onPressedChanged: if (!pressed) value = target
                                    onMoved: mixer.editor.setValue(strip.modelData.volId, strip.modelData.index, Math.round(value))
                                    WheelStep { onStep: function(n) { mixer.editor.setValue(strip.modelData.volId, strip.modelData.index, Math.max(0, Math.min(127, fader.target + n))) } }
                                    Accessible.name: qsTr("Volume of part %1").arg(strip.modelData.label)
                                    background: Rectangle { x: fader.leftPadding + fader.availableWidth / 2 - 2; y: fader.topPadding + 6; width: 4; height: fader.availableHeight - 12; radius: 2; color: Theme.track
                                        Rectangle { y: fader.visualPosition * parent.height; width: 4; height: parent.height - y; radius: 2; color: Theme.accent } }
                                    handle: Rectangle { x: fader.leftPadding + fader.availableWidth / 2 - width / 2; y: fader.topPadding + fader.visualPosition * (fader.availableHeight - height); width: 24; height: 12; radius: 3; color: fader.pressed ? Theme.text : Theme.textSoft }
                                }
                            }
                        }
                        // Valore del volume: si può scrivere (0–127), Invio conferma
                        TextField {
                            id: volField
                            Layout.alignment: Qt.AlignHCenter; Layout.preferredWidth: 52
                            implicitHeight: appSettings.touchMode ? 36 : (mixer.compact ? 22 : 26)
                            topPadding: mixer.compact ? 0 : 6; bottomPadding: mixer.compact ? 0 : 6
                            horizontalAlignment: Text.AlignHCenter
                            font.family: Theme.mono; font.pixelSize: 13; color: Theme.text
                            validator: IntValidator { bottom: 0; top: 127 }
                            inputMethodHints: Qt.ImhDigitsOnly
                            readonly property int target: strip.modelData.volume || 0
                            onTargetChanged: if (!activeFocus) text = target
                            Component.onCompleted: text = target
                            onEditingFinished: {
                                var v = parseInt(text)
                                if (!isNaN(v)) mixer.editor.setValue(strip.modelData.volId, strip.modelData.index, Math.max(0, Math.min(127, v)))
                                text = strip.modelData.volume
                            }
                            Accessible.name: qsTr("Volume of part %1").arg(strip.modelData.label)
                            background: Rectangle { radius: 5; color: Theme.surface; border.color: volField.activeFocus ? Theme.accent : Theme.borderStrong }
                        }
                    }
                }
            }
        }
    }

    // ---- Voice Copier (PRF-10, MIX-06) ----
    Popup {
        id: copier
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(620, parent ? parent.width - 40 : 620); height: Math.min(560, parent ? parent.height - 40 : 560)
        modal: true; padding: 16
        Overlay.modal: Rectangle { color: Theme.scrim }
        background: DialogFrame {}
        property var sources: []
        property int chosen: -1
        property int part: 0
        property string filter: ""
        function openFor(p) { sources = mixer.editor.copierSources(); chosen = -1; part = Math.max(0, Math.min(p, mixer.parts.length - 1)); filter = ""; open() }
        readonly property var shown: sources.filter(function(s) { return filter === "" || (s.label + " " + s.name).toLowerCase().indexOf(filter.toLowerCase()) >= 0 })
        ColumnLayout {
            anchors.fill: parent; spacing: 8
            Text { text: qsTr("Voice Copier"); color: Theme.text; font.pixelSize: 17; font.bold: true }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12
                text: qsTr("The part plays the chosen user voice; the options copy what the part does not take from the voice, so that it sounds as in Voice mode. The voices come from the library open in the Librarian. To be checked on the instrument.")
            }
            TextField {
                Layout.fillWidth: true; placeholderText: qsTr("Find a voice"); color: Theme.text; placeholderTextColor: Theme.textDim
                text: copier.filter; onTextChanged: copier.filter = text
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: Theme.borderStrong }
            }
            ListView {
                id: srcList
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                model: copier.shown
                ScrollBar.vertical: ScrollBar { }
                delegate: Rectangle {
                    required property var modelData
                    width: srcList.width; height: 26; radius: 4
                    readonly property bool sel: copier.chosen >= 0 && copier.sources[copier.chosen] && copier.sources[copier.chosen].code === modelData.code && copier.sources[copier.chosen].index === modelData.index
                    color: sel ? Theme.selected : (sma.containsMouse ? Theme.surface2 : "transparent")
                    MouseArea {
                        id: sma; anchors.fill: parent; hoverEnabled: true
                        // Per codice e posizione: indexOf sull'oggetto non lo trovava (copie diverse dello stesso
                        // elenco), e «Copia» restava spento (prove dell'8/12/2026)
                        function pick() {
                            for (var k = 0; k < copier.sources.length; k++)
                                if (copier.sources[k].code === modelData.code && copier.sources[k].index === modelData.index) { copier.chosen = k; break }
                        }
                        onClicked: pick()
                        onDoubleClicked: { pick(); if (copier.chosen >= 0) copyBtn.clicked() }
                    }
                    Row {
                        anchors.verticalCenter: parent.verticalCenter; x: 6; spacing: 12
                        Text { width: 150; text: modelData.label; color: Theme.textDim; font.family: Theme.mono; font.pixelSize: 12 }
                        Text { text: modelData.name + (modelData.drum ? "   (" + qsTr("drum kit") + ")" : ""); color: Theme.text; font.family: Theme.mono }
                    }
                }
            }
            Text { visible: copier.sources.length === 0; text: qsTr("The open library has no user voices: open or fill one in the Librarian."); color: Theme.warn; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            RowLayout {
                spacing: 8
                Text { text: qsTr("Into part"); color: Theme.textSoft }
                ComboBox {
                    implicitHeight: 28
                    model: mixer.parts.map(function(p) { return p.label })
                    currentIndex: copier.part
                    onActivated: function(i) { copier.part = i }
                }
            }
            Check { id: optName; visible: mixer.editor.kind === "performance"; text: qsTr("Name and category of the voice"); checked: true }
            Check { id: optFx; text: qsTr("System effects: Reverb, Chorus and the voice's sends"); checked: true }
            Check { id: optArp; text: qsTr("Arpeggio settings"); checked: true }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button { text: qsTr("Cancel"); onClicked: copier.close() }
                Button {
                    id: copyBtn
                    text: qsTr("Copy"); enabled: copier.chosen >= 0
                    onClicked: {
                        var s = copier.sources[copier.chosen]
                        mixer.editor.copyVoice(s.code, s.index, mixer.parts[copier.part].index, optName.visible && optName.checked, optFx.checked, optArp.checked)
                        copier.close()
                    }
                }
            }
        }
    }

    // ---- PF Copy (MIX-12) ----
    Popup {
        id: pfCopy
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(560, parent ? parent.width - 40 : 560); height: Math.min(520, parent ? parent.height - 40 : 520)
        modal: true; padding: 16
        Overlay.modal: Rectangle { color: Theme.scrim }
        background: DialogFrame {}
        property var sources: []
        property int chosen: -1
        onAboutToShow: { sources = mixer.editor.performanceSources(); chosen = -1 }
        ColumnLayout {
            anchors.fill: parent; spacing: 8
            Text { text: qsTr("Copy a performance into the multi"); color: Theme.text; font.pixelSize: 17; font.bold: true }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12
                text: qsTr("Like the instrument's PF COPY job: parts 1–4 of the performance replace four parts of the multi; their MIDI channels stay. A part switched off in the performance comes with volume 0. The other parts do not change.")
            }
            ListView {
                id: pfList
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                model: pfCopy.sources
                ScrollBar.vertical: ScrollBar { }
                delegate: Rectangle {
                    required property var modelData
                    required property int index
                    width: pfList.width; height: 26; radius: 4
                    color: pfCopy.chosen === index ? Theme.selected : (pma.containsMouse ? Theme.surface2 : "transparent")
                    MouseArea { id: pma; anchors.fill: parent; hoverEnabled: true; onClicked: pfCopy.chosen = index }
                    Row {
                        anchors.verticalCenter: parent.verticalCenter; x: 6; spacing: 12
                        Text { width: 150; text: modelData.label; color: Theme.textDim; font.family: Theme.mono; font.pixelSize: 12 }
                        Text { text: modelData.name; color: Theme.text; font.family: Theme.mono }
                    }
                }
            }
            Text { visible: pfCopy.sources.length === 0; text: qsTr("The open library has no performances."); color: Theme.warn }
            RowLayout {
                spacing: 8
                Text { text: qsTr("Into parts"); color: Theme.textSoft }
                NumSpin { id: firstPart; from: 1; to: 13; value: 1; editable: true }
                Text { text: "– " + (firstPart.value + 3); color: Theme.textSoft }
                Item { Layout.fillWidth: true }
                Button { text: qsTr("Cancel"); onClicked: pfCopy.close() }
                Button {
                    text: qsTr("Copy"); enabled: pfCopy.chosen >= 0
                    onClicked: { mixer.editor.copyPerformance(pfCopy.sources[pfCopy.chosen].index, firstPart.value - 1); pfCopy.close() }
                }
            }
        }
    }
}
