import QtQuick

// Il marchio «S90ES ARCHITECT»: la firma S90ES e ARCHITECT come un solo nome.
// stacked: ARCHITECT subito sotto la firma, largo quanto lei (schermata di avvio, finestra About).
// Altrimenti in linea, sulla stessa riga (barra in alto, accanto alle schede).
// revealT, archT e swashProgress servono alle animazioni della schermata di avvio; di serie è tutto visibile.
Item {
    id: bw
    property real u: 1                     // scala: 1 = misura della schermata di avvio
    property bool stacked: true
    property bool onLight: false            // su fondo chiaro (tema chiaro): tratto scuro e oro più carico
    property real revealT: 1               // 0..1: la firma compare da sinistra
    property real archT: 1                 // 0..1: ARCHITECT compare e si stringe
    property real swashProgress: 1         // 0..1: l'onda sotto il nome
    property bool swash: stacked

    // Misure della firma: la S ha una coda a sinistra, il carattere ha molta interlinea
    readonly property real scriptPx: stacked ? 158 * u : 34 * u
    readonly property real padL: 0.28 * scriptPx
    readonly property real padR: 0.15 * scriptPx
    readonly property real archPx: stacked ? 0.33 * scriptPx : 0.6 * scriptPx
    // ARCHITECT largo come le lettere della firma (senza le code): spaziatura calcolata
    readonly property real glyphW: s90.implicitWidth - padL - padR
    readonly property real archSpacing: stacked ? Math.max(0, (glyphW - archMetrics.width) / 8.6) : 0.16 * archPx

    implicitWidth: stacked ? s90.implicitWidth : s90.implicitWidth + 8 * u + arch.implicitWidth
    implicitHeight: stacked ? arch.y + arch.implicitHeight + (swash ? 34 * u : 0) : s90.implicitHeight
    width: implicitWidth; height: implicitHeight

    TextMetrics { id: archMetrics; font.family: "Montserrat"; font.weight: Font.DemiBold; font.pixelSize: bw.archPx; text: "ARCHITECT" }

    // La firma compare da sinistra come una pennellata
    Item {
        id: reveal
        x: -0.24 * bw.scriptPx
        width: s90.implicitWidth * bw.revealT; height: s90.implicitHeight; clip: true
        Text {
            id: s90
            text: "S90ES"
            font.family: "Mr Dafoe"; font.pixelSize: bw.scriptPx
            color: bw.onLight ? "#14171b" : "#FFFFFF"
            leftPadding: bw.padL; rightPadding: bw.padR
            style: bw.onLight ? Text.Normal : Text.Raised; styleColor: "#3A4A10"
        }
    }
    Text {
        id: arch
        text: "ARCHITECT"
        font.family: "Montserrat"; font.weight: Font.DemiBold; font.pixelSize: bw.archPx
        // nell'animazione parte più larga e si stringe fino alla misura della firma
        font.letterSpacing: bw.archSpacing + (bw.stacked ? 0.35 * bw.archPx * (1 - bw.archT) : 0)
        color: bw.onLight ? "#8a5a00" : "#E9C46A"
        opacity: bw.archT
        x: bw.stacked ? reveal.x + bw.padL + 0.02 * bw.scriptPx : reveal.x + s90.implicitWidth - bw.padR + 8 * bw.u
        // in colonna: subito sotto le lettere, dentro l'interlinea del carattere della firma
        y: bw.stacked ? s90.implicitHeight * 0.74 : s90.y + s90.baselineOffset - arch.baselineOffset
        style: bw.onLight ? Text.Normal : Text.Raised; styleColor: "#3A2A08"
    }
    // L'onda che esce dall'anello, ora sotto il nome intero
    Canvas {
        id: swashCanvas
        visible: bw.swash
        x: arch.x - 6 * bw.u; y: arch.y + arch.implicitHeight * 0.78
        width: bw.glyphW + 40 * bw.u; height: 30 * bw.u
        property real progress: bw.swashProgress
        onProgressChanged: requestPaint()
        onWidthChanged: requestPaint()
        onPaint: {
            var c = getContext("2d")
            c.reset()
            if (progress <= 0) return
            var g = c.createLinearGradient(0, 0, width, 0)
            g.addColorStop(0, "rgba(198,244,50,0)")
            g.addColorStop(0.2, "#C6F432")
            g.addColorStop(0.75, "#F2C14E")
            g.addColorStop(1, "rgba(255,138,30,0.1)")
            c.strokeStyle = g
            c.lineWidth = Math.max(1.5, 3 * bw.u)
            c.lineCap = "round"
            c.beginPath()
            var n = Math.max(2, Math.round(120 * progress))
            for (var i = 0; i < n; i++) {
                var t = i / 119
                var x = 4 * bw.u + (width - 8 * bw.u) * t
                var yy = height * (0.55 - 0.35 * Math.sin(Math.PI * t) * (1 - t) + 0.25 * t * t)
                if (i === 0) c.moveTo(x, yy); else c.lineTo(x, yy)
            }
            c.stroke()
        }
    }
}
