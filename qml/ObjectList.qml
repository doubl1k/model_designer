import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Pane {
    id: root

    property var controller

    padding: 0

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Label {
            text: qsTr("Objects (%1)").arg(root.controller.objectCount)
            font.bold: true
            padding: 10
            Layout.fillWidth: true
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: root.controller.objects

            ScrollBar.vertical: ScrollBar {}

            delegate: ItemDelegate {
                id: row
                required property int objectId
                required property string name
                required property string typeTitle

                width: ListView.view.width
                height: 30
                highlighted: row.objectId === root.controller.selectedId
                text: row.name
                onClicked: root.controller.select(row.objectId)

                Label {
                    anchors.right: parent.right
                    anchors.rightMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.typeTitle
                    opacity: 0.5
                    font.pixelSize: 11
                }
            }

            Connections {
                target: root.controller
                function onSelectionChanged() {
                    var r = root.controller.objects.rowOfId(root.controller.selectedId)
                    if (r >= 0)
                        list.positionViewAtIndex(r, ListView.Contain)
                }
            }
        }
    }
}
