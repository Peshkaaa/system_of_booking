import QtQuick
import QtQuick.Layouts
import Olkha.UI

Item {
    id: root
    property string iconName: "sparkles"
    property string title: "Нет данных"
    property string subtitle: ""

    implicitHeight: col.implicitHeight + Theme.s8

    ColumnLayout {
        id: col
        anchors.centerIn: parent
        width: Math.min(parent.width - Theme.s6, 360)
        spacing: Theme.s2

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            width: 44
            height: 44
            radius: 22
            color: Theme.surfaceRaised
            border.width: 1
            border.color: Theme.border

            OIcon {
                anchors.centerIn: parent
                name: root.iconName
                size: 20
                iconColor: Theme.textMuted
            }
        }

        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: root.title
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontLg
            font.weight: Font.DemiBold
        }

        Text {
            Layout.fillWidth: true
            visible: root.subtitle.length > 0
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: root.subtitle
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSm
        }
    }
}
