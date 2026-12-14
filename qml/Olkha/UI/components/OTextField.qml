import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

ColumnLayout {
    id: root
    property string label: ""
    property alias text: inputField.text
    property alias placeholderText: inputField.placeholderText
    property alias validator: inputField.validator
    property alias echoMode: inputField.echoMode
    property alias maximumLength: inputField.maximumLength
    property alias cursorPosition: inputField.cursorPosition
    property string errorText: ""
    property bool readOnly: false
    signal editingFinished()
    signal textEdited()

    spacing: 2
    implicitWidth: 160
    Layout.minimumWidth: 80

    Text {
        Layout.fillWidth: true
        visible: root.label.length > 0
        text: root.label
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontXs
        font.weight: Font.Medium
        elide: Text.ElideRight
    }

    TextField {
        id: inputField
        Layout.fillWidth: true
        Layout.minimumWidth: 80
        implicitWidth: 160
        implicitHeight: 33
        readOnly: root.readOnly
        color: Theme.textPrimary
        placeholderTextColor: Theme.textMuted
        selectionColor: Theme.accent
        selectedTextColor: Theme.accentText
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontMd
        leftPadding: Theme.s3
        rightPadding: Theme.s3
        verticalAlignment: TextInput.AlignVCenter

        background: Rectangle {
            radius: Theme.rMd
            color: Theme.surfaceInput
            border.width: inputField.activeFocus ? 1.5 : 1
            border.color: root.errorText.length > 0
                ? Theme.statusSeated
                : (inputField.activeFocus ? Theme.accent : Theme.border)
        }

        onEditingFinished: root.editingFinished()
        onTextEdited: root.textEdited()
    }

    Text {
        visible: root.errorText.length > 0
        text: root.errorText
        color: Theme.statusSeated
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontXs
    }
}
