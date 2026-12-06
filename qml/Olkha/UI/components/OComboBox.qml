import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

ColumnLayout {
    id: root
    property string label: ""
    property alias model: combo.model
    property alias textRole: combo.textRole
    property alias valueRole: combo.valueRole
    property alias currentIndex: combo.currentIndex
    property alias currentValue: combo.currentValue
    property alias displayText: combo.displayText
    signal activated(int index)

    function indexOfValue(val) {
        return combo.indexOfValue(val)
    }

    spacing: 2
    implicitWidth: 160
    Layout.minimumWidth: 90

    Text {
        Layout.fillWidth: true
        visible: root.label.length > 0
        text: root.label
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontXs
        font.weight: Font.Medium
        elide: Text.ElideRight
    }

    ComboBox {
        id: combo
        Layout.fillWidth: true
        Layout.minimumWidth: 80
        implicitWidth: 160
        implicitHeight: 33
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontMd

        contentItem: Text {
            leftPadding: Theme.s3
            rightPadding: 28
            text: combo.displayText
            font: combo.font
            color: Theme.textPrimary
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        indicator: Text {
            x: combo.width - width - Theme.s3
            y: (combo.height - height) / 2
            text: "▾"
            color: Theme.textSecondary
            font.pixelSize: 12
        }

        background: Rectangle {
            radius: Theme.rMd
            color: combo.hovered ? Theme.surfaceHover : Theme.surfaceInput
            border.width: combo.visualFocus ? 1.5 : 1
            border.color: combo.visualFocus ? Theme.accent : Theme.border
        }

        delegate: ItemDelegate {
            width: combo.width
            height: 34
            highlighted: combo.highlightedIndex === index

            contentItem: Text {
                text: (modelData === undefined || modelData === null)
                      ? ""
                      : (root.textRole.length > 0
                         ? (modelData[root.textRole] !== undefined ? String(modelData[root.textRole]) : "")
                         : String(modelData))
                color: highlighted ? Theme.accent : Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontMd
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
                leftPadding: Theme.s2
            }

            background: Rectangle {
                color: highlighted ? Theme.surfaceHover : "transparent"
                radius: Theme.rSm
            }
        }

        popup: Popup {
            y: combo.height + 4
            width: combo.width
            implicitHeight: Math.min(280, contentItem.implicitHeight + 8)
            padding: 4

            contentItem: ListView {
                clip: true
                implicitHeight: contentHeight
                model: combo.popup.visible ? combo.delegateModel : null
                currentIndex: combo.highlightedIndex
                ScrollIndicator.vertical: ScrollIndicator {}
            }

            background: Rectangle {
                color: Theme.surfaceRaised
                border.color: Theme.borderStrong
                border.width: 1
                radius: Theme.rMd
            }
        }

        onActivated: function(idx) {
            root.activated(idx)
        }
    }
}
