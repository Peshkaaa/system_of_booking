import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

Popup {
    id: root
    property string dialogTitle: "Редактирование комментария"
    property string dialogSubtitle: ""
    property string placeholder: "Введите текст..."
    property alias textValue: textEdit.text
    signal accepted(string newText)

    function openWithText(titleText, subText, initialText) {
        dialogTitle = titleText
        dialogSubtitle = subText
        textEdit.text = initialText
        open()
        textEdit.forceActiveFocus()
    }

    anchors.centerIn: Overlay.overlay
    width: 460
    modal: true
    focus: true
    padding: Theme.s5
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    Overlay.modal: Rectangle {
        color: "#990E0D0C"
    }

    background: Rectangle {
        radius: Theme.rLg
        color: Theme.surface
        border.width: 1.5
        border.color: Theme.borderStrong
    }

    contentItem: ColumnLayout {
        spacing: Theme.s4

        Text {
            Layout.fillWidth: true
            text: root.dialogTitle
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontXl
            font.weight: Font.Bold
            elide: Text.ElideRight
        }

        Text {
            Layout.fillWidth: true
            visible: root.dialogSubtitle.length > 0
            text: root.dialogSubtitle
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSm
            wrapMode: Text.WordWrap
        }

        OTextField {
            id: textEdit
            Layout.fillWidth: true
            placeholderText: root.placeholder
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s3

            Item { Layout.fillWidth: true }

            OButton {
                variant: "secondary"
                text: "Отмена"
                onClicked: root.close()
            }

            OButton {
                variant: "primary"
                iconName: "check"
                text: "Сохранить"
                onClicked: {
                    root.accepted(textEdit.text)
                    root.close()
                }
            }
        }
    }
}
