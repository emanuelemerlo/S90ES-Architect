import QtQuick

// Una pagina creata quando serve: alla prima apertura della scheda, o poco dopo l'avvio in sottofondo
// (Main.preload). Così la finestra compare prima: creare tutti gli editor all'avvio costava secondi
// (log 8/12/2026, startup.phase qml). Nelle prove automatiche (S90ES_UI_TEST) tutto è subito pronto.
Loader {
    id: lp
    property bool wanted: false
    active: wanted || appSettings.uiTest !== ""
    asynchronous: appSettings.uiTest === ""
    onVisibleChanged: if (visible) wanted = true
    Component.onCompleted: if (visible) wanted = true

    Text {
        anchors.centerIn: parent
        visible: lp.visible && lp.status !== Loader.Ready
        text: qsTr("Loading…")
        color: Theme.textDim; font.pixelSize: 14
    }
}
