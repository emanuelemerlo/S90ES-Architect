import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Impostazioni dello strumento (specifica 12, STR): le impostazioni di [UTILITY] dell'S90 ES, cioè
// l'area System della Data List. Si apre dal tasto [UTILITY] del pannello e dal menu ⚙.
// All'apertura si leggono dallo strumento; ogni modifica parte subito (Parameter Change). Le scelte
// che possono interrompere il collegamento o zittire la tastiera chiedono conferma prima.
Popup {
    id: dlg
    modal: true
    Overlay.modal: Rectangle { color: Theme.scrim }
    anchors.centerIn: Overlay.overlay
    // Quasi a tutto schermo: tutte le sezioni insieme, in colonne, per una vista d'insieme senza scorrere
    width: parent ? parent.width - 24 : 1200
    height: parent ? parent.height - 24 : 800
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: DialogFrame {}

    // "all": tutte le sezioni; altrimenti una sola (le linguette restano come scorciatoia)
    property string pageKey: "all"
    readonly property var pages: { instrumentSettings.revision; instrumentSettings.loaded; return instrumentSettings.pages() }
    readonly property var shown: pageKey === "all" ? pages : pages.filter(function(p) { return p.key === dlg.pageKey })
    readonly property bool editable: midi.online && instrumentSettings.loaded
    property string message: ""

    // Altezza delle righe: la più comoda (fino a 44, buona col tocco) che fa stare tutto senza scorrere;
    // mai meno di 28 (38 in modalità tocco)
    readonly property int rowH: {
        var units = 0
        for (var i = 0; i < shown.length; i++) units += shown[i].rows.length + 1.6
        var perCol = units / columns + 2
        var fit = Math.floor(body.height / perCol)
        return Math.max(appSettings.touchMode ? 38 : 28, Math.min(44, fit))
    }
    // Colonne: almeno 340 px ciascuna
    readonly property int columns: Math.max(1, Math.floor((body.width + 10) / 350))
    // Sezioni in colonna una dopo l'altra, nell'ordine di [UTILITY]; una sezione che non entra nello
    // spazio rimasto si divide e continua nella colonna successiva. Se le colonne non bastano si scorre.
    readonly property var layoutCols: {
        var head = 1.6   // titolo e margini di una scheda, in righe
        var cap = Math.max(6, Math.floor(body.height / rowH) - 1)
        var cols = [[]], used = [0]
        function place(part) { cols[cols.length - 1].push(part); used[used.length - 1] += part.rows.length + head }
        function next() { if (cols.length < columns) { cols.push([]); used.push(0); return true } return false }
        for (var i = 0; i < shown.length; i++) {
            var rows = shown[i].rows.slice(), piece = 0
            while (rows.length) {
                var title = shown[i].title + (piece ? " " + qsTr("(continued)") : "")
                var room = Math.floor(cap - used[used.length - 1] - head)
                if (rows.length <= room) { place({ title: title, rows: rows }); break }
                if (room >= 4) {
                    place({ title: title, rows: rows.slice(0, room) })
                    rows = rows.slice(room); piece++
                    if (!next()) { place({ title: shown[i].title + " " + qsTr("(continued)"), rows: rows }); break }
                    continue
                }
                if (!next()) { place({ title: title, rows: rows }); break }   // niente più colonne: si scorre
            }
        }
        return cols
    }

    onOpened: { message = ""; if (midi.online) instrumentSettings.read() }

    // Cambia subito, o dopo la conferma se la scelta è delicata
    // history: "" modifica nuova, "undo" / "redo" da Annulla / Ripeti
    function change(id, value, history) {
        var risk = instrumentSettings.riskOf(id)
        if (risk !== "") { confirm.id = id; confirm.value = value; confirm.history = history || ""; confirm.text = risk; confirm.open(); return }
        apply(id, value, history)
    }
    function apply(id, value, history) {
        var e = instrumentSettings.setValue(id, value, history || "")
        message = e === "" ? "" : qsTr("Not sent: %1").arg(e)
    }
    function undo() { var st = instrumentSettings.undoStep(); if (st.id && editable) change(st.id, st.value, "undo") }
    function redo() { var st = instrumentSettings.redoStep(); if (st.id && editable) change(st.id, st.value, "redo") }
    Shortcut { sequences: [StandardKey.Undo]; enabled: dlg.opened; onActivated: dlg.undo() }
    Shortcut { sequences: [StandardKey.Redo, "Ctrl+Y"]; enabled: dlg.opened; onActivated: dlg.redo() }

    component Btn: Button {
        id: b
        property string iconName: ""
        implicitHeight: 32; leftPadding: 12; rightPadding: 12
        contentItem: IconText { text: b.text; icon: b.iconName; allowStack: false; iconOpacity: 1; color: Theme.text; bold: false; fontSize: 13; opacity: b.enabled ? 1 : 0.45 }
        background: Rectangle { radius: 6; color: b.down ? Theme.borderStrong : Theme.surface2; border.color: Theme.borderStrong }
    }
    component Seg: AbstractButton {
        id: sg
        property bool on: false
        property int minW: 40
        implicitHeight: dlg.rowH - 6; implicitWidth: Math.max(minW, tx.implicitWidth + 14)
        contentItem: Text { id: tx; text: sg.text; elide: Text.ElideRight; color: sg.on ? Theme.accentText : Theme.textSoft; font.pixelSize: 12; font.bold: sg.on; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: sg.enabled ? 1 : 0.5 }
        background: Rectangle { radius: 4; color: sg.on ? Theme.accent : (sg.hovered ? Theme.borderStrong : Theme.surface); border.color: sg.on ? Theme.accent : Theme.borderStrong }
    }

    // Una riga: nome, comando e valore accanto al comando
    component SettingRow: RowLayout {
        id: row
        required property var modelData
        property real labelW: 150
        spacing: 8
        implicitHeight: dlg.rowH
        Text {
            Layout.preferredWidth: row.labelW
            text: row.modelData.name + (row.modelData.risky ? " ⚠" : "")
            color: Theme.text; font.pixelSize: 12; elide: Text.ElideRight
            // Suggerimento: nome intero, spiegazione del parametro e, per le scelte delicate, l'avviso
            readonly property string help: instrumentSettings.help(row.modelData.id, appSettings.effectiveLanguage)
            ToolTip.visible: rowHover.hovered; ToolTip.delay: 400
            ToolTip.text: [row.modelData.name, help, row.modelData.risky ? "⚠ " + instrumentSettings.riskOf(row.modelData.id) : ""].filter(function(x) { return x !== "" }).join("\n\n")
            HoverHandler { id: rowHover }
        }
        // Pochi valori: pulsanti
        Row {
            id: segs
            visible: row.modelData.kind === "choice"
            Layout.fillWidth: true; spacing: 3
            readonly property int count: row.modelData.kind === "choice" ? row.modelData.options.length : 1
            Repeater {
                model: row.modelData.kind === "choice" ? row.modelData.options : []
                delegate: Seg {
                    required property string modelData
                    required property int index
                    // se non entrano, si dividono lo spazio in parti uguali
                    width: Math.min(implicitWidth, (segs.width - segs.spacing * (segs.count - 1)) / segs.count)
                    text: modelData
                    enabled: dlg.editable
                    on: row.modelData.value === row.modelData.values[index]
                    onClicked: dlg.change(row.modelData.id, row.modelData.values[index])
                }
            }
        }
        // Tabella di nomi: tendina, con il valore dentro
        ComboBox {
            id: combo
            visible: row.modelData.kind === "list"
            Layout.fillWidth: true; implicitHeight: dlg.rowH - 4
            enabled: dlg.editable
            model: row.modelData.kind === "list" ? row.modelData.options : []
            currentIndex: row.modelData.kind === "list" ? row.modelData.values.indexOf(row.modelData.value) : -1
            onActivated: function(i) { dlg.change(row.modelData.id, row.modelData.values[i]) }
            // valore fuori dall'elenco (per esempio un canale «off»): si mostra il testo dello strumento
            contentItem: Text { leftPadding: 8; text: combo.currentIndex >= 0 ? combo.displayText : row.modelData.text; color: Theme.text; font.pixelSize: 12; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight; opacity: combo.enabled ? 1 : 0.5 }
            background: Rectangle { radius: 5; color: Theme.surface; border.color: combo.activeFocus ? Theme.accent : Theme.borderStrong }
        }
        // Numeri: cursore; il valore parte quando lo si lascia
        Slider {
            id: sl
            visible: row.modelData.kind === "range"
            Layout.fillWidth: true; implicitHeight: dlg.rowH - 4
            enabled: dlg.editable
            from: row.modelData.min; to: row.modelData.max; stepSize: 1; snapMode: Slider.SnapAlways
            value: Math.max(row.modelData.min, row.modelData.value)
            onPressedChanged: if (!pressed && Math.round(value) !== row.modelData.value) dlg.change(row.modelData.id, Math.round(value))
            Keys.onReleased: if (Math.round(value) !== row.modelData.value) dlg.change(row.modelData.id, Math.round(value))
            readonly property real zero: row.modelData.min < 0 && row.modelData.max > 0 ? (0 - row.modelData.min) / (row.modelData.max - row.modelData.min) : 0
            background: Rectangle { x: sl.leftPadding; y: sl.topPadding + sl.availableHeight / 2 - 2; width: sl.availableWidth; height: 4; radius: 2; color: Theme.track
                Rectangle { x: Math.min(sl.zero, sl.visualPosition) * parent.width; width: Math.abs(sl.visualPosition - sl.zero) * parent.width; height: 4; radius: 2; color: Theme.accent; opacity: sl.enabled ? 1 : 0.5 } }
            handle: Rectangle { x: sl.leftPadding + sl.visualPosition * (sl.availableWidth - width); y: sl.topPadding + sl.availableHeight / 2 - height / 2; width: Math.max(14, Math.round(dlg.rowH * 0.5)); height: width; radius: width / 2; color: sl.pressed ? Theme.text : Theme.textSoft; opacity: sl.enabled ? 1 : 0.5 }
        }
        Text {   // Master Effect: il tipo si sceglie sullo strumento (troppi tipi per una tendina, e i parametri cambiano con il tipo)
            visible: row.modelData.kind === "readonly"
            Layout.fillWidth: true; text: qsTr("chosen on the instrument"); color: Theme.textDim; font.pixelSize: 12; elide: Text.ElideRight
        }
        Text {
            visible: row.modelData.kind === "range" || row.modelData.kind === "readonly"
            Layout.preferredWidth: 64; horizontalAlignment: Text.AlignRight
            text: row.modelData.kind === "range" && sl.pressed ? String(Math.round(sl.value)) : row.modelData.text
            color: Theme.text; font.pixelSize: 12; font.family: Theme.mono; elide: Text.ElideRight
        }
    }

    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true; Layout.leftMargin: 16; Layout.rightMargin: 16; Layout.topMargin: 10; Layout.bottomMargin: 8
            spacing: 8
            Image { source: "qrc:/qt/qml/S90ES/resources/icons/strumento.svg"; sourceSize.width: 48; sourceSize.height: 48; Layout.preferredWidth: 24; Layout.preferredHeight: 24; visible: appSettings.tabIcons }
            Text { text: qsTr("Instrument settings (UTILITY)"); color: Theme.text; font.pixelSize: 16; font.bold: true }
            Item { implicitWidth: 8 }
            // Sezioni: tutte insieme oppure una
            Repeater {
                model: [{ key: "all", title: qsTr("All") }].concat(dlg.pages.map(function(p) { return { key: p.key, title: p.title } }))
                delegate: Seg {
                    required property var modelData
                    text: modelData.title; on: dlg.pageKey === modelData.key; minW: 60
                    implicitHeight: 28
                    onClicked: dlg.pageKey = modelData.key
                }
            }
            Text {
                Layout.fillWidth: true; leftPadding: 8
                elide: Text.ElideRight; font.pixelSize: 12
                color: dlg.message !== "" ? Theme.warn : Theme.textSoft
                text: dlg.message !== "" ? dlg.message : instrumentSettings.status
                ToolTip.visible: stHover.hovered && truncated; ToolTip.text: text
                HoverHandler { id: stHover }
            }
            Btn {
                text: "↶ " + qsTr("Undo"); enabled: dlg.editable && instrumentSettings.undoText !== ""
                ToolTip.visible: hovered && enabled; ToolTip.delay: 400; ToolTip.text: qsTr("Undo: %1 (Ctrl+Z)").arg(instrumentSettings.undoText)
                onClicked: dlg.undo()
            }
            Btn {
                text: "↷ " + qsTr("Redo"); enabled: dlg.editable && instrumentSettings.redoText !== ""
                ToolTip.visible: hovered && enabled; ToolTip.delay: 400; ToolTip.text: qsTr("Redo: %1 (Ctrl+Y)").arg(instrumentSettings.redoText)
                onClicked: dlg.redo()
            }
            Btn { text: qsTr("Read again"); iconName: "ricevi"; enabled: midi.online && !instrumentSettings.reading; onClicked: instrumentSettings.read() }
            Btn { text: qsTr("Close"); onClicked: dlg.close() }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }

        Flickable {
            id: body
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.margins: 10
            clip: true
            contentWidth: width; contentHeight: colsRow.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: body.contentHeight > body.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
            Row {
                id: colsRow
                spacing: 10
                Repeater {
                    model: dlg.layoutCols
                    delegate: Column {
                        id: col
                        required property var modelData
                        width: (body.width - 10 * (dlg.columns - 1) - (body.contentHeight > body.height ? 12 : 0)) / dlg.columns
                        spacing: 10
                        Repeater {
                            model: col.modelData
                            delegate: Rectangle {
                                id: card
                                required property var modelData
                                width: col.width; height: cardCol.implicitHeight + 12
                                radius: 8; color: Theme.surface2; border.color: Theme.border
                                Column {
                                    id: cardCol
                                    x: 10; y: 6; width: card.width - 20
                                    Text { text: card.modelData.title.toUpperCase(); color: Theme.textDim; font.pixelSize: 11; font.bold: true; font.letterSpacing: 0.8; height: 22; verticalAlignment: Text.AlignVCenter }
                                    Repeater {
                                        model: card.modelData.rows
                                        delegate: SettingRow {
                                            width: cardCol.width
                                            labelW: Math.max(110, Math.min(200, cardCol.width * 0.46))
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
        Text {
            Layout.fillWidth: true; Layout.leftMargin: 16; Layout.rightMargin: 16; Layout.topMargin: 6; Layout.bottomMargin: 8
            wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 11
            text: qsTr("Changes take effect at once but last until the instrument is switched off: to keep them, press [STORE] in UTILITY mode on the instrument. Plug-in board settings and the Master Effect slider destinations are not here.")
        }
    }

    Dialog {
        id: confirm
        property string id: ""
        property int value: 0
        property string history: ""
        property string text: ""
        anchors.centerIn: Overlay.overlay
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        width: Math.min(520, dlg.width - 40)
        title: qsTr("Change this setting?")
        background: DialogFrame {}
        header: Text { text: confirm.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4 }
        contentItem: Text { text: confirm.text; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 13 }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: { confirm.close(); instrumentSettings.changed() } }
            Btn { text: qsTr("Change"); onClicked: { confirm.close(); dlg.apply(confirm.id, confirm.value, confirm.history) } }
            Item { implicitWidth: 8 }
        }
    }
}
