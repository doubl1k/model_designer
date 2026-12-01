import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Pane {
    id: panel

    property var controller

    padding: 10

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        Label {
            text: panel.controller.selectionTitle
            font.bold: true
            font.pixelSize: 15
            elide: Text.ElideRight
            Layout.fillWidth: true
        }

        Label {
            visible: !panel.controller.hasSelection
            text: qsTr("Кликните по фигуре, чтобы изменить её свойства. Клик в пустое место возвращает сюда.")
            wrapMode: Text.Wrap
            opacity: 0.7
            font.pixelSize: 12
            Layout.fillWidth: true
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            boundsBehavior: Flickable.StopAtBounds
            model: panel.controller.properties

            ScrollBar.vertical: ScrollBar {}

            section.property: "group"
            section.criteria: ViewSection.FullString
            section.delegate: Label {
                required property string section
                text: section === "common" ? qsTr("Общие") : section === "shape" ? qsTr("Параметры формы") : qsTr("Сцена")
                font.bold: true
                topPadding: 6
                bottomPadding: 2
                color: "#2a7fd4"
            }

            delegate: PropertyDelegate {
                width: ListView.view.width - 14
                controller: panel.controller
                onPickColor: (key, current) => {
                    colorDialog.targetKey = key
                    colorDialog.selectedColor = Qt.rgba(current[0], current[1], current[2], 1)
                    colorDialog.open()
                }
            }
        }

        Button {
            visible: panel.controller.hasSelection
            text: qsTr("Удалить фигуру")
            Layout.fillWidth: true
            onClicked: panel.controller.deleteSelected()
        }
    }

    ColorDialog {
        id: colorDialog
        property string targetKey
        title: qsTr("Цвет")
        onAccepted: {
            panel.controller.setValue(targetKey, [selectedColor.r, selectedColor.g, selectedColor.b], false)
            panel.controller.endEdit()
        }
    }
}
