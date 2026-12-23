import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Scelta da una lista lunga in una schermata (UX-31): tutte le voci su più colonne, divise per
// categoria quando le voci la indicano («Seq|Seq:UpOct1», «Pc|Pc ElMarcs», «Misc: 3 Band EQ»),
// con ricerca. Un clic sceglie e chiude; Esc o un clic fuori chiudono senza cambiare.
// La griglia crea solo le caselle visibili: va bene anche per le 2.044 voci degli arpeggi.
// Con le spiegazioni (OptionHelp) ogni casella ha una seconda riga e un disegnino, le categorie il nome
// esteso, e la striscia in basso spiega la voce sotto il puntatore. Con `previewable` il pulsante ▶
// fa sentire la voce senza sceglierla; chiudendo senza scegliere si torna a quella di prima.
// Con `stayOpen` (onde) un clic sceglie senza chiudere.
Popup {
    id: picker
    modal: true
    Overlay.modal: Rectangle { color: Theme.scrim }
    parent: Overlay.overlay
    x: 20; y: 20
    width: parent ? parent.width - 40 : 1200
    height: parent ? parent.height - 40 : 760
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: DialogFrame {}

    property string title: ""
    property var labels: []          // voci della tabella
    property int current: -1         // indice della voce attuale
    property string category: ""     // "" = tutte
    property string filter: ""
    property string helpKey: ""      // chiave delle spiegazioni ("" = nessuna)
    property var editorRef: null     // per i parametri degli effetti nelle destinazioni (InsA-P3…)
    property bool previewable: false
    property string previewHint: ""  // perché ▶ non si può usare (vuoto = si può)
    property int hovered: -1
    property int previewed: -1
    property bool chose: false
    // Scelta che resta aperta (onde, segnalazione di un utente 21/12/2026), come la griglia dei suoni:
    // un clic sceglie e la schermata resta aperta per provarne altre suonando; il doppio clic o Invio
    // scelgono e chiudono; Esc, Chiudi o un clic fuori chiudono e tengono l'ultima scelta.
    property bool stayOpen: false
    signal chosen(int index)
    signal previewRequested(int index)
    signal reverted(int index)

    function openWith(t, l, cur, key) {
        title = t; labels = l; current = cur; filter = ""
        helpKey = key || ""
        category = ""; hovered = -1; previewed = -1; chose = false
        open()
        // la categoria della voce attuale, se ce ne sono
        // (liste brevi: tutte insieme, si vedono a colpo d'occhio)
        if (cur >= 0 && categories.length > 1 && labels.length > 40) category = catOf(labels[cur])
    }
    onClosed: if (!chose && previewed >= 0 && previewed !== current) reverted(current)
    function choose(i) { chose = true; chosen(i); close() }
    function pick(i) {
        if (!stayOpen) { choose(i); return }
        chose = true; current = i; previewed = -1; chosen(i)
    }

    function split(l) {
        // "Gruppo|Categoria|Nome" (wave dei Drum Kit): conta la categoria, non il gruppo
        var parts = l.split("|")
        if (parts.length > 1) return [parts[parts.length - 2], parts[parts.length - 1]]
        var i = l.indexOf(": ")
        if (i > 0) return [l.substr(0, i), l.substr(i + 2)]
        return ["", l]
    }
    function catOf(l) {
        var c = split(l)[0]
        return c !== "" || helpKey === "" ? c : optionHelp.itemGroup(helpKey, l)   // filtri: gruppi delle spiegazioni
    }
    function nameOf(l) { return split(l)[1] }
    // Il nome senza la categoria ripetuta («Seq:UpOct1» nella categoria Seq → «UpOct1»)
    function shortName(l) {
        var n = nameOf(l), c = split(l)[0]
        if (c !== "" && n.indexOf(c + ":") === 0) return n.substr(c.length + 1)
        return n
    }
    function groupInfo(code) { return helpKey === "" || code === "" ? ({}) : optionHelp.group(helpKey, code) }
    function groupName(code) { var g = groupInfo(code); return g.name ? g.name : code }

    // Spiegazione di una voce: dalle spiegazioni, e per le destinazioni degli effetti il parametro vero
    function info(i) {
        if (i < 0 || i >= labels.length || helpKey === "") return ({})
        var r = optionHelp.item(helpKey, labels[i])
        var m = /^(InsA|InsB)-P(\d+)$|^(MEFF|Reverb|Chorus) P(\d+)$/.exec(labels[i])
        if (m && editorRef) {
            var block = m[1] || m[3], n = Number(m[2] || m[4])
            var t = editorRef.effectParamTitle(block, n)
            var blockName = ({ InsA: qsTr("Insertion effect A"), InsB: qsTr("Insertion effect B"), MEFF: qsTr("Master Effect"), Reverb: qsTr("Reverb"), Chorus: qsTr("Chorus") })[block]
            if (t === "-") return { text: qsTr("%1, parameter %2: which one depends on the effect type chosen where the %1 is set.").arg(blockName).arg(n) }
            r = { sub: t !== "" ? t : qsTr("not used"),
                  text: t !== "" ? qsTr("%1, parameter %2: %3 (with the effect type chosen now).").arg(blockName).arg(n).arg(t)
                               : qsTr("%1, parameter %2: the effect type chosen now does not use it.").arg(blockName).arg(n) }
        }
        return r
    }
    readonly property bool described: helpKey !== ""

    readonly property var categories: {
        var seen = {}, out = []
        for (var i = 0; i < labels.length; i++) {
            var c = catOf(labels[i])
            if (c !== "" && !seen[c]) { seen[c] = true; out.push(c) }
        }
        return out
    }
    // Indici delle voci mostrate
    readonly property var shown: {
        var out = [], f = filter.toLowerCase()
        for (var i = 0; i < labels.length; i++) {
            if (category !== "" && catOf(labels[i]) !== category) continue
            if (f !== "") {
                var inf = described ? info(i) : ({})
                var hay = (labels[i] + " " + (inf.text || "") + " " + (inf.sub || "")).toLowerCase()
                if (hay.indexOf(f) < 0) continue
            }
            out.push(i)
        }
        return out
    }

    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true; Layout.margins: 12
            spacing: 8
            Text { text: picker.title; color: Theme.text; font.pixelSize: 16; font.bold: true }
            Text { text: picker.current >= 0 ? "· " + picker.labels[picker.current].split("|").slice(-2).join(" · ") : ""; color: Theme.textSoft; font.pixelSize: 13; elide: Text.ElideRight; Layout.fillWidth: true }
            TextField {
                id: search
                Layout.preferredWidth: 220; implicitHeight: 32
                placeholderText: qsTr("Search")
                text: picker.filter; onTextEdited: { picker.filter = text; if (text !== "") picker.category = "" }
                color: Theme.text; placeholderTextColor: Theme.textDim
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: search.activeFocus ? Theme.accent : Theme.borderStrong }
            }
            AbstractButton {
                implicitHeight: 32; implicitWidth: 72
                onClicked: picker.close()
                contentItem: Text { text: qsTr("Close"); color: Theme.text; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 6; color: Theme.surface2; border.color: Theme.borderStrong }
            }
        }
        // Frase introduttiva della lista
        Text {
            visible: text !== ""
            Layout.fillWidth: true; Layout.leftMargin: 12; Layout.rightMargin: 12; Layout.bottomMargin: 8
            text: picker.described ? optionHelp.intro(picker.helpKey) : ""
            color: Theme.textSoft; font.pixelSize: 12; wrapMode: Text.WordWrap
        }
        // Categorie: nome esteso, con la sigla dello strumento sotto
        Flow {
            visible: picker.categories.length > 1
            Layout.fillWidth: true; Layout.leftMargin: 12; Layout.rightMargin: 12; Layout.bottomMargin: 8
            spacing: 4
            Repeater {
                model: [""].concat(picker.categories)
                delegate: AbstractButton {
                    id: cb
                    required property string modelData
                    readonly property bool on: picker.category === modelData
                    readonly property string longName: cb.modelData === "" ? qsTr("All") : picker.groupName(cb.modelData)
                    readonly property bool hasLong: longName !== cb.modelData && cb.modelData !== ""
                    implicitHeight: hasLong ? 40 : 28; implicitWidth: Math.max(ct.implicitWidth, cs.implicitWidth) + 16
                    onClicked: picker.category = modelData
                    Accessible.role: Accessible.PageTab; Accessible.name: cb.longName; Accessible.checked: cb.on
                    hoverEnabled: true
                    ToolTip.visible: hovered && (picker.groupInfo(cb.modelData).text || "") !== ""
                    ToolTip.delay: 500
                    ToolTip.text: picker.groupInfo(cb.modelData).text || ""
                    contentItem: Column {
                        Text { id: ct; anchors.horizontalCenter: parent.horizontalCenter; text: cb.longName; color: cb.on ? Theme.text : Theme.textSoft; font.pixelSize: 12; font.bold: cb.on }
                        Text { id: cs; visible: cb.hasLong; anchors.horizontalCenter: parent.horizontalCenter; text: cb.modelData; color: Theme.textDim; font.pixelSize: 10; font.family: Theme.mono }
                    }
                    background: Rectangle { radius: 5; color: cb.on ? Theme.selected : Theme.surface2; border.color: cb.on ? Theme.accent : Theme.borderStrong }
                }
            }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
        GridView {
            id: gv
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 12
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            // Onde: nome corto e una riga breve (stereo, canale…), riquadri più stretti per vederne di più
            // (prova del 23/12/2026: con 260 px a 1080p restava molto spazio vuoto)
            readonly property bool waves: picker.helpKey === "WaveList"
            cellWidth: width / Math.max(1, Math.floor(width / (picker.described ? (waves ? 175 : 260) : 190)))
            cellHeight: picker.described ? (appSettings.touchMode ? 64 : (waves ? 48 : 56)) : 44
            model: picker.shown
            ScrollBar.vertical: ScrollBar { }
            delegate: Item {
                id: cell
                required property var modelData
                width: gv.cellWidth; height: gv.cellHeight
                readonly property bool cur: modelData === picker.current
                readonly property var inf: picker.described ? picker.info(modelData) : ({})
                readonly property string second: inf.sub ? inf.sub : (inf.grouped ? "" : (inf.text || ""))
                // Accessibilità (EDC-41): la voce con la sua spiegazione
                Accessible.role: Accessible.Button
                Accessible.name: picker.labels[cell.modelData].split("|").slice(-1)[0] + (cell.cur ? " " + qsTr("(current)") : "")
                Accessible.description: cell.second
                Accessible.onPressAction: picker.pick(cell.modelData)
                Rectangle {
                    anchors.fill: parent; anchors.margins: 2
                    radius: 5
                    color: cell.cur ? Theme.selected : ma.containsMouse ? Theme.borderStrong : Theme.surface2
                    border.color: cell.modelData === picker.previewed ? Theme.warn : cell.cur ? Theme.accent : Theme.border
                    MouseArea {
                        id: ma; anchors.fill: parent; hoverEnabled: true
                        onClicked: picker.pick(cell.modelData)
                        onDoubleClicked: picker.choose(cell.modelData)
                        onContainsMouseChanged: if (containsMouse) picker.hovered = cell.modelData
                    }
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 4
                        spacing: 8
                        OptionIcon { kind: cell.inf.icon || ""; Layout.alignment: Qt.AlignVCenter }
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 1
                            Text {
                                Layout.fillWidth: true; elide: Text.ElideRight
                                text: picker.category !== "" ? picker.shortName(picker.labels[cell.modelData]) : picker.labels[cell.modelData].split("|").slice(-2).join(" · ")
                                color: Theme.text; font.pixelSize: 12
                            }
                            Text {
                                visible: cell.second !== ""
                                Layout.fillWidth: true; elide: Text.ElideRight
                                text: cell.second; color: Theme.textDim; font.pixelSize: 11
                            }
                        }
                        // ▶ ascolto senza scegliere
                        AbstractButton {
                            visible: picker.previewable && (ma.containsMouse || hovered || appSettings.touchMode || cell.modelData === picker.previewed)
                            enabled: picker.previewHint === ""
                            implicitWidth: appSettings.touchMode ? 36 : 26; implicitHeight: implicitWidth
                            hoverEnabled: true
                            onClicked: { picker.previewed = cell.modelData; picker.previewRequested(cell.modelData) }
                            Accessible.name: qsTr("Listen without choosing")
                            ToolTip.visible: hovered; ToolTip.delay: 400
                            ToolTip.text: picker.previewHint !== "" ? picker.previewHint : qsTr("Listen without choosing")
                            contentItem: Text { text: "▶"; color: parent.enabled ? Theme.accent : Theme.textDim; font.pixelSize: 12; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            background: Rectangle { radius: width / 2; color: parent.hovered ? Theme.surface : "transparent"; border.color: Theme.borderStrong }
                        }
                    }
                }
            }
            Text {
                visible: picker.shown.length === 0
                anchors.centerIn: parent
                text: qsTr("Nothing matches the search"); color: Theme.textDim; font.pixelSize: 13
            }
        }
        // Striscia della spiegazione: la voce sotto il puntatore, altrimenti quella scelta
        Rectangle {
            id: stripBox
            visible: picker.described || picker.previewable || picker.stayOpen
            Layout.fillWidth: true; Layout.preferredHeight: strip.implicitHeight + 16
            color: Theme.surface; border.color: Theme.border
            readonly property int idx: picker.hovered >= 0 ? picker.hovered : picker.current
            readonly property var inf: picker.info(idx)
            ColumnLayout {
                id: strip
                anchors.left: parent.left; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 12; anchors.rightMargin: 12
                spacing: 2
                RowLayout {
                    spacing: 8
                    OptionIcon { kind: stripBox.inf.icon || ""; implicitWidth: 56; implicitHeight: 30 }
                    Text {
                        text: stripBox.idx >= 0 ? picker.labels[stripBox.idx].split("|").slice(-1)[0] : ""
                        color: Theme.text; font.pixelSize: 13; font.bold: true
                    }
                    Text {
                        visible: text !== ""
                        text: stripBox.inf.sub || ""
                        color: Theme.textSoft; font.pixelSize: 12
                    }
                }
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: {
                        var s = stripBox
                        var t = s.inf.text || ""
                        var g = picker.groupInfo(picker.catOf(picker.labels[s.idx] || "")).text || ""
                        if (t === "" && g !== "") t = g
                        if (s.inf.uncertain) t += (t !== "" ? " " : "") + qsTr("(Read from the name: to check.)")
                        if (picker.stayOpen) t += (t !== "" ? "  " : "") + qsTr("A click chooses and keeps the list open, to try more while playing; a double click chooses and closes.")
                        else if (picker.previewable) t += (t !== "" ? "  " : "") + (picker.previewHint !== "" ? picker.previewHint : qsTr("▶ plays the choice without closing; closing without choosing goes back to the previous one."))
                        return t
                    }
                    color: Theme.textSoft; font.pixelSize: 12
                }
            }
        }
    }
    onOpened: gv.positionViewAtIndex(Math.max(0, picker.shown.indexOf(picker.current)), GridView.Center)
}
