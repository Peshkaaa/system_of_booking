import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

Item {
    id: root
    property var model: null

    implicitHeight: 210

    readonly property int peakOcc: (root.model && root.model.peakOccupied !== undefined) ? root.model.peakOccupied : 0

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.s1

        // Область столбцов с мягкими горизонтальными ориентирами (25% / 50% / 75%)
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Горизонтальные направляющие линии сетки
            Repeater {
                model: [0.25, 0.50, 0.75]
                delegate: Rectangle {
                    x: 0
                    width: parent.width
                    y: Math.round(18 + (parent.height - 38) * (1.0 - modelData))
                    height: 1
                    color: Theme.border
                    opacity: 0.45
                }
            }

            RowLayout {
                anchors.fill: parent
                spacing: 6

                Repeater {
                    model: root.model

                    delegate: ColumnLayout {
                        id: barCol
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 4

                        readonly property bool isPeak: root.peakOcc > 0 && model.occupiedCount === root.peakOcc
                        readonly property color barTopColor: {
                            if (isPeak) return Theme.accentHover
                            if (model.loadRatio >= 0.75) return Theme.statusSeated
                            if (model.loadRatio >= 0.40) return Theme.statusBooked
                            return Qt.lighter(Theme.statusFree, Theme.isDark ? 1.15 : 1.05)
                        }
                        readonly property color barBottomColor: {
                            if (isPeak) return Theme.accentPressed
                            if (model.loadRatio >= 0.75) return Qt.darker(Theme.statusSeated, 1.2)
                            if (model.loadRatio >= 0.40) return Qt.darker(Theme.statusBooked, 1.15)
                            return Theme.statusFree
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: barCol.width < 34
                                  ? String(model.occupiedCount)
                                  : (model.occupiedCount + "/" + model.totalTables)
                            color: barCol.isPeak ? Theme.accent : (model.occupiedCount > 0 ? Theme.textPrimary : Theme.textMuted)
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: (barCol.isPeak || model.occupiedCount > 0) ? Font.Bold : Font.Normal
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            Rectangle {
                                anchors.fill: parent
                                radius: 6
                                color: barMouse.containsMouse ? Theme.surfaceHover : Theme.surfaceInput
                                border.width: barCol.isPeak ? 1.2 : 1
                                border.color: barCol.isPeak ? Qt.alpha(Theme.accent, 0.55) : Qt.alpha(Theme.border, 0.75)

                                Behavior on color { ColorAnimation { duration: 120 } }

                                Rectangle {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.bottom: parent.bottom
                                    anchors.margins: 2
                                    height: Math.max(model.loadRatio > 0 ? 8 : 0, (parent.height - 4) * model.loadRatio)
                                    radius: 4
                                    gradient: Gradient {
                                        GradientStop { position: 0.0; color: barCol.barTopColor }
                                        GradientStop { position: 1.0; color: barCol.barBottomColor }
                                    }

                                    // Тонкий световой блик сверху столбца
                                    Rectangle {
                                        visible: parent.height >= 10
                                        anchors.top: parent.top
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.margins: 1
                                        height: 2
                                        radius: 1
                                        color: "#33FFFFFF"
                                    }

                                    Behavior on height { NumberAnimation { duration: 280; easing.type: Easing.OutCubic } }
                                }

                                MouseArea {
                                    id: barMouse
                                    anchors.fill: parent
                                    hoverEnabled: true

                                    OToolTip {
                                        parent: barMouse
                                        visible: barMouse.containsMouse
                                        delay: 150
                                        text: (model.hour >= 24 ? (model.hourText + " (+1)") : model.hourText)
                                              + " • занято " + model.occupiedCount + " из " + model.totalTables
                                              + " (" + model.loadPercent + "%)" + (barCol.isPeak ? " • Пиковый час" : "")
                                    }
                                }
                            }
                        }

                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: barCol.width < 36
                                  ? String(model.hour % 24).padStart(2, "0")
                                  : model.hourText
                            color: barCol.isPeak ? Theme.accent : Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: barCol.isPeak ? Font.Bold : Font.Normal
                        }
                    }
                }
            }
        }
    }
}
