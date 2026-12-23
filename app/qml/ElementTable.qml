import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Tutti gli Element insieme (prova del 23/12/2026, spunto dagli editor di J. Melas): una riga per Element,
// le stesse colonne per tutti, così si confrontano a colpo d'occhio. Le prime colonne non cambiano mai
// (Element acceso o spento, onda). Ogni cella:
//  - mouse: trascinare in orizzontale cambia il valore, la rotella un passo alla volta, un clic apre il riquadro;
//  - tocco e penna: un tocco apre il riquadro con cursore grande e pulsanti − e +.
// Gli inviluppi sono miniature: un tocco apre quell'Element nel dettaglio.
Item {
    id: table
    required property var editor
    required property var host        // PatchEditorPage: etichette, parametri non disponibili, scelta delle onde
    property var columns: []          // {kind: "value"|"range"|"env", id, low, high, page, group, label}
    signal openElement(int index)
    // Riga aperta: sotto la riga, l'inviluppo o lo scaling grande, da modificare lì
    property int openEl: -1
    property int openCol: -1
    function toggleOpen(el, col) { if (openEl === el && openCol === col) { openEl = -1; openCol = -1 } else { openEl = el; openCol = col } }
    onColumnsChanged: { openEl = -1; openCol = -1 }
    readonly property int expandH: touch ? 230 : 200
    // Fasce sopra le intestazioni (Pitch, Filter, Amp…): colonne vicine con la stessa sezione
    readonly property var spans: {
        var out = []
        for (var i = 0; i < columns.length; i++) {
            var sc = columns[i].sec || ""
            if (out.length && out[out.length - 1].sec === sc) out[out.length - 1].n++
            else out.push({ sec: sc, n: 1 })
        }
        return out
    }
    readonly property bool hasSections: columns.some(function(c) { return !!c.sec })
    signal waveRequested(int index)

    readonly property bool touch: appSettings.touchMode
    readonly property bool hasEnv: columns.some(function(c) { return c.kind === "env" })
    readonly property int rowH: hasEnv ? (touch ? 76 : 64) : (touch ? 56 : 40)
    readonly property int fixedW: (touch ? 64 : 52) + 170
    readonly property real colW: Math.max(touch ? 96 : 78, (width - fixedW - 8) / Math.max(1, columns.length))
    implicitHeight: (hasSections ? 22 : 0) + header.height + rows.implicitHeight + 8
    implicitWidth: fixedW + columns.length * (touch ? 96 : 78)

    // Solo per le prove automatiche: apre il riquadro di una cella
    function testPop(el, col) {
        var c = columns[col]
        pop.openFor({ c: c, el: el, range: c.kind === "range", width: colW, height: rowH, mapToItem: function() { return { x: fixedW + col * colW, y: 30 + (el + 1) * (rowH + 4) } } })
    }
    // Scaling: quattro punti (nota, scostamento) da C-2 a G8; prima del primo e dopo l'ultimo il valore resta
    function scalePts(c, el) {
        var out = []
        for (var i = 0; i < c.notes.length; i++) {
            var n = info(c.notes[i], el), o = info(c.offs[i], el)
            out.push({ x: n.value, y: (o.value - o.min) / Math.max(1, o.max - o.min) })
        }
        if (!out.length) return { list: [], total: 1, bip: true }
        out.unshift({ x: 0, y: out[0].y }); out.push({ x: 127, y: out[out.length - 1].y })
        return { list: out, total: 127, bip: true }
    }
    function testOpen(el, col) { toggleOpen(el, col) }
    function info(id, i) { editor.revision; return editor.paramInfo(id, i, "") }
    function isList(inf) { return inf.table !== undefined && inf.table !== "" && inf.table !== "NOTENAME" && inf.table !== "PAN" }
    function labelOf(c) {
        if (c.label) return c.label
        if (c.kind === "env") return c.group
        return host.labelOf({ id: c.kind === "range" ? c.low : c.id, name: info(c.kind === "range" ? c.low : c.id, 0).name || "" }).replace(" (low)", "")
    }

    Flickable {
        anchors.fill: parent
        contentWidth: Math.max(width, table.fixedW + table.columns.length * table.colW)
        contentHeight: height
        flickableDirection: Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        interactive: contentWidth > width

        Column {
            width: parent.width
            Row {
                visible: table.hasSections
                height: visible ? 22 : 0
                Item { width: table.fixedW; height: 1 }
                Repeater {
                    model: table.spans
                    delegate: Item {
                        required property var modelData
                        width: modelData.n * table.colW; height: 22
                        Rectangle { visible: modelData.sec !== ""; anchors.fill: parent; anchors.leftMargin: 3; anchors.rightMargin: 3; anchors.bottomMargin: 2; radius: 4; color: Theme.surface2
                            Text { anchors.centerIn: parent; text: modelData.sec; color: Theme.textSoft; font.pixelSize: 11; font.bold: true; font.letterSpacing: 0.6 } }
                    }
                }
            }
            // Intestazione
            Row {
                id: header
                height: 26
                Item { width: table.fixedW; height: parent.height
                    Text { anchors.verticalCenter: parent.verticalCenter; x: 6; text: qsTr("Element · wave"); color: Theme.textDim; font.pixelSize: 11; font.bold: true } }
                Repeater {
                    model: table.columns
                    delegate: Text {
                        required property var modelData
                        width: table.colW; height: header.height
                        text: table.labelOf(modelData); color: Theme.textDim; font.pixelSize: 11; font.bold: true
                        elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter; leftPadding: 6
                    }
                }
            }
            Column {
                id: rows
                spacing: 4
                Repeater {
                    model: table.editor.instanceLabels.length
                    delegate: Rectangle {
                        id: rowItem
                        required property int index
                        readonly property bool on: { table.editor.revision; return table.editor.instanceSwitches[index] === true }
                        width: table.fixedW + table.columns.length * table.colW; height: table.rowH + (table.openEl === index ? table.expandH : 0)
                        radius: 6
                        color: table.host.element === index ? Theme.selectedSoft : Theme.surface2
                        border.color: table.host.element === index ? Theme.accent : Theme.border
                        Row {
                            x: 2; y: 2; width: parent.width - 4; height: table.rowH - 4
                            // Element: numero e interruttore
                            AbstractButton {
                                id: elBtn
                                width: table.touch ? 60 : 48; height: parent.height
                                onClicked: table.editor.toggleInstanceSwitch(rowItem.index)
                                Accessible.name: qsTr("Element %1").arg(table.editor.instanceLabels[rowItem.index]) + " · " + (rowItem.on ? qsTr("on") : qsTr("off"))
                                ToolTip.visible: hovered; ToolTip.delay: 600; ToolTip.text: qsTr("Switches the Element on and off")
                                contentItem: Row {
                                    spacing: 6; leftPadding: 6
                                    Rectangle { anchors.verticalCenter: parent.verticalCenter; width: 10; height: 10; radius: 5; color: rowItem.on ? Theme.ok : "transparent"; border.color: rowItem.on ? Theme.ok : Theme.textDim; border.width: 1.5 }
                                    Text { anchors.verticalCenter: parent.verticalCenter; text: table.editor.instanceLabels[rowItem.index]; color: rowItem.on ? Theme.text : Theme.textDim; font.bold: true; font.strikeout: !rowItem.on; font.pixelSize: 15 }
                                }
                                background: Rectangle { radius: 5; color: elBtn.hovered ? Theme.surface : "transparent" }
                            }
                            // Onda: si sceglie dalla lista che resta aperta
                            AbstractButton {
                                id: waveBtn
                                width: 170; height: parent.height
                                readonly property var inf: table.info("41xx03", rowItem.index)
                                onClicked: table.waveRequested(rowItem.index)
                                Accessible.name: qsTr("Wave of Element %1: %2").arg(table.editor.instanceLabels[rowItem.index]).arg(String(inf.text || ""))
                                contentItem: Text { leftPadding: 6; text: String(waveBtn.inf.text || "").split("|").slice(-1)[0]; color: rowItem.on ? Theme.text : Theme.textDim; font.pixelSize: 12; elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 5; color: waveBtn.hovered ? Theme.surface : "transparent"; border.color: waveBtn.hovered ? Theme.accent : "transparent" }
                            }
                            Repeater {
                                model: table.columns
                                delegate: Loader {
                                    required property var modelData
                                    width: table.colW; height: parent.height
                                    sourceComponent: modelData.kind === "env" || modelData.kind === "scale" ? envCell : valueCell
                                    property var col: modelData
                                    property int el: rowItem.index
                                    property int colIndex: index
                                    required property int index
                                }
                            }
                        }
                        Loader {
                            active: table.openEl === rowItem.index && table.openCol >= 0
                            x: 8; y: table.rowH; width: Math.min(parent.width, table.width) - 16; height: table.expandH - 8
                            sourceComponent: expansion
                            property int el: rowItem.index
                        }
                        // Un clic sulla riga (fuori dalle celle) sceglie l'Element per il pannello e la tastiera
                        TapHandler { onTapped: table.editor.instanceIndex = rowItem.index }
                    }
                }
            }
        }
    }

    // Cella con un valore (o un intervallo): testo, barra, trascinamento col mouse, riquadro al tocco
    Component {
        id: valueCell
        Item {
            id: cell
            readonly property var c: parent ? parent.col : ({})
            readonly property int el: parent ? parent.el : 0
            readonly property bool range: c.kind === "range"
            readonly property var inf: table.info(range ? c.low : c.id, el)
            readonly property var inf2: range ? table.info(c.high, el) : ({})
            readonly property string off: table.host.unavailable({ id: c.id || "" }, el)
            readonly property real frac: inf.max > inf.min ? (inf.value - inf.min) / (inf.max - inf.min) : 0
            opacity: off !== "" ? 0.35 : 1
            Rectangle {
                anchors.fill: parent; anchors.margins: 3; radius: 5
                color: ma.containsMouse && cell.off === "" ? Theme.surface : Theme.graphBg
                border.color: pop.opened && pop.cell === cell ? Theme.accent : Theme.border
                Text {
                    anchors.fill: parent; anchors.leftMargin: 6; anchors.rightMargin: 6; anchors.bottomMargin: 4
                    text: cell.range ? String(cell.inf.text) + " – " + String(cell.inf2.text) : String(cell.inf.text || "").split("|").slice(-1)[0]
                    color: Theme.text; font.family: Theme.mono; font.pixelSize: 12; elide: Text.ElideRight
                    verticalAlignment: Text.AlignVCenter; horizontalAlignment: table.isList(cell.inf) ? Text.AlignLeft : Text.AlignRight
                }
                // Barra del valore (o dell'intervallo)
                Rectangle {
                    visible: !table.isList(cell.inf)
                    anchors.bottom: parent.bottom; anchors.bottomMargin: 3
                    x: 4 + (cell.range ? cell.frac : 0) * (parent.width - 8)
                    width: Math.max(2, (cell.range ? ((cell.inf2.value - cell.inf.value) / Math.max(1, cell.inf.max - cell.inf.min)) : cell.frac) * (parent.width - 8))
                    height: 3; radius: 1.5; color: Theme.accent
                }
            }
            MouseArea {
                id: ma
                anchors.fill: parent
                enabled: cell.off === ""
                hoverEnabled: true
                property real sx: 0; property int v0: 0; property bool dragging: false
                onPressed: function(m) { sx = m.x; v0 = cell.inf.value; dragging = false }
                onPositionChanged: function(m) {
                    // Solo col mouse vero: col dito si scorre la tabella e si tocca per aprire il riquadro
                    if (!pressed || m.source !== Qt.MouseEventNotSynthesized || cell.range || table.isList(cell.inf)) return
                    if (!dragging && Math.abs(m.x - sx) < 4) return
                    dragging = true
                    var span = cell.inf.max - cell.inf.min, per = Math.max(1, 160 / Math.max(1, span))
                    var nv = Math.max(cell.inf.min, Math.min(cell.inf.max, Math.round(v0 + (m.x - sx) / per)))
                    if (nv !== cell.inf.value) table.editor.setValue(cell.c.id, cell.el, nv)
                }
                onReleased: if (!dragging) pop.openFor(cell)
            }
            WheelStep {
                active: cell.off === "" && !cell.range
                onStep: function(n) {
                    if (table.isList(cell.inf)) {
                        var i = Math.max(0, Math.min(table.editor.tableLabels(cell.inf.table).length - 1, table.editor.tableIndex(cell.inf.table, cell.inf.value) + n))
                        table.editor.setValue(cell.c.id, cell.el, table.editor.tableValue(cell.inf.table, i))
                    } else table.editor.setValue(cell.c.id, cell.el, Math.max(cell.inf.min, Math.min(cell.inf.max, cell.inf.value + n)))
                }
            }
            ToolTip.visible: ma.containsMouse && cell.off !== ""; ToolTip.text: cell.off; ToolTip.delay: 400
            Accessible.role: Accessible.Button
            Accessible.name: table.labelOf(cell.c) + " · " + qsTr("Element %1").arg(table.editor.instanceLabels[cell.el]) + ": " + String(cell.inf.text || "")
        }
    }

    // Miniatura di un inviluppo: si guarda qui, si modifica nel dettaglio dell'Element
    Component {
        id: envCell
        AbstractButton {
            id: ec
            readonly property var c: parent ? parent.col : ({})
            readonly property int el: parent ? parent.el : 0
            readonly property int colIndex: parent ? parent.colIndex : -1
            readonly property bool opened: table.openEl === el && table.openCol === colIndex
            readonly property var params: {
                table.editor.revision
                if (c.kind !== "env") return []
                var gs = table.editor.groups(c.page, el)
                for (var i = 0; i < gs.length; i++) if (gs[i].title === c.group) return gs[i].params
                return []
            }
            onClicked: table.toggleOpen(el, colIndex)
            Accessible.name: qsTr("%1 of Element %2: open it below the row").arg(table.labelOf(c)).arg(table.editor.instanceLabels[el])
            ToolTip.visible: hovered; ToolTip.delay: 600; ToolTip.text: ec.opened ? qsTr("Close") : qsTr("Edit it below the row")
            background: Rectangle { anchors.fill: parent; anchors.margins: 3; radius: 5; color: Theme.graphBg; border.color: ec.opened || ec.hovered ? Theme.accent : Theme.border; border.width: ec.opened ? 2 : 1 }
            contentItem: Canvas {
                id: cv
                // Linea dell'inviluppo: ogni fase avanza del suo tempo e arriva al suo livello; il sustain
                // ha una larghezza fissa. PEG e FEG stanno sopra e sotto lo zero.
                readonly property var pts: ec.c.kind === "scale" ? table.scalePts(ec.c, ec.el) : envPts
                readonly property var envPts: {
                    var order = ["Init", "Hold", "Attack", "Decay 1", "Decay 2", "Decay", "Release"], m = {}, bip = false
                    for (var i = 0; i < ec.params.length; i++) {
                        var p = ec.params[i]
                        if (!p.stage || p.stage === "Sustain") continue
                        if (!m[p.stage]) m[p.stage] = {}
                        var inf = table.info(p.id, ec.el)
                        if (p.role === "Time") m[p.stage].t = inf.value
                        if (p.role === "Level") { m[p.stage].l = inf.value; m[p.stage].min = inf.min; m[p.stage].max = inf.max; if (p.offset < 0) bip = true }
                    }
                    var out = [], x = 0, last = 0
                    for (var j = 0; j < order.length; j++) {
                        var st = m[order[j]]
                        if (!st) continue
                        if (order[j] === "Release") x += 40   // sustain
                        x += st.t !== undefined ? st.t : 0
                        var lv = st.l !== undefined ? (st.l - st.min) / Math.max(1, st.max - st.min) : (order[j] === "Release" && !bip ? 0 : last)
                        if (order[j] === "Release" && st.l === undefined) lv = bip ? 0.5 : 0
                        if (out.length === 0 && order[j] !== "Init") out.push({ x: 0, y: bip ? 0.5 : 0 })
                        out.push({ x: x, y: lv }); last = lv
                        if (order[j] === "Decay 2" || order[j] === "Decay") { out.push({ x: x + 40, y: lv }); x += 0 }
                    }
                    return { list: out, total: Math.max(1, x), bip: bip }
                }
                onPtsChanged: requestPaint()
                onWidthChanged: requestPaint()
                onPaint: {
                    var c = getContext("2d"); c.reset()
                    var w = width - 12, h = height - 12, L = pts.list
                    if (pts.bip) { c.strokeStyle = Theme.grid; c.lineWidth = 1; c.beginPath(); c.moveTo(6, 6 + h / 2); c.lineTo(6 + w, 6 + h / 2); c.stroke() }
                    if (L.length < 2) return
                    c.beginPath()
                    for (var i = 0; i < L.length; i++) {
                        var px = 6 + L[i].x / pts.total * w, py = 6 + (1 - L[i].y) * h
                        if (i === 0) c.moveTo(px, py); else c.lineTo(px, py)
                    }
                    c.strokeStyle = Theme.accent; c.lineWidth = 2; c.stroke()
                    c.lineTo(6 + w, 6 + (pts.bip ? h / 2 : h)); c.lineTo(6, 6 + (pts.bip ? h / 2 : h)); c.closePath()
                    c.fillStyle = Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.15); c.fill()
                }
            }
        }
    }

    // Sotto la riga aperta: inviluppo grande da trascinare e, accanto, i suoi valori come celle
    Component {
        id: expansion
        Rectangle {
            id: ex
            readonly property int el: parent ? parent.el : 0
            readonly property var c: table.columns[table.openCol] || ({})
            readonly property var params: {
                table.editor.revision
                if (c.kind !== "env") return []
                var gs = table.editor.groups(c.page, el)
                for (var i = 0; i < gs.length; i++) if (gs[i].title === c.group) return gs[i].params
                return []
            }
            // Celle dei valori: per l'inviluppo ogni fase (tempo, livello), per lo scaling ogni punto (nota, scostamento)
            readonly property var cells: {
                var out = []
                if (c.kind === "env") {
                    // Una colonna per fase, nell'ordine del tempo: il tempo sopra, il livello sotto
                    var order = ["Init", "Hold", "Attack", "Decay 1", "Decay 2", "Decay", "Sustain", "Release"], m = {}
                    for (var i = 0; i < params.length; i++) {
                        var p = params[i]
                        if (!p.stage || (p.role !== "Time" && p.role !== "Level")) continue
                        if (!m[p.stage]) m[p.stage] = {}
                        m[p.stage][p.role] = { kind: "value", id: p.id, label: p.name }
                    }
                    for (var k = 0; k < order.length; k++) {
                        var st = m[order[k]]
                        if (!st) continue
                        out.push(st.Time || { kind: "none", label: "" })
                        out.push(st.Level || { kind: "none", label: "" })
                    }
                } else if (c.kind === "scale") {
                    for (var j = 0; j < c.notes.length; j++) {
                        out.push({ kind: "value", id: c.notes[j], label: qsTr("Point %1 · note").arg(j + 1) })
                        out.push({ kind: "value", id: c.offs[j], label: qsTr("Point %1 · offset").arg(j + 1) })
                    }
                }
                return out
            }
            radius: 8; color: Theme.surface; border.color: Theme.accent
            RowLayout {
                anchors.fill: parent; anchors.margins: 8; spacing: 10
                ColumnLayout {
                    Layout.preferredWidth: parent.width * 0.42; Layout.fillHeight: true; spacing: 4
                    RowLayout {
                        Layout.fillWidth: true
                        Text { Layout.fillWidth: true; text: table.labelOf(ex.c) + " · " + qsTr("Element %1").arg(table.editor.instanceLabels[ex.el]); color: Theme.text; font.bold: true; font.pixelSize: 13; elide: Text.ElideRight }
                        Btn2 { text: qsTr("Open in detail"); onClicked: table.openElement(ex.el) }
                        Btn2 { text: "✕"; implicitWidth: table.touch ? 44 : 30; onClicked: table.toggleOpen(-1, -1); Accessible.name: qsTr("Close") }
                    }
                    Envelope {
                        visible: ex.c.kind === "env"
                        Layout.fillWidth: true; Layout.fillHeight: true
                        editor: table.editor
                        params: table.host.currentAll(ex.params)
                        instance: ex.el
                    }
                    Canvas {
                        id: scv
                        visible: ex.c.kind === "scale"
                        Layout.fillWidth: true; Layout.fillHeight: true
                        readonly property var pts: ex.c.kind === "scale" ? table.scalePts(ex.c, ex.el) : ({ list: [] })
                        onPtsChanged: requestPaint()
                        onWidthChanged: requestPaint(); onHeightChanged: requestPaint()
                        onPaint: {
                            var g = getContext("2d"); g.reset()
                            g.fillStyle = Theme.graphBg; g.fillRect(0, 0, width, height)
                            var w = width - 16, h = height - 16, L = pts.list
                            g.strokeStyle = Theme.grid; g.beginPath(); g.moveTo(8, 8 + h / 2); g.lineTo(8 + w, 8 + h / 2); g.stroke()
                            if (L.length < 2) return
                            g.strokeStyle = Theme.accent; g.lineWidth = 2; g.beginPath()
                            for (var i = 0; i < L.length; i++) { var px = 8 + L[i].x / 127 * w, py = 8 + (1 - L[i].y) * h; if (i === 0) g.moveTo(px, py); else g.lineTo(px, py) }
                            g.stroke()
                            g.fillStyle = Theme.handle
                            for (var k = 1; k < L.length - 1; k++) { g.beginPath(); g.arc(8 + L[k].x / 127 * w, 8 + (1 - L[k].y) * h, 5, 0, Math.PI * 2); g.fill() }
                        }
                    }
                }
                // Valori: si trascinano, si toccano, si scrivono come nelle altre celle
                GridLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.alignment: Qt.AlignTop
                    flow: GridLayout.TopToBottom
                    rows: ex.c.kind === "scale" ? 2 : 2
                    columnSpacing: 4; rowSpacing: 2
                    Repeater {
                        model: ex.cells
                        delegate: ColumnLayout {
                            required property var modelData
                            Layout.fillWidth: true; spacing: 0
                            Text { Layout.fillWidth: true; text: modelData.label; color: Theme.textDim; font.pixelSize: 10; elide: Text.ElideRight; leftPadding: 4 }
                            Loader {
                                Layout.fillWidth: true; Layout.preferredHeight: table.touch ? 48 : 36
                                active: modelData.kind !== "none"
                                sourceComponent: valueCell
                                property var col: modelData
                                property int el: ex.el
                            }
                        }
                    }
                }
            }
        }
    }

    // Riquadro di modifica: grande abbastanza per il dito, con cursore, − e +, oppure la lista delle voci
    Popup {
        id: pop
        property var cell: null
        readonly property var inf: cell ? table.info(cell.range ? cell.c.low : cell.c.id, cell.el) : ({})
        readonly property var inf2: cell && cell.range ? table.info(cell.c.high, cell.el) : ({})
        readonly property bool list: cell ? table.isList(inf) : false
        function openFor(c) {
            cell = c
            var p = c.mapToItem(table, 0, c.height)
            x = Math.max(0, Math.min(table.width - width, p.x - (width - c.width) / 2))
            y = p.y + 4
            open()
            Qt.callLater(function() { if (pop.list) popList.positionViewAtIndex(popList.currentIndex, ListView.Center) })
        }
        width: table.touch ? 360 : 300
        padding: 12
        background: Rectangle { radius: 10; color: Theme.dialog; border.color: Theme.dialogBorder }
        contentItem: ColumnLayout {
            spacing: 8
            Text {
                Layout.fillWidth: true
                text: pop.cell ? qsTr("Element %1").arg(table.editor.instanceLabels[pop.cell.el]) + " · " + table.labelOf(pop.cell.c) : ""
                color: Theme.textSoft; font.pixelSize: 12; elide: Text.ElideRight
            }
            Text {
                Layout.fillWidth: true
                text: pop.cell ? (pop.cell.range ? String(pop.inf.text) + " – " + String(pop.inf2.text) : String(pop.inf.text || "").split("|").slice(-1)[0]) : ""
                color: Theme.text; font.pixelSize: 22; font.bold: true; font.family: Theme.mono; elide: Text.ElideRight
            }
            // Numeri: − cursore +
            RowLayout {
                visible: !pop.list && pop.cell !== null && !pop.cell.range
                Layout.fillWidth: true; spacing: 6
                Button { text: "−"; implicitWidth: 44; implicitHeight: 44; autoRepeat: true; onClicked: table.editor.setValue(pop.cell.c.id, pop.cell.el, Math.max(pop.inf.min, pop.inf.value - 1)); Accessible.name: qsTr("Decrease") }
                Slider {
                    Layout.fillWidth: true; implicitHeight: 44
                    from: pop.inf.min || 0; to: pop.inf.max || 1; stepSize: 1; value: pop.inf.value || 0; live: true
                    onMoved: table.editor.setValue(pop.cell.c.id, pop.cell.el, Math.round(value))
                }
                Button { text: "+"; implicitWidth: 44; implicitHeight: 44; autoRepeat: true; onClicked: table.editor.setValue(pop.cell.c.id, pop.cell.el, Math.min(pop.inf.max, pop.inf.value + 1)); Accessible.name: qsTr("Increase") }
            }
            // Intervalli: due cursori, estremo basso e alto
            Repeater {
                model: pop.cell && pop.cell.range ? [{ id: pop.cell.c.low, inf: pop.inf, label: qsTr("Low") }, { id: pop.cell.c.high, inf: pop.inf2, label: qsTr("High") }] : []
                delegate: RowLayout {
                    required property var modelData
                    Layout.fillWidth: true; spacing: 6
                    Text { text: modelData.label; color: Theme.textSoft; font.pixelSize: 12; Layout.preferredWidth: 44 }
                    Button { text: "−"; implicitWidth: 44; implicitHeight: 40; autoRepeat: true; onClicked: table.editor.setValue(modelData.id, pop.cell.el, Math.max(modelData.inf.min, modelData.inf.value - 1)) }
                    Slider {
                        Layout.fillWidth: true; implicitHeight: 40
                        from: modelData.inf.min; to: modelData.inf.max; stepSize: 1; value: modelData.inf.value; live: true
                        onMoved: table.editor.setValue(modelData.id, pop.cell.el, Math.round(value))
                    }
                    Button { text: "+"; implicitWidth: 44; implicitHeight: 40; autoRepeat: true; onClicked: table.editor.setValue(modelData.id, pop.cell.el, Math.min(modelData.inf.max, modelData.inf.value + 1)) }
                }
            }
            // Liste: tutte le voci, quella scelta in evidenza
            ListView {
                id: popList
                visible: pop.list
                Layout.fillWidth: true
                Layout.preferredHeight: visible ? Math.min(contentHeight, 300) : 0
                clip: true
                model: pop.list ? table.editor.tableLabels(pop.inf.table) : []
                currentIndex: pop.list ? table.editor.tableIndex(pop.inf.table, pop.inf.value) : -1
                delegate: AbstractButton {
                    id: li
                    required property string modelData
                    required property int index
                    width: ListView.view.width; implicitHeight: table.touch ? 44 : 30
                    onClicked: table.editor.setValue(pop.cell.c.id, pop.cell.el, table.editor.tableValue(pop.inf.table, index))
                    contentItem: Text { leftPadding: 8; text: li.modelData; color: li.index === li.ListView.view.currentIndex ? Theme.accentText : Theme.text; font.pixelSize: 13; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                    background: Rectangle { radius: 5; color: li.index === li.ListView.view.currentIndex ? Theme.accent : (li.hovered ? Theme.surface2 : "transparent") }
                }
            }
            // Scrivere il valore
            TextField {
                visible: !pop.list && pop.cell !== null && !pop.cell.range
                Layout.fillWidth: true
                placeholderText: qsTr("Type a value and press Enter")
                color: Theme.text; placeholderTextColor: Theme.textDim; font.family: Theme.mono
                inputMethodHints: Qt.ImhPreferNumbers
                background: Rectangle { radius: 5; color: Theme.surface2; border.color: Theme.border }
                onAccepted: { if (table.editor.setFromText(pop.cell.c.id, pop.cell.el, text)) text = "" }
            }
            Btn2 {
                Layout.alignment: Qt.AlignRight
                text: qsTr("Open Element %1 in detail").arg(pop.cell ? table.editor.instanceLabels[pop.cell.el] : "")
                onClicked: { var e = pop.cell.el; pop.close(); table.openElement(e) }
            }
        }
    }
    component Btn2: Button {
        id: b2
        implicitHeight: table.touch ? 44 : 30
        contentItem: Text { text: b2.text; color: Theme.accent; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { radius: 6; color: b2.hovered ? Theme.surface2 : "transparent"; border.color: Theme.border }
    }
}
