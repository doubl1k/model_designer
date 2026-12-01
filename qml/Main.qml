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
            saveDialog.open()
        }
    }

    Dialog {
        id: unsavedDialog
        title: qsTr("Несохранённые изменения")
        modal: true
        anchors.centerIn: Overlay.overlay
        standardButtons: Dialog.Save | Dialog.Discard | Dialog.Cancel
        contentItem: Label {
            text: qsTr("В сцене есть несохранённые изменения. Сохранить их?")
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
        title: qsTr("Открыть сцену")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Сцены и старые файлы (*.json *.csv *.txt)"), qsTr("Все файлы (*)")]
        onAccepted: editor.openFile(selectedFile)
    }

    FileDialog {
        id: importDialog
        title: qsTr("Импорт фигур из старого формата")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("CSV / TXT (*.csv *.txt)"), qsTr("Все файлы (*)")]
        onAccepted: editor.importFile(selectedFile)
    }

    FileDialog {
        id: saveDialog
        title: qsTr("Сохранить сцену")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: [qsTr("Сцены (*.json)")]
        onAccepted: {
            if (editor.saveFileAs(selectedFile) && win.saveThenRun)
                win.runPending()
        }
        onRejected: win.pendingAction = null
    }

    Action {
        id: actNew
        text: qsTr("Новая сцена")
        shortcut: StandardKey.New
        onTriggered: win.confirmThen(function() { editor.newScene() })
    }
    Action {
        id: actOpen
        text: qsTr("Открыть…")
        shortcut: StandardKey.Open
        onTriggered: win.confirmThen(function() { openDialog.open() })
    }
    Action {
        id: actSave
        text: qsTr("Сохранить")
        shortcut: StandardKey.Save
        onTriggered: win.saveCurrent(false)
    }
    Action {
        id: actSaveAs
        text: qsTr("Сохранить как…")
        shortcut: StandardKey.SaveAs
        onTriggered: { win.saveThenRun = false; saveDialog.open() }
    }
    Action {
        id: actUndo
        text: editor.canUndo ? qsTr("Отменить: %1").arg(editor.undoText) : qsTr("Отменить")
        shortcut: StandardKey.Undo
        enabled: editor.canUndo
        onTriggered: editor.undo()
    }
    Action {
        id: actRedo
        text: editor.canRedo ? qsTr("Повторить: %1").arg(editor.redoText) : qsTr("Повторить")
        shortcut: StandardKey.Redo
        enabled: editor.canRedo
        onTriggered: editor.redo()
    }

    menuBar: MenuBar {
        Menu {
            title: qsTr("Файл")
            MenuItem { action: actNew }
            MenuItem { action: actOpen }
            MenuItem { text: qsTr("Импорт из CSV/TXT…"); onTriggered: importDialog.open() }
            MenuSeparator {}
            MenuItem { action: actSave }
            MenuItem { action: actSaveAs }
            MenuSeparator {}
            MenuItem {
                text: qsTr("Нагрузочная сцена (1900 фигур)")
                onTriggered: win.confirmThen(function() { editor.loadPerformanceScene() })
            }
            MenuSeparator {}
            MenuItem { text: qsTr("Выход"); onTriggered: win.close() }
        }
        Menu {
            title: qsTr("Правка")
            MenuItem { action: actUndo }
            MenuItem { action: actRedo }
            MenuSeparator {}
            MenuItem {
                text: qsTr("Удалить выбранную фигуру (Del)")
                enabled: editor.hasSelection
                onTriggered: editor.deleteSelected()
            }
        }
        Menu {
            title: qsTr("Добавить")
            MenuItem { text: editor.shapeTitles[0]; onTriggered: editor.addShape(0) }
            MenuItem { text: editor.shapeTitles[1]; onTriggered: editor.addShape(1) }
            MenuItem { text: editor.shapeTitles[2]; onTriggered: editor.addShape(2) }
            MenuItem { text: editor.shapeTitles[3]; onTriggered: editor.addShape(3) }
            MenuItem { text: editor.shapeTitles[4]; onTriggered: editor.addShape(4) }
        }
        Menu {
            title: qsTr("Вид")
            MenuItem { text: qsTr("Сбросить камеру"); onTriggered: viewport.resetCamera() }
            MenuItem {
                text: qsTr("К выбранной фигуре (F)")
                enabled: editor.hasSelection
                onTriggered: viewport.focusSelected()
            }
            MenuSeparator {}
            MenuItem {
                text: qsTr("Анимация вращения")
                checkable: true
                checked: editor.playing
                onTriggered: editor.setPlaying(checked)
            }
            MenuItem { text: qsTr("Сбросить анимацию"); onTriggered: editor.resetAnimation() }
        }
        Menu {
            title: qsTr("Справка")
            MenuItem {
                text: qsTr("Управление")
                onTriggered: errorDialog.show(
                    qsTr("Правая кнопка мыши — вращать камеру\n"
                       + "Средняя кнопка — сдвигать камеру\n"
                       + "Колесо — приблизить/отдалить\n"
                       + "Левая кнопка — выбрать фигуру; удерживая — перетащить\n"
                       + "X / Y / Z при перетаскивании — двигать только вдоль оси\n"
                       + "Esc при перетаскивании — отменить\n"
                       + "Del — удалить выбранную фигуру\n"
                       + "F — навести камеру на выбранную фигуру\n"
                       + "Ctrl+Z — отмена, Ctrl+Shift+Z (в Windows Ctrl+Y) — повтор\n"
                       + "Клик в пустое место — свойства сцены (фон, свет)"),
                    qsTr("Управление"))
            }
        }
    }

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            spacing: 2

            ToolButton { action: actUndo; text: qsTr("Отменить") }
            ToolButton { action: actRedo; text: qsTr("Повторить") }
            ToolSeparator {}

            Repeater {
                model: editor.shapeTitles
                delegate: ToolButton {
                    required property int index
                    required property string modelData
                    text: "+ " + modelData
                    onClicked: editor.addShape(index)
                }
            }

            ToolSeparator {}
            ToolButton {
                text: editor.playing ? qsTr("Остановить вращение") : qsTr("Запустить вращение")
                onClicked: editor.setPlaying(!editor.playing)
            }
            ToolButton {
                text: qsTr("Сбросить анимацию")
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
                text: qsTr("Сцена пуста\nДобавьте фигуру кнопками сверху или откройте файл (Ctrl+O)")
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
            text: qsTr("ПКМ — вращать · СКМ — сдвиг · колесо — зум · ЛКМ — выбрать/тянуть (X/Y/Z — по оси) · Del — удалить")
        }
    }
}
