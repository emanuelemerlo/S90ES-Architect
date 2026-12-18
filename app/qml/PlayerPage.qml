import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

// MIDI Player, fase 1 (specifica 10): scaletta a sinistra, brano al centro.
Item {
    id: page

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: 32
        leftPadding: 12; rightPadding: 12
        property string iconName: ""
        contentItem: IconText { text: b.text; icon: b.iconName; allowStack: false; dark: b.primary; iconOpacity: 1; color: b.primary ? Theme.accentText : Theme.text; bold: b.primary; fontSize: 14; opacity: b.enabled ? 1 : 0.45 }
        background: Rectangle { radius: 6; color: b.primary ? Theme.accent : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.primary ? Theme.accent : Theme.borderStrong }
        ToolTip.visible: hovered && ToolTip.text !== ""
        ToolTip.delay: 500
    }
    // Comandi di riproduzione: simboli disegnati (i caratteri ⏮ ⏸ su Windows diventano emoji)
    component TBtn: AbstractButton {
        id: t
        property string kind: "play"
        property bool on: false
        property string tip: ""
        implicitWidth: 44; implicitHeight: 38
        Accessible.name: tip
        ToolTip.visible: hovered && tip !== ""
        ToolTip.text: tip
        ToolTip.delay: 500
        background: Rectangle { radius: 6; color: t.on ? Theme.accent : (t.down ? Theme.borderStrong : Theme.surface2); border.color: t.on ? Theme.accent : Theme.borderStrong; opacity: t.enabled ? 1 : 0.45 }
        contentItem: Canvas {
            id: cv
            Connections { target: Theme; function onNameChanged() { cv.requestPaint() } }   // tema cambiato
            property string k: t.kind
            property color ink: t.on ? Theme.accentText : Theme.text
            onKChanged: requestPaint()
            onInkChanged: requestPaint()
            onPaint: {
                var c = getContext("2d"), w = width, h = height, s = 13, x0 = (w - s) / 2, y0 = (h - s) / 2
                c.reset(); c.fillStyle = ink
                function tri(a, b) { c.beginPath(); c.moveTo(a, y0); c.lineTo(b, y0 + s / 2); c.lineTo(a, y0 + s); c.closePath(); c.fill() }
                if (k === "play") tri(x0 + 1, x0 + s)
                else if (k === "pause") { c.fillRect(x0 + 1, y0, 4, s); c.fillRect(x0 + s - 5, y0, 4, s) }
                else if (k === "stop") c.fillRect(x0 + 1, y0 + 1, s - 2, s - 2)
                else if (k === "start") { c.fillRect(x0, y0, 3, s); tri(x0 + s, x0 + 3) }
                else if (k === "back") { tri(x0 + s / 2, x0 - 2); tri(x0 + s + 1, x0 + s / 2) }
                else if (k === "fwd") { tri(x0 - 1, x0 + s / 2); tri(x0 + s / 2, x0 + s + 2) }
            }
        }
    }
    component Combo: ComboBox {
        id: c
        implicitHeight: 32
        contentItem: Text { leftPadding: 10; text: c.displayText; color: Theme.text; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
        background: Rectangle { radius: 6; color: Theme.surface2; border.color: c.activeFocus ? Theme.accent : Theme.borderStrong }
    }
    component Mini: AbstractButton {
        id: mb
        implicitWidth: 24; implicitHeight: 24
        contentItem: Text { text: mb.text; color: mb.hovered ? Theme.text : Theme.textDim; opacity: mb.enabled ? 1 : 0.3; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { radius: 4; color: mb.hovered && mb.enabled ? Theme.surface2 : "transparent" }
    }
    component Section: Text { color: Theme.textDim; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8; font.capitalization: Font.AllUppercase }
    component Spin: SpinBox {
        id: sp
        implicitHeight: 32
        editable: true
        palette.text: Theme.text
        palette.base: Theme.surface2
        palette.button: Theme.surface2
        palette.buttonText: Theme.text
        palette.mid: Theme.borderStrong
    }


    // Righello (misure, cambi di metro, loop A-B). Pensato anche per il tablet: si tocca per spostarsi,
    // le maniglie di A e B sono alte 44 px e si trascinano col dito; scattano alla misura più vicina.
    component Ruler: Item {
        id: rl
        implicitHeight: 100
        property real preview: -1          // posizione mostrata mentre si trascina (0..1)
        property int dragEdge: 0           // 1 = A, 2 = B
        property real dragAt: 0
        readonly property var bars: player.ruler
        readonly property int every: {
            var n = Math.max(1, bars.length - 1), steps = [1, 2, 4, 8, 16, 32, 64]
            for (var i = 0; i < steps.length; i++) if (width * steps[i] / n >= 40) return steps[i]
            return 128
        }
        readonly property real shownAt: preview >= 0 ? preview : player.progress
        // Maniglie: A a sinistra della sua linea, B a destra, così non si coprono; vicino ai bordi, dove
        // non c'è posto, si affiancano (la linea resta sulla misura giusta)
        readonly property real handleW: 40
        readonly property real aPx: (dragEdge === 1 ? dragAt : player.loopAAt) * width
        readonly property real bPx: (dragEdge === 2 ? dragAt : player.loopBAt) * width
        readonly property var handleX: {
            var w = handleW, gap = 2
            var a = Math.max(0, Math.min(width - w, aPx - w)), b = Math.max(0, Math.min(width - w, bPx))
            if (b < a + w + gap) {
                if (a + 2 * w + gap <= width) b = a + w + gap
                else { b = width - w; a = b - w - gap }
            }
            return [a, b]
        }
        Accessible.role: Accessible.Slider
        Accessible.name: qsTr("Position in the song")

        // Misure
        Item {
            id: scale
            width: parent.width; height: 34
            Repeater {
                model: rl.bars
                delegate: Item {
                    required property var modelData
                    required property int index
                    readonly property bool labelled: (modelData.bar - 1) % rl.every === 0
                    x: modelData.at * rl.width
                    visible: labelled || rl.width / Math.max(1, rl.bars.length) >= 5
                    Rectangle { y: labelled ? 18 : 26; width: 1; height: labelled ? 16 : 8; color: Theme.borderStrong }
                    Text { visible: labelled && x + 30 < rl.width; x: 3; y: 16; text: modelData.bar; color: Theme.textDim; font.pixelSize: 12; font.family: Theme.mono }
                    Text { visible: modelData.meter !== ""; x: 3; y: 0; text: modelData.meter; color: Theme.lcd; font.pixelSize: 12; font.bold: true }
                }
            }
        }
        // Barra: avanzamento, tratto del loop, testina
        Rectangle {
            id: track
            y: 36; width: parent.width; height: 14; radius: 4
            color: Theme.surface2; border.color: Theme.borderStrong
            Rectangle {
                visible: player.loaded
                x: (rl.dragEdge === 1 ? rl.dragAt : player.loopAAt) * track.width
                width: Math.max(2, ((rl.dragEdge === 2 ? rl.dragAt : player.loopBAt) - (rl.dragEdge === 1 ? rl.dragAt : player.loopAAt)) * track.width)
                height: parent.height; radius: 4
                color: Qt.rgba(0.36, 0.78, 1, player.loopOn ? 0.35 : 0.12)
            }
            Rectangle { width: rl.shownAt * track.width; height: parent.height; radius: 4; color: Qt.rgba(0.66, 0.88, 0.35, 0.35) }
            Rectangle { x: rl.shownAt * track.width - 1; y: -6; width: 3; height: parent.height + 12; radius: 1; color: Theme.lcd }
        }
        // Tocco o clic sulle misure e sulla barra: sposta la posizione
        MouseArea {
            width: parent.width; height: 52
            enabled: player.loaded
            preventStealing: true
            onPressed: function(m) { rl.preview = Math.max(0, Math.min(1, m.x / width)) }
            onPositionChanged: function(m) { if (pressed) rl.preview = Math.max(0, Math.min(1, m.x / width)) }
            onReleased: { player.seekProgress(rl.preview); rl.preview = -1 }
            onCanceled: rl.preview = -1
        }
        // Maniglie A e B
        Repeater {
            model: [1, 2]
            delegate: Rectangle {
                id: hd
                required property int modelData
                readonly property bool isA: modelData === 1
                readonly property real at: rl.dragEdge === modelData ? rl.dragAt : (isA ? player.loopAAt : player.loopBAt)
                visible: player.loaded
                width: rl.handleW; height: 44; radius: 6
                x: rl.handleX[isA ? 0 : 1]
                y: 54
                color: player.loopOn ? Theme.accent : Theme.surface2
                border.color: Theme.accent
                Accessible.role: Accessible.Button
                Accessible.name: isA ? qsTr("Loop start (A): drag to a bar") : qsTr("Loop end (B): drag to a bar")
                // Asta dalla barra alla maniglia, sulla misura (anche quando la maniglia è spostata di lato)
                Rectangle { x: hd.at * rl.width - hd.x - 1; y: -18; width: 2; height: 18; color: Theme.accent }
                Column {
                    anchors.centerIn: parent
                    Text { anchors.horizontalCenter: parent.horizontalCenter; text: hd.isA ? "A" : "B"; font.bold: true; color: player.loopOn ? Theme.accentText : Theme.text }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: rl.dragEdge === hd.modelData ? player.barAt(rl.dragAt) : (hd.isA ? player.loopA : player.loopB)
                        font.pixelSize: 11; font.family: Theme.mono; color: player.loopOn ? Theme.accentText : Theme.textDim
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -6        // un po' più grande del disegno, per il dito
                    preventStealing: true
                    onPressed: { rl.dragEdge = hd.modelData; rl.dragAt = hd.at }
                    onPositionChanged: function(m) {
                        if (!pressed) return
                        var p = mapToItem(rl, m.x, m.y)
                        rl.dragAt = Math.max(0, Math.min(1, p.x / rl.width))
                    }
                    onReleased: { player.setLoopAt(hd.isA, rl.dragAt); rl.dragEdge = 0 }
                    onCanceled: rl.dragEdge = 0
                }
            }
        }
    }

    // Suoni del brano alla prima apertura (MPL-22)
    SongSetupDialog { id: songSetup }
    Connections {
        target: player
        function onSetupChanged() {
            if (player.setupPending && !songSetup.visible) songSetup.open()
            else if (!player.setupPending && songSetup.visible) songSetup.dismiss()  // brano chiuso o scelto altrove
        }
    }

    FileDialog {
        id: openDlg
        title: qsTr("Open a MIDI file")
        nameFilters: [qsTr("MIDI files (*.mid *.MID *.midi *.smf)"), qsTr("All files (*)")]
        onAccepted: player.open(selectedFile)
    }
    FileDialog {
        id: addDlg
        title: qsTr("Add songs to the set list")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("MIDI files (*.mid *.MID *.midi *.smf)"), qsTr("All files (*)")]
        onAccepted: player.addToChain(selectedFiles)
    }
    FileDialog {
        id: saveF0Dlg
        title: qsTr("Save for the instrument (Format 0)")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "mid"
        nameFilters: [qsTr("MIDI file Format 0 (*.mid)")]
        onAccepted: player.saveFormat0(selectedFile)
    }
    FileDialog {
        id: openChainDlg
        title: qsTr("Open a set list")
        nameFilters: [qsTr("S90ES Architect set list (*.s90chain)"), qsTr("All files (*)")]
        onAccepted: player.openChain(selectedFile)
    }
    FileDialog {
        id: saveChainDlg
        title: qsTr("Save the set list")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "s90chain"
        nameFilters: [qsTr("S90ES Architect set list (*.s90chain)")]
        onAccepted: player.saveChain(selectedFile)
    }

    // Spazio = Play/Pausa quando la pagina è visibile e il fuoco non è in un campo
    Shortcut {
        sequence: "Space"
        enabled: page.visible && player.loaded
        onActivated: player.state === "playing" ? player.pause() : player.play()
    }

    // File MIDI rilasciati sulla pagina: si aprono; sulla scaletta (sopra) si aggiungono
    DropArea {
        anchors.fill: parent
        keys: ["text/uri-list"]
        onDropped: function(drop) { if (drop.hasUrls) { player.dropFiles(drop.urls, false); drop.accept(Qt.CopyAction) } }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 12

        // ---- Scaletta (MPL-13) ----
        Rectangle {
            Layout.preferredWidth: 320
            Layout.fillHeight: true
            radius: 8; color: Theme.surface; border.color: chainDrop.containsDrag ? Theme.accent : Theme.border
            DropArea {
                id: chainDrop
                anchors.fill: parent
                keys: ["text/uri-list"]
                onDropped: function(drop) { if (drop.hasUrls) { player.dropFiles(drop.urls, true); drop.accept(Qt.CopyAction) } }
            }
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 12
                spacing: 8
                RowLayout {
                    Section { text: qsTr("Set list"); Layout.fillWidth: true }
                    Btn { text: "⋯"; implicitWidth: 36; onClicked: chainMenu.popup(); Accessible.name: qsTr("Set list options") }
                    Menu {
                        id: chainMenu
                        MenuItem { text: qsTr("Open set list…"); onTriggered: openChainDlg.open() }
                        MenuItem { text: qsTr("Save set list as…"); onTriggered: saveChainDlg.open() }
                        MenuItem { text: qsTr("New set list"); onTriggered: player.newChain() }
                        MenuItem { text: qsTr("Add the demo songs"); onTriggered: player.addDemoSongs() }
                    }
                }
                Text {
                    Layout.fillWidth: true
                    text: player.chainPath ? player.chainPath.split(/[\\/]/).pop() : qsTr("Set list saved automatically")
                    color: Theme.textDim; font.pixelSize: 12; elide: Text.ElideMiddle
                }
                Text { Layout.fillWidth: true; visible: chainList.count > 0; text: player.chainTotal; color: Theme.textSoft; font.pixelSize: 12 }
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: player.chainProgress !== ""
                    spacing: 4
                    Text { Layout.fillWidth: true; text: player.chainProgress; color: Theme.text; font.pixelSize: 12; elide: Text.ElideRight }
                    Rectangle {
                        Layout.fillWidth: true; height: 6; radius: 3; color: Theme.surface2
                        Rectangle { width: parent.width * player.chainFraction; height: parent.height; radius: 3; color: Theme.lcd }
                    }
                }
                ListView {
                    id: chainList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 2
                    model: player.chain
                    delegate: Rectangle {
                        id: row
                        required property var modelData
                        required property int index
                        width: chainList.width
                        height: 44
                        radius: 6
                        color: player.chainIndex === index ? Theme.surface2 : (rma.containsMouse ? Theme.hover : "transparent")
                        border.color: player.chainIndex === index ? Theme.accent : "transparent"
                        MouseArea { id: rma; anchors.fill: parent; hoverEnabled: true; onDoubleClicked: player.playChainEntry(row.index) }
                        RowLayout {
                            anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 4
                            spacing: 6
                            Text { text: row.index + 1; color: Theme.textDim; font.family: Theme.mono; Layout.preferredWidth: 22 }
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 0
                                Text { Layout.fillWidth: true; text: row.modelData.name; color: row.modelData.exists ? Theme.text : Theme.bad; opacity: player.shuffle && row.modelData.played && player.chainIndex !== row.index ? 0.5 : 1; elide: Text.ElideRight; font.bold: player.chainIndex === row.index }
                                Text { Layout.fillWidth: true; text: row.modelData.exists ? row.modelData.setup + (row.modelData.length ? " · " + row.modelData.length : "") : qsTr("File not found"); color: Theme.textDim; font.pixelSize: 12; elide: Text.ElideRight }
                            }
                            Mini { text: "▲"; enabled: row.index > 0; onClicked: player.moveInChain(row.index, -1); Accessible.name: qsTr("Move up") }
                            Mini { text: "▼"; enabled: row.index < chainList.count - 1; onClicked: player.moveInChain(row.index, 1); Accessible.name: qsTr("Move down") }
                            Mini { text: "✕"; onClicked: player.removeFromChain(row.index); Accessible.name: qsTr("Remove from the set list") }
                        }
                    }
                    Column {
                        anchors.centerIn: parent; width: parent.width - 20
                        visible: chainList.count === 0
                        spacing: 12
                        Text {
                            width: parent.width
                            text: qsTr("Add songs to play them in order, each with its own sounds: like the Chain of the instrument's Sequence Play mode.")
                            color: Theme.textDim; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter
                        }
                        Btn { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Add the demo songs"); onClicked: player.addDemoSongs()
                              ToolTip.visible: hovered; ToolTip.delay: 500
                              ToolTip.text: qsTr("Spectrums and The Cleansing by JayB (www.jaybmusic.net), adapted to the S90 ES factory voices") }
                    }
                }
                Btn { Layout.fillWidth: true; text: qsTr("Add songs…"); onClicked: addDlg.open() }
                Check {
                    text: qsTr("Random order")
                    checked: player.shuffle
                    onToggled: player.shuffle = checked
                }
                Check {
                    text: qsTr("At the end, go to the next song")
                    checked: player.autoNext
                    onToggled: player.autoNext = checked
                }
                Check {
                    text: qsTr("Double-click starts the song")
                    checked: player.playOnOpen
                    onToggled: player.playOnOpen = checked
                }
                Text { Layout.fillWidth: true; text: player.playOnOpen ? qsTr("Double-click (or double-tap) a song to open and play it. You can also drop MIDI files here.") : qsTr("Double-click a song to open it. You can also drop MIDI files here."); color: Theme.textDim; font.pixelSize: 12; wrapMode: Text.WordWrap }
            }
        }

        // ---- Canali: mute e solo (MPL-06); il canale scelto si vede sulla tastiera (MPL-12) ----
        // Colonna verticale a tutta altezza: sotto al brano se ne vedevano solo un paio
        Rectangle {
            Layout.preferredWidth: 300
            Layout.fillHeight: true
            radius: 8; color: Theme.surface; border.color: Theme.border
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 12
                spacing: 6
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Section { text: qsTr("Channels"); Layout.fillWidth: true }
                    Btn { text: qsTr("Clear solo"); enabled: player.loaded; onClicked: player.clearSolo() }
                }
                Text { text: qsTr("Show on the keyboard"); color: Theme.textSoft; font.pixelSize: 12 }
                Combo {
                    id: kbCh
                    Layout.fillWidth: true
                    enabled: player.loaded
                    readonly property var chs: player.channels
                    model: [qsTr("No channel")].concat(chs.map(function(c) { return qsTr("Channel %1").arg(c.channel + 1) + (c.name ? " · " + c.name : "") }))
                    currentIndex: {
                        for (var i = 0; i < chs.length; i++) if (chs[i].channel === player.keyboardChannel) return i + 1
                        return 0
                    }
                    onActivated: function(i) { player.keyboardChannel = i === 0 ? -1 : chs[i - 1].channel }
                }
                ListView {
                    id: chList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    model: player.channels
                    ScrollBar.vertical: ScrollBar { }
                    delegate: Rectangle {
                        id: ch
                        required property var modelData
                        width: chList.width - 10
                        height: 46
                        color: player.keyboardChannel === ch.modelData.channel ? Theme.surface2 : "transparent"
                        radius: 4
                        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }
                        // Clic sulla riga: il canale va sulla tastiera
                        MouseArea { anchors.fill: parent; onClicked: player.keyboardChannel = ch.modelData.channel }
                        RowLayout {
                            anchors.fill: parent; anchors.leftMargin: 4; anchors.rightMargin: 2
                            spacing: 6
                            Text { text: ch.modelData.channel + 1; color: ch.modelData.audible ? Theme.text : Theme.textDim; font.family: Theme.mono; font.bold: true; Layout.preferredWidth: 22 }
                            // LED come nel mixer: il canale sta suonando (note in uscita verso lo strumento)
                            Rectangle {
                                readonly property bool lit: !player.outputAux && (midi.activeChannels & (1 << ch.modelData.channel)) !== 0
                                Layout.alignment: Qt.AlignVCenter
                                width: 11; height: 11; radius: 5.5
                                color: lit ? "#7CFF6B" : Theme.ledOff
                                border.color: lit ? "#B8FFB0" : Theme.borderStrong
                                Accessible.role: Accessible.Indicator; Accessible.name: lit ? qsTr("Playing") : qsTr("Silent")
                            }
                            ColumnLayout {
                                Layout.fillWidth: true; spacing: 1
                                Text { Layout.fillWidth: true; text: ch.modelData.name || ch.modelData.sound || "—"; color: ch.modelData.audible ? Theme.text : Theme.textDim; elide: Text.ElideRight }
                                Text { Layout.fillWidth: true; text: (ch.modelData.name && ch.modelData.sound ? ch.modelData.sound + " · " : "") + qsTr("%n note(s)", "", ch.modelData.notes); color: Theme.textDim; font.pixelSize: 11; elide: Text.ElideRight }
                            }
                            // Prova suoni: apre il catalogo, i suoni scelti vanno a questa parte del Multi
                            AbstractButton {
                                id: tryBtn
                                implicitWidth: Math.max(44, tryTx.implicitWidth + 12); implicitHeight: 24
                                readonly property bool on: catalog.partTarget === ch.modelData.channel + 1
                                text: qsTr("Try")
                                Accessible.name: qsTr("Try sounds on channel %1").arg(ch.modelData.channel + 1)
                                ToolTip.visible: hovered; ToolTip.delay: 500
                                ToolTip.text: qsTr("Opens the sound catalogue: the sounds you choose play on this channel of the song, without storing anything")
                                onClicked: win.trySoundsOnChannel(ch.modelData.channel)
                                contentItem: Text { id: tryTx; text: tryBtn.text; color: tryBtn.on ? Theme.accentText : Theme.accent; font.pixelSize: 12; font.bold: tryBtn.on; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 4; color: tryBtn.on ? Theme.accent : (tryBtn.down ? Theme.borderStrong : Theme.surface2); border.color: tryBtn.visualFocus ? Theme.text : Theme.borderStrong }
                            }
                            AbstractButton {
                                implicitWidth: 28; implicitHeight: 24
                                Accessible.name: qsTr("Mute channel %1").arg(ch.modelData.channel + 1)
                                onClicked: player.setMute(ch.modelData.channel, !ch.modelData.mute)
                                contentItem: Text { text: "M"; color: ch.modelData.mute ? "#111" : Theme.textSoft; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 4; color: ch.modelData.mute ? Theme.orange : Theme.surface2; border.color: Theme.borderStrong }
                            }
                            AbstractButton {
                                implicitWidth: 28; implicitHeight: 24
                                Accessible.name: qsTr("Solo channel %1").arg(ch.modelData.channel + 1)
                                onClicked: player.setSolo(ch.modelData.channel, !ch.modelData.solo)
                                contentItem: Text { text: "S"; color: ch.modelData.solo ? "#111" : Theme.textSoft; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 4; color: ch.modelData.solo ? Theme.solo : Theme.surface2; border.color: Theme.borderStrong }
                            }
                        }
                    }
                }
            }
        }

        // ---- Brano ----
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 2
                    Text { text: player.loaded ? player.fileName : qsTr("No song open"); color: Theme.text; font.pixelSize: 18; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                    Text { text: player.loaded ? player.songInfo : qsTr("Open a MIDI file (type 0 or 1) to play it on the S90 ES."); color: Theme.textDim; elide: Text.ElideRight; Layout.fillWidth: true }
                }
                Btn { text: qsTr("Open…"); onClicked: openDlg.open() }
                Btn { text: qsTr("Close"); enabled: player.loaded; onClicked: player.closeSong()
                      ToolTip.visible: hovered; ToolTip.delay: 500; ToolTip.text: qsTr("Stops and closes the song; the set list does not change") }
                Btn {
                    text: qsTr("Save for the instrument…"); iconName: "formato0"; enabled: player.loaded; onClicked: saveF0Dlg.open()
                    ToolTip.text: qsTr("The song as a Format 0 MIDI file, the only format the instrument's Sequence Play mode reads from a USB stick")
                }
            }

            // SysEx del file (MPL-17)
            Rectangle {
                Layout.fillWidth: true
                visible: player.loaded && player.sysexSummary !== ""
                implicitHeight: sx.implicitHeight + 20
                radius: 6
                color: player.sysexQuestion ? Qt.rgba(0.95, 0.82, 0.55, 0.12) : Theme.surface
                border.color: player.sysexQuestion ? Theme.warn : Theme.border
                RowLayout {
                    id: sx
                    anchors.fill: parent; anchors.margins: 10
                    spacing: 8
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text
                        text: player.sysexSummary + " " + (player.sysexQuestion
                              ? qsTr("Send those for the S90 ES? They change the instrument's settings or memory.")
                              : player.sysexSend ? qsTr("Those for the S90 ES are sent.") : qsTr("Those for the S90 ES are not sent."))
                    }
                    Btn { visible: player.sysexQuestion; text: qsTr("Send"); onClicked: player.answerSysex(true) }
                    Btn { visible: player.sysexQuestion; text: qsTr("Don't send"); primary: true; onClicked: player.answerSysex(false) }
                    Btn { visible: !player.sysexQuestion && player.sysexSummary.indexOf("S90 ES") >= 0; text: player.sysexSend ? qsTr("Don't send") : qsTr("Send"); onClicked: player.answerSysex(!player.sysexSend) }
                }
            }

            // Trasporto
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: transport.implicitHeight + 24
                radius: 8; color: Theme.surface; border.color: Theme.border
                ColumnLayout {
                    id: transport
                    anchors.fill: parent; anchors.margins: 12
                    spacing: 10
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        TBtn { kind: "start"; tip: qsTr("To the start"); enabled: player.loaded; onClicked: player.toStart() }
                        TBtn { kind: "back"; tip: qsTr("Previous bar"); enabled: player.loaded; onClicked: player.stepBar(-1) }
                        TBtn { kind: player.state === "playing" ? "pause" : "play"; on: player.state === "playing"; tip: player.state === "playing" ? qsTr("Pause (Space)") : qsTr("Play (Space)"); enabled: player.loaded
                               onClicked: player.state === "playing" ? player.pause() : player.play() }
                        TBtn { kind: "stop"; tip: qsTr("Stop"); enabled: player.loaded; onClicked: player.stop() }
                        TBtn { kind: "fwd"; tip: qsTr("Next bar"); enabled: player.loaded; onClicked: player.stepBar(1) }
                        Item { implicitWidth: 12 }
                        ColumnLayout {
                            spacing: 0
                            Text { text: player.positionText; color: Theme.lcd; font.family: Theme.mono; font.pixelSize: 26; font.bold: true }
                            Text { text: qsTr("bar . beat"); color: Theme.textDim; font.pixelSize: 11 }
                        }
                        Item { implicitWidth: 12 }
                        ColumnLayout {
                            spacing: 0
                            Text { text: player.timeText || "0:00 / 0:00"; color: Theme.text; font.family: Theme.mono; font.pixelSize: 16 }
                            Text { text: player.loaded ? qsTr("%1 BPM").arg(player.bpm.toFixed(1)) : ""; color: Theme.textDim; font.pixelSize: 12 }
                        }
                        Item { Layout.fillWidth: true }
                        Btn {
                            readonly property bool perf: midi.instrumentMode === "PERFORM"
                            visible: player.loaded && !player.outputAux
                            text: perf ? qsTr("Performance mixer") : qsTr("Multi mixer")
                            onClicked: win.openMixerFromPlayer(perf ? "performance" : "multi")
                            ToolTip.visible: hovered; ToolTip.delay: 500
                            ToolTip.text: qsTr("Opens the mixer of the parts in the editor, for the mode the song plays in; a bar brings you back here")
                        }
                        Btn { text: qsTr("Panic"); onClicked: player.panic(); ToolTip.text: qsTr("Silences everything: All Sound Off, All Notes Off and Reset All Controllers on the 16 channels (%1)").arg(win.keyText("Ctrl+.")) }
                    }
                    Ruler { Layout.fillWidth: true }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 10
                        Check { text: qsTr("Loop"); checked: player.loopOn; enabled: player.loaded; onToggled: player.loopOn = checked }
                        Btn { text: qsTr("A here"); enabled: player.loaded; onClicked: player.loopEdgeHere(true); ToolTip.text: qsTr("The loop starts at the current bar") }
                        Btn { text: qsTr("B here"); enabled: player.loaded; onClicked: player.loopEdgeHere(false); ToolTip.text: qsTr("The loop ends after the current bar") }
                        Btn { text: qsTr("4 bars from here"); enabled: player.loaded; onClicked: player.loopHere() }
                        Text { height: 32; verticalAlignment: Text.AlignVCenter; text: player.loaded ? qsTr("Bars %1–%2").arg(player.loopA).arg(player.loopB - 1) : ""; color: Theme.textSoft }
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 10
                        Text { height: 32; verticalAlignment: Text.AlignVCenter; text: qsTr("Tempo"); color: Theme.textSoft }
                        Slider {
                            id: tempo
                            from: 25; to: 200; stepSize: 1
                            value: player.tempoPercent
                            onMoved: player.tempoPercent = value
                            width: 160; height: 32
                            Accessible.name: qsTr("Tempo")
                        }
                        Text { height: 32; verticalAlignment: Text.AlignVCenter; text: player.tempoPercent + " %"; color: Theme.text; font.family: Theme.mono; width: 46
                               MouseArea { anchors.fill: parent; onDoubleClicked: player.tempoPercent = 100 } }
                        Text { height: 32; verticalAlignment: Text.AlignVCenter; text: qsTr("Transpose"); color: Theme.textSoft }
                        Spin { from: -24; to: 24; value: player.transpose; onValueModified: player.transpose = value }
                        // Uscita (OFF-09): lo strumento o l'uscita ausiliaria del Collegamento MIDI
                        Text { height: 32; verticalAlignment: Text.AlignVCenter; text: qsTr("Plays on"); color: Theme.textSoft }
                        Combo {
                            width: 240; height: 32
                            model: ["S90 ES", midi.auxOut !== "" ? qsTr("Other port: %1").arg(midi.auxOut) : qsTr("Other port (none chosen)")]
                            currentIndex: player.outputAux ? 1 : 0
                            onActivated: function(i) { player.outputAux = i === 1 }
                            Accessible.name: qsTr("Output of the player")
                            ToolTip.visible: hovered; ToolTip.delay: 500
                            ToolTip.text: qsTr("The other port is the auxiliary output chosen in MIDI connection: a GM module or the computer's synthesizer")
                        }
                        Check {
                            text: qsTr("Send MIDI Clock"); checked: player.clockOut; onToggled: player.clockOut = checked
                            ToolTip.visible: hovered; ToolTip.delay: 500
                            ToolTip.text: qsTr("The arpeggio follows the song's tempo when the instrument has UTILITY › MIDI › MIDI Sync set to MIDI")
                        }
                    }
                }
            }

            // Suoni del brano (MPL-18)
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: snd.implicitHeight + 24
                radius: 8; color: Theme.surface; border.color: Theme.border
                ColumnLayout {
                    id: snd
                    anchors.fill: parent; anchors.margins: 12
                    spacing: 8
                    Section { text: qsTr("Sounds of the song") }
                    // Altra porta (OFF-09): semplice player, l'etichetta lo ricorda
                    Text {
                        Layout.fillWidth: true; visible: player.outputAux; wrapMode: Text.WordWrap; color: Theme.warn; font.pixelSize: 12
                        text: midi.auxOut !== ""
                              ? qsTr("Playing on %1: a simple player. What you hear is not the S90 ES: SysEx and the instrument's sounds are not sent.").arg(midi.auxOut)
                              : qsTr("Choose the other port in MIDI connection (auxiliary output), or play on the S90 ES.")
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        enabled: !player.outputAux
                        opacity: enabled ? 1 : 0.5
                        Combo {
                            id: kind
                            Layout.preferredWidth: 300
                            Layout.minimumWidth: 300
                            model: [qsTr("Leave the instrument as it is"), qsTr("GM (Multi mode, GM System On)"), qsTr("A Multi of the instrument"), qsTr("The song's own sounds (S90 ES)")]
                            currentIndex: Math.max(0, ["none", "gm", "multi", "song"].indexOf(player.setupKind))
                            onActivated: function(i) { player.setSetup(["none", "gm", "multi", "song"][i], player.setupMulti) }
                        }
                        // Sempre al loro posto (nascondere e mostrare dentro una pagina nascosta confonde il layout):
                        // spenti finché non si sceglie un Multi
                        Text { text: "USER"; color: Theme.textSoft; opacity: player.setupKind === "multi" ? 1 : 0.4 }
                        Spin {
                            enabled: player.setupKind === "multi"
                            opacity: enabled ? 1 : 0.4
                            Layout.minimumWidth: 130
                            from: 1; to: 128; value: player.setupMulti + 1
                            onValueModified: player.setSetup("multi", value - 1)
                        }
                        Btn { text: qsTr("Set the instrument"); enabled: player.loaded && player.setupKind !== "none" && midi.online; onClicked: player.applySetup()
                              ToolTip.text: qsTr("Switches to Multi mode and selects the sounds now") }
                        Check { text: qsTr("When the song is opened"); checked: player.setupOnOpen; onToggled: player.setupOnOpen = checked }
                        Item { Layout.fillWidth: true }
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 16
                        Check { text: qsTr("Ignore the file's program changes"); checked: player.filterPrograms; onToggled: player.filterPrograms = checked
                                ToolTip.visible: hovered; ToolTip.delay: 500; ToolTip.text: qsTr("Bank Select and Program Change of the file are not sent: the parts keep the Multi's voices") }
                        Check { text: qsTr("Ignore the file's volume, pan and effect sends"); checked: player.filterMixer; onToggled: player.filterMixer = checked
                                ToolTip.visible: hovered; ToolTip.delay: 500; ToolTip.text: qsTr("CC 7, 10, 71–74, 91, 93 and 94 are not sent: the Multi's mix stays as it is") }
                        Check { text: qsTr("At Stop, put the instrument back as before the song"); checked: player.restoreOnStop; onToggled: player.restoreOnStop = checked
                                enabled: !player.outputAux; opacity: enabled ? 1 : 0.5
                                ToolTip.visible: hovered; ToolTip.delay: 500
                                ToolTip.text: qsTr("At Stop and at the end of the song, the volume, pan, effect sends, filter and voices that the song changed go back to the Multi's values; the whole Multi if the song sent SysEx. Pause keeps everything.") }
                    }
                    Text {
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                        text: qsTr("Like each step of the instrument's Chain: the song plays on a Multi. To change the sound of a part, use the Multi mixer. The settings are sent at the song's first Play or when you ask, not at every Play.")
                    }
                }
            }

            Item { Layout.fillHeight: true }  // la tastiera resta in fondo
            Keyboard {
                id: pkeys
                Layout.fillWidth: true
                Layout.preferredHeight: 72
                visible: player.keyboardChannel >= 0
                showLabels: false
                onNotePressed: function(n, v) { midi.noteOn(n, v) }
                onNoteReleased: function(n) { midi.noteOff(n) }
            }
            Connections {
                target: midi
                enabled: pkeys.visible
                function onNoteEvent(note, on, source) { pkeys.setNote(note, on, source) }
            }
            Text {
                Layout.fillWidth: true
                visible: player.message !== ""
                text: player.message
                color: Theme.textSoft
                wrapMode: Text.WordWrap
            }
        }
    }
}
