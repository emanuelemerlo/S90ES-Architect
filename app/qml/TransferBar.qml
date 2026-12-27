import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Trasferimento del Librarian in corso (27/12/2026): una barra in fondo a ogni pagina, con la percentuale
// e il tempo rimanente; prima stava solo nella pagina del Librarian, piccola. Si ferma con «Ferma».
Rectangle {
    id: bar
    visible: librarian.busy
    implicitHeight: tcol.implicitHeight + 16
    component Btn: Button {
        id: b
        implicitHeight: appSettings.touchMode ? 42 : 32
        leftPadding: 14; rightPadding: 14
        contentItem: Text { text: b.text; color: Theme.text; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { radius: 6; color: b.down ? Theme.borderStrong : Theme.surface2; border.color: Theme.borderStrong }
    }
    radius: 8; color: Theme.surface; border.color: Theme.accent; border.width: 2
    ColumnLayout {
        id: tcol
        anchors.left: parent.left; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 12; anchors.rightMargin: 8; spacing: 4
        RowLayout {
            Layout.fillWidth: true; spacing: 10
            Text {
                Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.text; font.bold: true
                text: librarian.progressText + "  ·  " + Math.round(librarian.progress * 100) + "%"
                      + (librarian.remainingText !== "" ? "  ·  " + librarian.remainingText : "")
            }
            Btn { text: qsTr("Stop"); onClicked: librarian.cancelTransfer()
                  ToolTip.visible: hovered; ToolTip.text: qsTr("Stops after the position being transferred: what is already written stays") }
        }
        ProgressBar { Layout.fillWidth: true; value: librarian.progress }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 12
            text: qsTr("Meanwhile you can browse the catalogue and organise libraries. Better not to edit or play songs on the instrument until it ends: the S90 ES answers late and the edits would mix with the transfer.")
        }
    }
}
