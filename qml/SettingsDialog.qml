import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import VE

Dialog {
    id: dialog

    title: qsTr("Settings")
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(460, (parent ? parent.width : 460) - 40)
    standardButtons: Dialog.Close

    readonly property var languageChoices:
        [{ "code": "auto", "name": qsTr("System default") }].concat(LanguageManager.languages)
    readonly property var logLevels: ["debug", "info", "warning", "error"]

    function sourceHint(key) {
        return qsTr("Source: %1").arg(ConfigManager.sourceOf(key))
    }

    contentItem: ColumnLayout {
        spacing: 10

        GridLayout {
            columns: 2
            columnSpacing: 12
            rowSpacing: 8
            Layout.fillWidth: true

            Label { text: qsTr("Language") }
            ComboBox {
                Layout.fillWidth: true
                textRole: "name"
                model: dialog.languageChoices
                currentIndex: {
                    for (var i = 0; i < dialog.languageChoices.length; ++i)
                        if (dialog.languageChoices[i].code === ConfigManager.language)
                            return i
                    return 0
                }
                onActivated: (index) => ConfigManager.language = dialog.languageChoices[index].code
                ToolTip.visible: hovered
                ToolTip.text: dialog.sourceHint("language")
            }

            Label { text: qsTr("Field of view (°)") }
            NumberField {
                Layout.fillWidth: true
                from: 10; to: 120; stepSize: 1; decimals: 1
                value: ConfigManager.fovYDeg
                onValueEdited: (v, merge) => ConfigManager.fovYDeg = v
                ToolTip.visible: hovered
                ToolTip.text: dialog.sourceHint("camera.fovYDeg")
            }

            Label { text: qsTr("Camera rotation sensitivity (°/pixel)") }
            NumberField {
                Layout.fillWidth: true
                from: 0.01; to: 5; stepSize: 0.05; decimals: 2
                value: ConfigManager.orbitDegPerPixel
                onValueEdited: (v, merge) => ConfigManager.orbitDegPerPixel = v
                ToolTip.visible: hovered
                ToolTip.text: dialog.sourceHint("camera.orbitDegPerPixel")
            }

            Label { text: qsTr("Grid step") }
            NumberField {
                Layout.fillWidth: true
                from: 0.1; to: 1000; stepSize: 1; decimals: 2
                value: ConfigManager.gridStep
                onValueEdited: (v, merge) => ConfigManager.gridStep = v
                ToolTip.visible: hovered
                ToolTip.text: dialog.sourceHint("grid.step")
            }

            Label { text: qsTr("Log level") }
            ComboBox {
                Layout.fillWidth: true
                model: dialog.logLevels
                currentIndex: Math.max(0, dialog.logLevels.indexOf(ConfigManager.logLevel))
                onActivated: (index) => ConfigManager.logLevel = dialog.logLevels[index]
                ToolTip.visible: hovered
                ToolTip.text: dialog.sourceHint("logging.level")
            }
        }

        CheckBox {
            text: qsTr("Check for updates on startup")
            checked: ConfigManager.autoCheckUpdates
            onToggled: ConfigManager.autoCheckUpdates = checked
            ToolTip.visible: hovered
            ToolTip.text: dialog.sourceHint("updates.autoCheck")
        }

        Label {
            Layout.fillWidth: true
            visible: ConfigManager.restartPending
            wrapMode: Text.Wrap
            text: qsTr("Some changes will take effect after restart.")
        }

        Button {
            text: qsTr("Reset to defaults")
            onClicked: ConfigManager.resetToDefaults()
        }

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WrapAnywhere
            opacity: 0.7
            font.pixelSize: 11
            text: qsTr("Settings file: %1").arg(ConfigManager.userConfigPath)
        }
    }
}
