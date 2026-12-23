import QtQuick

// Rotella del mouse su uno slider (segnalazione di un utente, 21/12/2026): una tacca = un passo,
// con Maiuscole o Ctrl dieci passi. Solo il mouse: con touchpad, tocco e penna la pagina scorre come prima.
// Per non cambiare valori mentre si scorre la pagina, la rotella vale solo dopo che il puntatore è rimasto
// fermo sul controllo per un attimo; prima la rotella passa alla pagina.
Item {
    id: root
    anchors.fill: parent
    signal step(int n)
    property bool active: true   // non «enabled»: quello di Item non va ridefinito
    property bool armed: false
    property real acc: 0

    HoverHandler {
        id: hover
        acceptedDevices: PointerDevice.Mouse
        onHoveredChanged: { root.armed = false; root.acc = 0; if (hovered) arm.restart(); else arm.stop() }
        onPointChanged: if (!root.armed) arm.restart()
    }
    Timer { id: arm; interval: 350; onTriggered: root.armed = hover.hovered }
    WheelHandler {
        acceptedDevices: PointerDevice.Mouse
        enabled: root.active
        onWheel: function(w) {
            if (!root.armed) { w.accepted = false; return }
            const d = w.angleDelta.y !== 0 ? w.angleDelta.y : w.angleDelta.x
            root.acc += d
            const n = root.acc > 0 ? Math.floor(root.acc / 120) : Math.ceil(root.acc / 120)
            if (n === 0) return
            root.acc -= n * 120
            root.step(n * ((w.modifiers & (Qt.ShiftModifier | Qt.ControlModifier)) ? 10 : 1))
        }
    }
}
