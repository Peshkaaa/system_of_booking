import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

Popup {
    id: root
    property var appController: null
    property int reservationId: 0
    property string bookingCode: ""
    property string guestName: ""
    property int partySize: 2
    property string targetDate: ""
    property int targetStartMinutes: 1140
    property int targetDurationMinutes: 120
    property int targetTableId: 1
    property var tableOptionsModel: []
    property var slotOptionsModel: []

    function openForReservation(resId) {
        if (!appController) return
        var d = appController.getReservationDetails(resId)
        if (!d || !d.found) return
        reservationId = d.id
        bookingCode = d.bookingCode
        guestName = d.guestName
        partySize = d.partySize
        targetDate = d.visitDate
        targetStartMinutes = d.startMinutes
        targetDurationMinutes = d.durationMinutes
        targetTableId = d.tableId
        slotOptionsModel = appController.timeSlotOptions()
        var idxSlot = slotCombo.indexOfValue(targetStartMinutes)
        if (idxSlot >= 0) {
            slotCombo.currentIndex = idxSlot
        } else if (slotOptionsModel.length > 0) {
            slotCombo.currentIndex = 0
            targetStartMinutes = slotOptionsModel[0].minutes
            var maxDur = Math.max(30, Math.min(300, appController.closeMinutes - targetStartMinutes))
            if (targetDurationMinutes > maxDur) {
                targetDurationMinutes = maxDur
            }
        } else {
            slotCombo.currentIndex = -1
        }
        refreshTableOptions()
        open()
    }

    function refreshTableOptions() {
        if (!appController) return
        tableOptionsModel = appController.tableOptionsForSlot(
            partySize, targetDate, targetStartMinutes, targetDurationMinutes, reservationId)
        for (var i = 0; i < tableOptionsModel.length; ++i) {
            if (tableOptionsModel[i].tableId === targetTableId) {
                tableCombo.currentIndex = i
                return
            }
        }
        if (tableOptionsModel.length > 0) {
            tableCombo.currentIndex = 0
            targetTableId = tableOptionsModel[0].tableId
        }
    }

    OCalendarPopup {
        id: resCalendarPopup
        appController: root.appController
        onDatePicked: function(iso) {
            root.targetDate = iso
            root.refreshTableOptions()
        }
    }

    anchors.centerIn: Overlay.overlay
    width: Math.min(480, Overlay.overlay ? Math.max(320, Overlay.overlay.width - 32) : 480)
    modal: true
    focus: true
    padding: Theme.s5
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    onClosed: resCalendarPopup.close()

    Overlay.modal: Rectangle {
        color: "#990E0D0C"
    }

    background: Rectangle {
        radius: Theme.rLg
        color: Theme.surface
        border.width: 1.5
        border.color: Theme.borderStrong
    }

    contentItem: ColumnLayout {
        spacing: Theme.s4

        Text {
            text: "Перенос бронирования " + root.bookingCode
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontXl
            font.weight: Font.Bold
        }

        Text {
            text: "Гость: " + root.guestName + " (" + root.partySize + " чел.)"
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSm
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            Text {
                text: "Новая дата визита"
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontXs
                font.weight: Font.Medium
            }

            OButton {
                Layout.fillWidth: true
                variant: "secondary"
                iconName: "calendar"
                text: root.targetDate
                onClicked: resCalendarPopup.openForDate(root.targetDate)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s3

            OComboBox {
                id: slotCombo
                Layout.fillWidth: true
                label: "Время начала (шаг 30 мин)"
                model: root.slotOptionsModel
                textRole: "label"
                valueRole: "minutes"
                onActivated: function(idx) {
                    if (currentValue === undefined) return
                    root.targetStartMinutes = currentValue
                    var maxDur = Math.max(30, Math.min(300, (root.appController ? root.appController.closeMinutes : 1380) - root.targetStartMinutes))
                    if (root.targetDurationMinutes > maxDur) {
                        root.targetDurationMinutes = maxDur
                    }
                    root.refreshTableOptions()
                }
            }

            OSpinBox {
                controlled: true
                label: "Длительность (мин)"
                value: root.targetDurationMinutes
                from: 30
                to: Math.max(30, Math.min(300, (root.appController ? root.appController.closeMinutes : 1380) - root.targetStartMinutes))
                stepSize: 30
                suffix: " мин"
                onValueModified: function(val) {
                    root.targetDurationMinutes = val
                    root.refreshTableOptions()
                }
            }
        }

        OComboBox {
            id: tableCombo
            Layout.fillWidth: true
            label: "Столик зала (с проверкой доступности)"
            model: root.tableOptionsModel
            textRole: "label"
            valueRole: "tableId"
            onActivated: function(idx) {
                if (currentValue !== undefined) {
                    root.targetTableId = currentValue
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s3

            Item { Layout.fillWidth: true }

            OButton {
                variant: "secondary"
                text: "Отмена"
                onClicked: root.close()
            }

            OButton {
                variant: "primary"
                iconName: "check"
                text: "Сохранить перенос"
                onClicked: {
                    if (!root.appController) return
                    if (root.appController.rescheduleReservation(
                            root.reservationId,
                            root.targetTableId,
                            root.targetDate,
                            root.targetStartMinutes,
                            root.targetDurationMinutes)) {
                        root.close()
                    }
                }
            }
        }
    }
}
