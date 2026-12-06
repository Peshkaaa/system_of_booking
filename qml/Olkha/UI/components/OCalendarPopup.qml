import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

Popup {
    id: root
    property var appController: null
    property string selectedIsoDate: ""
    property int viewYear: 2026
    property int viewMonth: 1
    property var cellsModel: []

    signal datePicked(string isoDate)

    readonly property var monthNames: [
        "Январь", "Февраль", "Март", "Апрель", "Май", "Июнь",
        "Июль", "Август", "Сентябрь", "Октябрь", "Ноябрь", "Декабрь"
    ]

    function openForDate(isoStr) {
        selectedIsoDate = isoStr
        var parts = isoStr.split("-")
        if (parts.length === 3) {
            var y = parseInt(parts[0], 10)
            var m = parseInt(parts[1], 10)
            if (!isNaN(y) && !isNaN(m) && m >= 1 && m <= 12) {
                viewYear = y
                viewMonth = m
            }
        }
        rebuildGrid()
        open()
    }

    function stepMonth(delta) {
        var m = viewMonth + delta
        var y = viewYear
        if (m < 1) {
            m = 12
            y -= 1
        } else if (m > 12) {
            m = 1
            y += 1
        }
        viewYear = y
        viewMonth = m
        rebuildGrid()
    }

    function rebuildGrid() {
        if (!appController) return
        cellsModel = appController.calendarDaysForMonth(viewYear, viewMonth)
    }

    width: 304
    padding: Theme.s3
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    Overlay.modal: Rectangle {
        color: "#550E0D0C"
    }

    background: Rectangle {
        radius: Theme.rLg
        color: Theme.surface
        border.width: 1.5
        border.color: Theme.borderStrong
    }

    contentItem: ColumnLayout {
        spacing: Theme.s2

        // Заголовок месяца и года
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            OButton {
                compact: true
                variant: "secondary"
                iconName: "chevron-left"
                onClicked: root.stepMonth(-1)
            }

            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: root.monthNames[Math.max(0, Math.min(11, root.viewMonth - 1))] + " " + root.viewYear
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontMd
                font.weight: Font.Bold
            }

            OButton {
                compact: true
                variant: "secondary"
                iconName: "chevron-right"
                onClicked: root.stepMonth(1)
            }
        }

        // Дни недели (Пн..Вс)
        GridLayout {
            Layout.fillWidth: true
            columns: 7
            columnSpacing: 4
            rowSpacing: 4

            Repeater {
                model: ["Пн", "Вт", "Ср", "Чт", "Пт", "Сб", "Вс"]
                delegate: Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: modelData
                    color: index >= 5 ? Theme.accent : Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                }
            }
        }

        // Сетка 6×7 дней месяца
        GridLayout {
            Layout.fillWidth: true
            columns: 7
            columnSpacing: 4
            rowSpacing: 4

            Repeater {
                model: root.cellsModel
                delegate: Rectangle {
                    readonly property bool isChosen: modelData.isoDate === root.selectedIsoDate
                    Layout.fillWidth: true
                    implicitHeight: 32
                    radius: Theme.rSm
                    color: isChosen
                        ? Theme.accent
                        : (dayMouse.containsMouse ? Theme.surfaceHover : (modelData.inCurrentMonth ? Theme.surfaceRaised : "transparent"))
                    border.width: modelData.isToday && !isChosen ? 1.5 : 0
                    border.color: Theme.accent
                    opacity: modelData.inCurrentMonth ? 1.0 : 0.42

                    Text {
                        anchors.centerIn: parent
                        text: modelData.dayNumber
                        color: parent.isChosen ? Theme.accentText : Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSm
                        font.weight: (parent.isChosen || modelData.isToday) ? Font.Bold : Font.Medium
                    }

                    MouseArea {
                        id: dayMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            root.selectedIsoDate = modelData.isoDate
                            root.datePicked(modelData.isoDate)
                            root.close()
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            OButton {
                Layout.fillWidth: true
                compact: true
                variant: "ghost"
                iconName: "calendar"
                text: "Сегодня"
                onClicked: {
                    var now = new Date()
                    var y = now.getFullYear()
                    var m = String(now.getMonth() + 1).padStart(2, "0")
                    var d = String(now.getDate()).padStart(2, "0")
                    var todayIso = y + "-" + m + "-" + d
                    root.selectedIsoDate = todayIso
                    root.datePicked(todayIso)
                    root.close()
                }
            }
        }
    }
}
