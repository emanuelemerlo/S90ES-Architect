import QtQuick

// Rotella pitch bend o modulation (PAN-02). Il pitch bend torna al centro quando si rilascia.
Item {
    id: root
    property bool spring: false
    property real minimum: 0
    property real maximum: 127
    property real value: spring ? (minimum + maximum) / 2 : minimum
    property string name: ""
    signal moved(real value)
    implicitWidth: 34
    implicitHeight: 150
    Accessible.role: Accessible.Slider
    Accessible.name: name

    // Vista dall'alto come sullo strumento: la feritoia con le due battute, la rotella scura e
    // leggermente ruvida (più chiara al centro, dove la luce la prende, più scura verso le estremità
    // che girano via) e l'incavo a mezza luna, liscio, che segna la posizione. Il pitch bend lo ha
    // al centro, la modulation a zero verso chi suona. La rotella gira: l'incavo segue il seno
    // dell'angolo e si accorcia verso le estremità.
    readonly property real frac: (value - minimum) / (maximum - minimum)
    readonly property real span: 68 * Math.PI / 180      // metà dell'arco visibile
    readonly property real travel: 50 * Math.PI / 180    // corsa dell'incavo dal centro (a fine corsa resta in vista)
    readonly property real notchArc: 24 * Math.PI / 180  // ampiezza dell'incavo

    Rectangle {
        id: slot
        anchors.fill: parent
        radius: 2
        color: "#030303"
        border.color: "#2a2827"
        clip: true
        // Battute della feritoia: quella lontana prende la luce, quella vicina resta in ombra
        Rectangle {
            id: farStop
            x: 1; y: 1; width: parent.width - 2; height: parent.height * 0.075
            gradient: Gradient {
                GradientStop { position: 0; color: "#46423f" }
                GradientStop { position: 1; color: "#24221f" }
            }
        }
        Rectangle {
            id: nearStop
            x: 1; width: parent.width - 2; height: parent.height * 0.075
            y: parent.height - height - 1
            color: "#161412"
        }
        Item {
            id: body
            x: 2; width: parent.width - 4
            y: farStop.y + farStop.height + 1
            height: nearStop.y - y - 1
            readonly property real r: height / 2 / Math.sin(root.span)
            readonly property real mid: height / 2
            Rectangle {
                anchors.fill: parent
                radius: 2
                gradient: Gradient {
                    GradientStop { position: 0; color: "#060606" }
                    GradientStop { position: 0.16; color: "#18181a" }
                    GradientStop { position: 0.42; color: "#323234" }
                    GradientStop { position: 0.62; color: "#262628" }
                    GradientStop { position: 0.86; color: "#141415" }
                    GradientStop { position: 1; color: "#050505" }
                }
            }
            // Superficie ruvida: puntini chiari e scuri fissi
            Canvas {
                anchors.fill: parent
                opacity: 0.5
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onPaint: {
                    var c = getContext("2d"); c.reset()
                    var seed = 7
                    function rnd() { seed = (seed * 16807) % 2147483647; return seed / 2147483647 }
                    var n = Math.round(width * height / 5)
                    for (var i = 0; i < n; ++i) {
                        c.fillStyle = rnd() < 0.5 ? "rgba(255,255,255,0.10)" : "rgba(0,0,0,0.35)"
                        c.fillRect(rnd() * width, rnd() * height, 1, 1)
                    }
                }
            }
            // Incavo a mezza luna
            Item {
                id: notch
                readonly property real theta: (root.frac - 0.5) * 2 * root.travel
                readonly property real a1: Math.max(-Math.PI / 2, Math.min(Math.PI / 2, theta + root.notchArc / 2))
                readonly property real a0: Math.max(-Math.PI / 2, Math.min(Math.PI / 2, theta - root.notchArc / 2))
                width: parent.width
                y: body.mid - body.r * Math.sin(a1)
                height: Math.max(1, body.r * (Math.sin(a1) - Math.sin(a0)))
                // più chiaro dove guarda la luce (verso la battuta lontana), più scuro verso le estremità
                readonly property real light: Math.cos(theta) * (theta > 0 ? 1.0 : 0.85)
                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        GradientStop { position: 0; color: "#000000" }
                        GradientStop { position: 0.12; color: Qt.rgba(0.10, 0.10, 0.11, 1) }
                        GradientStop { position: 0.5; color: Qt.rgba(0.14 + 0.16 * notch.light, 0.14 + 0.16 * notch.light, 0.15 + 0.16 * notch.light, 1) }
                        GradientStop { position: 0.86; color: Qt.rgba(0.20 + 0.18 * notch.light, 0.20 + 0.18 * notch.light, 0.21 + 0.18 * notch.light, 1) }
                        GradientStop { position: 1; color: Qt.rgba(0.30 + 0.22 * notch.light, 0.30 + 0.22 * notch.light, 0.31 + 0.22 * notch.light, 1) }
                    }
                }
            }
        }
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.SizeVerCursor
        function update(y) {
            var f = 1 - Math.max(0, Math.min(1, y / root.height))
            var v = Math.round(root.minimum + f * (root.maximum - root.minimum))
            if (v !== root.value) { root.value = v; root.moved(v) }
        }
        onPressed: function(m) { back.stop(); update(m.y) }
        onPositionChanged: function(m) { if (pressed) update(m.y) }
        onReleased: if (root.spring) back.start()
        onWheel: function(w) {
            var step = (root.maximum - root.minimum) / 64
            var v = Math.max(root.minimum, Math.min(root.maximum, root.value + (w.angleDelta.y > 0 ? step : -step)))
            root.value = Math.round(v); root.moved(root.value)
        }
    }
    NumberAnimation {
        id: back
        target: root; property: "value"; to: (root.minimum + root.maximum) / 2; duration: 120
        onFinished: root.moved(root.value)
    }
}
