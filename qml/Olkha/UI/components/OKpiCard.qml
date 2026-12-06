import QtQuick
import QtQuick.Layouts
import Olkha.UI

Rectangle {
    id: root
    property string title: ""
    property string valueText: ""
    property string subtitle: ""
    property string iconName: ""
    property color accentColor: Theme.accent
    property bool compact: false

    color: Theme.surface
    radius: Theme.rLg
    border.width: 1
    border.color: kpiHoverArea.containsMouse ? Qt.alpha(root.accentColor, 0.48) : Qt.alpha(Theme.border, Theme.isDark ? 0.92 : 0.78)
    clip: true
    implicitHeight: compact ? 66 : 82

    Behavior on border.color { ColorAnimation { duration: 140 } }

    // Мягкое боковое свечение строго внутри скруглённого контура карточки (без выпирания острых углов)
    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: 1
        width: parent.width * 0.45
        radius: Math.max(0, root.radius - 1)
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: Qt.alpha(root.accentColor, Theme.isDark ? 0.14 : 0.09) }
            GradientStop { position: 0.7; color: Qt.alpha(root.accentColor, Theme.isDark ? 0.03 : 0.02) }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }

    // Тонкий верхний световой блик
    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: parent.radius
        anchors.rightMargin: parent.radius
        height: 1
        color: Theme.sheenTop
    }

    MouseArea {
        id: kpiHoverArea
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.NoButton
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: root.compact ? 9 : Theme.s3
        spacing: root.compact ? Theme.s2 : Theme.s3

        Rectangle {
            width: 4
            Layout.fillHeight: true
            radius: 2
            color: root.accentColor
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: root.compact ? 1 : 2

            RowLayout {
                Layout.fillWidth: true
                spacing: 5

                OIcon {
                    visible: root.iconName.length > 0
                    name: root.iconName
                    size: root.compact ? 12 : 13
                    iconColor: root.accentColor
                }

                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: root.title
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: root.compact ? 10 : Theme.fontXs
                    font.weight: Font.DemiBold
                    font.letterSpacing: 0.5
                    elide: Text.ElideRight
                }
            }

            Text {
                Layout.fillWidth: true
                text: root.valueText
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: root.compact ? Theme.fontLg : Theme.fontXl
                font.weight: Font.Bold
                elide: Text.ElideRight
            }

            Text {
                Layout.fillWidth: true
                text: root.subtitle
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: root.compact ? 10 : Theme.fontXs
                elide: Text.ElideRight
            }
        }
    }
}
