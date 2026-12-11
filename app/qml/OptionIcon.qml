import QtQuick

// Disegnino di una voce di lista (OptionHelp): forme dell'LFO, risposte dei filtri, curve di velocity,
// equalizzatori e figure musicali. `kind` è la stringa "icon" delle spiegazioni, per esempio "lfo:squ:0.25".
Canvas {
    id: c
    Connections { target: Theme; function onNameChanged() { c.requestPaint() } }   // tema cambiato
    property string kind: ""
    property color ink: Theme.accent
    implicitWidth: 48; implicitHeight: 28
    visible: kind !== ""
    onKindChanged: requestPaint()
    onInkChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    onPaint: {
        var g = getContext("2d")
        g.reset()
        if (kind === "") return
        var p = kind.split(":"), w = width, h = height, m = 3
        var L = m, R = w - m, T = m, B = h - m, H = B - T, W = R - L, mid = T + H / 2
        g.lineWidth = 1.6; g.strokeStyle = ink; g.fillStyle = ink; g.lineJoin = "round"; g.lineCap = "round"
        function line(pts) { g.beginPath(); g.moveTo(pts[0][0], pts[0][1]); for (var i = 1; i < pts.length; i++) g.lineTo(pts[i][0], pts[i][1]); g.stroke() }
        function X(t) { return L + t * W }
        function Y(v) { return mid - v * H / 2 }     // v da -1 a 1
        var i, pts = []
        if (p[0] === "lfo") {
            var s = p[1]
            if (s === "tri" || s === "tri+") {
                var k = s === "tri+" ? 0.12 : 0
                line([[X(0), Y(0)], [X(0.25 - k), Y(1)], [X(0.25 + k), Y(1)], [X(0.75 - k), Y(-1)], [X(0.75 + k), Y(-1)], [X(1), Y(0)]])
            } else if (s === "sawup") line([[X(0), Y(-1)], [X(0.5), Y(1)], [X(0.5), Y(-1)], [X(1), Y(1)]])
            else if (s === "sawdown") line([[X(0), Y(1)], [X(0.5), Y(-1)], [X(0.5), Y(1)], [X(1), Y(-1)]])
            else if (s === "squ") {
                var d = Number(p[2]) / 2
                line([[X(0), Y(1)], [X(d), Y(1)], [X(d), Y(-1)], [X(0.5), Y(-1)], [X(0.5), Y(1)], [X(0.5 + d), Y(1)], [X(0.5 + d), Y(-1)], [X(1), Y(-1)]])
            } else if (s === "trpzd") line([[X(0), Y(-1)], [X(0.1), Y(1)], [X(0.4), Y(1)], [X(0.5), Y(-1)], [X(0.6), Y(1)], [X(0.9), Y(1)], [X(1), Y(-1)]])
            else if (s === "sh" || s === "sh2") {
                var v = s === "sh" ? [0.3, -0.8, 0.9, -0.2, 0.6, -0.6, 0.1, 0.8] : [-0.5, 0.7, 0.2, -0.9, 0.5, 0, -0.4, 0.9]
                for (i = 0; i < v.length; i++) { pts.push([X(i / v.length), Y(v[i])]); pts.push([X((i + 1) / v.length), Y(v[i])]) }
                line(pts)
            } else if (s === "user") {
                g.setLineDash([2, 2]); line([[X(0), Y(0)], [X(0.2), Y(0.8)], [X(0.45), Y(-0.3)], [X(0.7), Y(0.5)], [X(1), Y(-0.6)]]); g.setLineDash([])
            }
        } else if (p[0] === "filter") {
            // Risposta in frequenza: livello in alto = passa
            var t = p[1], res = Number(p[3] || 0), steep = Number(p[2] || 12) / 24
            var top = T + H * 0.4, peak = top - res * H * 0.35
            // pendenza: più ripida con più dB/ott; la punta di risonanza prima del taglio
            function lp(f0) { var fall = 0.12 + 0.3 * (1 - steep); return [[L, top], [X(f0 - 0.12), top], [X(f0 - 0.03), peak], [X(f0), top], [X(f0 + fall), B]] }
            function hp(f0) { var fall = 0.12 + 0.3 * (1 - steep); return [[X(f0 - fall), B], [X(f0), top], [X(f0 + 0.03), peak], [X(f0 + 0.12), top], [R, top]] }
            if (t === "lp") line(lp(0.55))
            else if (t === "hp") line(hp(0.45))
            else if (t === "bp") line([[X(0.12), B], [X(0.4), top], [X(0.5), peak], [X(0.6), top], [X(0.88), B]])
            else if (t === "bpw") line([[X(0.08), B], [X(0.25), top], [X(0.75), top], [X(0.92), B]])
            else if (t === "be") line([[L, top], [X(0.35), top], [X(0.5), B], [X(0.65), top], [R, top]])
            else if (t === "dlp") line([[L, top], [X(0.3), top - H * 0.2], [X(0.4), top], [X(0.55), top - H * 0.2], [X(0.75), B]])
            else if (t === "dhp") line([[X(0.25), B], [X(0.45), top - H * 0.2], [X(0.6), top], [X(0.7), top - H * 0.2], [R, top]])
            else if (t === "dbp") line([[X(0.05), B], [X(0.25), top], [X(0.4), B], [X(0.6), B], [X(0.75), top], [X(0.95), B]])
            else if (t === "dbe") line([[L, top], [X(0.25), top], [X(0.32), B], [X(0.4), top], [X(0.6), top], [X(0.68), B], [X(0.75), top], [R, top]])
            else if (t === "lpbp") line([[L, top], [X(0.3), top], [X(0.45), top - H * 0.25], [X(0.6), top], [X(0.85), B]])
            else if (t === "thru") line([[L, top], [R, top]])
        } else if (p[0] === "curve") {
            // Velocity (orizzontale) → volume (verticale)
            g.globalAlpha = 0.35; line([[L, B], [L, T], [L, B], [R, B]]); g.globalAlpha = 1
            for (i = 0; i <= 20; i++) {
                var x = i / 20, y
                if (p[1] === "norm") y = x
                else if (p[1] === "soft") y = Math.pow(x, 0.5)
                else if (p[1] === "hard") y = Math.pow(x, 2)
                else if (p[1] === "wide") y = x < 0.5 ? 2 * x * x : 1 - 2 * (1 - x) * (1 - x)
                else y = 0.6
                pts.push([X(x), B - y * H])
            }
            line(pts)
        } else if (p[0] === "eq") {
            var base = mid
            if (p[1] === "lh") line([[L, base - H * 0.3], [X(0.25), base - H * 0.3], [X(0.4), base], [X(0.6), base], [X(0.75), base + H * 0.25], [R, base + H * 0.25]])
            else if (p[1] === "peq") line([[L, base], [X(0.3), base], [X(0.45), base - H * 0.4], [X(0.55), base - H * 0.4], [X(0.7), base], [R, base]])
            else if (p[1] === "boost") { var b = Number(p[2]) / 18; g.globalAlpha = 0.35; line([[L, B], [R, B]]); g.globalAlpha = 1; line([[L, B - b * H * 0.9], [R, B - b * H * 0.9]]) }
            else line([[L, base], [R, base]])
        } else if (p[0] === "note") {
            // Figura musicale: testa, gambo e codette; "3" terzina, "." puntata
            var v2 = Number(p[1]) || 1, hollow = v2 <= 2, flags = v2 >= 8 ? Math.round(Math.log(v2 / 4) / Math.log(2)) : 0
            var cx = w / 2 - 6, cy = B - 4
            g.save(); g.translate(cx, cy); g.rotate(-0.4); g.beginPath(); g.ellipse(-4, -3, 8, 6); g.restore()
            if (hollow) g.stroke(); else g.fill()
            if (v2 >= 2) {
                line([[cx + 3.5, cy - 1], [cx + 3.5, T]])
                for (i = 0; i < flags; i++) line([[cx + 3.5, T + i * 4], [cx + 9, T + 5 + i * 4]])
            }
            if (p[2] === ".") { g.beginPath(); g.arc(cx + 8, cy, 1.6, 0, 2 * Math.PI); g.fill() }
            if (p[2] === "3") { g.font = "bold 10px sans-serif"; g.fillText("3", cx + 12, T + 9) }
        }
    }
}
