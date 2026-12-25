import QtQuick
import QtQuick.Controls

// Schema della catena degli effetti (UX-31), come lo schema di un mixer:
//
//            ┌ Ins A ┐                ┌ Chorus ┐
//   Voice ──┤       ├──●── diretto ────────────────→ Uscita
//            └ Ins B ┘                └ Reverb ┘
//
// Insertion A e B in serie o in parallelo secondo il collegamento; dal punto ● partono le mandate a
// Chorus (sopra) e Reverb (sotto), che tornano all'uscita; Chorus→Reverb tratteggiato quando è 0.
// Dimensioni fisse, centrato nella pagina: non si allarga sugli schermi grandi.
// I blocchi spenti (Thru, Off) restano leggibili, con il bordo tratteggiato. Un clic seleziona il tipo.
Item {
    id: chain
    required property var editor
    required property var groups
    property string sourceLabel: "Voice"
    // Effetto aperto sotto lo schema (insA, insB, chorus, reverb, master); "" = tutti affiancati
    property string selectedFx: ""
    signal picked(string key)
    signal routingRequested()      // una connessione cambiata dallo schema: il riquadro Routing la mostra

    readonly property var info: {
        var r = { insA: null, insB: null, connection: -1, connParam: null, reverb: null, chorus: null,
                  reverbReturn: null, chorusReturn: null, chorusToReverb: null, master: null, masterOn: null }
        var g = groups || []
        for (var i = 0; i < g.length; i++) {
            var ps = g[i].params, kind = ""
            for (var k = 0; k < ps.length; k++) {
                var p = ps[k]
                if (p.table === "INSFX_TYPES") { if (!r.insA) r.insA = p; else r.insB = p }
                else if (p.table === "INSERT_CONNECT1") { r.connection = editor.tableIndex(p.table, p.value); r.connParam = p }
                else if (p.table === "REVERB_TYPES") { r.reverb = p; kind = "reverb" }
                else if (p.table === "CHORUS_TYPES") { r.chorus = p; kind = "chorus" }
                else if (p.table === "MASTER_FX_TYPES") { r.master = p; kind = "master" }
                else if (kind === "master" && /^enable$/i.test(p.name)) r.masterOn = p
                else if (kind !== "" && /^return$/i.test(p.name)) r[kind + "Return"] = p
                else if (kind === "chorus" && /reverb/i.test(p.name)) r.chorusToReverb = p
            }
        }
        return r
    }
    // Voce: un'insertion senza Element che ci passano non lavora (InsFX Send «thru» per tutti), anche se ha un tipo.
    // In serie, chi entra nella prima passa anche per la seconda.
    readonly property var sends: {
        editor.revision
        var r = []
        if (editor.kind !== "voice") return r
        for (var e = 0; e < 4; e++) {
            var gs = editor.groups("osc", e)
            for (var i = 0; i < gs.length; i++)
                for (var k = 0; k < gs[i].params.length; k++)
                    if (gs[i].params[k].name === "InsFX Send") r.push(gs[i].params[k].value)
        }
        return r
    }
    readonly property bool sendsKnown: sends.length > 0
    readonly property bool toA: sends.indexOf(1) >= 0
    readonly property bool toB: sends.indexOf(2) >= 0
    readonly property bool insAUnused: sendsKnown && !(toA || (bFirst && toB))
    readonly property bool insBUnused: sendsKnown && !(toB || (serial && !bFirst && toA))
    readonly property bool hasInsertion: info.insA !== null
    readonly property bool hasSystem: info.reverb !== null || info.chorus !== null
    // Master Effect di Performance e Multi: dopo il missaggio, prima dell'uscita
    readonly property bool hasMaster: info.master !== null
    readonly property bool masterOff: !info.master || isOff(info.master) || (info.masterOn !== null && info.masterOn.value === 0)
    readonly property bool parallel: info.connection === 0
    readonly property bool bFirst: info.connection === 2
    readonly property bool serial: info.insB !== null && !parallel

    function typeName(p) {
        if (!p) return ""
        var t = String(p.text).replace("|", ": ")
        var c = t.indexOf(": ")
        return c >= 0 ? t.substring(c + 2) : t
    }
    function isOff(p) { return !p || /^(thru|no effect|off|---)$/i.test(typeName(p).trim()) }

    // ---- Geometria fissa ----
    readonly property int bw: 150          // blocco effetto
    readonly property int bh: 46
    readonly property int tw: 84           // sorgente e uscita
    readonly property int gap: 34
    readonly property int h: 156
    readonly property int mid: h / 2
    readonly property int insX: tw + gap
    readonly property int insEnd: !hasInsertion ? tw : serial ? insX + 2 * bw + gap : insX + bw
    readonly property int busX: insEnd + gap
    readonly property int sysX: busX + gap + 10
    readonly property int mixX: (hasSystem ? sysX + bw : busX) + gap + 16   // dove si riuniscono diretto e ritorni
    readonly property int mfxX: mixX + gap
    readonly property int outX: hasMaster ? mfxX + bw + gap : mixX
    readonly property int diagramWidth: outX + tw
    readonly property real x0: Math.max(0, (width - diagramWidth) / 2)

    visible: hasInsertion || hasSystem || hasMaster
    implicitHeight: visible ? h + 8 : 0

    // Vista: un effetto alla volta (quello scelto nello schema) o tutti affiancati per confrontarli.
    // Due pulsanti come «Una parte / Tutte le parti», non un link poco visibile (24/12/2026)
    Row {
        anchors.right: parent.right; anchors.top: parent.top
        spacing: 4
        Repeater {
            model: [{ all: false, label: qsTr("One effect") }, { all: true, label: qsTr("All effects") }]
            delegate: AbstractButton {
                id: vb
                required property var modelData
                readonly property bool on: (chain.selectedFx === "") === modelData.all
                implicitWidth: vbt.implicitWidth + 28; implicitHeight: appSettings.touchMode ? 40 : 30
                onClicked: if (!on) chain.picked(modelData.all ? "" : "insA")
                Accessible.role: Accessible.RadioButton; Accessible.name: modelData.label; Accessible.checked: on
                ToolTip.visible: hovered; ToolTip.delay: 500
                ToolTip.text: modelData.all ? qsTr("All the effects side by side, to compare them.") : qsTr("Only the effect chosen in the diagram: click a block to change it.")
                background: Rectangle { radius: 6; color: vb.on ? Theme.accent : (vb.hovered ? Theme.surface2 : Theme.surface); border.color: vb.on ? Theme.accent : Theme.borderStrong }
                contentItem: Text { id: vbt; text: vb.modelData.label; color: vb.on ? Theme.accentText : Theme.text; font.pixelSize: 13; font.bold: vb.on; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
            }
        }
    }

    readonly property rect rA: !info.insB ? Qt.rect(insX, mid - bh / 2, bw, bh)
                             : parallel ? Qt.rect(insX, mid - bh - 6, bw, bh)
                             : Qt.rect(bFirst ? insX + bw + gap : insX, mid - bh / 2, bw, bh)
    readonly property rect rB: parallel ? Qt.rect(insX, mid + 6, bw, bh)
                             : Qt.rect(bFirst ? insX : insX + bw + gap, mid - bh / 2, bw, bh)
    readonly property rect rChorus: Qt.rect(sysX, 4, bw, bh)
    readonly property rect rReverb: Qt.rect(sysX, h - bh - 4, bw, bh)

    onInfoChanged: wires.requestPaint()
    onDiagramWidthChanged: wires.requestPaint()

    Item {
        id: diagram
        x: chain.x0; width: chain.diagramWidth; height: chain.h

        Canvas {
            id: wires
            Connections { target: Theme; function onNameChanged() { wires.requestPaint() } }   // tema cambiato
            anchors.fill: parent
            onPaint: {
                var ctx = getContext("2d"); ctx.reset()
                var on = String(Theme.accent), off = String(Theme.textDim)
                function line(pts, active, dashed) {
                    ctx.strokeStyle = active ? on : off; ctx.lineWidth = 2
                    ctx.setLineDash(dashed ? [5, 4] : [])
                    ctx.beginPath(); ctx.moveTo(pts[0], pts[1])
                    for (var i = 2; i < pts.length; i += 2) ctx.lineTo(pts[i], pts[i + 1])
                    ctx.stroke(); ctx.setLineDash([])
                }
                function head(x, y, active) {  // freccia verso destra
                    ctx.fillStyle = active ? on : off
                    ctx.beginPath(); ctx.moveTo(x, y); ctx.lineTo(x - 8, y - 5); ctx.lineTo(x - 8, y + 5); ctx.closePath(); ctx.fill()
                }
                function headDown(x, y, active) {
                    ctx.fillStyle = active ? on : off
                    ctx.beginPath(); ctx.moveTo(x, y); ctx.lineTo(x - 5, y - 8); ctx.lineTo(x + 5, y - 8); ctx.closePath(); ctx.fill()
                }
                var i = chain.info, m = chain.mid, a = chain.rA, b = chain.rB
                // Sorgente → insertion → punto di mandata
                if (!chain.hasInsertion) {
                    line([chain.tw, m, chain.busX, m], true)
                } else if (!i.insB || chain.serial) {
                    var f = i.insB ? (chain.bFirst ? b : a) : a, s = i.insB ? (chain.bFirst ? a : b) : null
                    line([chain.tw, m, f.x, m], true); head(f.x, m, true)
                    if (s) { line([f.x + f.width, m, s.x, m], true); head(s.x, m, true) }
                    var last = s ? s : f
                    line([last.x + last.width, m, chain.busX, m], true)
                } else {
                    var sx = chain.tw + chain.gap / 2, mx = chain.insEnd + chain.gap / 2
                    var ya = a.y + a.height / 2, yb = b.y + b.height / 2
                    line([chain.tw, m, sx, m], true)
                    line([sx, ya, sx, yb], true)
                    line([sx, ya, a.x, ya], true); head(a.x, ya, true)
                    line([sx, yb, b.x, yb], true); head(b.x, yb, true)
                    line([a.x + a.width, ya, mx, ya, mx, yb, b.x + b.width, yb], true)
                    line([mx, m, chain.busX, m], true)
                }
                // Diretto all'uscita (attraverso il Master Effect, se c'è)
                if (chain.hasMaster) {
                    line([chain.busX, m, chain.mfxX, m], true); head(chain.mfxX, m, true)
                    line([chain.mfxX + chain.bw, m, chain.outX, m], true); head(chain.outX, m, true)
                } else {
                    line([chain.busX, m, chain.outX, m], true); head(chain.outX, m, true)
                }
                // Mandate e ritorni degli effetti di sistema
                if (chain.hasSystem) {
                    var c = chain.rChorus, r = chain.rReverb, rx = chain.mixX - 16
                    if (i.chorus) {
                        var yc = c.y + c.height / 2, cOn = !chain.isOff(i.chorus)
                        line([chain.busX, m, chain.busX, yc, c.x, yc], cOn); head(c.x, yc, cOn)
                        line([c.x + c.width, yc, rx, yc, rx, m], cOn)
                    }
                    if (i.reverb) {
                        var yr = r.y + r.height / 2, rOn = !chain.isOff(i.reverb)
                        line([chain.busX, m, chain.busX, yr, r.x, yr], rOn); head(r.x, yr, rOn)
                        line([r.x + r.width, yr, rx, yr, rx, m], rOn)
                    }
                    if (i.chorus && i.reverb && i.chorusToReverb) {
                        var cr = i.chorusToReverb.value > 0 && !chain.isOff(i.chorus) && !chain.isOff(i.reverb)
                        var x = c.x + c.width - 24
                        line([x, c.y + c.height, x, r.y], cr, !cr); headDown(x, r.y, cr)
                    }
                }
                ctx.fillStyle = on; ctx.beginPath(); ctx.arc(chain.busX, m, 4, 0, 2 * Math.PI); ctx.fill()
            }
        }

        component Pill: AbstractButton {
            id: pill
            property string tip: ""
            implicitWidth: pillT.implicitWidth + 18
            implicitHeight: appSettings.touchMode ? 40 : 26
            hoverEnabled: true
            Accessible.role: Accessible.Button; Accessible.name: text; Accessible.description: tip
            ToolTip.visible: hovered; ToolTip.delay: 500; ToolTip.text: tip
            background: Rectangle { radius: height / 2; color: pill.hovered ? Theme.selectedSoft : Theme.surface2; border.color: pill.hovered ? Theme.accent : Theme.borderStrong }
            contentItem: Text { id: pillT; text: pill.text; color: Theme.text; font.pixelSize: 12; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        }
        component Terminal: Rectangle {
            property string label: ""
            width: chain.tw; height: chain.bh; y: chain.mid - chain.bh / 2
            radius: 6; color: Theme.surface2; border.color: Theme.borderStrong
            Text { anchors.centerIn: parent; text: parent.label; color: Theme.text; font.pixelSize: 13; font.bold: true }
        }
        component Node: AbstractButton {
            id: node
            property var param: null
            property rect r: Qt.rect(0, 0, 0, 0)
            property string title: ""
            property string extra: ""
            property string key: ""
            property bool unused: false          // insertion senza Element che ci passano
            readonly property bool off: chain.isOff(param) || unused
            readonly property bool current: param !== null && chain.selectedFx === key
            visible: param !== null
            x: r.x; y: r.y; width: r.width; height: r.height
            // un clic apre sotto l'editor di questo effetto (e ne sceglie il tipo, per la guida)
            onClicked: if (param) { chain.picked(key); chain.editor.selected = param.id }
            Accessible.name: title + ": " + chain.typeName(param)
            ToolTip.visible: hovered; ToolTip.delay: 500
            ToolTip.text: title + ": " + chain.typeName(param) + (unused ? "\n" + qsTr("No Element goes through it: InsFX Send is thru (or the other insertion) for all of them.") : "")
            // Il blocco aperto sotto è pieno, come un pulsante scelto (24/12/2026: col solo bordo si notava poco)
            background: Rectangle {
                radius: 6
                color: node.current ? Theme.accent : (node.hovered ? Theme.surface2 : Theme.surface)
                border.color: node.current ? Theme.accent : !node.off ? Theme.textSoft : Theme.borderStrong
                border.width: 1
            }
            contentItem: Column {
                leftPadding: 10; rightPadding: 8; topPadding: 6; spacing: 1
                Text {
                    width: node.width - 18; elide: Text.ElideRight
                    text: node.title + (node.extra !== "" ? "  ·  " + node.extra : "")
                    color: node.current ? Theme.accentText : Theme.textSoft; font.pixelSize: 12; font.bold: true
                }
                Text {
                    width: node.width - 18; elide: Text.ElideRight
                    text: node.unused && !chain.isOff(node.param) ? qsTr("%1 · not used").arg(chain.typeName(node.param)) : node.off ? qsTr("off") : chain.typeName(node.param)
                    color: node.current ? Theme.accentText : node.off ? Theme.textSoft : Theme.text; font.pixelSize: 14; font.bold: !node.off; font.italic: node.off
                }
            }
        }

        Terminal { x: 0; label: chain.sourceLabel }
        Terminal { x: chain.outX; label: qsTr("Output") }
        Node { param: chain.info.insA; r: chain.rA; title: qsTr("Insertion A"); key: "insA"; unused: chain.insAUnused }
        Node { param: chain.info.insB; r: chain.rB; title: qsTr("Insertion B"); key: "insB"; unused: chain.insBUnused }
        Node {
            param: chain.info.chorus; r: chain.rChorus; title: qsTr("Chorus"); key: "chorus"
            extra: chain.info.chorusReturn ? qsTr("return %1").arg(chain.info.chorusReturn.text) : ""
        }
        Node {
            param: chain.info.reverb; r: chain.rReverb; title: qsTr("Reverb"); key: "reverb"
            extra: chain.info.reverbReturn ? qsTr("return %1").arg(chain.info.reverbReturn.text) : ""
        }
        AbstractButton {
            id: mfx
            visible: chain.hasMaster
            x: chain.mfxX; y: chain.mid - chain.bh / 2; width: chain.bw; height: chain.bh
            readonly property bool current: chain.info.master !== null && chain.selectedFx === "master"
            onClicked: if (chain.info.master) { chain.picked("master"); chain.editor.selected = chain.info.master.id }
            Accessible.name: qsTr("Master Effect") + ": " + chain.typeName(chain.info.master)
            background: Rectangle {
                radius: 6
                color: mfx.current ? Theme.accent : (mfx.hovered ? Theme.surface2 : Theme.surface)
                border.color: mfx.current ? Theme.accent : !chain.masterOff ? Theme.textSoft : Theme.borderStrong
                border.width: 1
            }
            contentItem: Column {
                leftPadding: 10; rightPadding: 8; topPadding: 6; spacing: 1
                Text { width: mfx.width - 18; elide: Text.ElideRight; text: qsTr("Master Effect"); color: mfx.current ? Theme.accentText : Theme.textSoft; font.pixelSize: 12; font.bold: true }
                Text { width: mfx.width - 18; elide: Text.ElideRight; text: chain.masterOff ? qsTr("off") : chain.typeName(chain.info.master)
                       color: mfx.current ? Theme.accentText : chain.masterOff ? Theme.textSoft : Theme.text; font.pixelSize: 14; font.bold: !chain.masterOff; font.italic: chain.masterOff }
            }
        }
        // Connessioni modificabili dallo schema (25/12/2026): pastiglie con l'aspetto di un pulsante.
        // Collegamento delle insertion: un clic passa al successivo (parallelo, A → B, B → A).
        Pill {
            visible: chain.info.insB !== null && chain.info.connParam !== null
            x: chain.insX; y: chain.parallel ? chain.h - height + 2 : chain.mid + chain.bh / 2 + 4
            text: chain.parallel ? qsTr("A and B in parallel") : chain.bFirst ? qsTr("B → A") : qsTr("A → B")
            tip: qsTr("How Insertion A and B are connected. Click for the next way.")
            onClicked: {
                var p = chain.info.connParam
                chain.editor.setValue(p.id, 0, p.value >= p.max ? p.min : p.value + 1)
                chain.routingRequested()
            }
        }
        // Chorus → Reverb: quanto del chorus va nel reverb; un clic apre il cursore
        Pill {
            id: crPill
            visible: chain.info.chorus !== null && chain.info.reverb !== null && chain.info.chorusToReverb !== null
            x: chain.rChorus.x + chain.rChorus.width - 24 - width / 2
            y: chain.mid - height / 2
            text: chain.info.chorusToReverb ? "↓ " + chain.info.chorusToReverb.text : ""
            tip: qsTr("How much of the chorus goes into the reverb. Click to change it.")
            onClicked: crPop.open()
            Popup {
                id: crPop
                y: crPill.height + 4; x: -60
                padding: 10
                background: Rectangle { radius: 8; color: Theme.surface2; border.color: Theme.borderStrong }
                contentItem: Column {
                    spacing: 6
                    Text { text: qsTr("Chorus → Reverb"); color: Theme.textSoft; font.pixelSize: 12; font.bold: true }
                    Row {
                        spacing: 8
                        Slider {
                            id: crSlider
                            width: 180
                            from: chain.info.chorusToReverb ? chain.info.chorusToReverb.min : 0
                            to: chain.info.chorusToReverb ? chain.info.chorusToReverb.max : 127
                            stepSize: 1
                            value: chain.info.chorusToReverb ? chain.info.chorusToReverb.value : 0
                            onMoved: if (chain.info.chorusToReverb) chain.editor.setValue(chain.info.chorusToReverb.id, 0, Math.round(value))
                            Accessible.name: qsTr("Chorus → Reverb")
                        }
                        Text { anchors.verticalCenter: parent.verticalCenter; text: chain.info.chorusToReverb ? chain.info.chorusToReverb.text : ""; color: Theme.text; font.pixelSize: 13; width: 30 }
                    }
                }
            }
        }
        Text {
            visible: chain.hasSystem
            x: chain.busX + 10; y: chain.mid - 17
            text: qsTr("dry"); color: Theme.textSoft; font.pixelSize: 12
        }
    }
}
