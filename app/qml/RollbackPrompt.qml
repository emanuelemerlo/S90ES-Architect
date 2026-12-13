import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

// UPD-09: la versione installata da un aggiornamento non è riuscita a partire per due volte di fila.
// Finestra a sé, caricata prima di tutto il resto: propone di tornare alla versione precedente.
// startupChoice.choose("rollback" | "continue") decide; Main.qml si carica solo con "continue".
Window {
    id: w
    visible: true
    width: 560; height: col.implicitHeight + 48
    minimumWidth: 420
    title: "S90ES Architect"
    color: Theme.bg
    flags: Qt.Dialog

    property bool working: false

    ColumnLayout {
        id: col
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
        anchors.margins: 24
        spacing: 14
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: qsTr("Version %1 did not start properly").arg(updater.currentVersion)
            color: Theme.text; font.pixelSize: 18; font.bold: true
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft
            text: qsTr("The last %n start(s) of this version did not finish. You can go back to version %1, which you used before the update: your libraries, catalogue and settings stay as they are.", "", startupChoice.failed).arg(updater.previousVersion)
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: updater.state === "error" ? Theme.bad : Theme.textSoft
            visible: w.working || updater.state === "error"
            text: updater.state === "error" ? updater.error
                : updater.state === "downloading" ? qsTr("Downloading version %1… %2%").arg(updater.previousVersion).arg(Math.round(updater.progress * 100))
                : qsTr("Going back to version %1…").arg(updater.previousVersion)
        }
        ProgressBar { Layout.fillWidth: true; visible: updater.state === "downloading"; value: updater.progress }
        RowLayout {
            Layout.fillWidth: true; spacing: 10
            Item { Layout.fillWidth: true }
            Button {
                text: qsTr("Try this version again")
                enabled: !w.working || updater.state === "error"
                onClicked: { w.close(); startupChoice.choose("continue") }
            }
            Button {
                text: qsTr("Go back to %1").arg(updater.previousVersion)
                enabled: !w.working
                highlighted: true
                onClicked: { w.working = true; startupChoice.choose("rollback") }
            }
        }
        Text {
            Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 11
            text: qsTr("If the problem comes back, ⚙ › Report a problem attaches the log.")
        }
    }
}
