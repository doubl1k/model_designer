import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: root

    property var value: [0, 0, 0]
    property bool isColor: false
    property real from: -1000000
    property real to: 1000000
    property real stepSize: 0.1

    signal changed(var newValue, bool merge)
    signal editingDone()
    signal swatchClicked()

    spacing: 4

    function comp(i) {
        return (root.value && root.value.length > i) ? root.value[i] : 0
    }

    Rectangle {
        visible: root.isColor
        Layout.preferredWidth: 24
        Layout.preferredHeight: 24
        radius: 3
        border.color: "#808080"
        color: Qt.rgba(root.comp(0), root.comp(1), root.comp(2), 1)

        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: root.swatchClicked()
        }
    }

    Repeater {
        model: 3

        delegate: RowLayout {
            id: cell
            required property int index
            spacing: 2
            Layout.fillWidth: true

            Label {
                text: (root.isColor ? ["R", "G", "B"] : ["X", "Y", "Z"])[cell.index]
                font.bold: true
                color: ["#d9534f", "#3c9a3c", "#3f6fd9"][cell.index]
            }
            NumberField {
                Layout.fillWidth: true
                Layout.minimumWidth: 36
                value: root.comp(cell.index)
                from: root.from
                to: root.to
                stepSize: root.stepSize
                onValueEdited: (v, merge) => {
                    var a = [root.comp(0), root.comp(1), root.comp(2)]
                    a[cell.index] = v
                    root.changed(a, merge)
                }
                onEditingDone: root.editingDone()
            }
        }
    }
}
