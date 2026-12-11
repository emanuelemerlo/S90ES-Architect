import QtQuick

// Disegno dell'LFO in testa ai riquadri della pagina LFO:
//  - "lfo-element": l'LFO dell'Element nel tempo dalla pressione del tasto (ritardo, entrata graduale,
//    forma e velocità) e quanto muove intonazione, filtro e volume;
//  - "lfo-common": un paio di cicli della forma dell'LFO comune, con la fase di partenza;
//  - "lfo-env": l'inviluppo dell'LFO comune (ritardo, entrata, tenuta, uscita) con l'onda dentro;
//  - "lfo-user": i passi dell'onda utente, da trascinare con il mouse, il dito o la penna.
// I tempi in secondi dello strumento non sono documentati: il disegno è indicativo, le proporzioni
// seguono i valori (0-127). I valori passano per l'editor, quindi disegno e cursori restano uguali.
Item {
    id: lg
    required property var editor
    required property string mode
    required property int instance
    implicitHeight: mode === "lfo-user" ? 120 : 104

    // Valore attuale di un parametro (si ridisegna a ogni modifica)
    function v(id) { lg.editor.revision; var i = lg.editor.paramInfo(id, lg.instance, ""); return i && i.value !== undefined ? i.value : 0 }
    function t(id) { lg.editor.revision; var i = lg.editor.paramInfo(id, lg.instance, ""); return i && i.text !== undefined ? i.text : "" }

    readonly property int rev: editor.revision
    onRevChanged: canvas.requestPaint()
    onWarningChanged: canvas.requestPaint()
    onWidthChanged: canvas.requestPaint()

    // Forma: valore da -1 a 1 alla fase p (0-1)
    readonly property var commonWaves: ["tri", "tri+", "sawup", "sawdown", "squ1/4", "squ1/3", "squ", "squ2/3", "squ3/4", "trpzd", "sh", "sh2", "user"]
    function userSteps() {
        var counts = [2, 3, 4, 6, 8, 12, 16], n = counts[Math.min(6, v("400613"))] || 16, s = []
        for (var i = 0; i < n; i++) s.push((v((0x400615 + i).toString(16).toUpperCase()) - 64) / 64)
        return s
    }
    function shape(w, p, cycle, steps) {
        p = p - Math.floor(p)
        if (w === "tri") return p < 0.25 ? p * 4 : p < 0.75 ? 2 - p * 4 : p * 4 - 4
        if (w === "tri+") { var tr = shape("tri", p); return Math.max(-1, Math.min(1, tr * 1.35)) }
        if (w === "sawup" || w === "saw") return p * 2 - 1
        if (w === "sawdown") return 1 - p * 2
        if (w.indexOf("squ") === 0) {
            var d = ({ "squ1/4": 0.25, "squ1/3": 1 / 3, "squ": 0.5, "squ2/3": 2 / 3, "squ3/4": 0.75 })[w] || 0.5
            return p < d ? 1 : -1
        }
        if (w === "trpzd") return Math.max(-1, Math.min(1, shape("tri", p) * 2.2))
        if (w === "sh" || w === "sh2") {
            // campiona e tiene: un valore a caso per ciclo (S/H 2: due per ciclo), sempre gli stessi
            var k = w === "sh" ? cycle : cycle * 2 + (p >= 0.5 ? 1 : 0)
            var x = Math.sin(k * 12.9898 + 78.233) * 43758.5453
            return (x - Math.floor(x)) * 2 - 1
        }
        if (w === "user" && steps && steps.length) return steps[Math.min(steps.length - 1, Math.floor(p * steps.length))]
        return Math.sin(p * Math.PI * 2)
    }
    // Cicli nella larghezza del disegno: da 1,5 a 15 con la velocità (0-63), in scala logaritmica
    function cycles(speed) { return 1.5 * Math.pow(10, speed / 63) }

    readonly property real padX: 10
    readonly property real padY: 10

    Rectangle { anchors.fill: parent; radius: 6; color: Theme.surface; border.color: Theme.border }

    Canvas {
        id: canvas
        Connections { target: Theme; function onNameChanged() { canvas.requestPaint() } }   // tema cambiato
        anchors.fill: parent
        onPaint: {
            var g = getContext("2d")
            g.reset()
            var L = lg.padX, R = width - lg.padX, T = lg.padY + 4, B = height - lg.padY - 12
            var W = R - L, H = B - T, mid = T + H / 2
            g.lineJoin = "round"; g.lineCap = "round"
            g.font = "10px sans-serif"
            // asse dello zero
            g.strokeStyle = Theme.border; g.lineWidth = 1
            g.beginPath(); g.moveTo(L, mid); g.lineTo(R, mid); g.stroke()
            function label(x, y, s, color) { g.fillStyle = color || Theme.textDim; g.fillText(s, x, y) }
            var i, x, steps = null

            if (lg.mode === "lfo-user") {
                steps = lg.userSteps()
                var bw = W / steps.length
                for (i = 0; i < steps.length; i++) {
                    var y = mid - steps[i] * H / 2
                    g.globalAlpha = lg.warning !== "" ? 0.45 : 1
                    g.fillStyle = i === lg.dragStep ? Theme.accent : Qt.rgba(0.36, 0.78, 1, 0.35)
                    g.fillRect(L + i * bw + 2, Math.min(y, mid), bw - 4, Math.max(1.5, Math.abs(y - mid)))
                    g.strokeStyle = Theme.accent; g.lineWidth = 2
                    g.beginPath(); g.moveTo(L + i * bw + 2, y); g.lineTo(L + (i + 1) * bw - 2, y); g.stroke()
                    label(L + i * bw + bw / 2 - 3, height - 6, String(i + 1))
                }
                return
            }

            var wave, speed, phase = 0, keyOn = false
            var env = []   // punti [t 0-1, ampiezza 0-1] dell'inviluppo
            if (lg.mode === "lfo-element") {
                wave = ["saw", "tri", "squ"][lg.v("44xx40")] || "tri"
                speed = lg.v("44xx43")
                keyOn = lg.v("44xx41") === 1
                var d = lg.v("44xx42") / 127 * 0.4, f = lg.v("44xx47") / 127 * 0.4
                env = [[0, 0], [d, 0], [d + f, 1], [1, 1]]
            } else {
                var wi = lg.v("400601")
                wave = lg.commonWaves[wi] || "tri"
                if (wave === "user") steps = lg.userSteps()
                speed = lg.v("400602")
                keyOn = lg.v("400609") > 0
                phase = [0, 90, 120, 180, 240, 270][lg.v("400600")] / 360
                if (lg.mode === "lfo-common") env = [[0, 1], [1, 1]]
                else {
                    var dl = lg.v("400605") / 127 * 0.25, fi = lg.v("400606") / 127 * 0.25
                    var hd = lg.v("400607"), fo = lg.v("400608") / 127 * 0.25
                    var t1 = dl + fi
                    var t2 = t1 + hd / 127 * 0.25
                    env = [[0, 0], [dl, 0], [t1, 1], [t2, 1], [Math.min(1, t2 + fo), 0], [1, 0]]
                }
            }
            function amp(tt) {
                for (var k = 1; k < env.length; k++)
                    if (tt <= env[k][0]) {
                        var a = env[k - 1], b = env[k], span = b[0] - a[0]
                        return span <= 0 ? b[1] : a[1] + (b[1] - a[1]) * (tt - a[0]) / span
                    }
                return env[env.length - 1][1]
            }
            var n = lg.mode === "lfo-common" ? 2 : lg.cycles(speed)
            // inviluppo tratteggiato
            if (lg.mode !== "lfo-common") {
                g.strokeStyle = Theme.textDim; g.lineWidth = 1; g.setLineDash([3, 3])
                g.beginPath()
                for (i = 0; i <= 200; i++) { x = i / 200; var yy = mid - amp(x) * H / 2; if (i === 0) g.moveTo(L + x * W, yy); else g.lineTo(L + x * W, yy) }
                g.stroke(); g.setLineDash([])
            }
            // onda
            g.strokeStyle = lg.warning !== "" ? Theme.textDim : Theme.accent; g.lineWidth = 1.8
            g.beginPath()
            var N = Math.max(300, Math.round(W * 2))
            for (i = 0; i <= N; i++) {
                x = i / N
                var ph = x * n + phase, val = lg.shape(wave, ph, Math.floor(ph), steps) * amp(x)
                var py = mid - val * H / 2
                if (i === 0) g.moveTo(L + x * W, py); else g.lineTo(L + x * W, py)
            }
            g.stroke()
            // il tasto: da qui l'LFO riparte (Key On Reset)
            if (lg.mode !== "lfo-common") {
                g.strokeStyle = keyOn ? Theme.text : Theme.border; g.lineWidth = 1.5
                g.beginPath(); g.moveTo(L, T - 4); g.lineTo(L, B); g.stroke()
                label(L + 4, height - 6, qsTr("key pressed"), keyOn ? Theme.text : Theme.textDim)
                for (i = 1; i < env.length - 1; i++) {
                    var ex = L + env[i][0] * W
                    g.strokeStyle = Theme.border; g.lineWidth = 1
                    g.beginPath(); g.moveTo(ex, T); g.lineTo(ex, B); g.stroke()
                }
            }
        }
    }

    // Avvisi sopra il disegno (su fondo pieno, per non coprirsi con l'onda)
    readonly property string warning: {
        editor.revision
        if (mode === "lfo-element" && v("44xx44") === 0 && v("44xx45") === 0 && v("44xx46") === 0)
            return qsTr("Silent: raise vibrato, wah or tremolo to hear it")
        if (mode === "lfo-common" && v("40060B") === 0 && v("40060E") === 0 && v("400611") === 0)
            return qsTr("Silent: raise an amount in Destinations to hear it")
        if (mode === "lfo-user" && v("400601") !== 12) return qsTr("Used only with the «user» wave")
        return ""
    }
    readonly property string note: {
        editor.revision
        if (mode === "lfo-common" && v("400604") === 1) return qsTr("Follows the tempo: %1").arg(t("400603"))
        return ""
    }
    Rectangle {
        anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 5
        visible: lg.warning !== "" || lg.note !== ""
        width: warnText.implicitWidth + 10; height: warnText.implicitHeight + 4; radius: 4
        color: Theme.surface; border.color: lg.warning !== "" ? Theme.warn : Theme.border
        Text { id: warnText; anchors.centerIn: parent; text: lg.warning !== "" ? lg.warning : lg.note; color: lg.warning !== "" ? Theme.warn : Theme.textSoft; font.pixelSize: 11 }
    }
    Text {
        anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 4
        visible: lg.mode !== "lfo-user"
        text: qsTr("indicative"); color: Theme.textDim; font.pixelSize: 9
    }

    // Onda utente: si trascinano i passi
    property int dragStep: -1
    MouseArea {
        anchors.fill: parent
        enabled: lg.mode === "lfo-user"
        preventStealing: true
        cursorShape: enabled ? Qt.SizeVerCursor : Qt.ArrowCursor
        function setAt(mx, my) {
            var steps = lg.userSteps(), W = width - 2 * lg.padX
            var i = Math.max(0, Math.min(steps.length - 1, Math.floor((mx - lg.padX) / (W / steps.length))))
            var T = lg.padY + 4, B = height - lg.padY - 12, mid = (T + B) / 2
            var val = Math.round(64 + (mid - my) / ((B - T) / 2) * 64)
            val = Math.max(0, Math.min(127, val))
            lg.dragStep = i
            lg.editor.setValue((0x400615 + i).toString(16).toUpperCase(), lg.instance, val)
        }
        onPressed: function(m) { setAt(m.x, m.y) }
        onPositionChanged: function(m) { if (pressed) setAt(m.x, m.y) }
        onReleased: { lg.dragStep = -1; canvas.requestPaint() }
    }
}
