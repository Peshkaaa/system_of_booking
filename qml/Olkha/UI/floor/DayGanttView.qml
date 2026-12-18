import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

Rectangle {
    id: root
    objectName: "dayGanttView"
    property var floorModel: null
    property int openMinutes: 600
    property int closeMinutes: 1380
    property int selectedMinutes: 1140
    property int durationMinutes: 120
    property int selectedTableId: 1
    property bool isToday: false
    property int currentClockMinutes: 0

    signal tableSelected(int tableId)
    signal tableSlotClicked(int tableId, int slotMinutes)
    signal reservationRescheduled(int reservationId, int newTableId, int newStartMinutes, int newDurationMinutes)

    readonly property int totalSpanMinutes: Math.max(60, closeMinutes - openMinutes)
    readonly property int leftColWidth: 134
    readonly property int rowHeight: 40
    readonly property int rowSpacing: 4
    readonly property int rowStep: rowHeight + rowSpacing
    readonly property bool showNowLine: isToday && currentClockMinutes >= openMinutes && currentClockMinutes <= closeMinutes
    readonly property real nowRatio: Math.max(0, Math.min(1, (currentClockMinutes - openMinutes) / totalSpanMinutes))

    // Состояние живого перетаскивания или изменения длительности брони (как в календаре)
    property bool dragBannerActive: false
    property string dragBannerText: ""
    property int dragTargetRowIndex: -1

    function formatMins(mins, markNextDay) {
        var dayOff = Math.floor(mins / 1440)
        var wrapped = ((mins % 1440) + 1440) % 1440
        var h = Math.floor(wrapped / 60)
        var m = wrapped % 60
        var base = String(h).padStart(2, "0") + ":" + String(m).padStart(2, "0")
        return (markNextDay && dayOff > 0) ? (base + " (+" + dayOff + ")") : base
    }

    function snap30(mins) {
        return Math.round(mins / 30.0) * 30
    }

    radius: Theme.rMd
    color: Theme.isDark ? "#191714" : "#EFE9DF"
    border.width: 1
    border.color: Theme.border
    clip: true

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.s2
        spacing: 4

        // Шапка шкалы времени по часам + подсказка интерактивного перетаскивания
        Rectangle {
            Layout.fillWidth: true
            height: 30
            radius: Theme.rSm
            color: Theme.surfaceRaised
            border.width: 1
            border.color: Theme.border

            RowLayout {
                anchors.fill: parent
                spacing: 0

                Item {
                    Layout.preferredWidth: root.leftColWidth
                    Layout.fillHeight: true

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.leftMargin: Theme.s2
                        text: "Столик / Вмест."
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: 11
                        font.weight: Font.Bold
                    }
                }

                Item {
                    id: headerTimelineArea
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true

                    // Подсветка выбранного временного окна в шапке
                    Rectangle {
                        x: ((root.selectedMinutes - root.openMinutes) / root.totalSpanMinutes) * parent.width
                        width: Math.max(8, (root.durationMinutes / root.totalSpanMinutes) * parent.width)
                        height: parent.height
                        color: Qt.alpha(Theme.accent, 0.22)
                        border.width: 1
                        border.color: Theme.accent
                    }

                    Repeater {
                        model: Math.floor(root.totalSpanMinutes / 60)
                        delegate: Item {
                            readonly property int hourMins: root.openMinutes + index * 60
                            readonly property int wrappedHour: Math.floor(hourMins / 60) % 24
                            x: ((hourMins - root.openMinutes) / root.totalSpanMinutes) * headerTimelineArea.width
                            width: (60.0 / root.totalSpanMinutes) * headerTimelineArea.width
                            height: headerTimelineArea.height

                            Rectangle {
                                width: 1
                                height: parent.height
                                color: Theme.border
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.left: parent.left
                                anchors.leftMargin: 4
                                text: root.formatMins(parent.hourMins, parent.width >= 56)
                                color: parent.hourMins >= 1440 ? Theme.accent : Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }
                        }
                    }

                    // Маркер реального текущего времени («Сейчас»)
                    Rectangle {
                        visible: root.showNowLine
                        x: Math.max(0, Math.min(parent.width - width, root.nowRatio * parent.width - width * 0.5))
                        y: 2
                        width: nowBadgeLbl.implicitWidth + 8
                        height: 15
                        radius: 4
                        color: Theme.statusSeated
                        z: 5

                        Text {
                            id: nowBadgeLbl
                            anchors.centerIn: parent
                            text: root.formatMins(root.currentClockMinutes)
                            color: "#FFFDF9"
                            font.family: Theme.fontFamily
                            font.pixelSize: 9
                            font.weight: Font.Bold
                        }
                    }
                }
            }
        }

        // Строки всех столов зала с перетаскиваемыми и растягиваемыми блоками броней
        ListView {
            id: ganttList
            objectName: "ganttListView"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: root.rowSpacing
            model: root.floorModel

            delegate: Rectangle {
                id: rowRect
                readonly property int rowIdx: index
                readonly property int rowTableId: model.tableId
                readonly property var rowReservations: model.dayReservations
                readonly property bool isDropTarget: root.dragBannerActive && root.dragTargetRowIndex === index

                width: ListView.view.width
                height: root.rowHeight
                radius: Theme.rSm
                color: isDropTarget
                    ? Qt.alpha(Theme.statusFree, 0.22)
                    : (model.isSelected ? Theme.accentSubtle : Theme.surface)
                border.width: (model.isSelected || model.isSearchMatch || isDropTarget) ? 1.5 : 1
                border.color: isDropTarget
                    ? Theme.statusFree
                    : (model.isSearchMatch ? "#F5B841" : (model.isSelected ? Theme.accent : Theme.border))
                opacity: model.matchesFilter ? 1.0 : 0.26
                z: (rowHasActiveDrag ? 30 : 1)
                property bool rowHasActiveDrag: false

                Behavior on opacity { NumberAnimation { duration: 130 } }

                RowLayout {
                    anchors.fill: parent
                    spacing: 0

                    // Левая ячейка стола
                    Item {
                        Layout.preferredWidth: root.leftColWidth
                        Layout.fillHeight: true

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Theme.s2
                            anchors.rightMargin: 6
                            spacing: 0

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 4
                                Text {
                                    text: "#" + model.tableId + " [" + model.code + "]"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSm
                                    font.weight: Font.Bold
                                }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: model.capacity + " чел."
                                    color: Theme.accent
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 10
                                    font.weight: Font.DemiBold
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: model.zoneName
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 10
                                elide: Text.ElideRight
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.tableSelected(model.tableId)
                        }
                    }

                    // Правая дорожка таймлайна стола
                    Item {
                        id: trackArea
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: !rowRect.rowHasActiveDrag

                        // Вертикальные часовые линии сетки
                        Repeater {
                            model: Math.floor(root.totalSpanMinutes / 60)
                            delegate: Rectangle {
                                x: ((index * 60) / root.totalSpanMinutes) * trackArea.width
                                width: 1
                                height: trackArea.height
                                color: Theme.border
                                opacity: 0.55
                            }
                        }

                        // Вертикальная полоса текущего выбранного интервала времени
                        Rectangle {
                            x: ((root.selectedMinutes - root.openMinutes) / root.totalSpanMinutes) * trackArea.width
                            width: Math.max(6, (root.durationMinutes / root.totalSpanMinutes) * trackArea.width)
                            height: trackArea.height
                            color: Qt.alpha(Theme.accent, 0.10)
                            border.width: 1
                            border.color: Qt.alpha(Theme.accent, 0.45)
                        }

                        // Предпросмотр свободного 30-минутного слота при наведении мышью
                        Rectangle {
                            visible: trackMouse.containsMouse && !root.dragBannerActive && trackMouse.hoveredSlotMinutes >= root.openMinutes
                            x: ((trackMouse.hoveredSlotMinutes - root.openMinutes) / root.totalSpanMinutes) * trackArea.width + 1
                            y: 5
                            width: Math.max(32, (30.0 / root.totalSpanMinutes) * trackArea.width - 2)
                            height: trackArea.height - 10
                            radius: 5
                            color: Qt.alpha(Theme.statusFree, 0.22)
                            border.width: 1
                            border.color: Qt.alpha(Theme.statusFree, 0.7)

                            Text {
                                anchors.centerIn: parent
                                text: "+" + root.formatMins(trackMouse.hoveredSlotMinutes)
                                color: Theme.statusFree
                                font.family: Theme.fontFamily
                                font.pixelSize: 9
                                font.weight: Font.Bold
                                visible: parent.width >= 34
                            }
                        }

                        // Клик по свободному месту дорожки выбирает стол и слот 30 мин
                        MouseArea {
                            id: trackMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            property int hoveredSlotMinutes: -1

                            function slotForX(mx) {
                                var ratio = Math.max(0, Math.min(0.999, mx / Math.max(1, trackArea.width)))
                                var rawMins = root.openMinutes + ratio * root.totalSpanMinutes
                                var snapped = Math.floor(rawMins / 30) * 30
                                var maxSlot = Math.max(root.openMinutes, root.closeMinutes - 30)
                                return Math.max(root.openMinutes, Math.min(maxSlot, snapped))
                            }

                            onPositionChanged: function(mouse) {
                                hoveredSlotMinutes = slotForX(mouse.x)
                            }
                            onExited: hoveredSlotMinutes = -1
                            onClicked: function(mouse) {
                                root.tableSlotClicked(rowRect.rowTableId, slotForX(mouse.x))
                            }
                        }

                        // Блоки активных броней этого стола (поддерживают перетаскивание и растягивание по краю)
                        Repeater {
                            model: rowRect.rowReservations
                            delegate: Rectangle {
                                id: resBlock
                                objectName: "ganttBlock_" + modelData.reservationId
                                readonly property bool overdue: !!(modelData.isOverdue)
                                readonly property bool editable: modelData.status === "confirmed" || modelData.status === "seated"
                                readonly property int origStart: modelData.startMinutes
                                readonly property int origDuration: modelData.durationMinutes

                                property bool isDraggingMove: false
                                property bool isResizingDur: false
                                property int previewStartMins: origStart
                                property int previewDurationMins: origDuration
                                property real visualOffsetY: 0

                                readonly property int activeStart: isDraggingMove ? previewStartMins : origStart
                                readonly property int activeDur: isResizingDur ? previewDurationMins : origDuration
                                readonly property real relStart: Math.max(0, (activeStart - root.openMinutes) / root.totalSpanMinutes)
                                readonly property real relWidth: Math.max(0.035, activeDur / root.totalSpanMinutes)
                                readonly property real maxBlockW: Math.max(24, trackArea.width - (relStart * trackArea.width + 1) - 1)
                                readonly property bool isYellowBlock: !overdue && modelData.status !== "seated" && modelData.status !== "completed"

                                x: relStart * trackArea.width + 1
                                y: 5 + (isDraggingMove ? visualOffsetY : 0)
                                width: Math.min(maxBlockW, Math.max(30, relWidth * trackArea.width - 2))
                                height: trackArea.height - 10
                                radius: 6
                                clip: true
                                z: (isDraggingMove || isResizingDur) ? 40 : 4
                                opacity: (isDraggingMove || isResizingDur) ? 0.94 : 1.0

                                color: {
                                    if (overdue) return "#A63D2F"
                                    if (modelData.status === "seated") return Theme.statusSeated
                                    if (modelData.status === "completed") return Theme.statusMuted
                                    return Theme.statusBooked
                                }
                                border.width: (isDraggingMove || isResizingDur || overdue) ? 1.6 : 1
                                border.color: (isDraggingMove || isResizingDur)
                                    ? "#FFFFFF"
                                    : (overdue ? "#FFD166" : Qt.lighter(color, 1.25))

                                // Лёгкий верхний блик на блоке брони (скруглённый внутри границы)
                                Rectangle {
                                    anchors.top: parent.top
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.margins: 1
                                    height: parent.height * 0.44
                                    radius: Math.max(0, parent.radius - 1)
                                    gradient: Gradient {
                                        GradientStop { position: 0.0; color: "#20FFFFFF" }
                                        GradientStop { position: 1.0; color: "transparent" }
                                    }
                                }

                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.leftMargin: 6
                                    anchors.rightMargin: resBlock.editable ? 12 : 4
                                    text: (resBlock.overdue ? "! " : "") + modelData.guestName + " (" + modelData.partySize + ")"
                                    color: resBlock.isYellowBlock ? "#1A1714" : "#FFFDF9"
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 10
                                    font.weight: Font.Bold
                                    elide: Text.ElideRight
                                }

                                // Перетаскивание всей брони по времени (X) и между столами (Y)
                                MouseArea {
                                    id: moveArea
                                    objectName: "ganttMoveArea_" + modelData.reservationId
                                    anchors.fill: parent
                                    anchors.rightMargin: resBlock.editable ? 9 : 0
                                    hoverEnabled: true
                                    preventStealing: resBlock.editable
                                    cursorShape: resBlock.editable
                                        ? (resBlock.isDraggingMove ? Qt.ClosedHandCursor : Qt.OpenHandCursor)
                                        : Qt.PointingHandCursor

                                    property real pressSceneX: 0
                                    property real pressSceneY: 0
                                    property int targetRowIdx: rowRect.rowIdx

                                    OToolTip {
                                        parent: moveArea
                                        visible: moveArea.containsMouse && !resBlock.isDraggingMove && !resBlock.isResizingDur
                                        delay: 250
                                        maxWidth: 340
                                        text: modelData.bookingCode + " • " + modelData.intervalText + " • " + modelData.guestName
                                              + " (" + modelData.partySize + " чел.) — " + modelData.statusLabel
                                              + (resBlock.overdue ? " • ОПАЗДЫВАЕТ" : "")
                                              + (resBlock.editable ? "\nПеретащите для переноса • потяните правый край для изменения длительности" : "")
                                    }

                                    onPressed: function(mouse) {
                                        var p = mapToItem(root, mouse.x, mouse.y)
                                        pressSceneX = p.x
                                        pressSceneY = p.y
                                        targetRowIdx = rowRect.rowIdx
                                        resBlock.previewStartMins = resBlock.origStart
                                        resBlock.visualOffsetY = 0
                                    }

                                    onPositionChanged: function(mouse) {
                                        if (!pressed || !resBlock.editable) return
                                        var p = mapToItem(root, mouse.x, mouse.y)
                                        var dx = p.x - pressSceneX
                                        var dy = p.y - pressSceneY
                                        if (!resBlock.isDraggingMove && (Math.abs(dx) > 6 || Math.abs(dy) > 8)) {
                                            resBlock.isDraggingMove = true
                                            rowRect.rowHasActiveDrag = true
                                            root.dragBannerActive = true
                                        }
                                        if (!resBlock.isDraggingMove) return

                                        var deltaMins = (dx / Math.max(1, trackArea.width)) * root.totalSpanMinutes
                                        var maxStart = Math.max(root.openMinutes, root.closeMinutes - resBlock.origDuration)
                                        resBlock.previewStartMins = Math.max(root.openMinutes, Math.min(maxStart, root.snap30(resBlock.origStart + deltaMins)))

                                        var rowDelta = Math.round(dy / root.rowStep)
                                        var maxRow = Math.max(0, ganttList.count - 1)
                                        targetRowIdx = Math.max(0, Math.min(maxRow, rowRect.rowIdx + rowDelta))
                                        resBlock.visualOffsetY = (targetRowIdx - rowRect.rowIdx) * root.rowStep
                                        root.dragTargetRowIndex = targetRowIdx

                                        var tCode = root.floorModel ? root.floorModel.tableCodeAtRow(targetRowIdx) : ""
                                        root.dragBannerText = "Перенос " + modelData.bookingCode
                                            + (tCode.length > 0 ? (" → [" + tCode + "]") : "")
                                            + " • " + root.formatMins(resBlock.previewStartMins, true)
                                            + "–" + root.formatMins(resBlock.previewStartMins + resBlock.origDuration, true)
                                    }

                                    onReleased: {
                                        if (resBlock.isDraggingMove) {
                                            var newStart = resBlock.previewStartMins
                                            var newTblId = root.floorModel ? root.floorModel.tableIdAtRow(targetRowIdx) : rowRect.rowTableId
                                            if (newTblId <= 0) newTblId = rowRect.rowTableId

                                            resBlock.isDraggingMove = false
                                            resBlock.visualOffsetY = 0
                                            rowRect.rowHasActiveDrag = false
                                            root.dragBannerActive = false
                                            root.dragTargetRowIndex = -1

                                            if (newStart !== resBlock.origStart || newTblId !== rowRect.rowTableId) {
                                                root.reservationRescheduled(modelData.reservationId, newTblId, newStart, resBlock.origDuration)
                                            }
                                        } else {
                                            root.tableSlotClicked(rowRect.rowTableId, modelData.startMinutes)
                                        }
                                    }

                                    onCanceled: {
                                        resBlock.isDraggingMove = false
                                        resBlock.visualOffsetY = 0
                                        rowRect.rowHasActiveDrag = false
                                        root.dragBannerActive = false
                                        root.dragTargetRowIndex = -1
                                    }
                                }

                                // Правая ручка изменения длительности визита (шаг 30 мин)
                                Item {
                                    visible: resBlock.editable
                                    anchors.top: parent.top
                                    anchors.bottom: parent.bottom
                                    anchors.right: parent.right
                                    width: 9

                                    Rectangle {
                                        anchors.centerIn: parent
                                        width: 3
                                        height: 12
                                        radius: 1.5
                                        color: resBlock.isYellowBlock ? "#1A1714" : "#FFFDF9"
                                        opacity: (resizeArea.containsMouse || resBlock.isResizingDur) ? 0.95 : 0.42
                                    }

                                    MouseArea {
                                        id: resizeArea
                                        objectName: "ganttResizeArea_" + modelData.reservationId
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        preventStealing: true
                                        cursorShape: Qt.SizeHorCursor
                                        property real pressSceneX: 0

                                        onPressed: function(mouse) {
                                            pressSceneX = mapToItem(root, mouse.x, mouse.y).x
                                            resBlock.previewDurationMins = resBlock.origDuration
                                            resBlock.isResizingDur = true
                                            rowRect.rowHasActiveDrag = true
                                            root.dragBannerActive = true
                                            root.dragTargetRowIndex = rowRect.rowIdx
                                            root.dragBannerText = "Длительность " + modelData.bookingCode + ": " + resBlock.origDuration + " мин"
                                        }

                                        onPositionChanged: function(mouse) {
                                            if (!pressed || !resBlock.isResizingDur) return
                                            var curX = mapToItem(root, mouse.x, mouse.y).x
                                            var dx = curX - pressSceneX
                                            var deltaMins = (dx / Math.max(1, trackArea.width)) * root.totalSpanMinutes
                                            var maxDur = Math.max(30, Math.min(300, root.closeMinutes - resBlock.origStart))
                                            resBlock.previewDurationMins = Math.max(30, Math.min(maxDur, root.snap30(resBlock.origDuration + deltaMins)))
                                            root.dragBannerText = "Длительность " + modelData.bookingCode + ": "
                                                + root.formatMins(resBlock.origStart, true) + "–" + root.formatMins(resBlock.origStart + resBlock.previewDurationMins, true)
                                                + " (" + resBlock.previewDurationMins + " мин)"
                                        }

                                        onReleased: {
                                            var newDur = resBlock.previewDurationMins
                                            resBlock.isResizingDur = false
                                            rowRect.rowHasActiveDrag = false
                                            root.dragBannerActive = false
                                            root.dragTargetRowIndex = -1
                                            if (newDur !== resBlock.origDuration) {
                                                root.reservationRescheduled(modelData.reservationId, rowRect.rowTableId, resBlock.origStart, newDur)
                                            }
                                        }

                                        onCanceled: {
                                            resBlock.isResizingDur = false
                                            rowRect.rowHasActiveDrag = false
                                            root.dragBannerActive = false
                                            root.dragTargetRowIndex = -1
                                        }
                                    }
                                }
                            }
                        }

                        // Вертикальная линия реального времени («Сейчас»)
                        Rectangle {
                            visible: root.showNowLine
                            x: root.nowRatio * trackArea.width
                            width: 2
                            height: trackArea.height
                            color: Theme.statusSeated
                            opacity: 0.9
                            z: 6
                        }
                    }
                }
            }

            OEmptyState {
                anchors.centerIn: parent
                visible: ganttList.count === 0
                iconName: "map"
                title: "В зале пока нет активных столиков"
                subtitle: "Добавьте столики в режиме редактирования зала (доступно Управляющему)"
            }
        }
    }

    // Плавающая подсказка внизу шахматки во время перетаскивания или изменения длительности
    Rectangle {
        visible: root.dragBannerActive
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.s3
        width: dragBannerLbl.implicitWidth + 24
        height: 30
        radius: 15
        color: Theme.accent
        z: 100

        Text {
            id: dragBannerLbl
            anchors.centerIn: parent
            text: root.dragBannerText
            color: Theme.accentText
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSm
            font.weight: Font.Bold
        }
    }
}
