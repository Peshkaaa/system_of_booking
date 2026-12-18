import QtQuick
import QtQuick.Layouts
import Olkha.UI

Rectangle {
    id: root
    property string title: ""
    property string subtitle: ""
    property bool elevated: false
    property bool showCloseButton: false
    property int padding: Theme.s4
    property int contentSpacing: Theme.s3
    default property alias content: bodyColumn.data
    signal closeRequested()

    color: elevated ? Theme.surfaceRaised : Theme.surface
    radius: Theme.rLg
    border.width: 1
    border.color: elevated
        ? Qt.alpha(Theme.borderStrong, Theme.isDark ? 0.72 : 0.65)
        : Qt.alpha(Theme.borderSubtle, Theme.isDark ? 0.85 : 0.72)
    clip: true
    implicitHeight: mainColumn.implicitHeight + padding * 2

    // Мягкий объёмный градиентный свет сверху карточки (строго внутри скругления)
    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 1
        height: 44
        radius: Math.max(0, root.radius - 1)
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.alpha("#FFF8EE", Theme.isDark ? 0.032 : 0.45) }
            GradientStop { position: 1.0; color: "transparent" }
        }
        z: 0
    }

    // Тонкий верхний световой блик для объёма карточки
    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: parent.radius
        anchors.rightMargin: parent.radius
        height: 1
        color: Theme.sheenTop
        z: 2
    }

    ColumnLayout {
        id: mainColumn
        anchors.fill: parent
        anchors.margins: root.padding
        spacing: root.contentSpacing

        RowLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: Theme.s2
            visible: root.title.length > 0 || root.subtitle.length > 0 || root.showCloseButton

            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 2

                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    visible: root.title.length > 0
                    text: root.title
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontLg
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    visible: root.subtitle.length > 0
                    text: root.subtitle
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSm
                    elide: Text.ElideRight
                }
            }

            OButton {
                objectName: "cardCloseBtn"
                visible: root.showCloseButton
                Layout.alignment: Qt.AlignTop
                compact: true
                variant: "ghost"
                iconName: "close"
                tooltipText: "Закрыть панель (Esc)"
                onClicked: root.closeRequested()
            }
        }

        ColumnLayout {
            id: bodyColumn
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 0
            spacing: root.contentSpacing
        }
    }
}
