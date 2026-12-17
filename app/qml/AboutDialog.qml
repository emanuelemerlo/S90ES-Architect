import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Informazioni: una fascia con il marchio, poi a sinistra la dedica e le note, a destra che cosa fa
// l'app in schede con icona; in fondo i collegamenti. Margini ampi; su schermi stretti una colonna
// sola e scorre.
Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 48, 1120) : 1000
    height: parent ? Math.min(parent.height - 48, 780) : 720
    modal: true; focus: true; padding: 0
    Overlay.modal: Rectangle { color: Theme.scrim }
    background: DialogFrame {}

    readonly property int m: width >= 900 ? 32 : 20          // margine
    readonly property bool twoColumns: width >= 900
    readonly property color gold: "#e8b052"
    readonly property color orange: "#ff8a1e"

    // Funzioni dal riassunto (resources/features_*.md): «- **Titolo** testo»
    readonly property var features: {
        var icons = ["strumento", "slider", "multi", "librarian", "usb", "catalogo", "player", "dial", "store"]
        var out = [], lines = appSettings.features().split("\n"), k = 0
        for (var i = 0; i < lines.length; i++) {
            var l = lines[i].trim()
            if (l.indexOf("- ") !== 0) continue
            l = l.substring(2)
            var mm = l.match(/^\*\*(.+?)\*\*:?\s*(.*)$/)
            out.push({ title: mm ? mm[1] : "", text: mm ? mm[2] : l, icon: icons[k] || "strumento" })
            k++
        }
        return out
    }

    component Caption: Text {
        color: Theme.textDim; font.pixelSize: 11; font.bold: true; font.letterSpacing: 1.2
        text: ""
    }
    component LinkBtn: Button {
        id: lb
        property string iconName: ""
        property bool primary: false
        implicitHeight: appSettings.touchMode ? 42 : 34
        contentItem: IconText { text: lb.text; icon: lb.iconName; allowStack: false; iconOpacity: 1; dark: lb.primary; color: lb.primary ? Theme.accentText : Theme.text; bold: lb.primary; fontSize: 13 }
        leftPadding: 14; rightPadding: 14
        background: Rectangle { radius: 7; color: lb.primary ? Theme.accent : (lb.down ? Theme.borderStrong : lb.hovered ? Theme.borderStrong : Theme.surface2); border.color: lb.primary ? Theme.accent : Theme.borderStrong }
    }
    component Chip: Rectangle {
        property alias text: ct.text
        property color tone: Theme.textSoft
        implicitWidth: ct.implicitWidth + 20; implicitHeight: 26; radius: 13
        color: Qt.rgba(1, 1, 1, 0.05); border.color: Qt.rgba(1, 1, 1, 0.14)
        Text { id: ct; anchors.centerIn: parent; color: parent.tone; font.pixelSize: 12 }
    }

    // ---- Colonna sinistra: dedica, compatibilità, riconoscimenti ----
    component LeftColumn: ColumnLayout {
        spacing: 20
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: quote.implicitHeight + 36
            radius: 10; color: Qt.rgba(1, 0.54, 0.12, 0.06); border.color: Qt.rgba(1, 0.54, 0.12, 0.25)
            Rectangle { width: 3; height: parent.height - 28; x: 0; y: 14; radius: 2; color: dlg.orange }
            Column {
                id: quote
                x: 22; y: 18; width: parent.width - 40; spacing: 10
                Text {
                    width: parent.width; wrapMode: Text.WordWrap; color: Theme.text; font.italic: true; font.pixelSize: 15; lineHeight: 1.25
                    text: qsTr("This application is a gesture of love for the S90 ES, the synthesizer and piano I learned to play on. It was known for its piano, musical and brilliant: I wanted it to keep playing, with tools worthy of it.")
                }
                Text { width: parent.width; horizontalAlignment: Text.AlignRight; color: "#F2E6C2"; font.family: "Montserrat"; font.pixelSize: 14; text: "— Emanuele Merlo" }
            }
        }
        ColumnLayout {
            spacing: 6
            Caption { text: qsTr("Compatibility").toUpperCase() }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 13; lineHeight: 1.15
                   text: qsTr("Yamaha S90 ES over MIDI and SysEx (Bulk Dump and Parameter Change). Libraries .s90es and ES Tools .all; instrument files .S7A, .S7V, .S7E; voices from Yamaha Motif ES, MO and Motif Rack ES adapted where possible. Plug-in boards: from the documentation, not verified.") }
        }
        ColumnLayout {
            spacing: 6
            Caption { text: qsTr("Credits").toUpperCase() }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 13; lineHeight: 1.15
                   text: qsTr("Qt (LGPL), libremidi (BSD), Monocypher (BSD); fonts Roboto Condensed (Apache), VT323, Mr Dafoe and Montserrat (OFL). Parameter tables from the Yamaha S90 ES Data List.") }
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 13; lineHeight: 1.15
                   text: qsTr("Demo songs: Spectrums and The Cleansing by JayB (www.jaybmusic.net), by courtesy of the author. Adapted to play with the S90 ES factory voices; JayB's versions play with his custom voices.") }
        }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 11; lineHeight: 1.15
               text: qsTr("Yamaha and S90 ES are trademarks of Yamaha Corporation; this application is not affiliated with Yamaha.") }
    }

    // ---- Colonna destra: che cosa fa, in schede ----
    component Features: ColumnLayout {
        id: fc
        spacing: 12
        property int cols: 2
        Caption { text: qsTr("What S90ES Architect does").toUpperCase() }
        // le voci senza titolo (sicurezza, manuale) vanno in una riga sotto le schede
        readonly property var notes: dlg.features.filter(function(f) { return f.title === "" })
        GridLayout {
            Layout.fillWidth: true
            columns: fc.cols; columnSpacing: 10; rowSpacing: 10
            Repeater {
                model: dlg.features.filter(function(f) { return f.title !== "" })
                delegate: Rectangle {
                    id: card
                    required property var modelData
                    Layout.fillWidth: true; Layout.preferredWidth: 1
                    Layout.fillHeight: true
                    implicitHeight: cardRow.implicitHeight + 20
                    radius: 10; color: Qt.rgba(1, 1, 1, 0.035); border.color: Qt.rgba(1, 1, 1, 0.08)
                    RowLayout {
                        id: cardRow
                        x: 12; y: 10; width: parent.width - 24; spacing: 12
                        Rectangle {
                            Layout.alignment: Qt.AlignTop
                            implicitWidth: 34; implicitHeight: 34; radius: 8
                            color: Qt.rgba(0.36, 0.78, 1, 0.10); border.color: Qt.rgba(0.36, 0.78, 1, 0.28)
                            Image { anchors.centerIn: parent; source: "qrc:/qt/qml/S90ES/resources/icons/" + card.modelData.icon + ".svg"; sourceSize.width: 40; sourceSize.height: 40; width: 20; height: 20 }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 3
                            Text { visible: card.modelData.title !== ""; Layout.fillWidth: true; text: card.modelData.title; color: Theme.text; font.bold: true; font.pixelSize: 14; wrapMode: Text.WordWrap }
                            Text { Layout.fillWidth: true; text: card.modelData.text; color: Theme.textSoft; font.pixelSize: 12; wrapMode: Text.WordWrap; lineHeight: 1.12; textFormat: Text.MarkdownText }
                        }
                    }
                }
            }
        }
        Repeater {
            model: fc.notes
            delegate: Text { required property var modelData; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12; text: "✓  " + modelData.text }
        }
    }

    contentItem: ColumnLayout {
        spacing: 0
        // Fascia del marchio
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: hero.implicitHeight + dlg.m
            radius: 12
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "#20201a" }
                GradientStop { position: 0.55; color: "#1c1f23" }
                GradientStop { position: 1; color: "#1a2128" }
            }
            // i due angoli bassi squadrati: la fascia appoggia sul corpo
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 12; color: "#1c1f23"
                gradient: Gradient { orientation: Gradient.Horizontal; GradientStop { position: 0; color: "#20201a" } GradientStop { position: 0.55; color: "#1c1f23" } GradientStop { position: 1; color: "#1a2128" } } }
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }
            RowLayout {
                id: hero
                anchors.left: parent.left; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: dlg.m; anchors.rightMargin: dlg.m
                spacing: 18
                Image { source: "qrc:/qt/qml/S90ES/resources/brand/symbol_glow.png"; sourceSize.width: 230; sourceSize.height: 192; Layout.preferredWidth: 88; Layout.preferredHeight: 74; fillMode: Image.PreserveAspectFit; mipmap: true }
                ColumnLayout {
                    spacing: 6
                    BrandWord { u: 0.34; Layout.preferredWidth: implicitWidth; Layout.preferredHeight: implicitHeight
                                Accessible.role: Accessible.StaticText; Accessible.name: "S90ES Architect" }
                    Text { text: qsTr("Editor · librarian for the Yamaha S90 ES").toUpperCase(); color: dlg.orange; font.family: "Montserrat"; font.weight: Font.Medium; font.pixelSize: 12; font.letterSpacing: 1.2 }
                }
                Item { Layout.fillWidth: true }
                ColumnLayout {
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 8
                    Chip { Layout.alignment: Qt.AlignRight; text: qsTr("Version %1").arg(appSettings.version); tone: dlg.gold }
                    Chip { Layout.alignment: Qt.AlignRight; text: appSettings.licenseName + " · " + qsTr("non-commercial") }
                    Chip { Layout.alignment: Qt.AlignRight; text: "Qt " + appSettings.qtVersion; tone: Theme.textDim }
                }
            }
        }
        // Corpo
        Flickable {
            id: body
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true
            contentWidth: width; contentHeight: bodyItem.implicitHeight + 2 * dlg.m
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: body.contentHeight > body.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
            Item {
                id: bodyItem
                x: dlg.m; y: dlg.m; width: body.width - 2 * dlg.m
                implicitHeight: dlg.twoColumns ? Math.max(left2.implicitHeight, right2.implicitHeight) : one.implicitHeight
                // Due colonne
                LeftColumn { id: left2; visible: dlg.twoColumns; width: Math.min(380, parent.width * 0.36) }
                Features { id: right2; visible: dlg.twoColumns; x: left2.width + dlg.m; width: parent.width - left2.width - dlg.m }
                // Una colonna
                ColumnLayout {
                    id: one
                    visible: !dlg.twoColumns; width: parent.width; spacing: 24
                    LeftColumn { Layout.fillWidth: true }
                    Features { Layout.fillWidth: true; cols: 1 }
                }
            }
        }
        // Collegamenti
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
        RowLayout {
            Layout.fillWidth: true; Layout.leftMargin: dlg.m; Layout.rightMargin: dlg.m; Layout.topMargin: 14; Layout.bottomMargin: 16
            spacing: 10
            Flow {
                Layout.fillWidth: true; spacing: 10
                LinkBtn { text: qsTr("Project on GitHub"); onClicked: Qt.openUrlExternally(appSettings.repositoryUrl) }
                LinkBtn { text: qsTr("Manual"); onClicked: win.openManual() }
                LinkBtn { text: qsTr("License"); onClicked: licenseDlg.showText() }
                LinkBtn { text: qsTr("Report a problem…"); onClicked: { dlg.close(); bugReport.open() } }
                LinkBtn { text: qsTr("Check for updates…"); onClicked: { dlg.close(); updateDlg.showCheck() } }
            }
            LinkBtn { text: qsTr("Close"); primary: true; onClicked: dlg.close() }
        }
    }
}
