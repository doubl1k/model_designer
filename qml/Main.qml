import QtQml
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import VE

ApplicationWindow {
    id: win

    width: 1360
    height: 820
    minimumWidth: 900
    minimumHeight: 560
    visible: true
    title: editor.windowTitle

    property var pendingAction: null
    property bool saveThenRun: false
    property bool quitConfirmed: false

    SceneController {
        id: editor
        onErrorOccurred: (message) => errorDialog.show(message)
    }

    ErrorDialog { id: errorDialog }

    SettingsDialog { id: settingsDialog }

    UpdateDialog {
        id: updateDialog
        onInstallRequested: win.confirmThen(function() {
            win.quitConfirmed = true
            if (!UpdateManager.launchInstaller()) {
                win.quitConfirmed = false
                updateDialog.open()
            }
        })
    }

    Connections {
        target: UpdateManager
        function onUpdateAvailable() { updateDialog.open() }
    }

    Timer {
        interval: 4000
        running: ConfigManager.autoCheckUpdates
        repeat: false
        onTriggered: UpdateManager.checkForUpdates(true)
    }

    Connections {
        target: ConfigManager
        function onErrorOccurred(message) { errorDialog.show(message) }
        function onNoticeOccurred(message) { errorDialog.show(message, qsTr("Settings")) }
    }

    Component.onCompleted: {
        var startup = ConfigManager.takeStartupMessages()
        if (startup !== "")
            errorDialog.show(startup, qsTr("Settings"))
    }

    function openDialogAt(dialog) {
        var url = ConfigManager.lastOpenDirUrl
        if (url.toString() !== "")
            dialog.currentFolder = url
        dialog.open()
    }

    function confirmThen(action) {
        if (!editor.dirty) {
            action()
            return
        }
        pendingAction = action
        unsavedDialog.open()
    }

    function runPending() {
        var action = pendingAction
        pendingAction = null
        saveThenRun = false
        if (action)
            action()
    }

    function saveCurrent(thenRun) {
        if (editor.hasFilePath) {
            if (editor.saveFile() && thenRun)
                runPending()
        } else {
            saveThenRun = thenRun
            win.openDialogAt(saveDialog)
        }
    }

    Dialog {
        id: unsavedDialog
        title: qsTr("Unsaved changes")
        modal: true
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Save | Dialog.Discard | Dialog.Cancel
        contentItem: Label {
            text: qsTr("The scene has unsaved changes. Save them?")
            wrapMode: Text.Wrap
        }
        onAccepted: win.saveCurrent(true)
        onDiscarded: {
            unsavedDialog.close()
            win.runPending()
        }
        onRejected: win.pendingAction = null
    }

    onClosing: (close) => {
        if (editor.dirty && !quitConfirmed) {
            close.accepted = false
            confirmThen(function() {
                win.quitConfirmed = true
                win.close()
            })
        }
    }

    FileDialog {
        id: openDialog
        title: qsTr("Open scene")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Scenes and legacy files (*.json *.csv *.txt)"), qsTr("All files (*)")]
        onAccepted: editor.openFile(selectedFile)
    }

    FileDialog {
        id: importDialog
        title: qsTr("Import shapes from a legacy format")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("CSV / TXT (*.csv *.txt)"), qsTr("All files (*)")]
        onAccepted: editor.importFile(selectedFile)
    }

    FileDialog {
        id: saveDialog
        title: qsTr("Save scene")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: [qsTr("Scenes (*.json)")]
        onAccepted: {
            if (editor.saveFileAs(selectedFile) && win.saveThenRun)
                win.runPending()
        }
        onRejected: win.pendingAction = null
    }

    Action {
        id: actNew
        text: qsTr("New scene")
        shortcut: StandardKey.New
        onTriggered: win.confirmThen(function() { editor.newScene() })
    }
    Action {
        id: actOpen
        text: qsTr("Open…")
        shortcut: StandardKey.Open
        onTriggered: win.confirmThen(function() { win.openDialogAt(openDialog) })
    }
    Action {
        id: actSave
        text: qsTr("Save")
        shortcut: StandardKey.Save
        onTriggered: win.saveCurrent(false)
    }
    Action {
        id: actSaveAs
        text: qsTr("Save as…")
        shortcut: StandardKey.SaveAs
        onTriggered: { win.saveThenRun = false; win.openDialogAt(saveDialog) }
    }
    Action {
        id: actUndo
        text: editor.canUndo ? qsTr("Undo: %1").arg(editor.undoText) : qsTr("Undo")
        shortcut: StandardKey.Undo
        enabled: editor.canUndo
        onTriggered: editor.undo()
    }
    Action {
        id: actRedo
        text: editor.canRedo ? qsTr("Redo: %1").arg(editor.redoText) : qsTr("Redo")
        shortcut: StandardKey.Redo
        enabled: editor.canRedo
        onTriggered: editor.redo()
    }

    menuBar: MenuBar {
        Menu {
            title: qsTr("File")
            MenuItem { action: actNew }
            MenuItem { action: actOpen }
            MenuItem { text: qsTr("Import from CSV/TXT…"); onTriggered: win.openDialogAt(importDialog) }
            MenuSeparator {}
            MenuItem { action: actSave }
            MenuItem { action: actSaveAs }
            Menu {
                id: recentMenu
                title: qsTr("Recent files")
                enabled: ConfigManager.recentFiles.length > 0

                Instantiator {
                    model: ConfigManager.recentFiles
                    delegate: MenuItem {
                        required property string modelData
                        text: modelData
                        onTriggered: win.confirmThen(function() { editor.openFile(ConfigManager.fileUrl(modelData)) })
                    }
                    onObjectAdded: (index, object) => recentMenu.insertItem(index, object)
                    onObjectRemoved: (index, object) => recentMenu.removeItem(object)
                }
            }
            MenuSeparator {}
            MenuItem {
                text: qsTr("Stress-test scene (1900 shapes)")
                onTriggered: win.confirmThen(function() { editor.loadPerformanceScene() })
            }
            MenuSeparator {}
            MenuItem { text: qsTr("Exit"); onTriggered: win.close() }
        }
        Menu {
            title: qsTr("Edit")
            MenuItem { action: actUndo }
            MenuItem { action: actRedo }
            MenuSeparator {}
            MenuItem {
                text: qsTr("Delete selected shape (Del)")
                enabled: editor.hasSelection
                onTriggered: editor.deleteSelected()
            }
        }
        Menu {
            title: qsTr("Add")
            MenuItem { text: editor.shapeTitles[0]; onTriggered: editor.addShape(0) }
            MenuItem { text: editor.shapeTitles[1]; onTriggered: editor.addShape(1) }
            MenuItem { text: editor.shapeTitles[2]; onTriggered: editor.addShape(2) }
            MenuItem { text: editor.shapeTitles[3]; onTriggered: editor.addShape(3) }
            MenuItem { text: editor.shapeTitles[4]; onTriggered: editor.addShape(4) }
        }
        Menu {
            title: qsTr("View")
            MenuItem { text: qsTr("Reset camera"); onTriggered: viewport.resetCamera() }
            MenuItem {
                text: qsTr("Focus on selected shape (F)")
                enabled: editor.hasSelection
                onTriggered: viewport.focusSelected()
            }
            MenuSeparator {}
            MenuItem {
                text: qsTr("Rotation animation")
                checkable: true
                checked: editor.playing
                onTriggered: editor.setPlaying(checked)
            }
            MenuItem { text: qsTr("Reset animation"); onTriggered: editor.resetAnimation() }
        }
        Menu {
            title: qsTr("Tools")
            MenuItem { text: qsTr("Settings…"); onTriggered: settingsDialog.open() }
        }
        Menu {
            id: languageMenu
            title: qsTr("Language")

            Instantiator {
                model: LanguageManager.languages
                delegate: MenuItem {
                    required property var modelData
                    text: modelData.name
                    checkable: true
                    autoExclusive: true
                    checked: LanguageManager.language === modelData.code
                    onTriggered: LanguageManager.language = modelData.code
                }
                onObjectAdded: (index, object) => languageMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => languageMenu.removeItem(object)
            }
        }
        Menu {
            title: qsTr("Help")
            MenuItem {
                text: qsTr("Check for updates…")
                onTriggered: { updateDialog.open(); UpdateManager.checkForUpdates(false) }
            }
            MenuItem {
                text: qsTr("About 3D Constructor")
                onTriggered: errorDialog.show(qsTr("3D Constructor, version %1").arg(UpdateManager.currentVersion),
                                              qsTr("About"))
            }
            MenuSeparator {}
            MenuItem {
                text: qsTr("Controls")
                onTriggered: errorDialog.show(
                    [qsTr("Right mouse button — rotate the camera"),
                     qsTr("Middle mouse button — pan the camera"),
                     qsTr("Wheel — zoom in/out"),
                     qsTr("Left mouse button — select a shape; hold to drag it"),
                     qsTr("X / Y / Z while dragging — move along that axis only"),
                     qsTr("Esc while dragging — cancel"),
                     qsTr("Del — delete the selected shape"),
                     qsTr("F — focus the camera on the selected shape"),
                     qsTr("Ctrl+Z — undo, Ctrl+Shift+Z (Ctrl+Y on Windows) — redo"),
                     qsTr("Click on empty space — scene properties (background, light)")].join("\n"),
                    qsTr("Controls"))
            }
        }
    }

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            spacing: 2

            ToolButton { action: actUndo; text: qsTr("Undo") }
            ToolButton { action: actRedo; text: qsTr("Redo") }
            ToolSeparator {}

            Repeater {
                model: editor.shapeTitles
                delegate: ToolButton {
                    required property int index
                    required property string modelData
                    text: qsTr("+ %1").arg(modelData)
                    onClicked: editor.addShape(index)
                }
            }

            ToolSeparator {}
            ToolButton {
                text: editor.playing ? qsTr("Stop rotation") : qsTr("Start rotation")
                onClicked: editor.setPlaying(!editor.playing)
            }
            ToolButton {
                text: qsTr("Reset animation")
                onClicked: editor.resetAnimation()
            }
            Item { Layout.fillWidth: true }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        ObjectList {
            controller: editor
            Layout.preferredWidth: 230
            Layout.fillHeight: true
        }

        SceneViewport {
            id: viewport
            controller: editor
            Layout.fillWidth: true
            Layout.fillHeight: true
            focus: true

            Label {
                anchors.centerIn: parent
                visible: editor.objectCount === 0
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("The scene is empty\nAdd a shape with the buttons above or open a file (Ctrl+O)")
                color: "white"
                style: Text.Outline
                styleColor: "#80000000"
                font.pixelSize: 16
            }
        }

        PropertyPanel {
            controller: editor
            Layout.preferredWidth: 340
            Layout.fillHeight: true
        }
    }

    footer: ToolBar {
        Label {
            anchors.verticalCenter: parent.verticalCenter
            leftPadding: 10
            font.pixelSize: 12
            opacity: 0.8
            text: qsTr("RMB — rotate · MMB — pan · wheel — zoom · LMB — select/drag (X/Y/Z — along axis) · Del — delete")
        }
    }
}
