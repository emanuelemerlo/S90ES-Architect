import QtQuick

// Curva di risposta teorica del filtro o dell'equalizzatore (revisione 3/12, bug 15).
// Non è una misura dello strumento: la forma viene dal tipo di filtro (pendenza, risonanza) o
// dalle bande dell'EQ. Ogni banda ha un punto da trascinare: in orizzontale la frequenza, in
// verticale il guadagno (o la risonanza per il filtro). I valori passano per l'editor come quelli
// degli slider, quindi grafico e slider restano sempre uguali.
Item {
    id: rc
    required property var editor
    required property int instance
    property string mode: "filter"      // "filter", "eq", "meq"
    property var params: []             // filtro ed EQ: parametri del gruppo con i valori attuali
    property var bands: []              // meq: [{title, params}]
    implicitHeight: 120

    readonly property real fMin: 20
    readonly property real fMax: 20000
    readonly property real dbRange: mode === "filter" ? 30 : 15
    readonly property real padX: 10
    readonly property real padY: 8

    function byName(list, names) {
        for (var i = 0; i < list.length; i++) if (names.indexOf(list[i].name) >= 0) return list[i]
        return null
    }
    function byTable(list, t) { for (var i = 0; i < list.length; i++) if (list[i].table === t) return list[i]; return null }
    function norm(p) { return p ? (p.value - p.min) / Math.max(1, p.max - p.min) : 0 }

    // Frequenza di un parametro: da tabella (EQFrequency in kHz, TABLE_3 in Hz o «1.0k») o, per il
    // cutoff senza tabella, una scala esponenziale 20 Hz – 20 kHz (teorica)
    function freqOf(p) {
        if (!p) return 1000
        if (p.table === "EQFrequency" || p.table === "TABLE_3") {
            var t = String(p.text || "")
            var k = t.indexOf("k") >= 0
            var n = parseFloat(t)
            if (isNaN(n)) return 1000
            // «0.014» (kHz, valori bassi), «212.5» (Hz), «12.9k»
            return k ? n * 1000 : (n < 1 ? n * 1000 : n)
        }
        return fMin * Math.pow(fMax / fMin, norm(p))
    }
    function gainOf(p) {
        if (!p) return 0
        var center = p.offset < 0 ? -p.offset : (p.min + p.max) / 2
        var half = Math.max(1, p.max - center)
        return (p.value - center) / half * 12
    }
    function xOf(f) { return padX + Math.log(f / fMin) / Math.log(fMax / fMin) * (width - 2 * padX) }
    function fOfX(x) { return fMin * Math.pow(fMax / fMin, (x - padX) / Math.max(1, width - 2 * padX)) }
    function yOf(db) { return padY + (1 - (db + dbRange) / (2 * dbRange)) * (height - 2 * padY) }

    // ---- Modello delle bande ----
    readonly property var model: {
        var m = { curves: [], handles: [] }
        if (mode === "filter") {
            var type = byTable(params, "FILTERS")
            var cut = byName(params, ["Cutoff"]), reso = byName(params, ["Reso"])
            var hpf = byName(params, ["HPF", "HPF Cutoff"]), gain = byName(params, ["Gain"])
            var t = type ? String(type.text) : (cut && hpf ? "LPF12+HPF" : "LPF12")
            m.type = t
            m.fc = freqOf(cut)
            m.q = reso ? norm(reso) : 0
            // Il passa alto aggiuntivo c'è solo con LPF12 e LPF6 (manuale, Filter: HPFCutoff); i tasti dei
            // drum kit (nessun tipo) hanno sempre LPF e HPF
            m.hpf = hpf && (!type || t === "LPF12" || t === "LPF6") ? freqOf(hpf) : 0
            m.gain = gain ? gainOf(gain) : 0
            // BPFw: il parametro è la larghezza della banda, non la risonanza (manuale, Resonance/Width)
            m.width = t === "BPFw"
            if (cut) m.handles.push({ x: cut, y: reso, f: m.fc, db: (reso && !m.width && t !== "LPF6" ? m.q * 18 : 0), label: t })
            if (hpf && m.hpf) m.handles.push({ x: hpf, y: null, f: m.hpf, db: 0, label: "HPF" })
        } else if (mode === "eq") {
            var et = byName(params, ["EQ Type"])
            var ty = et ? String(et.text) : "EQ L/H"
            m.type = ty
            var lf = byName(params, ["Low Freq"]), lg = byName(params, ["Low Gain"])
            var hf = byName(params, ["Hi Freq"]), hg = byName(params, ["Hi Gain"])
            var mf = byName(params, ["Mid Freq"]), mg = byName(params, ["Mid Gain"]), mq = byName(params, ["Mid Q"])
            var rs = byName(params, ["Reso"])
            if (ty === "thru") return m
            if (ty.indexOf("Boost") === 0) { m.curves.push({ kind: "flat", db: parseInt(ty.substr(5)) || 6 }); return m }
            if (ty === "P.EQ" && lf) {
                m.curves.push({ kind: "peak", f: freqOf(lf), db: gainOf(lg), q: rs ? 0.3 + norm(rs) * 6 : 1 })
                m.handles.push({ x: lf, y: lg, f: freqOf(lf), db: gainOf(lg), label: "P.EQ" })
                return m
            }
            if (lf) { m.curves.push({ kind: "lowshelf", f: freqOf(lf), db: gainOf(lg) }); m.handles.push({ x: lf, y: lg, f: freqOf(lf), db: gainOf(lg), label: "Low" }) }
            if (mf) { m.curves.push({ kind: "peak", f: freqOf(mf), db: gainOf(mg), q: mq ? 0.3 + norm(mq) * 6 : 1 }); m.handles.push({ x: mf, y: mg, f: freqOf(mf), db: gainOf(mg), label: "Mid" }) }
            if (hf) { m.curves.push({ kind: "highshelf", f: freqOf(hf), db: gainOf(hg) }); m.handles.push({ x: hf, y: hg, f: freqOf(hf), db: gainOf(hg), label: "High" }) }
        } else {
            for (var b = 0; b < bands.length; b++) {
                var ps = bands[b].params
                var g = byName(ps, ["Gain"]), f = byName(ps, ["Freq"]), qq = byName(ps, ["Q"]), sh = byName(ps, ["Shape"])
                if (!g || !f) continue
                var shelf = sh && String(sh.text).toLowerCase().indexOf("shelv") >= 0
                var kind = shelf ? (b === 0 ? "lowshelf" : "highshelf") : "peak"
                var qv = qq ? Math.max(0.1, qq.value / 10) : 1
                m.curves.push({ kind: kind, f: freqOf(f), db: gainOf(g), q: qv })
                m.handles.push({ x: f, y: g, f: freqOf(f), db: gainOf(g), label: bands[b].title })
            }
        }
        return m
    }

    // Risposta in dB alla frequenza f
    function response(f) {
        var m = model
        if (mode === "filter") {
            var t = m.type || "", fc = m.fc, db = 0
            if (t === "thru") return 0
            var order = t.indexOf("24") >= 0 ? 4 : t.indexOf("18") >= 0 ? 3 : t.indexOf("6") >= 0 && t.indexOf("12") < 0 ? 1 : 2
            var r = Math.log(f / fc) / Math.LN2   // ottave dal cutoff
            var peak = t === "LPF6" ? 0 : m.q * 18 * Math.exp(-r * r * (2 + m.q * 10))
            // BPFw: banda piatta larga da mezza ottava a circa 4 ottave, fianchi a 12 dB/ottava, nessun picco
            if (m.width) db = -12 * Math.max(0, Math.abs(r) - (0.25 + m.q * 2))
            else if (t.indexOf("LPF") >= 0 || t === "Dual LPF") db = -10 * Math.log(1 + Math.pow(f / fc, 2 * order)) / Math.LN10 + peak
            else if (t.indexOf("HPF") >= 0) db = -10 * Math.log(1 + Math.pow(fc / f, 2 * order)) / Math.LN10 + peak
            else if (t.indexOf("BPF") >= 0) {
                var w = 1 + (1 - m.q) * 2
                db = -12 * order / 2 * Math.abs(r) / w + peak
            } else if (t.indexOf("BEF") >= 0) db = -(10 + m.q * 20) * Math.exp(-r * r * (1 + m.q * 6))
            if (t.indexOf("+BPF") >= 0) db = Math.max(db, -6 * Math.abs(r))
            if (m.hpf) db += -10 * Math.log(1 + Math.pow(m.hpf / f, 4)) / Math.LN10
            return Math.max(-dbRange, Math.min(dbRange, db + (m.gain || 0)))
        }
        var s = 0
        for (var i = 0; i < m.curves.length; i++) {
            var c = m.curves[i]
            var oct = Math.log(f / c.f) / Math.LN2
            if (c.kind === "flat") s += c.db
            else if (c.kind === "peak") s += c.db * Math.exp(-oct * oct * c.q * 1.4)
            else if (c.kind === "lowshelf") s += c.db / (1 + Math.pow(f / c.f, 2))
            else if (c.kind === "highshelf") s += c.db / (1 + Math.pow(c.f / f, 2))
        }
        return Math.max(-dbRange, Math.min(dbRange, s))
    }

    Rectangle { anchors.fill: parent; radius: 6; color: Theme.graphBg; border.color: Theme.border }

    Canvas {
        id: cv
        Connections { target: Theme; function onNameChanged() { cv.requestPaint() } }   // tema cambiato
        anchors.fill: parent
        property var dep: rc.model
        onDepChanged: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            var c = getContext("2d")
            c.reset()
            c.font = "9px sans-serif"
            // griglia: decadi e zero
            c.strokeStyle = Theme.grid; c.lineWidth = 1
            var marks = [100, 1000, 10000]
            for (var k = 0; k < marks.length; k++) {
                var gx = rc.xOf(marks[k])
                c.beginPath(); c.moveTo(gx, rc.padY); c.lineTo(gx, height - rc.padY); c.stroke()
                c.fillStyle = Theme.graphLabel; c.fillText(marks[k] >= 1000 ? (marks[k] / 1000) + "k" : String(marks[k]), gx + 2, height - rc.padY - 2)
            }
            c.strokeStyle = Theme.grid
            c.beginPath(); c.moveTo(rc.padX, rc.yOf(0)); c.lineTo(width - rc.padX, rc.yOf(0)); c.stroke()
            // curva
            c.beginPath()
            var steps = Math.max(60, Math.floor(width / 3))
            for (var i = 0; i <= steps; i++) {
                var x = rc.padX + i / steps * (width - 2 * rc.padX)
                var y = rc.yOf(rc.response(rc.fOfX(x)))
                if (i === 0) c.moveTo(x, y); else c.lineTo(x, y)
            }
            c.strokeStyle = Theme.accent; c.lineWidth = 2; c.stroke()
            c.lineTo(width - rc.padX, rc.yOf(-rc.dbRange)); c.lineTo(rc.padX, rc.yOf(-rc.dbRange)); c.closePath()
            c.fillStyle = "rgba(92, 200, 255, 0.10)"; c.fill()
            c.fillStyle = Theme.graphLabel
            c.fillText(qsTr("theoretical curve"), width - rc.padX - 90, rc.padY + 10)
        }
    }

    // Punti trascinabili: frequenza in orizzontale, guadagno o risonanza in verticale
    Repeater {
        model: rc.model.handles.length
        delegate: Item {
            id: h
            required property int index
            readonly property var hd: rc.model.handles[index] || ({})
            width: 40; height: 40
            // dentro il grafico anche per frequenze sotto i 20 Hz o sopra i 20 kHz (EQ a 14 Hz)
            x: Math.max(rc.padX, Math.min(rc.width - rc.padX, rc.xOf(hd.f || 1000))) - width / 2
            y: rc.yOf(rc.mode === "filter" ? rc.response(hd.f || 1000) : (hd.db || 0)) - height / 2
            readonly property bool chosen: hd.x && (editor.selected === hd.x.id || (hd.y && editor.selected === hd.y.id))
            Rectangle {
                anchors.centerIn: parent
                width: area.pressed || h.chosen ? 14 : 11; height: width; radius: width / 2
                color: h.chosen ? Theme.accent : Theme.handle; border.color: Theme.graphBg; border.width: 2
            }
            Text {
                visible: area.pressed || area.containsMouse
                text: (h.hd.label || "") + "  " + (h.hd.x ? h.hd.x.text : "") + (h.hd.y ? " · " + h.hd.y.text : "")
                color: Theme.text; font.pixelSize: 12
                anchors.bottom: parent.top; anchors.horizontalCenter: parent.horizontalCenter
            }
            Accessible.role: Accessible.Slider
            Accessible.name: h.hd.label || ""
            MouseArea {
                id: area
                anchors.fill: parent; hoverEnabled: true; preventStealing: true
                property real sx; property real sy; property real x0; property int y0
                onPressed: function(m) {
                    sx = m.x + h.x; sy = m.y + h.y
                    x0 = rc.xOf(h.hd.f)
                    y0 = h.hd.y ? h.hd.y.value : 0
                    rc.editor.selected = h.hd.x.id
                }
                onPositionChanged: function(m) {
                    if (!pressed) return
                    var dx = m.x + h.x - sx, dy = m.y + h.y - sy
                    var P = h.hd.x
                    // frequenza: con tabella si sceglie la voce più vicina, senza tabella la scala teorica
                    var f = rc.fOfX(x0 + dx), v
                    if (P.table === "EQFrequency" || P.table === "TABLE_3") {
                        var labels = rc.editor.tableLabels(P.table), best = 0, bd = 1e9
                        for (var i = 0; i < labels.length; i++) {
                            var q = { table: P.table, text: labels[i] }
                            var d = Math.abs(Math.log(rc.freqOf(q) / f))
                            if (d < bd) { bd = d; best = i }
                        }
                        v = rc.editor.tableValue(P.table, best)
                        v = Math.max(P.min, Math.min(P.max, v))
                    } else {
                        v = Math.round(P.min + Math.log(f / rc.fMin) / Math.log(rc.fMax / rc.fMin) * (P.max - P.min))
                        v = Math.max(P.min, Math.min(P.max, v))
                    }
                    if (v !== P.value) rc.editor.setValue(P.id, rc.instance, v)
                    var Y = h.hd.y
                    if (Y) {
                        var range = Y.max - Y.min
                        var scale = rc.mode === "filter" ? (rc.height - 2 * rc.padY) / 2 : (rc.height - 2 * rc.padY)
                        var nv = Math.max(Y.min, Math.min(Y.max, Math.round(y0 - dy / scale * range)))
                        if (nv !== Y.value) rc.editor.setValue(Y.id, rc.instance, nv)
                    }
                }
            }
        }
    }
}
