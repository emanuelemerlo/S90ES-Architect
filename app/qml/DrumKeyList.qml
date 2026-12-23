import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Lista dei 73 tasti del Drum Kit: nota, wave, livello, pan, accordatura, gruppo alternato,
// mandate e uscita in una tabella. Un clic sceglie il tasto, Ctrl e Maiusc ne scelgono più
// d'uno da modificare insieme (DRM-10): livello e mandate cambiano della stessa quantità.
Item {
    id: list
    required property var editor
    signal openKey(int index)
    readonly property var keys: { editor.revision; return editor.keySummary() }
    property var held: null   // valori in trascinamento, per non ricreare la riga
    readonly property var cols: [[qsTr("Key"), 52], [qsTr("Wave"), -1], [qsTr("Level"), 150], [qsTr("Pan"), 110], [qsTr("Tune"), 70], [qsTr("Alt group"), 70], [qsTr("Reverb"), 110], [qsTr("Chorus"), 110], [qsTr("Output"), 70]]

    function pick(i, mods) {
        if (mods & Qt.ControlModifier) { editor.toggleLinked(i); return }
        if (mods & Qt.ShiftModifier) { editor.linkRange(editor.instanceIndex, i); return }
        editor.instanceIndex = i
    }

    component Mini: Slider {
        id: ms
        property string pid
        property int key
        property bool bipolar: false
        Layout.preferredWidth: 100; implicitHeight: 20
        stepSize: 1; live: true
        // Il valore segue i dati solo fuori dal trascinamento, così la riga non perde il cursore
        property int target: 0
        onTargetChanged: if (!pressed) value = target
        Component.onCompleted: value = target
        onPressedChanged: if (!pressed) value = target
        onMoved: list.editor.setValue(pid, key, Math.round(value))
        WheelStep { onStep: function(n) { list.editor.setValue(ms.pid, ms.key, Math.max(ms.from, Math.min(ms.to, ms.target + n))) } }
        readonly property real zero: bipolar ? 0.5 : 0
        background: Rectangle { x: ms.leftPadding; y: ms.topPadding + ms.availableHeight / 2 - 2; width: ms.availableWidth; height: 4; radius: 2; color: Theme.track
            Rectangle { x: Math.min(ms.zero, ms.visualPosition) * parent.width; width: Math.abs(ms.visualPosition - ms.zero) * parent.width; height: 4; radius: 2; color: Theme.accent } }
        handle: Rectangle { x: ms.leftPadding + ms.visualPosition * (ms.availableWidth - width); y: ms.topPadding + ms.availableHeight / 2 - 5; width: 10; height: 10; radius: 5; color: ms.pressed ? Theme.text : Theme.textSoft }
    }

    ColumnLayout {
        anchors.fill: parent; spacing: 4
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
            text: qsTr("Click a row to edit the key, Ctrl+click or Shift+click to choose several: then level, pan and sends move together. Double click opens the key pages.")
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 0
            Repeater {
                model: list.cols
                delegate: Text {
                    required property var modelData
                    Layout.preferredWidth: modelData[1] > 0 ? modelData[1] : -1
                    Layout.fillWidth: modelData[1] < 0
                    text: modelData[0]; color: Theme.textDim; font.pixelSize: 12; font.bold: true; leftPadding: 6
                }
            }
        }
        ListView {
            id: lv
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true; model: list.keys.length
            ScrollBar.vertical: ScrollBar { }
            Component.onCompleted: positionViewAtIndex(list.editor.instanceIndex, ListView.Center)
            delegate: Rectangle {
                id: row
                required property int index
                readonly property var modelData: list.keys[index] || ({})
                readonly property bool sel: list.editor.instanceIndex === modelData.index
                readonly property bool linked: list.editor.linked.indexOf(modelData.index) >= 0
                width: lv.width; height: appSettings.touchMode ? 36 : 26
                color: sel ? Theme.selected : linked ? Theme.linkedBg : (index % 2 ? Theme.stripe : "transparent")
                opacity: modelData.on ? 1 : 0.55
                MouseArea {
                    anchors.fill: parent
                    onClicked: function(m) { list.pick(row.modelData.index, m.modifiers) }
                    onDoubleClicked: list.openKey(row.modelData.index)
                }
                RowLayout {
                    anchors.fill: parent; spacing: 0
                    Text { Layout.preferredWidth: 52; leftPadding: 6; text: row.modelData.label; color: Theme.text; font.family: Theme.mono; font.bold: row.sel }
                    Text { Layout.fillWidth: true; leftPadding: 6; text: row.modelData.on ? row.modelData.wave : qsTr("off"); color: row.modelData.on ? Theme.text : Theme.textDim; elide: Text.ElideRight }
                    RowLayout {
                        Layout.preferredWidth: 150; spacing: 4
                        Mini { pid: row.modelData.levelId; key: row.modelData.index; from: 0; to: 127; target: row.modelData.level }
                        Text { text: row.modelData.level; color: Theme.textSoft; font.pixelSize: 12 }
                    }
                    RowLayout {
                        Layout.preferredWidth: 110; spacing: 4
                        Mini { Layout.preferredWidth: 70; pid: row.modelData.panId; key: row.modelData.index; from: row.modelData.panMin; to: row.modelData.panMax; target: row.modelData.pan; bipolar: true }
                        Text { text: row.modelData.panText; color: Theme.textSoft; font.pixelSize: 12 }
                    }
                    Text { Layout.preferredWidth: 70; leftPadding: 6; color: Theme.textSoft; font.pixelSize: 12
                           text: (row.modelData.coarse > 0 ? "+" : "") + row.modelData.coarse + (row.modelData.fine ? " / " + (row.modelData.fine > 0 ? "+" : "") + row.modelData.fine : "") }
                    Text { Layout.preferredWidth: 70; leftPadding: 6; text: row.modelData.alt; color: Theme.textSoft; font.pixelSize: 12 }
                    RowLayout {
                        Layout.preferredWidth: 110; spacing: 4
                        Mini { Layout.preferredWidth: 70; pid: row.modelData.revId; key: row.modelData.index; from: 0; to: 127; target: row.modelData.rev }
                        Text { text: row.modelData.rev; color: Theme.textSoft; font.pixelSize: 12 }
                    }
                    RowLayout {
                        Layout.preferredWidth: 110; spacing: 4
                        Mini { Layout.preferredWidth: 70; pid: row.modelData.choId; key: row.modelData.index; from: 0; to: 127; target: row.modelData.cho }
                        Text { text: row.modelData.cho; color: Theme.textSoft; font.pixelSize: 12 }
                    }
                    Text { Layout.preferredWidth: 70; leftPadding: 6; text: row.modelData.out; color: Theme.textSoft; font.pixelSize: 12; elide: Text.ElideRight }
                }
            }
        }
    }
}
