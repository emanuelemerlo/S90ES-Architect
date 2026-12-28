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
    property var columns: []          // {kind: "value"|"range"|"env"|"scale"|"switch", id, low, high, page, group, label, sec, w, common}
    property string nameHeader: qsTr("Element · wave")
    // Righe mostrate: per i Drum Kit solo i tasti con un'onda (73 tasti tutti insieme non si confrontano)
    readonly property var rowList: {
        editor.revision
        var out = []
        for (var i = 0; i < editor.instanceLabels.length; i++)
            if (editor.kind !== "drum" || Number(info("47xx00", i).value) === 1) out.push(i)
        return out
    }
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
            if (out.length && out[out.length - 1].sec === sc) out[out.length - 1].w += colWidth(columns[i])
            else out.push({ sec: sc, w: colWidth(columns[i]), common: columns[i].common || [], tip: columns[i].tip || "" })
        }
        return out
    }
    readonly property bool hasSections: columns.some(function(c) { return !!c.sec })
    // Parametri comuni di una sezione (sorgente, destinazione, profondità…): una fascia sopra le righe
    readonly property int commonCount: { var n = 0; for (var i = 0; i < columns.length; i++) n = Math.max(n, (columns[i].common || []).length); return n }
    readonly property int commonCellH: touch ? 60 : 36
    readonly property int commonH: commonCount > 0 ? commonCount * (commonCellH + 14) + 6 : 0
    signal waveRequested(int index)

    readonly property bool touch: appSettings.touchMode
    readonly property bool hasEnv: columns.some(function(c) { return c.kind === "env" })
    readonly property bool longLabels: editor.instanceLabels.some(function(l) { return String(l).length > 2 })
    readonly property int elW: (touch ? 60 : 48) + (longLabels ? 22 : 0)
    readonly property int fixedW: elW + 4 + 170
    // Larghezze: ogni colonna vale «w» unità (1 se non detto); le liste con disegno e spiegazione ne prendono di più
    // Gli inviluppi hanno le proporzioni del grafico grande (circa 3:1) e una riga bassa (E. Merlo, 23/12/2026:
    // meglio vedere tutti gli Element insieme, anche se a destra resta spazio): la colonna ha la larghezza
    // che serve al disegno, non si allarga
    readonly property real envAspect: 3
    readonly property bool hasGraph: columns.some(function(c) { return c.kind === "env" })
    readonly property int rowH: hasGraph ? (touch ? 84 : 52) : (touch ? 64 : 40)
    readonly property real graphW: (rowH - 4 - 14) * envAspect + 14
    function fixedCol(c) { return c && c.kind === "env" }
    readonly property real fixedCols: { var n = 0; for (var i = 0; i < columns.length; i++) if (fixedCol(columns[i])) n += graphW; return n }
    readonly property real units: { var n = 0; for (var i = 0; i < columns.length; i++) if (!fixedCol(columns[i])) n += columns[i].w || 1; return Math.max(1, n) }
    readonly property real minUnit: touch ? 104 : 84
    readonly property real unit: Math.max(minUnit, (width - fixedW - fixedCols - 8) / units)
    function colWidth(c) { return fixedCol(c) ? graphW : unit * ((c && c.w) || 1) }
    function colX(i) { var x = fixedW; for (var k = 0; k < i; k++) x += colWidth(columns[k]); return x }
    readonly property real rowW: { var x = fixedW; for (var k = 0; k < columns.length; k++) x += colWidth(columns[k]); return x }
    implicitHeight: (hasSections ? 22 : 0) + commonH + header.height + rows.implicitHeight + 8
    implicitWidth: fixedW + fixedCols + units * minUnit

    // Solo per le prove automatiche: apre il riquadro di una cella
    function testPop(el, col) {
        var c = columns[col]
        pop.openFor({ c: c, el: el, range: c.kind === "range", width: colWidth(c), height: rowH, mapToItem: function() { return { x: colX(col), y: 30 + (el + 1) * (rowH + 4) } } })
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
    function rowWord(i) { var w = host.tInstance; return (w.charAt(0).toUpperCase() + w.slice(1)) + " " + (editor.instanceLabels[i] || "") }
    function info(id, i) { editor.revision; return editor.paramInfo(id, i, "") }
    function isList(inf) { return inf.table !== undefined && inf.table !== "" && inf.table !== "NOTENAME" && inf.table !== "PAN" }
    function labelOf(c) {
        if (c.label) return c.label
        if (c.kind === "env") return c.group
        return host.labelOf({ id: c.kind === "range" ? c.low : c.id, name: info(c.kind === "range" ? c.low : c.id, 0).name || "" }).replace(" (low)", "")
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: Math.max(width, table.rowW)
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
                        width: modelData.w; height: 22
                        HoverHandler { id: secHover }
                        ToolTip.visible: secHover.hovered && modelData.tip !== ""; ToolTip.text: modelData.tip; ToolTip.delay: 400
                        Accessible.description: modelData.tip
                        Rectangle { visible: modelData.sec !== ""; anchors.fill: parent; anchors.leftMargin: 3; anchors.rightMargin: 3; anchors.bottomMargin: 2; radius: 4; color: Theme.surface2
                            Text { anchors.centerIn: parent; text: modelData.sec; color: Theme.textSoft; font.pixelSize: 11; font.bold: true; font.letterSpacing: 0.6 } }
                    }
                }
            }
            // Parametri comuni delle sezioni
            Row {
                visible: table.commonCount > 0
                height: table.commonH
                Item { width: table.fixedW; height: parent.height; z: 2
                    Item { x: flick.contentX; width: parent.width; height: parent.height
                        Rectangle { anchors.fill: parent; color: Theme.surface }
                        Text { anchors.bottom: parent.bottom; anchors.bottomMargin: 8; x: 6; width: parent.width - 12; text: qsTr("Common"); color: Theme.textDim; font.pixelSize: 11; font.bold: true; wrapMode: Text.WordWrap } } }
                Repeater {
                    model: table.spans
                    delegate: Column {
                        id: commonCol
                        required property var modelData
                        // altezza esplicita: una colonna vuota (sezione senza parametri comuni) alta 0 verrebbe saltata dalla Row
                        width: modelData.w; height: table.commonH; spacing: 0
                        Repeater {
                            model: commonCol.modelData.common
                            delegate: Column {
                                required property var modelData
                                width: commonCol.width
                                Text { width: parent.width; text: modelData.label || ""; color: Theme.textDim; font.pixelSize: 10; leftPadding: 6; topPadding: 4; elide: Text.ElideRight }
                                Loader {
                                    width: parent.width; height: table.commonCellH
                                    sourceComponent: valueCell
                                    property var col: modelData
                                    property int el: 0
                                }
                            }
                        }
                    }
                }
            }
            // Intestazione
            Row {
                id: header
                height: 26
                Item { width: table.fixedW; height: parent.height; z: 2
                    Item { x: flick.contentX; width: parent.width; height: parent.height
                        Rectangle { anchors.fill: parent; color: Theme.surface }
                        Text { anchors.verticalCenter: parent.verticalCenter; x: 6; text: table.nameHeader; color: Theme.textDim; font.pixelSize: 11; font.bold: true } } }
                Repeater {
                    model: table.columns
                    delegate: Text {
                        required property var modelData
                        width: table.colWidth(modelData); height: header.height
                        text: table.labelOf(modelData); color: Theme.textDim; font.pixelSize: 11; font.bold: true
                        elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter; leftPadding: 6
                    }
                }
            }
            Column {
                id: rows
                spacing: 4
                Repeater {
                    model: table.rowList
                    delegate: Rectangle {
                        id: rowItem
                        required property int modelData
                        readonly property int index: modelData
                        readonly property bool hasSwitch: { table.editor.revision; return table.editor.instanceSwitches[index] !== undefined && table.editor.instanceSwitches[index] !== null }
                        readonly property bool on: { table.editor.revision; return !hasSwitch || table.editor.instanceSwitches[index] === true }
                        width: table.rowW; height: table.rowH + (table.openEl === index ? table.expandH : 0)
                        radius: 6
                        color: table.host.element === index ? Theme.selectedSoft : Theme.surface2
                        border.color: table.host.element === index ? Theme.accent : Theme.border
                        Row {
                            x: 2; y: 2; width: parent.width - 4; height: table.rowH - 4
                            // Le prime colonne restano ferme quando si scorre in orizzontale
                            Item { width: table.fixedW - 2; height: parent.height }
                            Repeater {
                                model: table.columns
                                delegate: Loader {
                                    required property var modelData
                                    width: table.colWidth(modelData); height: parent.height
                                    sourceComponent: modelData.kind === "env" || modelData.kind === "scale" ? envCell : modelData.kind === "switch" ? switchCell : valueCell
                                    property var col: modelData
                                    property int el: rowItem.index
                                    property int colIndex: index
                                    required property int index
                                }
                            }
                        }
                        Rectangle {
                            z: 2
                            x: flick.contentX + 1; y: 1; width: table.fixedW - 1; height: table.rowH - 2
                            radius: 6
                            color: Theme.surface
                            Rectangle { anchors.fill: parent; radius: 6; color: rowItem.color }
                        Row {
                            x: 1; y: 1; width: parent.width - 2; height: parent.height - 2
                            // Element: numero e interruttore
                            AbstractButton {
                                id: elBtn
                                width: table.elW; height: parent.height
                                onClicked: if (rowItem.hasSwitch) table.editor.toggleInstanceSwitch(rowItem.index); else table.editor.instanceIndex = rowItem.index
                                Accessible.name: table.rowWord(rowItem.index) + " · " + (rowItem.on ? qsTr("on") : qsTr("off"))
                                ToolTip.visible: hovered; ToolTip.delay: 600; ToolTip.text: qsTr("Switches the Element on and off")
                                contentItem: Row {
                                    spacing: 6; leftPadding: 6
                                    Rectangle { visible: rowItem.hasSwitch; anchors.verticalCenter: parent.verticalCenter; width: 10; height: 10; radius: 5; color: rowItem.on ? Theme.ok : "transparent"; border.color: rowItem.on ? Theme.ok : Theme.textDim; border.width: 1.5 }
                                    Text { anchors.verticalCenter: parent.verticalCenter; text: table.editor.instanceLabels[rowItem.index]; color: rowItem.on ? Theme.text : Theme.textDim; font.bold: true; font.strikeout: !rowItem.on; font.pixelSize: 15 }
                                }
                                background: Rectangle { radius: 5; color: elBtn.hovered ? Theme.surface : "transparent" }
                            }
                            // Onda: si sceglie dalla lista che resta aperta
                            AbstractButton {
                                id: waveBtn
                                width: 170; height: parent.height
                                readonly property var inf: table.host.rowName(rowItem.index)
                                onClicked: table.waveRequested(rowItem.index)
                                Accessible.name: qsTr("Wave of Element %1: %2").arg(table.editor.instanceLabels[rowItem.index]).arg(String(inf.text || ""))
                                contentItem: Text { leftPadding: 6; text: String(waveBtn.inf.text || "").split("|").slice(-1)[0]; color: rowItem.on ? Theme.text : Theme.textDim; font.pixelSize: 12; elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 5; color: waveBtn.hovered ? Theme.surface : "transparent"; border.color: waveBtn.hovered ? Theme.accent : "transparent" }
                            }
                        }
                        }
                        Loader {
                            active: table.openEl === rowItem.index && table.openCol >= 0
                            x: 8 + flick.contentX; y: table.rowH; width: Math.min(parent.width, table.width) - 16; height: table.expandH - 8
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

    // Interruttore per Element (matrici: Control Set e box dell'LFO comune): un tocco o un clic lo cambia
    Component {
        id: switchCell
        AbstractButton {
            id: sw
            readonly property var c: parent ? parent.col : ({})
            readonly property int el: parent ? parent.el : 0
            readonly property var inf: table.info(c.id, el)
            readonly property bool on: inf.value === 1
            onClicked: table.editor.setValue(c.id, el, on ? 0 : 1)
            Accessible.role: Accessible.CheckBox; Accessible.checked: on
            Accessible.name: table.labelOf(c) + " · " + table.rowWord(el)
            background: Rectangle { anchors.fill: parent; anchors.margins: 3; radius: 5; color: sw.hovered ? Theme.surface : Theme.graphBg; border.color: sw.on ? Theme.accent : Theme.border }
            contentItem: Item {
                Rectangle {
                    anchors.centerIn: parent
                    width: table.touch ? 30 : 22; height: width; radius: 5
                    color: sw.on ? Theme.accent : "transparent"; border.color: sw.on ? Theme.accent : Theme.textDim; border.width: 1.5
                    Text { anchors.centerIn: parent; visible: sw.on; text: "✓"; color: Theme.accentText; font.pixelSize: table.touch ? 18 : 14; font.bold: true }
                }
            }
        }
    }

    // Cella con un valore (o un intervallo). Numeri: valore in alto e, sotto, il cursore con tutto
    // l'intervallo, lo zero se c'è e la maniglia. Liste: disegno, nome e una riga di spiegazione.
    //  - maniglia: si trascina col mouse, col dito o con la penna e il valore segue la posizione;
    //  - resto della cella: col mouse un trascinamento in orizzontale cambia il valore poco a poco;
    //  - un clic o un tocco apre il riquadro; la rotella fa un passo.
    Component {
        id: valueCell
        Item {
            id: cell
            readonly property var c: parent ? parent.col : ({})
            readonly property int el: parent ? parent.el : 0
            readonly property bool range: c.kind === "range"
            readonly property var inf: table.info(range ? c.low : c.id, el)
            readonly property var inf2: range ? table.info(c.high, el) : ({})
            readonly property bool list: table.isList(inf)
            readonly property var help: list ? optionHelp.item(optionHelp.key(inf.table, inf.name || ""), String(inf.text || "")) : ({})
            readonly property string off: table.host.unavailable({ id: c.id || "" }, el)
            function fracOf(v, i) { return i.max > i.min ? (v - i.min) / (i.max - i.min) : 0 }
            readonly property real frac: fracOf(inf.value, inf)
            readonly property real frac2: range ? fracOf(inf2.value, inf2) : 0
            // Zero al centro: pan (64) o parametri con scostamento negativo
            readonly property real zero: inf.table === "PAN" ? fracOf(64, inf)
                                       : (inf.offset < 0 ? Math.max(0, Math.min(1, fracOf(-inf.offset, inf))) : 0)
            readonly property bool centred: inf.table === "PAN" || inf.offset < 0
            opacity: off !== "" ? 0.35 : 1
            Rectangle {
                id: box
                anchors.fill: parent; anchors.margins: 3; radius: 5
                color: ma.containsMouse && cell.off === "" ? Theme.surface : Theme.graphBg
                border.color: pop.opened && pop.cell === cell ? Theme.accent : Theme.border
                // Lista: disegno, nome e spiegazione
                Row {
                    visible: cell.list
                    anchors.fill: parent; anchors.leftMargin: 6; anchors.rightMargin: 6
                    spacing: 6
                    OptionIcon { kind: cell.help.icon || ""; width: 40; height: 24; anchors.verticalCenter: parent.verticalCenter }
                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - (cell.help.icon ? 46 : 0)
                        Text { width: parent.width; text: String(cell.inf.text || "").split("|").slice(-1)[0]; color: Theme.text; font.pixelSize: 13; font.bold: true; elide: Text.ElideRight }
                        Text {
                            visible: !!cell.help.text && box.height >= 44
                            width: parent.width; text: String(cell.help.text || "").split(/[.;:]/)[0]
                            color: Theme.textSoft; font.pixelSize: 10; elide: Text.ElideRight
                        }
                    }
                }
                // Numero o intervallo. Col mouse su una riga sola (cursore a sinistra, numero a destra), così le
                // righe sono basse e a 1080p si vedono tutti gli Element con gli intervalli dei tasti; col
                // touch sopra il cursore, che resta largo
                Text {
                    id: valText
                    visible: !cell.list
                    readonly property bool inline: !table.touch
                    x: inline ? parent.width - width - 8 : 8
                    y: inline ? (parent.height - height) / 2 : 4
                    width: inline ? Math.min(implicitWidth, parent.width * (cell.range ? 0.6 : 0.42)) : parent.width - 16
                    text: cell.range ? String(cell.inf.text) + " – " + String(cell.inf2.text) : String(cell.inf.text || "")
                    color: Theme.text; font.family: Theme.mono; font.pixelSize: 13; elide: Text.ElideRight
                    horizontalAlignment: Text.AlignRight
                }
                Item {
                    id: track
                    visible: !cell.list
                    anchors.left: parent.left; anchors.leftMargin: 10
                    anchors.right: valText.inline ? valText.left : parent.right; anchors.rightMargin: valText.inline ? 10 : 10
                    y: valText.inline ? (parent.height - height) / 2 : parent.height - height - 10
                    height: 4
                    readonly property real lo: cell.range ? cell.frac : Math.min(cell.zero, cell.frac)
                    readonly property real hi: cell.range ? cell.frac2 : Math.max(cell.zero, cell.frac)
                    Rectangle { anchors.fill: parent; radius: 2; color: Theme.borderStrong }
                    Rectangle { x: track.lo * track.width; width: Math.max(2, (track.hi - track.lo) * track.width); height: parent.height; radius: 2; color: Theme.accent }
                    // Zero
                    Rectangle { visible: cell.centred; x: cell.zero * track.width - 1; y: -3; width: 2; height: 10; radius: 1; color: Theme.textDim }
                    // Maniglie (due per un intervallo)
                    Repeater {
                        model: cell.range ? [cell.frac, cell.frac2] : [cell.frac]
                        delegate: Rectangle {
                            required property real modelData
                            readonly property real d: table.touch ? 18 : 12
                            width: d; height: d; radius: d / 2
                            x: modelData * track.width - d / 2; y: (track.height - d) / 2
                            color: ma.grab ? Theme.text : Theme.handle
                            border.color: Theme.graphBg; border.width: 2
                        }
                    }
                }
            }
            MouseArea {
                id: ma
                anchors.fill: parent
                enabled: cell.off === ""
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                cursorShape: cell.list ? Qt.PointingHandCursor : Qt.SizeHorCursor
                // Sul PC un clic su un cursore imposta il valore lì e si trascina, senza aprire il riquadro
                // (28/12/2026: il riquadro rallentava; si rivaluta per il tablet). Il riquadro resta per le
                // liste, al tocco e con il tasto destro (per scrivere un valore).
                readonly property bool direct: !table.touch && !cell.list
                property real sx: 0; property int v0: 0; property bool dragging: false
                property bool grab: false          // presa la maniglia: il valore segue la posizione
                property string grabId: ""
                preventStealing: grab
                function valueAt(x, i) {
                    var p = track.mapFromItem(ma, x, 0).x / Math.max(1, track.width)
                    return Math.max(i.min, Math.min(i.max, Math.round(i.min + Math.max(0, Math.min(1, p)) * (i.max - i.min))))
                }
                onPressed: function(m) {
                    sx = m.x; v0 = cell.inf.value; dragging = false; grab = false
                    if (m.button === Qt.RightButton) return
                    if (cell.list) return
                    if (direct) {
                        var px = track.mapFromItem(ma, m.x, 0).x
                        var n1 = Math.abs(px - cell.frac * track.width), n2 = cell.range ? Math.abs(px - cell.frac2 * track.width) : 1e9
                        grab = true; dragging = true
                        grabId = cell.range ? (n2 < n1 ? cell.c.high : cell.c.low) : cell.c.id
                        var gi = grabId === cell.c.high ? cell.inf2 : cell.inf
                        var gv = valueAt(m.x, gi)
                        if (cell.range) gv = grabId === cell.c.high ? Math.max(gv, cell.inf.value) : Math.min(gv, cell.inf2.value)
                        if (gv !== gi.value) table.editor.setValue(grabId, cell.el, gv)
                        return
                    }
                    var tx = track.mapFromItem(ma, m.x, m.y), hit = table.touch ? 24 : 12
                    if (Math.abs(tx.y - track.height / 2) > hit + 6) return
                    var d1 = Math.abs(tx.x - cell.frac * track.width), d2 = cell.range ? Math.abs(tx.x - cell.frac2 * track.width) : 1e9
                    if (Math.min(d1, d2) <= hit) { grab = true; grabId = cell.range ? (d2 < d1 ? cell.c.high : cell.c.low) : cell.c.id }
                }
                onPositionChanged: function(m) {
                    if (!pressed) return
                    if (grab) {
                        var i = grabId === cell.c.high ? cell.inf2 : cell.inf
                        var nv = valueAt(m.x, i)
                        if (cell.range) nv = grabId === cell.c.high ? Math.max(nv, cell.inf.value) : Math.min(nv, cell.inf2.value)
                        dragging = true
                        if (nv !== i.value) table.editor.setValue(grabId, cell.el, nv)
                        return
                    }
                    // Col dito, fuori dalla maniglia, si scorre la tabella
                    if (m.source !== Qt.MouseEventNotSynthesized || cell.range || cell.list) return
                    if (!dragging && Math.abs(m.x - sx) < 4) return
                    dragging = true
                    var span = cell.inf.max - cell.inf.min, per = Math.max(1, 160 / Math.max(1, span))
                    var v = Math.max(cell.inf.min, Math.min(cell.inf.max, Math.round(v0 + (m.x - sx) / per)))
                    if (v !== cell.inf.value) table.editor.setValue(cell.c.id, cell.el, v)
                }
                onReleased: function(m) {
                    if (m.button === Qt.RightButton || !dragging) pop.openFor(cell)
                    grab = false
                }
                onCanceled: grab = false
            }
            WheelStep {
                active: cell.off === "" && !cell.range
                onStep: function(n) {
                    if (cell.list) {
                        var i = Math.max(0, Math.min(table.editor.tableLabels(cell.inf.table).length - 1, table.editor.tableIndex(cell.inf.table, cell.inf.value) + n))
                        table.editor.setValue(cell.c.id, cell.el, table.editor.tableValue(cell.inf.table, i))
                    } else table.editor.setValue(cell.c.id, cell.el, Math.max(cell.inf.min, Math.min(cell.inf.max, cell.inf.value + n)))
                }
            }
            ToolTip.visible: ma.containsMouse && !ma.pressed; ToolTip.delay: 600
            ToolTip.text: cell.off !== "" ? cell.off : cell.list ? String(cell.help.text || cell.inf.text || "") : String(cell.inf.minText || "") + " … " + String(cell.inf.maxText || "")
            Accessible.role: cell.list ? Accessible.Button : Accessible.Slider
            Accessible.name: table.labelOf(cell.c) + " · " + table.rowWord(cell.el) + ": " + String(cell.inf.text || "")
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
            // Stesse proporzioni del grafico grande (circa 3:1): nelle colonne larghe il disegno non si stira
            contentItem: Item {
                readonly property real gw: Math.min(width - 8, (height - 8) * table.envAspect)
                Envelope {
                    visible: ec.c.kind === "env"
                    preview: true
                    x: 4; y: 4; width: parent.gw; height: parent.height - 8
                    editor: table.editor
                    params: visible ? table.host.currentAll(ec.params) : []
                    instance: ec.el
                }
                Canvas {
                    id: scv
                    visible: ec.c.kind === "scale"
                    x: 4; y: 4; width: parent.gw; height: parent.height - 8
                    readonly property var pts: visible ? table.scalePts(ec.c, ec.el) : ({ list: [] })
                    onPtsChanged: requestPaint()
                    onWidthChanged: requestPaint(); onHeightChanged: requestPaint()
                    onPaint: {
                        var g = getContext("2d"); g.reset()
                        var w = width - 8, h = height - 8, L = pts.list
                        g.strokeStyle = Theme.grid; g.lineWidth = 1; g.beginPath(); g.moveTo(4, 4 + h / 2); g.lineTo(4 + w, 4 + h / 2); g.stroke()
                        if (L.length < 2) return
                        g.strokeStyle = Theme.accent; g.lineWidth = 2; g.beginPath()
                        for (var i = 0; i < L.length; i++) { var px = 4 + L[i].x / 127 * w, py = 4 + (1 - L[i].y) * h; if (i === 0) g.moveTo(px, py); else g.lineTo(px, py) }
                        g.stroke()
                    }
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
                        Text { Layout.fillWidth: true; text: table.labelOf(ex.c) + " · " + table.rowWord(ex.el); color: Theme.text; font.bold: true; font.pixelSize: 13; elide: Text.ElideRight }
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
        width: pop.list ? (table.touch ? 440 : 400) : (table.touch ? 360 : 300)
        margins: 8   // resta dentro la finestra
        padding: 12
        background: Rectangle { radius: 10; color: Theme.dialog; border.color: Theme.dialogBorder }
        contentItem: ColumnLayout {
            spacing: 8
            Text {
                Layout.fillWidth: true
                text: pop.cell ? table.rowWord(pop.cell.el) + " · " + table.labelOf(pop.cell.c) : ""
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
                    readonly property var help: optionHelp.item(optionHelp.key(pop.inf.table, pop.inf.name || ""), modelData)
                    readonly property bool cur: index === ListView.view.currentIndex
                    width: ListView.view.width; implicitHeight: help.text ? (table.touch ? 52 : 42) : (table.touch ? 44 : 30)
                    onClicked: table.editor.setValue(pop.cell.c.id, pop.cell.el, table.editor.tableValue(pop.inf.table, index))
                    contentItem: Row {
                        spacing: 8; leftPadding: 6
                        OptionIcon { kind: li.help.icon || ""; width: 40; height: 24; anchors.verticalCenter: parent.verticalCenter; ink: li.cur ? Theme.accentText : Theme.accent }
                        Column {
                            anchors.verticalCenter: parent.verticalCenter
                            width: li.width - (li.help.icon ? 60 : 14)
                            Text { width: parent.width; text: li.modelData; color: li.cur ? Theme.accentText : Theme.text; font.pixelSize: 13; font.bold: true; elide: Text.ElideRight }
                            Text { visible: !!li.help.text; width: parent.width; text: String(li.help.text || ""); color: li.cur ? Theme.accentText : Theme.textSoft; font.pixelSize: 11; elide: Text.ElideRight }
                        }
                    }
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
                text: qsTr("Open %1 in detail").arg(pop.cell ? table.rowWord(pop.cell.el) : "")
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
