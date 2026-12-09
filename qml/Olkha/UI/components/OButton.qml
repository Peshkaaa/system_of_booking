import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.Templates as T
import Olkha.UI

T.Button {
    id: control
    property string variant: "secondary" // "primary", "secondary", "ghost", "danger", "success"
    property string iconName: ""
    property bool compact: false
    property string tooltipText: ""

    readonly property real naturalContentWidth:
        (iconName.length > 0 ? (compact ? 14 : 16) : 0)
        + (iconName.length > 0 && text.length > 0 ? 6 : 0)
        + (text.length > 0 ? labelText.implicitWidth : 0)

    implicitWidth: Math.max(compact ? 30 : 76, naturalContentWidth + (compact ? 18 : 26))
    implicitHeight: compact ? 30 : 36
    Layout.minimumWidth: implicitWidth
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    scale: (control.down && control.enabled) ? 0.97 : 1.0

    Behavior on scale { NumberAnimation { duration: 85; easing.type: Easing.OutCubic } }

    TextMetrics {
        id: tipMetrics
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontXs
        text: control.tooltipText
    }

    ToolTip {
        id: btnTip
        parent: control
        visible: control.tooltipText.length > 0 && control.hovered
        delay: 450
        timeout: 4500
        margins: 10
        padding: 8
        implicitWidth: Math.min(tipMetrics.advanceWidth + leftPadding + rightPadding + 6, 250)

        contentItem: Text {
            text: control.tooltipText
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontXs
            wrapMode: Text.WordWrap
        }

        background: Rectangle {
            color: Theme.surfaceRaised
            border.width: 1
            border.color: Theme.borderStrong
            radius: Theme.rSm
        }
    }

    readonly property color baseBg: {
        if (!control.enabled) return Theme.statusMutedBg
        if (variant === "primary") {
            return control.down ? Theme.accentPressed : (control.hovered ? Theme.accentHover : Theme.accent)
        }
        if (variant === "success") {
            return control.down ? Qt.darker(Theme.statusFree, 1.15) : (control.hovered ? Qt.lighter(Theme.statusFree, 1.1) : Theme.statusFree)
        }
        if (variant === "danger") {
            return control.hovered ? Theme.statusSeated : Theme.statusSeatedBg
        }
        if (variant === "ghost") {
            return control.hovered ? Theme.surfaceHover : "transparent"
        }
        return control.hovered ? Theme.surfaceHover : Theme.surfaceRaised
    }

    readonly property color fgColor: {
        if (!control.enabled) return Theme.textMuted
        if (variant === "primary" || variant === "success") return Theme.accentText
        if (variant === "danger") return control.hovered ? Theme.accentText : Theme.statusSeated
        return Theme.textPrimary
    }

    background: Rectangle {
        radius: Theme.rMd
        color: control.baseBg
        border.width: (control.variant === "primary" || control.variant === "success" || control.variant === "ghost") ? 0 : 1
        border.color: control.activeFocus ? Theme.accent : (control.variant === "danger" ? Theme.statusSeated : Theme.border)
        clip: true

        // Лёгкий верхний градиентный блик строго внутри скругления кнопки
        Rectangle {
            visible: control.enabled && (control.variant === "primary" || control.variant === "success")
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: 1
            height: parent.height * 0.48
            radius: Math.max(0, parent.radius - 1)
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#22FFFFFF" }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }

        Behavior on color { ColorAnimation { duration: 120 } }
    }

    contentItem: Item {
        clip: true

        Row {
            id: innerRow
            anchors.centerIn: parent
            spacing: 6

            OIcon {
                visible: control.iconName.length > 0
                name: control.iconName
                size: control.compact ? 14 : 16
                iconColor: control.fgColor
                anchors.verticalCenter: parent.verticalCenter
            }

            Text {
                id: labelText
                visible: control.text.length > 0
                width: Math.min(implicitWidth, Math.max(0, control.width - (control.iconName.length > 0 ? (control.compact ? 34 : 42) : (control.compact ? 14 : 20))))
                text: control.text
                color: control.fgColor
                font.family: Theme.fontFamily
                font.pixelSize: control.compact ? Theme.fontSm : Theme.fontMd
                font.weight: (control.variant === "primary" || control.variant === "success") ? Font.DemiBold : Font.Medium
                elide: Text.ElideRight
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
}
