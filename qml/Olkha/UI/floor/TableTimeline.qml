import QtQuick
import QtQuick.Layouts
import Olkha.UI

Item {
    id: root
    property var slotModel: null
    property string tableCode: "W1"
    property int tableId: 1
    property bool showZoomControls: false
    property real zoomFactor: 1.0
    signal slotClicked(int startMinutes)
    signal zoomOutRequested()
    signal zoomResetRequested()
    signal zoomInRequested()

    implicitHeight: 66

    Rectangle {
        anchors.fill: parent
        radius: Theme.rMd
        color: Theme.surfaceRaised
        border.width: 1
        border.color: Theme.border

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: Theme.s2
            spacing: 4

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s2

                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: root.tableId > 0
                          ? ("Шкала занятости стола #" + root.tableId + " [" + root.tableCode + "] (шаг 30 мин, клик переключает время):")
                          : "Шкала занятости стола (нет активных столиков)"
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontXs
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                RowLayout {
                    spacing: 8

                    RowLayout {
                        spacing: 4
                        Rectangle { width: 8; height: 8; radius: 4; color: Theme.statusFree }
                        Text { text: "Свободно"; color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: Theme.fontXs }
                    }

                    RowLayout {
                        spacing: 4
                        Rectangle { width: 8; height: 8; radius: 4; color: Theme.statusBooked }
                        Text { text: "Бронь"; color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: Theme.fontXs }
                    }

                    RowLayout {
                        spacing: 4
                        Rectangle { width: 8; height: 8; radius: 4; color: Theme.statusSeated }
                        Text { text: "Занят"; color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: Theme.fontXs }
                    }
                }

                Rectangle {
                    visible: root.showZoomControls
                    width: 1
                    height: 16
                    color: Theme.border
                }

                // Компактный пульт масштабирования 2D-чертежа (не перекрывает схему и вход «▲ ВХОД • ХОСТЕС»)
                RowLayout {
                    visible: root.showZoomControls
                    spacing: 2

                    OButton {
                        objectName: "floorZoomOutBtn"
                        compact: true
                        implicitWidth: 24
                        implicitHeight: 22
                        Layout.minimumWidth: 24
                        variant: "ghost"
                        iconName: "zoom-out"
                        tooltipText: "Уменьшить масштаб (Ctrl + колесо)"
                        onClicked: root.zoomOutRequested()
                    }

                    Rectangle {
                        radius: 5
                        color: zoomResetMouse.containsMouse ? Theme.surfaceHover : Theme.surface
                        border.width: 1
                        border.color: root.zoomFactor !== 1.0 ? Qt.alpha(Theme.accent, 0.55) : Theme.borderSubtle
                        implicitWidth: zoomPctTxt.implicitWidth + 10
                        implicitHeight: 22

                        Text {
                            id: zoomPctTxt
                            anchors.centerIn: parent
                            text: Math.round(root.zoomFactor * 100) + "%"
                            color: root.zoomFactor !== 1.0 ? Theme.accent : Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.Bold
                        }

                        MouseArea {
                            id: zoomResetMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.zoomResetRequested()
                        }

                        OToolTip {
                            parent: zoomResetMouse
                            visible: zoomResetMouse.containsMouse
                            delay: 300
                            text: "Сбросить масштаб чертежа к 100%"
                        }
                    }

                    OButton {
                        objectName: "floorZoomInBtn"
                        compact: true
                        implicitWidth: 24
                        implicitHeight: 22
                        Layout.minimumWidth: 24
                        variant: "ghost"
                        iconName: "zoom-in"
                        tooltipText: "Увеличить масштаб (Ctrl + колесо)"
                        onClicked: root.zoomInRequested()
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 3

                Repeater {
                    model: root.slotModel

                    delegate: Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: 4
                        color: {
                            if (model.status === 2) return Theme.statusSeated
                            if (model.status === 1) return Theme.statusBooked
                            return slotMouse.containsMouse ? Qt.lighter(Theme.statusFree, 1.15) : Theme.statusFree
                        }
                        border.width: model.isActiveSlot ? 2 : 0
                        border.color: Theme.textPrimary
                        opacity: model.isActiveSlot ? 1.0 : 0.78

                        Text {
                            anchors.centerIn: parent
                            visible: model.isFullHour && parent.width >= 14
                            text: parent.width >= 27
                                ? (String(model.hourNumber).padStart(2, "0") + ":00")
                                : String(model.hourNumber).padStart(2, "0")
                            color: model.status === 2 ? "#FFFDF9" : "#141311"
                            font.family: Theme.fontFamily
                            font.pixelSize: 9
                            font.weight: Font.Bold
                        }

                        MouseArea {
                            id: slotMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.slotClicked(model.startMinutes)
                        }
                    }
                }
            }
        }
    }
}
