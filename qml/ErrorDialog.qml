import QtQuick
import QtQuick.Controls

Dialog {
    id: dialog

    property alias message: label.text

    title: qsTr("Ошибка")
    modal: true
    standardButtons: Dialog.Ok
    anchors.centerIn: Overlay.overlay
    width: Math.min(520, (parent ? parent.width : 520) - 40)

    function show(text, heading) {
        label.text = text
        title = heading !== undefined ? heading : qsTr("Ошибка")
        open()
    }

    contentItem: Label {
        id: label
        wrapMode: Text.Wrap
    }
}
