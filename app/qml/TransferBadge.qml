import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Trasferimento lungo in corso con lo strumento (Bulk Dump in lettura o in scrittura): finché dura,
// lo strumento può rispondere in ritardo a tasti e note. Una tastierina con un'onda di tasti che corre
// verso lo strumento (scrittura) o verso l'app (lettura). La frase che cambia e i byte passati stanno
// nel suggerimento: nell'intestazione, troncate, perdevano senso, e in vista richiamavano troppo
// l'attenzione (15 dicembre). Compare solo dopo un secondo di traffico (MidiController::updateTransfer).
// Senza trasferimenti la stessa tastierina dice che l'app sta ancora preparando qualcosa (18/12/2026):
// la lettura del catalogo all'avvio o il controllo dei suoi file. L'onda va avanti e indietro, in verde.
Rectangle {
    id: badge
    readonly property bool transfer: midi.transferring
    readonly property bool preparing: !transfer && (catalog.loading || catalog.integrityChecking)
    readonly property bool writing: midi.transferKind === "write"
    readonly property color tint: preparing ? Theme.ok : writing ? Theme.orange : Theme.accent
    readonly property var phrases: preparing
        ? (catalog.loading ? [qsTr("Reading the sound catalogue…")] : [qsTr("Checking the catalogue files…")])
        : writing
        ? [qsTr("Teaching the S90 ES something new…"), qsTr("Bytes on their way to the S90 ES…"), qsTr("Shh, the S90 ES is listening…")]
        : [qsTr("The S90 ES is telling its secrets…"), qsTr("Bytes coming down the MIDI cable…"), qsTr("31,250 bits per second, as fast as 1983 allows…")]
    property int phrase: 0
    property int wave: 0
    readonly property int keys: 9

    visible: transfer || preparing
    // Larghezza fissa e piccola: non sposta i comandi accanto
    implicitWidth: 74
    implicitHeight: 34
    Layout.preferredWidth: 74
    radius: height / 2
    color: Theme.surface2
    border.color: tint
    border.width: 1

    function kb(n) { return n < 1024 ? qsTr("%1 bytes").arg(n) : qsTr("%1 KB").arg((n / 1024).toFixed(1)) }

    onVisibleChanged: if (visible) { phrase = Math.floor(Math.random() * phrases.length); wave = 0 }
    // In preparazione l'onda rimbalza: 0..keys-1 e ritorno
    Timer { running: badge.visible; repeat: true; interval: 90; onTriggered: badge.wave = (badge.wave + 1) % (badge.preparing ? 2 * badge.keys - 2 : badge.keys + 4) }
    Timer { running: badge.visible; repeat: true; interval: 3200; onTriggered: badge.phrase = (badge.phrase + 1) % badge.phrases.length }

    ToolTip.visible: hover.hovered
    ToolTip.delay: 300
    ToolTip.text: preparing
                  ? phrases[0] + "\n" + qsTr("The app is still getting ready: the sound catalogue and what uses it will be available in a moment.")
                  : phrases[phrase % phrases.length] + "  " + kb(midi.transferBytes) + "\n"
                    + qsTr("Data transfer with the instrument in progress: until it ends, the S90 ES may answer keys and notes with some delay.")
    HoverHandler { id: hover }

    Accessible.role: Accessible.StaticText
    Accessible.name: preparing ? phrases[0]
                     : (writing ? qsTr("Writing to the instrument") : qsTr("Reading from the instrument")) + ", " + kb(midi.transferBytes)

    Item {
        id: row
        anchors.fill: parent
        // La tastierina: i tasti si accendono uno dopo l'altro nella direzione del trasferimento
        Rectangle {
            width: badge.keys * 6 + 4; height: 18
            anchors.centerIn: parent
            radius: 3; color: Theme.surface; border.color: Theme.borderStrong
            Row {
                anchors.fill: parent; anchors.margins: 2; spacing: 1
                Repeater {
                    model: badge.keys
                    Rectangle {
                        required property int index
                        readonly property int pos: badge.writing ? index : badge.keys - 1 - index
                        // in preparazione: un tasto acceso che va e viene, con la scia dietro
                        readonly property int bounce: badge.wave < badge.keys ? badge.wave : 2 * badge.keys - 2 - badge.wave
                        readonly property int d: badge.preparing ? Math.abs(bounce - index) : badge.wave - pos
                        width: 5; height: parent.height; radius: 1
                        color: d >= 0 && d < (badge.preparing ? 2 : 3) ? badge.tint : "#eef0f3"
                        opacity: d === 0 ? 1 : d === 1 ? 0.75 : d === 2 ? 0.5 : 0.85
                        Behavior on color { ColorAnimation { duration: 80 } }
                    }
                }
            }
            // tasti neri
            Row {
                x: 2 + 4; y: 2; spacing: 0
                Repeater {
                    model: [1, 1, 0, 1, 1, 1, 0, 1]
                    Item {
                        required property var modelData
                        width: 6; height: 9
                        Rectangle { visible: parent.modelData === 1; width: 3; height: 9; color: "#15171a"; radius: 1 }
                    }
                }
            }
        }
    }
}
