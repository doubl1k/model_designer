import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root

    required property string key
    required property string label
    required property string kind
    required property var value
    required property real minimum
    required property real maximum
    required property real step

    property var controller

    signal pickColor(string key, var current)

    spacing: 2

    Label {
        visible: root.kind !== "bool"
        text: root.label
        font.pixelSize: 12
        opacity: 0.75
        Layout.fillWidth: true
        elide: Text.ElideRight
    }

    TextField {
        visible: root.kind === "text"
        Layout.fillWidth: true
        selectByMouse: true
        text: root.kind === "text" ? String(root.value) : ""
        onEditingFinished: {
            root.controller.setValue(root.key, text, false)
            root.controller.endEdit()
        }
    }

    NumberField {
        visible: root.kind === "float" || root.kind === "int"
        Layout.fillWidth: true
        integer: root.kind === "int"
        value: (root.kind === "float" || root.kind === "int") ? Number(root.value) : 0
        from: root.minimum
        to: root.maximum
        stepSize: root.step
        onValueEdited: (v, merge) => root.controller.setValue(root.key, v, merge)
        onEditingDone: root.controller.endEdit()
    }

    VectorField {
        visible: root.kind === "vec3" || root.kind === "color"
        Layout.fillWidth: true
        isColor: root.kind === "color"
        value: (root.kind === "vec3" || root.kind === "color") ? root.value : [0, 0, 0]
        from: root.minimum
        to: root.maximum
        stepSize: root.step
        onChanged: (v, merge) => root.controller.setValue(root.key, v, merge)
        onEditingDone: root.controller.endEdit()
        onSwatchClicked: root.pickColor(root.key, root.value)
    }

    CheckBox {
        visible: root.kind === "bool"
        text: root.label
        checked: root.kind === "bool" && root.value === true
        onToggled: {
            root.controller.setValue(root.key, checked, false)
            root.controller.endEdit()
        }
    }
}
