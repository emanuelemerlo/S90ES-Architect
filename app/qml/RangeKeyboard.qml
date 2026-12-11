import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Tastiera degli 88 tasti con gli intervalli di Element, parti e zone (VCE-21, MST-12).
// Per ogni istanza una fascia allineata ai tasti: nome, note estreme e velocity. Le fasce che
// escono dagli 88 tasti (il range va da C-2 a G8) finiscono al bordo con una freccia.
// L'istanza scelta colora i tasti del suo intervallo; un clic su un tasto dice dove va la nota.
// Le estremità delle fasce si trascinano per cambiare Note Limit Low e High.
Item {
    id: kb
    required property var editor
    property bool collapsed: false
    readonly property var ranges: { editor.revision; return editor.rangeSummary() }
    readonly property int low: 21     // A-1
    readonly property int high: 108   // C7
    readonly property int bandH: appSettings.touchMode ? 22 : 16
    readonly property int keysH: 42
    readonly property int maxBands: 8
    readonly property int shownBands: Math.min(ranges.length, maxBands)
    implicitHeight: 24 + (collapsed ? 0 : keysH + 4 + shownBands * (bandH + 2) + (ranges.length > maxBands ? 0 : 0) + 20)
    property int probe: -1          // ultimo tasto toccato
    property var drag: null         // {index, end: "lo"/"hi", note}
    readonly property var tones: ["#5ab0ff", "#ffb35a", Theme.solo, "#e88bd8", Theme.linked, "#ff8b8b", "#8be0e0", "#e0d68b"]

    function isBlack(n) { var k = ((n % 12) + 12) % 12; return k === 1 || k === 3 || k === 6 || k === 8 || k === 10 }
    readonly property var whiteIdx: {
        var a = {}, c = 0
        for (var n = low; n <= high; n++) { a[n] = c; if (!isBlack(n)) c++ }
        a.count = c
        return a
    }
    readonly property real kw: keys.width / Math.max(1, whiteIdx.count)
    function leftOf(n) {
        if (n < low) return 0
        if (n > high) return keys.width
        return isBlack(n) ? whiteIdx[n] * kw - kw * 0.32 : whiteIdx[n] * kw
    }
    function rightOf(n) {
        if (n < low) return 0
        if (n > high) return keys.width
        return isBlack(n) ? leftOf(n) + kw * 0.64 : leftOf(n) + kw
    }
    // Oltre i bordi della tastiera si arriva agli estremi del range dello strumento: C-2 (0) e G8 (127)
    function noteAt(x) {
        if (x < -6) return 0
        if (x > keys.width + 6) return 127
        if (x <= 0) return low
        if (x >= keys.width) return high
        var w = Math.floor(x / kw), best = low
        for (var n = low; n <= high; n++) if (!isBlack(n) && whiteIdx[n] === w) { best = n; break }
        return best
    }
    function noteName(n) {
        var names = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
        return names[((n % 12) + 12) % 12] + (Math.floor(n / 12) - 2)
    }
    // Con Low più alto di High l'intervallo è invertito: suona da C-2 a High e da Low a G8 (manuale dell'S90 ES)
    function inRange(n, lo, hi) { return lo <= hi ? n >= lo && n <= hi : n <= hi || n >= lo }
    function rangeOf(r) {
        if (drag && drag.index === r.index) return drag.end === "lo" ? [drag.note, r.hi] : [r.lo, drag.note]
        return [r.lo, r.hi]
    }
    readonly property var selected: {
        for (var i = 0; i < ranges.length; i++) if (ranges[i].index === editor.instanceIndex) return ranges[i]
        return null
    }
    readonly property string probeText: {
        if (probe < 0) return ""
        var hits = []
        for (var i = 0; i < ranges.length; i++) {
            var r = ranges[i], lr = rangeOf(r)
            if (kb.inRange(probe, lr[0], lr[1]) && r.on)
                hits.push(r.label + (r.info ? " (" + r.info + ")" : ""))
        }
        return hits.length ? qsTr("%1 plays: %2").arg(noteName(probe)).arg(hits.join(", ")) : qsTr("%1: nothing plays").arg(noteName(probe))
    }

    RowLayout {
        id: head
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
        height: 22; spacing: 8
        AbstractButton {
            id: tg
            implicitWidth: tgt.implicitWidth + 12; implicitHeight: 20
            onClicked: kb.collapsed = !kb.collapsed
            contentItem: Text { id: tgt; text: (kb.collapsed ? "▸ " : "▾ ") + qsTr("Key ranges"); color: Theme.textDim; font.pixelSize: 12; font.bold: true; verticalAlignment: Text.AlignVCenter }
            background: Rectangle { radius: 4; color: tg.hovered ? Theme.surface2 : "transparent" }
        }
        Text {
            Layout.fillWidth: true; elide: Text.ElideRight; font.pixelSize: 12
            color: kb.probe >= 0 ? Theme.text : Theme.textDim
            text: kb.collapsed ? "" : kb.probe >= 0 ? kb.probeText : qsTr("Click a key to see where it goes; drag the ends of a band to change the range.")
        }
    }

    Item {
        id: keys
        visible: !kb.collapsed
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: head.bottom; anchors.topMargin: 2
        height: kb.keysH
        Repeater {
            model: kb.high - kb.low + 1
            delegate: Rectangle {
                id: key
                required property int index
                readonly property int note: kb.low + index
                readonly property bool black: kb.isBlack(note)
                readonly property bool inSel: {
                    if (!kb.selected) return false
                    var lr = kb.rangeOf(kb.selected)
                    return kb.inRange(note, lr[0], lr[1])
                }
                x: kb.leftOf(note); z: black ? 2 : 1
                width: black ? kb.kw * 0.64 : kb.kw - 1
                height: black ? keys.height * 0.62 : keys.height
                radius: 2
                color: kb.probe === note ? Theme.accent : inSel ? (black ? "#2d5a7a" : "#a8d4f5") : (black ? "#1c1c1e" : "#eeeeea")
                border.color: black ? "#000" : "#9a9a96"
                Text {
                    visible: !key.black && key.note % 12 === 0 && kb.kw > 9
                    text: kb.noteName(key.note)
                    anchors.bottom: parent.bottom; anchors.bottomMargin: 1; anchors.horizontalCenter: parent.horizontalCenter
                    font.pixelSize: Math.max(7, Math.min(10, kb.kw * 0.5)); color: "#6a6d74"
                }
                MouseArea {
                    anchors.fill: parent
                    onPressed: { kb.probe = key.note; if (midi.online) midi.noteOn(key.note, 100) }
                    onReleased: if (midi.online) midi.noteOff(key.note)
                }
                Accessible.role: Accessible.Button
                Accessible.name: kb.noteName(key.note)
            }
        }
    }

    Flickable {
        id: bandsView
        visible: !kb.collapsed
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: keys.bottom; anchors.topMargin: 4
        height: kb.shownBands * (kb.bandH + 2)
        contentHeight: kb.ranges.length * (kb.bandH + 2)
        clip: true; interactive: contentHeight > height
        // La barra c'è solo con più fasce di quelle visibili: prima copriva l'estremità destra delle fasce
        ScrollBar.vertical: ScrollBar { visible: bandsView.interactive; enabled: visible }
        rightMargin: interactive ? 12 : 0
        Repeater {
            model: kb.ranges
            delegate: Item {
                id: band
                required property var modelData
                required property int index
                readonly property var lr: kb.rangeOf(modelData)
                readonly property int lo: lr[0]
                readonly property int hi: lr[1]
                // Low più alto di High: lo strumento suona fuori dall'intervallo, da C-2 a High e da Low a G8
                readonly property bool inverted: lo > hi
                readonly property bool sel: modelData.index === editor.instanceIndex
                readonly property color tone: kb.tones[modelData.index % kb.tones.length]
                readonly property var segments: inverted ? [[0, hi], [lo, 127]] : [[lo, hi]]
                readonly property real segX: kb.leftOf(inverted ? 0 : lo)
                readonly property real segEnd: kb.rightOf(inverted ? 127 : hi)
                readonly property bool narrow: !inverted && segEnd - segX < 200
                readonly property string info: modelData.label + "  " + (modelData.name || "") + "  ·  "
                        + (inverted ? kb.noteName(lo) + "–G8 + C-2–" + kb.noteName(hi) + " (" + qsTr("inverted") + ")" : kb.noteName(lo) + "–" + kb.noteName(hi))
                        + (modelData.vlo >= 0 ? "  ·  vel " + modelData.vlo + "–" + modelData.vhi : "")
                        + (modelData.info ? "  ·  " + modelData.info : "")
                        + (modelData.on ? "" : "  ·  " + qsTr("off"))
                y: index * (kb.bandH + 2); width: bandsView.width; height: kb.bandH
                Repeater {
                    model: band.segments
                    delegate: Rectangle {
                        required property var modelData
                        x: kb.leftOf(modelData[0]); width: Math.max(6, kb.rightOf(modelData[1]) - x)
                        height: band.height; radius: 4
                        color: band.modelData.on ? Qt.rgba(band.tone.r, band.tone.g, band.tone.b, band.sel ? 0.55 : 0.28) : Theme.surface2
                        border.color: band.sel ? band.tone : "transparent"; border.width: 1
                        opacity: band.modelData.on ? 1 : 0.6
                    }
                }
                // Testo dentro la fascia, o accanto se è stretta
                Text {
                    id: label
                    readonly property real room: band.width - band.segEnd - 22
                    x: !band.narrow ? band.segX + 14 : room > implicitWidth || band.segX < implicitWidth + 22 ? band.segEnd + 16 : band.segX - implicitWidth - 16
                    width: !band.narrow ? Math.max(0, band.segEnd - band.segX - 28) : implicitWidth
                    anchors.verticalCenter: parent.verticalCenter
                    elide: Text.ElideRight
                    font.pixelSize: 11; color: band.modelData.on ? Theme.text : Theme.textDim
                    text: band.info
                }
                MouseArea {
                    anchors.fill: parent
                    z: -1
                    onClicked: editor.instanceIndex = band.modelData.index
                    // Doppio clic: tutta l'estensione (C-2…G8)
                    onDoubleClicked: {
                        editor.setValue(band.modelData.loId, band.modelData.index, 0)
                        editor.setValue(band.modelData.hiId, band.modelData.index, 127)
                    }
                    ToolTip.visible: containsMouse && !pressed; ToolTip.delay: 900
                    ToolTip.text: qsTr("Double click: the whole range, C-2 to G8. Drag past the edge of the keyboard to reach C-2 or G8.")
                    hoverEnabled: true
                }
                // Maniglie: la sinistra sul bordo sinistro di Low, la destra sul bordo destro di High. Sporgono
                // verso l'esterno, così restano separate anche con un intervallo di un tasto
                Repeater {
                    model: ["lo", "hi"]
                    delegate: Rectangle {
                        id: grip
                        required property string modelData
                        readonly property bool isLeft: modelData === "lo"
                        // ai bordi della tastiera restano dentro la fascia, dove si possono prendere
                        x: isLeft ? Math.max(0, kb.leftOf(band.lo) - 10) : Math.min(band.width - width, kb.rightOf(band.hi) - 6)
                        width: 16; height: band.height; radius: 3; z: 3
                        color: "transparent"
                        Rectangle {
                            x: grip.isLeft ? Math.min(10, kb.leftOf(band.lo) - grip.x) : Math.max(2, kb.rightOf(band.hi) - grip.x - 4); width: 4; height: parent.height; radius: 2
                            color: gma.containsMouse || gma.pressed ? band.tone : Qt.rgba(band.tone.r, band.tone.g, band.tone.b, 0.5)
                        }
                        MouseArea {
                            id: gma
                            anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.SizeHorCursor
                            preventStealing: true
                            onPressed: { kb.drag = { index: band.modelData.index, end: grip.isLeft ? "lo" : "hi", note: grip.isLeft ? band.modelData.lo : band.modelData.hi } }
                            onCanceled: kb.drag = null
                            onPositionChanged: function(m) {
                                if (!pressed) return
                                var p = mapToItem(keys, m.x, 0)
                                var d = Object.assign({}, kb.drag); d.note = kb.noteAt(p.x); kb.drag = d
                                kb.probe = d.note
                            }
                            onReleased: {
                                var d = kb.drag; kb.drag = null
                                if (!d) return
                                editor.setValue(d.end === "lo" ? band.modelData.loId : band.modelData.hiId, band.modelData.index, d.note)
                            }
                            onDoubleClicked: editor.setValue(grip.isLeft ? band.modelData.loId : band.modelData.hiId, band.modelData.index, grip.isLeft ? 0 : 127)
                        }
                    }
                }
                // Intervallo oltre gli 88 tasti
                Text { visible: band.inverted || band.lo < kb.low; x: 1; anchors.verticalCenter: parent.verticalCenter; text: "◀"; color: band.tone; font.pixelSize: 10 }
                Text { visible: band.inverted || band.hi > kb.high; x: parent.width - 10; anchors.verticalCenter: parent.verticalCenter; text: "▶"; color: band.tone; font.pixelSize: 10 }
            }
        }
    }
}
