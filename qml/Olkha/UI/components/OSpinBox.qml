import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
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
        implicitHeight: 34
        radius: Theme.rMd
        color: Theme.surfaceInput
        border.width: 1
        border.color: Theme.border

        RowLayout {
            anchors.fill: parent
            anchors.margins: 4
            spacing: 4

            T.AbstractButton {
                id: minusBtn
                objectName: "spinMinusBtn"
                Layout.preferredWidth: 26
                Layout.preferredHeight: 26
                Layout.minimumWidth: 26
                Layout.minimumHeight: 26
                Layout.alignment: Qt.AlignVCenter
                hoverEnabled: true
                focusPolicy: Qt.ClickFocus
                enabled: root.value > root.from
                opacity: enabled ? 1.0 : 0.42
                scale: (down && enabled) ? 0.94 : 1.0

                Behavior on opacity { NumberAnimation { duration: 110 } }
                Behavior on scale { NumberAnimation { duration: 80; easing.type: Easing.OutCubic } }

                background: Rectangle {
                    radius: Theme.rSm
                    color: (minusBtn.down && minusBtn.enabled)
                        ? Theme.accentSubtle
                        : ((minusBtn.hovered && minusBtn.enabled) ? Theme.surfaceHover : Theme.surfaceRaised)
                    border.width: 1
                    border.color: (minusBtn.hovered && minusBtn.enabled) ? Theme.borderStrong : Theme.borderSubtle

                    Behavior on color { ColorAnimation { duration: 100 } }
                }

                contentItem: Item {
                    Rectangle {
                        anchors.centerIn: parent
                        width: 10
                        height: 1.6
                        radius: 0.8
                        antialiasing: true
                        color: Theme.textPrimary
                    }
                }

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

            T.AbstractButton {
                id: plusBtn
                objectName: "spinPlusBtn"
                Layout.preferredWidth: 26
                Layout.preferredHeight: 26
                Layout.minimumWidth: 26
                Layout.minimumHeight: 26
                Layout.alignment: Qt.AlignVCenter
                hoverEnabled: true
                focusPolicy: Qt.ClickFocus
                enabled: root.value < root.to
                opacity: enabled ? 1.0 : 0.42
                scale: (down && enabled) ? 0.94 : 1.0

                Behavior on opacity { NumberAnimation { duration: 110 } }
                Behavior on scale { NumberAnimation { duration: 80; easing.type: Easing.OutCubic } }

                background: Rectangle {
                    radius: Theme.rSm
                    color: (plusBtn.down && plusBtn.enabled)
                        ? Theme.accentSubtle
                        : ((plusBtn.hovered && plusBtn.enabled) ? Theme.surfaceHover : Theme.surfaceRaised)
                    border.width: 1
                    border.color: (plusBtn.hovered && plusBtn.enabled) ? Theme.borderStrong : Theme.borderSubtle

                    Behavior on color { ColorAnimation { duration: 100 } }
                }

                contentItem: Item {
                    Rectangle {
                        anchors.centerIn: parent
                        width: 10
                        height: 1.6
                        radius: 0.8
                        antialiasing: true
                        color: Theme.textPrimary
                    }
                    Rectangle {
                        anchors.centerIn: parent
                        width: 1.6
                        height: 10
                        radius: 0.8
                        antialiasing: true
                        color: Theme.textPrimary
                    }
                }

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
