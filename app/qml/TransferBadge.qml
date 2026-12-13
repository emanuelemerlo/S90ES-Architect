import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Trasferimento lungo in corso con lo strumento (Bulk Dump in lettura o in scrittura): finché dura,
// lo strumento può rispondere in ritardo a tasti e note. Una tastierina con un'onda di tasti che corre
// verso lo strumento (scrittura) o verso l'app (lettura), una frase che cambia e i byte passati.
// Compare solo dopo un secondo di traffico (MidiController::updateTransfer).
Rectangle {
    id: badge
    readonly property bool writing: midi.transferKind === "write"
    readonly property var phrases: writing
        ? [qsTr("Teaching the S90 ES something new…"), qsTr("Bytes on their way to the S90 ES…"), qsTr("Shh, the S90 ES is listening…")]
        : [qsTr("The S90 ES is telling its secrets…"), qsTr("Bytes coming down the MIDI cable…"), qsTr("31,250 bits per second, as fast as 1983 allows…")]
    property int phrase: 0
    property int wave: 0
    readonly property int keys: 9

    visible: midi.transferring
    // Larghezza fissa: la frase che cambia e i byte che crescono non devono spostare i comandi
    // accanto; se manca spazio si accorcia la frase (resta almeno la tastierina)
    implicitWidth: 360
    implicitHeight: 34
    Layout.preferredWidth: 360
    Layout.maximumWidth: 360
    Layout.minimumWidth: 74
    Layout.fillWidth: true   // senza fillWidth il layout non la stringe e spinge fuori i comandi
    radius: height / 2
    color: Theme.surface2
    border.color: writing ? Theme.orange : Theme.accent
    border.width: 1

    function kb(n) { return n < 1024 ? qsTr("%1 bytes").arg(n) : qsTr("%1 KB").arg((n / 1024).toFixed(1)) }

    onVisibleChanged: if (visible) { phrase = Math.floor(Math.random() * phrases.length); wave = 0 }
    Timer { running: badge.visible; repeat: true; interval: 90; onTriggered: badge.wave = (badge.wave + 1) % (badge.keys + 4) }
    Timer { running: badge.visible; repeat: true; interval: 3200; onTriggered: badge.phrase = (badge.phrase + 1) % badge.phrases.length }

    ToolTip.visible: hover.hovered
    ToolTip.delay: 300
    ToolTip.text: qsTr("Data transfer with the instrument in progress: until it ends, the S90 ES may answer keys and notes with some delay.")
    HoverHandler { id: hover }

    Accessible.role: Accessible.StaticText
    Accessible.name: (writing ? qsTr("Writing to the instrument") : qsTr("Reading from the instrument")) + ", " + kb(midi.transferBytes)

    TextMetrics { id: bytesWidth; font.pixelSize: 11; text: "9999.9 KB" }

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 12
        spacing: 8
        clip: true
        // La tastierina: i tasti si accendono uno dopo l'altro nella direzione del trasferimento
        Rectangle {
            implicitWidth: badge.keys * 6 + 4; implicitHeight: 18
            Layout.minimumWidth: implicitWidth; Layout.preferredWidth: implicitWidth
            radius: 3; color: Theme.surface; border.color: Theme.borderStrong
            Row {
                anchors.fill: parent; anchors.margins: 2; spacing: 1
                Repeater {
                    model: badge.keys
                    Rectangle {
                        required property int index
                        readonly property int pos: badge.writing ? index : badge.keys - 1 - index
                        readonly property int d: badge.wave - pos
                        width: 5; height: parent.height; radius: 1
                        color: d >= 0 && d < 3 ? (badge.writing ? Theme.orange : Theme.accent) : "#eef0f3"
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
        Text {
            text: badge.phrases[badge.phrase % badge.phrases.length]
            Layout.fillWidth: true; elide: Text.ElideRight
            color: Theme.text; font.pixelSize: 12
        }
        Text {
            text: badge.kb(midi.transferBytes)
            visible: badge.width > 200
            Layout.preferredWidth: bytesWidth.width; horizontalAlignment: Text.AlignRight
            color: Theme.textDim; font.pixelSize: 11
        }
    }
}
