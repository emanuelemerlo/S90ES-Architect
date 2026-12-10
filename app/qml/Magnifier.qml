import QtQuick

// Lente d'ingrandimento sopra un elemento (il pannello dello strumento): un cerchio che segue il
// mouse e mostra la zona sotto il puntatore ingrandita. Il pannello viene ridisegnato a una
// risoluzione più alta, così le scritte restano nitide. Non intercetta clic né rotella:
// sotto la lente si continua a usare il pannello normalmente.
Item {
    id: lens
    required property Item target
    property bool active: true
    property real zoom: 2.5
    property real diameter: 240
    property real limitY: 1.0      // frazione dell'altezza in cui la lente compare (la parte alta del pannello)
    property point testPoint: Qt.point(-1, -1)   // solo per le immagini della documentazione
    readonly property bool testing: testPoint.x >= 0
    readonly property real px: testing ? testPoint.x : hover.point.position.x
    readonly property real py: testing ? testPoint.y : hover.point.position.y
    // Con il renderer software gli shader non funzionano: la lente non c'è e l'opzione si nasconde
    readonly property bool supported: GraphicsInfo.api !== GraphicsInfo.Software
    readonly property bool shown: supported && active && (hover.hovered || testing) && py < height * limitY
                                  && target.width > 0 && target.height > 0

    x: target.x; y: target.y; width: target.width; height: target.height

    HoverHandler { id: hover }

    ShaderEffectSource {
        id: tex
        sourceItem: lens.target
        live: lens.shown
        hideSource: false
        visible: false
        smooth: true
        textureSize: Qt.size(Math.min(8192, Math.round(lens.target.width * lens.zoom)),
                             Math.min(8192, Math.round(lens.target.height * lens.zoom)))
    }

    ShaderEffect {
        visible: lens.shown
        width: lens.diameter; height: lens.diameter
        x: lens.px - width / 2
        y: lens.py - height / 2
        property variant source: tex
        property point center: Qt.point(lens.px / lens.width, lens.py / lens.height)
        property size span: Qt.size(width / 2 / lens.zoom / lens.width, height / 2 / lens.zoom / lens.height)
        property color ring: Theme.accent
        fragmentShader: "qrc:/qt/qml/S90ES/resources/shaders/lens.frag.qsb"
    }
}
