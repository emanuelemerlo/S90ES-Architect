import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Licenza: avviso al primo avvio (firstRun) e testo completo da Informazioni.
// La licenza vale anche senza accettazione esplicita: l'avviso informa, «Ho capito» non è un contratto.
Popup {
    id: dlg
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: parent ? Math.min(parent.width - 24, 760) : 720
    height: full ? (parent ? Math.min(parent.height - 24, 760) : 700) : implicitHeight
    modal: true; focus: true; padding: 20
    Overlay.modal: Rectangle { color: Theme.scrim }
    closePolicy: firstRun ? Popup.NoAutoClose : (Popup.CloseOnEscape | Popup.CloseOnPressOutside)
    background: DialogFrame {}

    property bool firstRun: false
    property bool full: false
    function showNotice() { firstRun = true; full = false; open() }
    function showText() { firstRun = false; full = true; open() }
    onClosed: if (firstRun) appSettings.markLicenseNoticeSeen()

    component Btn: Button {
        id: b
        property bool primary: false
        implicitHeight: appSettings.touchMode ? 40 : 32
        contentItem: Text { text: b.text; color: b.primary ? Theme.accentText : Theme.text; font.bold: b.primary; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; leftPadding: 12; rightPadding: 12 }
        background: Rectangle { radius: 6; color: b.primary ? Theme.accent : (b.down ? Theme.borderStrong : Theme.surface2); border.color: b.primary ? Theme.accent : Theme.borderStrong }
    }

    ColumnLayout {
        anchors.fill: parent; spacing: 12
        Text { text: dlg.firstRun ? qsTr("Welcome to S90ES Architect") : qsTr("License"); color: Theme.text; font.pixelSize: 18; font.bold: true }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font.pixelSize: 14; lineHeight: 1.15
            text: qsTr("S90ES Architect is free software for non-commercial use, under the %1 license: you can use it, copy it and change it for personal, study, hobby and non-profit purposes. Selling it or using it for commercial purposes is not allowed.").arg(appSettings.licenseName)
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 13; textFormat: Text.StyledText
            onLinkActivated: function(l) { Qt.openUrlExternally(l) }
            text: qsTr("Source code, new versions and problem reports: <a href=\"%1\">%2</a>").arg(appSettings.repositoryUrl).arg(appSettings.repositoryUrl.replace("https://", ""))
            linkColor: Theme.accent
            HoverHandler { cursorShape: parent.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
            text: qsTr("The software is provided as is, without warranty. Back up your instrument's data before transferring.")
        }
        // Testo legale completo (in inglese, come pubblicato)
        Rectangle {
            visible: dlg.full
            Layout.fillWidth: true; Layout.fillHeight: true
            radius: 8; color: Theme.surface2; border.color: Theme.border
            ScrollView {
                anchors.fill: parent; anchors.margins: 10
                contentWidth: availableWidth; clip: true
                Text {
                    width: parent.width; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12
                    textFormat: Text.MarkdownText; text: appSettings.licenseText()
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Btn { visible: !dlg.full; text: qsTr("Read the full license"); onClicked: dlg.full = true }
            Text { visible: dlg.full; Layout.fillWidth: true; text: qsTr("The legal text is in English."); color: Theme.textDim; font.pixelSize: 12 }
            Item { Layout.fillWidth: true; visible: !dlg.full }
            Btn { text: dlg.firstRun ? qsTr("I understand") : qsTr("Close"); primary: true; onClicked: dlg.close() }
        }
    }
}
