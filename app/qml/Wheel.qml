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

    Rectangle {
        anchors.fill: parent
        radius: 4
        color: "#020202"
        border.color: "#2a2827"
        clip: true
        Rectangle {
            id: thumb
            width: parent.width - 6
            height: parent.height * 0.3
            x: 3
            radius: 5
            y: (1 - (root.value - root.minimum) / (root.maximum - root.minimum)) * (root.height - height)
            // Rotella vista dall'alto: più chiara dove la luce la prende, zigrinata
            gradient: Gradient {
                GradientStop { position: 0; color: "#141415" }
                GradientStop { position: 0.4; color: "#353537" }
                GradientStop { position: 1; color: "#0b0b0c" }
            }
            Repeater {
                model: 7
                delegate: Rectangle { required property int index; width: parent.width; height: 1; y: parent.height * (0.12 + index * 0.12); color: "#000"; opacity: 0.45 }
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
