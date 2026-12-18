import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

Popup {
    id: root
    property string dialogTitle: "Подтверждение операции"
    property string messageText: ""
    property string confirmLabel: "Подтвердить"
    property bool danger: true
    property var pendingCallback: null

    function openConfirm(titleStr, msgStr, btnLabel, isDanger, callbackFn) {
        dialogTitle = titleStr
        messageText = msgStr
        confirmLabel = btnLabel || "Подтвердить"
        danger = (isDanger !== false)
        pendingCallback = callbackFn
        open()
    }

    anchors.centerIn: Overlay.overlay
    width: 430
    modal: true
    focus: true
    padding: Theme.s5
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    Overlay.modal: Rectangle {
        color: "#880C0B09"
    }

    enter: Transition {
        ParallelAnimation {
            NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 140; easing.type: Easing.OutCubic }
            NumberAnimation { property: "scale"; from: 0.95; to: 1.0; duration: 150; easing.type: Easing.OutCubic }
        }
    }

    exit: Transition {
        ParallelAnimation {
            NumberAnimation { property: "opacity"; from: 1.0; to: 0.0; duration: 100 }
            NumberAnimation { property: "scale"; from: 1.0; to: 0.97; duration: 100 }
        }
    }

    background: Rectangle {
        radius: Theme.rLg
        color: Theme.surface
        border.width: 1.5
        border.color: Theme.borderStrong
    }

    contentItem: ColumnLayout {
        spacing: Theme.s3

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s2

            Rectangle {
                width: 34
                height: 34
                radius: 17
                color: root.danger ? Theme.statusSeatedBg : Theme.accentSubtle
                border.width: 1
                border.color: root.danger ? Theme.statusSeated : Theme.accent

                OIcon {
                    anchors.centerIn: parent
                    name: root.danger ? "alert" : "check"
                    size: 17
                    iconColor: root.danger ? Theme.statusSeated : Theme.accent
                }
            }

            Text {
                Layout.fillWidth: true
                text: root.dialogTitle
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontLg
                font.weight: Font.Bold
                wrapMode: Text.WordWrap
            }
        }

        Text {
            Layout.fillWidth: true
            text: root.messageText
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontMd
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s2

            Item { Layout.fillWidth: true }

            OButton {
                variant: "secondary"
                text: "Отмена"
                onClicked: root.close()
            }

            OButton {
                objectName: "confirmDialogAcceptBtn"
                variant: root.danger ? "danger" : "primary"
                iconName: root.danger ? "trash" : "check"
                text: root.confirmLabel
                onClicked: {
                    var cb = root.pendingCallback
                    root.pendingCallback = null
                    root.close()
                    if (cb) cb()
                }
            }
        }
    }
}
