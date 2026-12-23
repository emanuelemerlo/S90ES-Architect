import QtQuick

// Inviluppo disegnato (AEG, PEG, FEG della voce; AEG del tasto di batteria). Ogni fase ha un punto
// che si trascina: in orizzontale cambia il tempo, in verticale il livello. I valori passano per
// l'editor come quelli degli slider, quindi grafico e slider restano sempre uguali.
// Pensato anche per il touch: i punti si prendono in un'area di 44 px.
Item {
    id: env
    required property var editor
    required property var params      // parametri del gruppo, con stage e role
    required property int instance   // indice dell'Element o del Key
    implicitHeight: 132

    // Fasi nell'ordine del tempo; per ognuna i parametri di tempo e di livello, se ci sono
    readonly property var stageOrder: ["Init", "Hold", "Attack", "Decay 1", "Decay 2", "Decay", "Release"]
    readonly property var stages: {
        var m = {}
        for (var i = 0; i < params.length; i++) {
            var p = params[i]
            if (!p.stage || p.stage === "Sustain") continue
            if (!m[p.stage]) m[p.stage] = { name: p.stage }
            if (p.role === "Time") m[p.stage].time = p
            if (p.role === "Level") m[p.stage].level = p
        }
        var out = []
        for (var j = 0; j < stageOrder.length; j++) if (m[stageOrder[j]]) out.push(m[stageOrder[j]])
        return out
    }
    // PEG e FEG vanno sopra e sotto lo zero; l'AEG parte dal basso
    readonly property bool bipolar: {
        // livelli mostrati con segno (-128 – +127): lo zero sta a metà
        for (var i = 0; i < params.length; i++) if (params[i].role === "Level" && params[i].offset < 0 && !params[i].unipolar) return true
        return false
    }
    readonly property bool amplitude: !bipolar

    // Anteprima (tabella di tutti gli Element): solo il disegno, senza punti da trascinare. Le proporzioni
    // sono quelle del grafico grande: margini e sustain in proporzione alla larghezza
    property bool preview: false
    readonly property real padX: preview ? 6 : 14
    readonly property real padY: preview ? 5 : 12
    readonly property real sustainW: preview ? width * 0.075 : 36
    // Scala fissa dei tempi: il grafico non si allunga né si accorcia mentre si trascina
    readonly property int timedStages: { var n = 0; for (var i = 0; i < stages.length; i++) if (stages[i].time) n++; return Math.max(1, n) }
    readonly property real unitX: (width - 2 * padX - sustainW) / (timedStages * 127)

    // Scostamenti (ADSR delle parti di Performance e Multi): il grafico non è l'inviluppo della voce, ma la
    // forma di riferimento (tutto a 0, tratteggiata) e quella con gli scostamenti sopra
    readonly property bool relative: { for (var i = 0; i < params.length; i++) if (params[i].relative) return true; return false }
    function val(p, ref) { return ref ? -(p.offset || 0) : p.value }
    function norm(p, ref) { return p ? (val(p, ref) - p.min) / Math.max(1, p.max - p.min) : 0 }
    function yOf(n) { return padY + (1 - n) * (height - 2 * padY) }

    // Punti del grafico: uno per fase, più l'inizio del sustain
    readonly property var points: buildPoints(false)
    readonly property var refPoints: relative ? buildPoints(true) : []
    function buildPoints(ref) {
        var pts = [], x = padX, y0
        var init = null
        for (var i = 0; i < stages.length; i++) if (stages[i].name === "Init" || stages[i].name === "Hold") { init = stages[i]; break }
        y0 = init && init.level ? norm(init.level, ref) : (bipolar ? 0.5 : 0)
        pts.push({ x: x, y: y0, stage: init, fixedX: true })
        for (var k = 0; k < stages.length; k++) {
            var s = stages[k]
            if (s.name === "Init") continue
            if (s.name === "Release") {
                var last = pts[pts.length - 1]
                pts.push({ x: last.x + sustainW, y: last.y, sustain: true })
            }
            x = pts[pts.length - 1].x + (s.time ? val(s.time, ref) * unitX : 0)
            var lv = s.level ? norm(s.level, ref)
                   : s.name === "Hold" ? pts[pts.length - 1].y
                   : s.name === "Attack" ? 1
                   : s.name === "Release" ? (bipolar ? 0.5 : 0) : pts[pts.length - 1].y
            pts.push({ x: x, y: lv, stage: s })
        }
        return pts
    }

    function chosen(s) {
        return s && ((s.time && editor.selected === s.time.id) || (s.level && editor.selected === s.level.id))
    }

    Rectangle { visible: !env.preview; anchors.fill: parent; radius: 6; color: Theme.graphBg; border.color: Theme.border }

    Canvas {
        id: cv
        Connections { target: Theme; function onNameChanged() { cv.requestPaint() } }   // tema cambiato
        anchors.fill: parent
        property var pts: env.points
        property var ref: env.refPoints
        onPtsChanged: requestPaint()
        onRefChanged: requestPaint()
        onWidthChanged: requestPaint()
        onPaint: {
            var c = getContext("2d")
            c.reset()
            if (env.bipolar) {
                c.strokeStyle = Theme.grid; c.lineWidth = 1
                c.beginPath(); c.moveTo(env.padX, env.yOf(0.5)); c.lineTo(width - env.padX, env.yOf(0.5)); c.stroke()
            }
            // Riferimento (scostamenti tutti a 0): tratteggiato, sotto la forma con gli scostamenti
            var r = ref
            if (r.length > 1) {
                c.save()
                c.setLineDash([4, 4])
                c.beginPath(); c.moveTo(r[0].x, env.yOf(r[0].y))
                for (var q = 1; q < r.length; q++) c.lineTo(r[q].x, env.yOf(r[q].y))
                c.strokeStyle = Theme.textDim; c.lineWidth = 1; c.stroke()
                c.restore()
            }
            var p = pts
            if (p.length < 2) return
            c.beginPath()
            c.moveTo(p[0].x, env.yOf(env.bipolar ? 0.5 : 0))
            for (var i = 0; i < p.length; i++) c.lineTo(p[i].x, env.yOf(p[i].y))
            c.lineTo(p[p.length - 1].x, env.yOf(env.bipolar ? 0.5 : 0))
            c.closePath()
            c.fillStyle = "rgba(92, 200, 255, 0.12)"; c.fill()
            c.beginPath()
            c.moveTo(p[0].x, env.yOf(p[0].y))
            for (var j = 1; j < p.length; j++) c.lineTo(p[j].x, env.yOf(p[j].y))
            c.strokeStyle = Theme.accent; c.lineWidth = 2; c.stroke()
        }
    }

    Text {
        visible: env.relative && env.height > 80
        anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 6
        width: Math.min(implicitWidth, parent.width * 0.45); horizontalAlignment: Text.AlignRight
        wrapMode: Text.WordWrap
        text: qsTr("relative to the voice · dashed: no offset")
        color: Theme.textDim; font.pixelSize: 11
    }

    // Punti trascinabili
    Repeater {
        model: env.points.length   // un numero: i punti non si ricreano mentre si trascina
        delegate: Item {
            id: h
            required property int index
            readonly property var modelData: env.points[index] || ({})
            readonly property var st: modelData.stage
            readonly property bool movable: !!st && (!!st.time || !!st.level) && !modelData.sustain
            visible: movable && !env.preview
            width: 44; height: 44
            x: modelData.x - width / 2; y: env.yOf(modelData.y) - height / 2
            Rectangle {
                anchors.centerIn: parent
                width: area.pressed || env.chosen(h.st) ? 16 : 12; height: width; radius: width / 2
                color: env.chosen(h.st) ? Theme.accent : Theme.handle
                border.color: Theme.graphBg; border.width: 2
            }
            Text {
                visible: area.pressed || area.containsMouse
                text: h.st ? h.st.name : ""
                color: Theme.text; font.pixelSize: 12
                anchors.bottom: parent.top; anchors.horizontalCenter: parent.horizontalCenter
            }
            Accessible.role: Accessible.Slider
            Accessible.name: h.st ? h.st.name : ""
            MouseArea {
                id: area
                anchors.fill: parent
                hoverEnabled: true
                preventStealing: true   // nella vista che scorre, il trascinamento resta al punto
                property real sx; property real sy; property int t0; property int l0
                onPressed: function(m) {
                    sx = m.x + h.x; sy = m.y + h.y
                    t0 = h.st.time ? h.st.time.value : 0
                    l0 = h.st.level ? h.st.level.value : 0
                    env.editor.selected = h.st.time ? h.st.time.id : h.st.level.id
                }
                onPositionChanged: function(m) {
                    if (!pressed) return
                    var dx = m.x + h.x - sx, dy = m.y + h.y - sy
                    if (h.st.time && !h.modelData.fixedX) {
                        var t = Math.max(h.st.time.min, Math.min(h.st.time.max, Math.round(t0 + dx / env.unitX)))
                        if (t !== h.st.time.value) env.editor.setValue(h.st.time.id, env.instance, t)
                    }
                    if (h.st.level) {
                        var L = h.st.level, range = L.max - L.min
                        var v = Math.max(L.min, Math.min(L.max, Math.round(l0 - dy / (env.height - 2 * env.padY) * range)))
                        if (v !== L.value) env.editor.setValue(L.id, env.instance, v)
                    }
                }
            }
        }
    }
}
