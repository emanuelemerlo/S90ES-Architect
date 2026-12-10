import QtQuick

// Tastiera di 88 tasti (PAN-01). Come in JD-Xi Alchemist il tasto premuto si abbassa,
// si scurisce e mostra in alto il panno rosso; le note del MIDI Player hanno una velatura.
Item {
    id: root
    property int low: 21
    property int high: 108
    property var active: ({})          // nota -> sorgente ("mouse", "instrument", "player")
    property int activeVersion: 0
    property bool sounding: true       // offline i tasti si muovono ma non suonano
    property bool showLabels: true
    signal notePressed(int note, int velocity)
    signal noteReleased(int note)

    function setNote(note, on, source) {
        if (on) active[note] = source; else delete active[note]
        activeVersion++
    }
    function isBlack(n) { var k = n % 12; return k === 1 || k === 3 || k === 6 || k === 8 || k === 10 }
    function whiteIndex(n) {
        var c = 0
        for (var i = low; i < n; i++) if (!isBlack(i)) c++
        return c
    }
    readonly property int whiteCount: whiteIndex(high + 1)
    readonly property real keyW: width / whiteCount

    Rectangle { anchors.fill: parent; color: "#050505" }
    // Panno bordeaux dietro i tasti, come sullo strumento
    Rectangle { width: parent.width; height: Math.max(2, root.height * 0.022); color: "#6e1a22"; z: 3
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: Math.max(1, parent.height * 0.35); color: "#3a0d12" } }

    component Key: Rectangle {
        id: key
        property int note
        property bool black: root.isBlack(note)
        readonly property string src: { root.activeVersion; return root.active[note] || "" }
        readonly property bool down: src !== ""
        x: black ? (root.whiteIndex(note) * root.keyW - root.keyW * 0.3) : root.whiteIndex(note) * root.keyW + 0.5
        y: down ? (black ? 2 : 3) : 0
        z: black ? 2 : 1
        width: black ? root.keyW * 0.6 : root.keyW - 1
        height: (black ? root.height * 0.6 : root.height) - y
        radius: black ? 1.5 : 2
        gradient: Gradient {
            GradientStop { position: 0; color: key.black ? (key.down ? "#3a3a3c" : "#1a1a1c") : (key.down ? "#c9c7c0" : "#ebe9e2") }
            GradientStop { position: 0.7; color: key.black ? (key.down ? "#2a2a2c" : "#0c0c0d") : (key.down ? "#bfbdb6" : "#f6f5f0") }
            GradientStop { position: 1; color: key.black ? (key.down ? "#1a1a1b" : "#000000") : (key.down ? "#a9a7a0" : "#dddbd3") }
        }
        // Tasti neri: faccia superiore lucida con un riflesso lungo il tasto e il fronte smussato
        Rectangle {
            visible: key.black
            x: parent.width * 0.14; width: parent.width * 0.72; y: 0; height: parent.height * 0.9; radius: 1
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "#141416" }
                GradientStop { position: 0.35; color: "#3a3a3e" }
                GradientStop { position: 0.6; color: "#232326" }
                GradientStop { position: 1; color: "#101012" }
            }
        }
        Rectangle { visible: key.black; anchors.bottom: parent.bottom; width: parent.width; height: parent.height * 0.1; radius: 1.5
            gradient: Gradient { GradientStop { position: 0; color: "#2e2e31" } GradientStop { position: 1; color: "#060606" } } }
        Rectangle { anchors.fill: parent; radius: 2; color: Theme.playerTint; opacity: key.src === "player" ? 0.55 : 0 }
        Rectangle { width: parent.width; height: key.down ? 4 : 0; color: Theme.felt }
        Text {
            visible: root.showLabels && !key.black && key.note % 12 === 0
            text: "C" + (Math.floor(key.note / 12) - 1)
            anchors.bottom: parent.bottom; anchors.bottomMargin: 4; anchors.horizontalCenter: parent.horizontalCenter
            font.pixelSize: Math.max(8, root.keyW * 0.35); color: "#8a8d94"
        }
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Key %1").arg(note)
        MouseArea {
            anchors.fill: parent
            onPressed: function(m) {
                var vel = Math.round(30 + 97 * Math.min(1, m.y / key.height))  // più in basso, più forte
                root.notePressed(key.note, vel)
            }
            onReleased: root.noteReleased(key.note)
            onCanceled: root.noteReleased(key.note)
        }
    }
    Repeater { model: root.high - root.low + 1; delegate: Key { note: root.low + index } }
}
