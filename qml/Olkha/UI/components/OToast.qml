import QtQuick
import QtQuick.Layouts
import Olkha.UI

Rectangle {
    id: root
    property bool active: false
    property string message: ""
    property string kind: "info" // "success", "error", "warning", "info"
    property string actionLabel: ""
    signal actionTriggered()
    signal dismissed()

    visible: opacity > 0.01
    opacity: active ? 1.0 : 0.0
    width: Math.min(540, parent ? Math.max(240, parent.width - 32) : 540, mainRow.implicitWidth + Theme.s6)
    height: 46
    radius: Theme.rLg
    color: Theme.surfaceRaised
    border.width: 1.5
    border.color: {
        if (kind === "success") return Theme.statusFree
        if (kind === "error")   return Theme.statusSeated
        if (kind === "warning") return Theme.statusBooked
        return Theme.accent
    }

    Behavior on opacity { NumberAnimation { duration: 160 } }

    RowLayout {
        id: mainRow
        anchors.fill: parent
        anchors.leftMargin: Theme.s4
        anchors.rightMargin: Theme.s3
        spacing: Theme.s3

        Rectangle {
            width: 8
            height: 8
            radius: 4
            color: root.border.color
        }

        Text {
            Layout.fillWidth: true
            text: root.message
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontMd
            font.weight: Font.Medium
            elide: Text.ElideRight
        }

        OButton {
            visible: root.actionLabel.length > 0
            compact: true
            variant: "primary"
            text: root.actionLabel
            onClicked: root.actionTriggered()
        }

        OButton {
            compact: true
            variant: "ghost"
            iconName: "close"
            onClicked: root.dismissed()
        }
    }
}
