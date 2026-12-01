import QtQuick
import QtQuick.Controls

TextField {
    id: root

    property real value: 0
    property real from: -1000000
    property real to: 1000000
    property real stepSize: 0.1
    property int decimals: 3
    property bool integer: false

    signal valueEdited(real newValue, bool merge)
    signal editingDone()

    implicitWidth: 70
    selectByMouse: true
    horizontalAlignment: TextInput.AlignRight
    inputMethodHints: Qt.ImhFormattedNumbersOnly

    function format(v) {
        if (integer)
            return String(Math.round(v))
        var s = Number(v).toFixed(decimals).replace(/0+$/, "").replace(/\.$/, "")
        return (s === "-0" || s === "") ? "0" : s
    }

    function clampValue(v) {
        v = Math.min(to, Math.max(from, v))
        return integer ? Math.round(v) : v
    }

    function step(direction) {
        var v = clampValue(value + direction * stepSize)
        valueEdited(v, true)
        text = format(v)
    }

    onValueChanged: if (!activeFocus) text = format(value)
    Component.onCompleted: text = format(value)

    onEditingFinished: {
        var raw = text.trim().replace(",", ".")
        var v = Number(raw)
        if (raw === "" || !isFinite(v)) {
            text = format(value)
        } else {
            v = clampValue(v)
            valueEdited(v, false)
            text = format(v)
        }
        editingDone()
    }

    Keys.onUpPressed: step(1)
    Keys.onDownPressed: step(-1)
    Keys.onEscapePressed: {
        text = format(value)
        focus = false
    }

    WheelHandler {
        enabled: root.activeFocus
        onWheel: (event) => root.step(event.angleDelta.y > 0 ? 1 : -1)
    }
}
