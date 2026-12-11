import QtQuick
import QtQuick.Controls

// Data dial (PAN-12): rotella del mouse, trascinamento verticale. Il clic apre la vista con tutti i
// suoni del banco (segnale browse) oppure l'elenco dei programmi vicini, secondo l'impostazione;
// tasto destro o pressione lunga aprono l'altra delle due.
Item {
    id: root
    property int value: 0
    property int count: 128
    property var nameOf: function(i) { return "" }
    signal changed(int value)
    // In modo EDIT la manopola non sceglie programmi: segnala solo di quanto è stata girata
    property bool free: false
    signal turned(int delta)
    property string clickOpens: "grid"   // "grid" o "list"
    signal browse()
    function openView(kind) { if (kind === "grid") browse(); else list.open() }
    implicitWidth: 110
    implicitHeight: 110
    Accessible.role: Accessible.Dial
    Accessible.name: qsTr("Data dial: choose the program")

    function step(d) {
        if (free) { turned(d); return }
        // Non si assegna value: resta legato al programma del pannello, che si aggiorna con changed()
        var v = ((value + d) % count + count) % count
        if (v !== value) changed(v)
    }
    // Come sullo strumento: anello incassato, manopola nera opaca e una sfera lucida per il dito
    Rectangle { anchors.centerIn: parent; width: parent.width * 1.08; height: width; radius: width / 2; color: "#050505"
        border.color: "#2e2c2a"; border.width: 1 }
    Rectangle {
        anchors.fill: parent
        radius: width / 2
        gradient: Gradient {
            GradientStop { position: 0; color: "#2c2b2b" }
            GradientStop { position: 0.5; color: "#1c1b1b" }
            GradientStop { position: 1; color: "#0f0e0e" }
        }
        border.color: "#000"; border.width: 1
    }
    Item {
        anchors.fill: parent
        rotation: root.value * 15 + 150
        Rectangle {
            width: parent.width * 0.3; height: width; radius: width / 2
            x: parent.width * 0.35; y: parent.height * 0.06
            rotation: -parent.rotation   // il riflesso resta in alto a sinistra mentre la manopola gira
            color: "#050505"
            gradient: Gradient {
                GradientStop { position: 0; color: "#3c4450" }
                GradientStop { position: 0.45; color: "#0d0f12" }
                GradientStop { position: 1; color: "#000" }
            }
            Rectangle { x: parent.width * 0.2; y: parent.height * 0.14; width: parent.width * 0.38; height: parent.height * 0.22; radius: height / 2
                color: "#ffffff"; opacity: 0.55; rotation: -25 }
        }
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.SizeVerCursor
        property real startY: 0
        property bool dragged: false
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        pressAndHoldInterval: 600
        property bool held: false
        onPressed: function(m) { startY = m.y; dragged = false; held = false }
        onPositionChanged: function(m) {
            var d = Math.trunc((startY - m.y) / 8)
            if (d !== 0) { root.step(d); startY -= d * 8; dragged = true }
        }
        onPressAndHold: if (!dragged && !root.free) { held = true; root.openView(root.clickOpens === "grid" ? "list" : "grid") }
        onClicked: function(m) {
            if (dragged || held || root.free) return
            const other = root.clickOpens === "grid" ? "list" : "grid"
            root.openView(m.button === Qt.RightButton ? other : root.clickOpens)
        }
        onWheel: function(w) { root.step(w.angleDelta.y > 0 ? 1 : -1) }
    }
    Popup {
        id: list
        x: root.width + 8; y: -root.height * 0.5
        width: 260; padding: 6
        background: Rectangle { color: Theme.surface; border.color: Theme.borderStrong; radius: 8 }
        contentItem: Column {
            spacing: 2
            Repeater {
                model: 9
                delegate: Rectangle {
                    readonly property int p: ((root.value + index - 4) % root.count + root.count) % root.count
                    width: 248; height: 24; radius: 4
                    color: index === 4 ? Theme.selected : (ma.containsMouse ? Theme.surface2 : "transparent")
                    Row {
                        anchors.verticalCenter: parent.verticalCenter; x: 8; spacing: 10
                        Text { text: String(parent.parent.p + 1).padStart(3, "0"); color: Theme.textDim; font.family: Theme.mono }
                        Text { text: root.nameOf(parent.parent.p); color: Theme.text }
                    }
                    // Il numero va letto prima di ogni altra cosa: p dipende da root.value e cambierebbe
                    MouseArea { id: ma; anchors.fill: parent; hoverEnabled: true; onClicked: { var chosen = p; list.close(); root.changed(chosen) } }
                }
            }
            Text { text: qsTr("Wheel to scroll · click to choose"); color: Theme.textDim; font.pixelSize: 12; leftPadding: 6 }
        }
        WheelHandler { onWheel: function(w) { root.step(w.angleDelta.y > 0 ? 1 : -1) } }
    }
}
