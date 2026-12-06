import QtQuick
import QtQuick.Layouts
import Olkha.UI

Rectangle {
    id: root
    property string text: ""
    property string iconName: ""
    property bool selected: false
    property bool checkable: true
    property bool interactive: true
    signal clicked()

    implicitWidth: contentRow.implicitWidth + Theme.s4
    implicitHeight: 28
    Layout.minimumWidth: implicitWidth
    radius: 14
    color: selected ? Theme.accentSubtle : (mouseArea.containsMouse && root.interactive ? Theme.surfaceHover : Theme.surfaceRaised)
    border.width: 1
    border.color: selected ? Theme.accent : Theme.border

    Behavior on color { ColorAnimation { duration: 120 } }
    Behavior on border.color { ColorAnimation { duration: 120 } }

    Row {
        id: contentRow
        anchors.centerIn: parent
        spacing: 5

        OIcon {
            visible: root.iconName.length > 0
            name: root.iconName
            size: 13
            iconColor: root.selected ? Theme.accent : Theme.textSecondary
            anchors.verticalCenter: parent.verticalCenter
        }

        Text {
            id: chipText
            text: root.text
            color: root.selected ? Theme.accent : Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSm
            font.weight: root.selected ? Font.DemiBold : Font.Normal
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    MouseArea {
        id: mouseArea
        anchors.fill: parent
        enabled: root.interactive
        hoverEnabled: root.interactive
        cursorShape: root.interactive ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: {
            if (root.checkable) {
                root.selected = !root.selected
            }
            root.clicked()
        }
    }
}
