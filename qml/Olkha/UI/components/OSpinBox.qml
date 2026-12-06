import QtQuick
import QtQuick.Layouts
import Olkha.UI

ColumnLayout {
    id: root
    property string label: ""
    property int value: 2
    property int from: 1
    property int to: 12
    property int stepSize: 1
    property string suffix: ""
    property bool controlled: false
    signal valueModified(int newValue)

    onFromChanged: if (!controlled && value < from) value = from
    onToChanged: if (!controlled && value > to) value = to

    spacing: 2
    implicitWidth: 132
    Layout.minimumWidth: 120

    Text {
        visible: root.label.length > 0
        text: root.label
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontXs
        font.weight: Font.Medium
        elide: Text.ElideRight
        Layout.fillWidth: true
    }

    Rectangle {
        Layout.fillWidth: true
        implicitWidth: 132
        implicitHeight: 33
        radius: Theme.rMd
        color: Theme.surfaceInput
        border.width: 1
        border.color: Theme.border

        RowLayout {
            anchors.fill: parent
            anchors.margins: 3
            spacing: 2

            OButton {
                objectName: "spinMinusBtn"
                compact: true
                variant: "ghost"
                text: "−"
                Layout.preferredWidth: 28
                Layout.minimumWidth: 28
                enabled: root.value > root.from
                onClicked: {
                    var nextVal = Math.max(root.from, root.value - root.stepSize)
                    if (!root.controlled) {
                        root.value = nextVal
                    }
                    root.valueModified(nextVal)
                }
            }

            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                text: root.value + root.suffix
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSm
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            OButton {
                objectName: "spinPlusBtn"
                compact: true
                variant: "ghost"
                text: "+"
                Layout.preferredWidth: 28
                Layout.minimumWidth: 28
                enabled: root.value < root.to
                onClicked: {
                    var nextVal = Math.min(root.to, root.value + root.stepSize)
                    if (!root.controlled) {
                        root.value = nextVal
                    }
                    root.valueModified(nextVal)
                }
            }
        }
    }
}
