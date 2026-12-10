import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VE

Dialog {
    id: dialog

    signal installRequested()

    title: qsTr("Software update")
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(460, (parent ? parent.width : 460) - 40)
    closePolicy: UpdateManager.state === "downloading" || UpdateManager.state === "verifying"
                 ? Popup.NoAutoClose : Popup.CloseOnEscape

    readonly property string st: UpdateManager.state

    function errorText(code) {
        switch (code) {
        case "network": return qsTr("Could not reach the update server. Check your internet connection.")
        case "bad_response": return qsTr("The update server returned an unexpected response.")
        case "bad_version": return qsTr("The release has an invalid version number.")
        case "no_asset": return qsTr("The release does not contain the installer files.")
        case "untrusted_url": return qsTr("The release points to an untrusted download address.")
        case "no_checksum": return qsTr("The release has no checksum for the installer.")
        case "hash_mismatch": return qsTr("The downloaded file is damaged or was modified (checksum mismatch). It was deleted.")
        case "bad_signature": return qsTr("The installer is not signed by the expected publisher. It was deleted.")
        case "too_large": return qsTr("The installer is unexpectedly large. Download cancelled.")
        case "disk": return qsTr("Could not write the downloaded file to disk.")
        case "unsupported": return qsTr("Installing updates is supported on Windows only.")
        case "install_start": return qsTr("Could not start the installer.")
        default: return qsTr("Update failed.")
        }
    }

    contentItem: ColumnLayout {
        spacing: 10

        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: {
                switch (dialog.st) {
                case "checking": return qsTr("Checking for updates…")
                case "upToDate": return qsTr("You have the latest version (%1).").arg(UpdateManager.currentVersion)
                case "available": return qsTr("Version %1 is available. You have %2.")
                                         .arg(UpdateManager.latestVersion).arg(UpdateManager.currentVersion)
                case "downloading": return qsTr("Downloading version %1…").arg(UpdateManager.latestVersion)
                case "verifying": return qsTr("Verifying the downloaded file…")
                case "ready": return qsTr("Version %1 is downloaded and verified. The program will close and restart after installation.")
                                      .arg(UpdateManager.latestVersion)
                case "failed": return dialog.errorText(UpdateManager.errorCode)
                default: return ""
                }
            }
        }

        ProgressBar {
            Layout.fillWidth: true
            visible: dialog.st === "checking" || dialog.st === "downloading" || dialog.st === "verifying"
            indeterminate: dialog.st !== "downloading"
            value: UpdateManager.progress
        }

        ScrollView {
            id: notesView
            Layout.fillWidth: true
            Layout.preferredHeight: 110
            visible: (dialog.st === "available" || dialog.st === "ready") && UpdateManager.releaseNotes !== ""
            contentWidth: availableWidth
            Label {
                width: notesView.availableWidth
                wrapMode: Text.Wrap
                text: UpdateManager.releaseNotes
            }
        }

        Label {
            Layout.fillWidth: true
            visible: dialog.st === "failed" && UpdateManager.errorDetail !== ""
            wrapMode: Text.WrapAnywhere
            opacity: 0.7
            font.pixelSize: 11
            text: UpdateManager.errorDetail
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Item { Layout.fillWidth: true }

            Button {
                visible: dialog.st === "available"
                text: qsTr("Download")
                highlighted: true
                onClicked: UpdateManager.downloadUpdate()
            }
            Button {
                visible: dialog.st === "ready"
                text: qsTr("Install and restart")
                highlighted: true
                onClicked: { dialog.close(); dialog.installRequested() }
            }
            Button {
                visible: dialog.st === "checking" || dialog.st === "downloading"
                text: qsTr("Cancel")
                onClicked: UpdateManager.cancel()
            }
            Button {
                visible: dialog.st === "failed"
                text: qsTr("Try again")
                onClicked: UpdateManager.checkForUpdates(false)
            }
            Button {
                visible: dialog.st !== "checking" && dialog.st !== "downloading" && dialog.st !== "verifying"
                text: dialog.st === "available" || dialog.st === "ready" ? qsTr("Later") : qsTr("Close")
                onClicked: dialog.close()
            }
        }
    }
}
