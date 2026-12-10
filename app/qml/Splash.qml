import QtQuick

// Schermata iniziale con il logo S90ES Architect (concetto L «Brochure»):
// nero con l'alone lime, due semicerchi attraversati dall'onda, «S90ES» a pennello (Mr Dafoe), «ARCHITECT» in Montserrat.
// Si chiude da sola dopo un paio di secondi, con un clic o con un tasto. Si spegne nelle Impostazioni.
Item {
    id: splash
    property bool hold: false            // prova automatica: resta aperta per la fotografia
    readonly property real u: Math.max(0.3, Math.min(width / 1000, height / 620))
    // Avanzamento delle fasi, da 0 a 1 (le misure seguono la dimensione della finestra)
    property real revealT: 0
    property real archT: 0
    property real swashT: 0
    // Riflesso di luce che attraversa logo e scritte da sinistra a destra (centro della banda, in
    // frazioni della larghezza del logo)
    property real sheen: -0.4
    signal finished()

    visible: opacity > 0
    focus: visible
    Keys.onPressed: function(e) { splash.dismiss(); e.accepted = true }
    function dismiss() { if (!fadeOut.running && opacity > 0) { intro.stop(); sheenLoop.stop(); fadeOut.duration = 220; fadeOut.start() } }

    Rectangle { anchors.fill: parent; color: "#000000" }
    Image {
        id: bg
        anchors.fill: parent; opacity: 0
        source: "qrc:/qt/qml/S90ES/resources/brand/splash_bg.jpg"
        fillMode: Image.PreserveAspectCrop; asynchronous: false
    }
    // Scritta d'ambiente in oro, come i titoli della brochure
    Text {
        id: ghost
        x: 40 * splash.u; y: -40 * splash.u; opacity: 0
        text: "The Architect of Sound"
        font.family: "Montserrat"; font.weight: Font.Medium; font.pixelSize: 140 * splash.u
        color: "#8A6A2A"
    }

    Row {
        id: brand
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -10 * splash.u
        spacing: 18 * splash.u

        Image {
            id: symbol
            anchors.verticalCenter: parent.verticalCenter
            height: 240 * splash.u; width: height * 614 / 512   // le code dell'onda escono ai lati
            source: "qrc:/qt/qml/S90ES/resources/brand/symbol_glow.png"
            sourceSize.width: 614; sourceSize.height: 512
            smooth: true; mipmap: true
            opacity: 0; scale: 0.86
        }
        // Il nome: firma S90ES e ARCHITECT come un solo marchio (BrandWord, lo stesso dell'About)
        BrandWord {
            id: word
            anchors.verticalCenter: parent.verticalCenter
            u: splash.u
            revealT: splash.revealT; archT: splash.archT; swashProgress: splash.swashT
        }
    }

    // La luce che passa da sinistra a destra: due bande sfumate e inclinate, sopra il logo.
    // Solo rettangoli con gradiente che si spostano: niente Canvas ridisegnati a ogni fotogramma né
    // fotografie del logo (la versione precedente su Windows bloccava l'interfaccia).
    Item {
        id: light
        anchors.fill: parent
        clip: true
        visible: splash.sheen > -0.4 && splash.sheen < 1.4
        component Band: Rectangle {
            property real bw: 100
            property real peak: 0.2
            width: bw; height: splash.height * 2
            y: -splash.height / 2
            rotation: 18
            antialiasing: true
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: Qt.rgba(1, 0.98, 0.88, 0) }
                GradientStop { position: 0.5; color: Qt.rgba(1, 0.98, 0.88, peak) }
                GradientStop { position: 1.0; color: Qt.rgba(1, 0.98, 0.88, 0) }
            }
        }
        Band { bw: brand.width * 0.45; peak: 0.10; x: brand.x + splash.sheen * brand.width - bw / 2 }
        Band { bw: brand.width * 0.12; peak: 0.22; x: brand.x + splash.sheen * brand.width - bw / 2 }
    }

    // Rete di sicurezza: qualunque cosa succeda all'animazione, la schermata si chiude
    Timer {
        interval: 7000
        running: splash.visible && !splash.hold
        onTriggered: { intro.stop(); sheenLoop.stop(); fadeOut.stop(); splash.opacity = 0; splash.finished() }
    }

    Column {
        anchors.left: parent.left; anchors.bottom: parent.bottom
        anchors.leftMargin: 56 * splash.u; anchors.bottomMargin: 40 * splash.u
        spacing: 6 * splash.u
        opacity: splash.archT
        Text {
            text: qsTr("EDITOR · LIBRARIAN FOR THE YAMAHA S90 ES")
            font.family: "Montserrat"; font.weight: Font.Medium; font.pixelSize: Math.max(11, 13 * splash.u); font.letterSpacing: 1
            color: "#FF8A1E"
        }
        // Il nome dell'autore ben leggibile (prima era quasi tono su tono con lo sfondo)
        Text {
            text: "Emanuele Merlo"
            font.family: "Montserrat"; font.weight: Font.DemiBold; font.pixelSize: Math.max(13, 17 * splash.u); font.letterSpacing: 0.5
            color: "#F2E6C2"
        }
        Text {
            text: qsTr("Version %1").arg(appSettings.version)
            font.family: "Montserrat"; font.pixelSize: Math.max(10, 12 * splash.u)
            color: "#B9C08A"
        }
    }
    Text {
        anchors.right: parent.right; anchors.bottom: parent.bottom
        anchors.rightMargin: 56 * splash.u; anchors.bottomMargin: 40 * splash.u
        width: Math.min(parent.width * 0.4, 420 * splash.u); horizontalAlignment: Text.AlignRight; wrapMode: Text.WordWrap
        opacity: splash.archT * 0.8
        text: qsTr("Free for non-commercial use · %1 license").arg(appSettings.licenseName) + "\n" + appSettings.repositoryUrl.replace("https://", "") + "\n\n" +
              qsTr("Yamaha and S90 ES are trademarks of Yamaha Corporation; this application is not affiliated with Yamaha.")
        font.pixelSize: Math.max(9, 10 * splash.u); color: "#A4A985"
    }

    MouseArea { anchors.fill: parent; onClicked: splash.dismiss() }

    SequentialAnimation {
        id: intro
        running: splash.visible
        ParallelAnimation {
            NumberAnimation { target: bg; property: "opacity"; to: 1; duration: 500 }
            NumberAnimation { target: symbol; property: "opacity"; to: 1; duration: 600; easing.type: Easing.OutCubic }
            NumberAnimation { target: symbol; property: "scale"; to: 1; duration: 700; easing.type: Easing.OutBack }
        }
        ParallelAnimation {
            NumberAnimation { target: splash; property: "revealT"; to: 1; duration: 650; easing.type: Easing.OutQuad }
            NumberAnimation { target: ghost; property: "opacity"; to: 0.22; duration: 900 }
            SequentialAnimation {
                PauseAnimation { duration: 250 }
                NumberAnimation { target: splash; property: "swashT"; to: 1; duration: 550; easing.type: Easing.OutCubic }
            }
        }
        NumberAnimation { target: splash; property: "archT"; to: 1; duration: 600; easing.type: Easing.OutCubic }
        // La luce passa una volta, poi la schermata resta ancora un attimo
        NumberAnimation { target: splash; property: "sheen"; from: -0.35; to: 1.35; duration: 1100; easing.type: Easing.InOutSine }
        PauseAnimation { duration: splash.hold ? 0 : 500 }
        ScriptAction { script: splash.hold ? sheenLoop.start() : fadeOut.start() }
    }
    // Prova automatica: la luce continua a passare, per vederla nelle fotografie
    SequentialAnimation {
        id: sheenLoop
        loops: Animation.Infinite
        PauseAnimation { duration: 700 }
        NumberAnimation { target: splash; property: "sheen"; from: -0.35; to: 1.35; duration: 1100; easing.type: Easing.InOutSine }
    }
    NumberAnimation {
        id: fadeOut
        target: splash; property: "opacity"; to: 0; duration: 500; easing.type: Easing.InQuad
        onFinished: splash.finished()
    }
}
