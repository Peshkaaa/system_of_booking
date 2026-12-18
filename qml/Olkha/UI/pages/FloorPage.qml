import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.Effects
import Olkha.UI

Item {
    id: root
    property var appController: null
    readonly property bool isCompact: width < 960
    property bool drawerOpen: false
    property bool bookingDrawerOpen: false
    property int feedTab: 0 // 0 = Визиты дня, 1 = Ожидание
    signal openTableReviewsRequested(int tableId)

    readonly property bool liveFeedOpen: appController ? appController.floorLiveFeedOpen : false
    readonly property bool expandedMode: appController ? appController.floorExpandedMode : false
    readonly property bool useDrawerForTableCard: root.isCompact || root.expandedMode
    readonly property int resCount: appController ? appController.dayActiveReservationsCount : 0
    readonly property int waitCount: (appController && appController.waitlistModel) ? appController.waitlistModel.count : 0

    onExpandedModeChanged: {
        if (!expandedMode) {
            root.drawerOpen = false
        }
    }

    onVisibleChanged: {
        if (!visible) {
            root.drawerOpen = false
            root.bookingDrawerOpen = false
        }
    }
    property var drawerDishOptions: []
    property var drawerMatchedGuest: ({ found: false })

    function openPreorderEditor(resId) {
        floorPreorderDialog.openForReservation(resId)
    }

    function closePreorderEditor() {
        floorPreorderDialog.close()
    }

    function updateDrawerPhoneLookup() {
        if (!root.appController) return
        var raw = drawerGuestPhone.text.trim()
        if (raw.length < 7) {
            drawerMatchedGuest = ({ found: false })
            return
        }
        var prof = root.appController.lookupGuestProfileByPhone(raw)
        drawerMatchedGuest = prof || ({ found: false })
        if (prof && prof.found && drawerGuestName.text.trim().length === 0) {
            drawerGuestName.text = prof.name
        }
    }

    readonly property var filteredDrawerDishes: {
        var q = drawerDishSearch.text.trim().toLowerCase()
        var out = []
        for (var i = 0; i < drawerDishOptions.length; ++i) {
            var d = drawerDishOptions[i]
            if (q.length === 0 || (d.label && d.label.toLowerCase().indexOf(q) >= 0)) {
                out.push(d)
            }
        }
        return out
    }

    function openBookingDrawer(channelMode) {
        openBookingDrawerPrefilled(channelMode, "", "", 0)
    }

    function openBookingDrawerPrefilled(channelMode, prefillName, prefillPhone, prefillParty) {
        if (!root.appController || root.appController.selectedTableId <= 0) return
        drawerChannel = channelMode || "online"
        if (root.appController.preorderCartModel) {
            root.appController.preorderCartModel.isOnline = (drawerChannel === "online")
        }
        var maxCap = Math.max(1, root.appController.selectedTableCapacity)
        var targetParty = (prefillParty !== undefined && prefillParty > 0) ? prefillParty : Math.min(2, maxCap)
        drawerPartySpin.value = Math.min(maxCap, Math.max(1, targetParty))
        drawerGuestName.text = (prefillName !== undefined) ? String(prefillName).trim() : ""
        drawerGuestPhone.text = (prefillPhone !== undefined) ? String(prefillPhone).trim() : ""
        drawerCommentField.text = ""
        updateDrawerPhoneLookup()
        drawerDishSearch.text = ""
        drawerDishOptions = root.appController.allDishOptions()
        bookingDrawerOpen = true
    }

    function closeAndResetOverlays() {
        root.bookingDrawerOpen = false
        root.drawerOpen = false
        drawerGuestName.text = ""
        drawerGuestPhone.text = ""
        drawerCommentField.text = ""
        drawerDishSearch.text = ""
        root.drawerMatchedGuest = ({ found: false })
        floorRescheduleDialog.close()
        floorPreorderDialog.close()
        floorCommentDialog.close()
        floorReceiptDialog.close()
        tableEditorDialog.close()
        deleteTableConfirm.close()
    }

    Connections {
        target: root.appController
        function onAuthChanged() {
            if (root.appController && root.appController.isLocked) {
                root.closeAndResetOverlays()
            }
        }
        function onFiltersReset() {
            root.closeAndResetOverlays()
        }
    }

    property string drawerChannel: "online"
    onDrawerChannelChanged: {
        if (root.appController && root.appController.preorderCartModel) {
            root.appController.preorderCartModel.isOnline = (drawerChannel === "online")
        }
    }

    RescheduleDialog {
        id: floorRescheduleDialog
        appController: root.appController
    }

    PreorderEditorDialog {
        id: floorPreorderDialog
        objectName: "floorPreorderDialog"
        appController: root.appController
    }

    CommentDialog {
        id: floorCommentDialog
        property int targetResId: 0
        onAccepted: function(newText) {
            if (root.appController && targetResId > 0) {
                root.appController.updateReservationComment(targetResId, newText)
            }
        }
    }

    ReceiptDialog {
        id: floorReceiptDialog
        appController: root.appController
    }

    TableEditorDialog {
        id: tableEditorDialog
        appController: root.appController
        onDeleteRequested: function(tblId, tblCode) {
            deleteTableConfirm.openConfirm(
                "Удалить столик [" + tblCode + "]?",
                "Столик будет скрыт со схемы зала (только при отсутствии активных будущих броней). История прошлых визитов сохранится.",
                "Удалить стол",
                true,
                function() {
                    if (root.appController) root.appController.deleteTable(tblId)
                })
        }
    }

    ConfirmDialog {
        id: deleteTableConfirm
    }

    Shortcut {
        sequence: "Escape"
        enabled: root.visible
            && !(root.appController && root.appController.isLocked)
            && (root.bookingDrawerOpen || (root.useDrawerForTableCard && root.drawerOpen))
        onActivated: {
            if (root.bookingDrawerOpen) {
                root.bookingDrawerOpen = false
            } else {
                root.drawerOpen = false
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: Theme.s3

        // ====================================================================
        // 1. ЖИВАЯ ЛЕНТА СМЕНЫ ХОСТЕС (в стиле Resy OS — визиты и лист ожидания рядом с 2D-картой)
        // ====================================================================
        OCard {
            visible: root.liveFeedOpen && !root.isCompact
            Layout.preferredWidth: 248
            Layout.minimumWidth: 228
            Layout.maximumWidth: 264
            Layout.fillHeight: true
            padding: Theme.s3
            contentSpacing: Theme.s2

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                OIcon { name: "bell"; size: 15; iconColor: Theme.accent }
                Text {
                    Layout.fillWidth: true
                    text: "Лента смены"
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontMd
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }
                OButton {
                    compact: true
                    variant: "ghost"
                    iconName: "close"
                    tooltipText: "Свернуть ленту смены"
                    onClicked: if (root.appController) root.appController.floorLiveFeedOpen = false
                }
            }

            // Переключатель «Визиты / Ожидание»
            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                OChip {
                    Layout.fillWidth: true
                    checkable: false
                    selected: root.feedTab === 0
                    text: "Визиты (" + root.resCount + ")"
                    onClicked: root.feedTab = 0
                }

                OChip {
                    Layout.fillWidth: true
                    checkable: false
                    selected: root.feedTab === 1
                    text: "Ожидание (" + root.waitCount + ")"
                    onClicked: root.feedTab = 1
                }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: root.feedTab

                // Вкладка 0: Живой поток визитов дня (все активные визиты дня, независимо от фильтров Журнала)
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 6
                    model: root.appController ? root.appController.dayActiveReservations : []

                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: feedResCol.implicitHeight + 16
                        radius: Theme.rMd
                        color: (root.appController && root.appController.selectedTableId === modelData.tableId)
                            ? Theme.accentSubtle
                            : Theme.surfaceRaised
                        border.width: 1
                        border.color: modelData.isOverdue
                            ? Theme.statusSeated
                            : ((root.appController && root.appController.selectedTableId === modelData.tableId) ? Theme.accent : Theme.borderSubtle)
                        clip: true

                        ColumnLayout {
                            id: feedResCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 8
                            spacing: 4

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 5

                                Rectangle {
                                    radius: 6
                                    color: Theme.surface
                                    border.width: 1
                                    border.color: Theme.accent
                                    implicitWidth: tblTagTxt.implicitWidth + 8
                                    implicitHeight: 18

                                    Text {
                                        id: tblTagTxt
                                        anchors.centerIn: parent
                                        text: modelData.tableCode
                                        color: Theme.accent
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 10
                                        font.weight: Font.Bold
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.intervalText
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 11
                                    font.weight: Font.Bold
                                    elide: Text.ElideRight
                                }

                                OStatusPill {
                                    status: modelData.status
                                    label: modelData.statusLabel
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: modelData.guestName + " • " + modelData.partySize + " чел."
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 4

                                OButton {
                                    visible: !!modelData.canCheckIn
                                    compact: true
                                    variant: "success"
                                    iconName: "check"
                                    text: "Посадить"
                                    onClicked: if (root.appController) root.appController.checkInReservation(modelData.reservationId)
                                }

                                OButton {
                                    visible: !!modelData.canCheckOut
                                    compact: true
                                    variant: "secondary"
                                    iconName: "check"
                                    text: "Закрыть"
                                    onClicked: if (root.appController) root.appController.checkOutReservation(modelData.reservationId)
                                }

                                Item { Layout.fillWidth: true }

                                OButton {
                                    compact: true
                                    variant: "ghost"
                                    iconName: "map"
                                    text: "На карте"
                                    onClicked: {
                                        if (root.appController) {
                                            root.appController.selectedMinutes = modelData.startMinutes
                                            root.appController.selectedTableId = modelData.tableId
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: root.resCount === 0
                        text: "Нет визитов на выбранную дату"
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontXs
                    }
                }

                // Вкладка 1: Лист ожидания с посадкой в 1 клик
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 6
                    model: root.appController ? root.appController.waitlistModel : null

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: waitCol.implicitHeight + 16
                        radius: Theme.rMd
                        color: Theme.surfaceRaised
                        border.width: 1
                        border.color: Qt.alpha(Theme.statusBooked, 0.45)

                        ColumnLayout {
                            id: waitCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 8
                            spacing: 4

                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    Layout.fillWidth: true
                                    text: model.guestName
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontXs
                                    font.weight: Font.Bold
                                    elide: Text.ElideRight
                                }
                                Text {
                                    text: model.preferredTimeText + " • " + model.partySize + " чел."
                                    color: Theme.statusBooked
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 10
                                    font.weight: Font.Bold
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: model.guestPhone
                                color: Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                OButton {
                                    Layout.fillWidth: true
                                    compact: true
                                    variant: "success"
                                    iconName: "check"
                                    text: "Посадить в зал"
                                    onClicked: if (root.appController) root.appController.seatFromWaitlist(model.waitlistId, 0)
                                }
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: root.waitCount === 0
                        text: "Лист ожидания пуст"
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontXs
                    }
                }
            }
        }

        // ====================================================================
        // 2. ЦЕНТРАЛЬНЫЙ АРХИТЕКТУРНЫЙ ЧЕРТЁЖ ЗАЛА / ШАХМАТКА
        // ====================================================================
        FloorPlan {
            Layout.fillWidth: true
            Layout.fillHeight: true
            floorModel: root.appController ? root.appController.floorModel : null
            timelineModel: root.appController ? root.appController.timelineModel : null
            selectedTableId: root.appController ? root.appController.selectedTableId : 1
            selectedTableCode: root.appController ? root.appController.selectedTableCode : "W1"
            capacityFilter: root.appController ? root.appController.capacityFilter : 0
            searchQuery: root.appController ? root.appController.floorSearchQuery : ""
            viewMode: root.appController ? root.appController.floorViewMode : 0
            editMode: root.appController ? root.appController.floorEditMode : false
            heatmapMode: root.appController ? root.appController.floorHeatmapMode : false
            liveFeedOpen: root.liveFeedOpen
            expandedMode: root.expandedMode
            liveFeedBadgeCount: root.waitCount
            isManager: root.appController ? root.appController.isManager : false
            openMinutes: root.appController ? root.appController.openMinutes : 600
            closeMinutes: root.appController ? root.appController.closeMinutes : 1380
            selectedMinutes: root.appController ? root.appController.selectedMinutes : 1140
            durationMinutes: root.appController ? root.appController.durationMinutes : 120
            isToday: root.appController ? root.appController.isSelectedDateToday : false
            currentClockMinutes: root.appController ? root.appController.currentClockMinutes : 0
            isCompactLayout: root.isCompact
            showDrawerButton: root.useDrawerForTableCard

            onSearchQueryEdited: function(q) {
                if (root.appController) root.appController.floorSearchQuery = q
            }

            onReservationRescheduled: function(resId, newTblId, newStartMins, newDurMins) {
                if (root.appController) {
                    root.appController.rescheduleReservation(
                        resId,
                        newTblId,
                        root.appController.selectedDate,
                        newStartMins,
                        newDurMins)
                }
            }

            onTableClicked: function(tId) {
                if (root.appController) {
                    root.appController.selectedTableId = tId
                    if (root.expandedMode && !root.appController.floorEditMode) {
                        root.drawerOpen = true
                    }
                }
            }

            onSlotClicked: function(mins) {
                if (root.appController) root.appController.selectedMinutes = mins
            }

            onTableSlotClicked: function(tId, mins) {
                if (root.appController) {
                    root.appController.bookTableAtSlot(tId, mins)
                    if (root.useDrawerForTableCard) root.drawerOpen = true
                }
            }

            onCapacityFilterSelected: function(minCap) {
                if (root.appController) root.appController.capacityFilter = minCap
            }

            onViewModeChangedRequested: function(mode) {
                if (root.appController) root.appController.floorViewMode = mode
            }

            onEditModeToggled: function(enabled) {
                if (root.appController) root.appController.floorEditMode = enabled
            }

            onHeatmapModeToggled: function(enabled) {
                if (root.appController) root.appController.floorHeatmapMode = enabled
            }

            onLiveFeedToggled: {
                if (root.appController) root.appController.floorLiveFeedOpen = !root.appController.floorLiveFeedOpen
            }

            onExpandedModeToggled: function(enabled) {
                if (root.appController) root.appController.floorExpandedMode = enabled
            }

            onTableMoved: function(tId, px, py) {
                if (root.appController) root.appController.moveTable(tId, px, py)
            }

            onAddTableRequested: tableEditorDialog.openForCreate()
            onEditTableRequested: function(tId) { tableEditorDialog.openForEdit(tId) }
            onDrawerRequested: root.drawerOpen = !root.drawerOpen
        }

        // ====================================================================
        // 3. ПРАВАЯ КАРТОЧКА ВЫБРАННОГО СТОЛА (скрывается в узком или развёрнутом режиме)
        // ====================================================================
        TableCard {
            id: desktopTableCard
            visible: !root.useDrawerForTableCard
            Layout.preferredWidth: root.liveFeedOpen ? 312 : 344
            Layout.minimumWidth: 292
            Layout.fillHeight: true
            appController: root.appController
            tableId: root.appController ? root.appController.selectedTableId : 1
            tableCode: root.appController ? root.appController.selectedTableCode : "W1"
            tableZone: root.appController ? root.appController.selectedTableZone : ""
            tableCapacity: root.appController ? root.appController.selectedTableCapacity : 2
            depositText: root.appController ? root.appController.selectedTableDepositText : ""
            tableRating: root.appController ? root.appController.selectedTableRating : 0.0
            features: root.appController ? root.appController.selectedTableFeatures : []
            description: root.appController ? root.appController.selectedTableDescription : ""
            occupancy: root.appController ? root.appController.selectedTableOccupancy : 0
            statusText: root.appController ? root.appController.selectedTableStatusText : ""
            freeWindowText: root.appController ? root.appController.selectedTableFreeWindowText : ""
            guestBadge: root.appController ? root.appController.selectedTableGuestBadge : ""
            reviewsList: root.appController ? root.appController.selectedTableReviews : []
            activeReservation: root.appController ? root.appController.selectedTableActiveReservation : ({})

            onBookOnlineClicked: function(pName, pPhone, pParty) {
                root.openBookingDrawerPrefilled("online", pName, pPhone, pParty)
            }
            onSeatWalkInClicked: root.openBookingDrawer("walk_in")
            onReviewsRequested: function(tblId) {
                root.openTableReviewsRequested(tblId)
            }
            onRescheduleRequested: function(resId) {
                floorRescheduleDialog.openForReservation(resId)
            }
            onPreorderEditRequested: function(resId) {
                floorPreorderDialog.openForReservation(resId)
            }
            onCommentRequested: function(resId, code, gName, curText) {
                floorCommentDialog.targetResId = resId
                floorCommentDialog.openWithText("Комментарий к брони " + code, "Гость: " + gName, curText)
            }
            onReceiptRequested: function(resId, code) {
                floorReceiptDialog.openForReservation(resId, code)
            }
        }
    }

    // ========================================================================
    // ВЫЕЗЖАЮЩИЙ SLIDE-OVER DRAWER ОФОРМЛЕНИЯ БРОНИ И ПРЕДЗАКАЗА ПОВЕРХ КАРТЫ ЗАЛА
    // (Позволяет оформить бронь с выбором блюд и повода, не уходя с 2D-чертежа)
    // ========================================================================
    Rectangle {
        visible: root.bookingDrawerOpen
        anchors.fill: parent
        z: 40
        color: Theme.isDark ? "#990A0908" : "#66282018"

        MouseArea {
            anchors.fill: parent
            onClicked: root.bookingDrawerOpen = false
        }

        MultiEffect {
            source: slideBookingPanel
            anchors.fill: slideBookingPanel
            shadowEnabled: true
            shadowColor: "#CC000000"
            shadowBlur: 0.8
            shadowHorizontalOffset: -10
        }

        Rectangle {
            id: slideBookingPanel
            width: Math.min(450, parent.width - 24)
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.right: parent.right
            anchors.margins: 6
            radius: Theme.rXl
            color: Theme.isDark ? "#1E1B18" : "#FFFFFF"
            border.width: 1
            border.color: Qt.alpha(Theme.accent, 0.5)
            clip: true

            MouseArea { anchors.fill: parent }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: Theme.s4
                spacing: Theme.s2

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1

                        Text {
                            Layout.fillWidth: true
                            text: "Бронь стола #" + (root.appController ? root.appController.selectedTableId : 1)
                                  + " [" + (root.appController ? root.appController.selectedTableCode : "W1") + "]"
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontLg
                            font.weight: Font.Bold
                            elide: Text.ElideRight
                        }

                        Text {
                            Layout.fillWidth: true
                            text: (root.appController ? root.appController.selectedDate : "")
                                  + " • " + (root.appController ? root.appController.selectedTimeText : "19:00")
                                  + " (" + (root.appController ? root.appController.durationText : "2 ч.") + ")"
                            color: Theme.accent
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                    }

                    OButton {
                        compact: true
                        variant: "ghost"
                        iconName: "close"
                        onClicked: root.bookingDrawerOpen = false
                    }
                }

                // Переключатель канала (Онлайн со скидкой / Walk-in)
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    OButton {
                        Layout.fillWidth: true
                        compact: true
                        variant: root.drawerChannel === "online" ? "primary" : "secondary"
                        iconName: "calendar"
                        text: "Онлайн (−" + (root.appController ? root.appController.onlineDiscountPercent : 5) + "%)"
                        onClicked: root.drawerChannel = "online"
                    }

                    OButton {
                        Layout.fillWidth: true
                        compact: true
                        variant: root.drawerChannel === "walk_in" ? "primary" : "secondary"
                        iconName: "users"
                        text: "В зале (Walk-in)"
                        onClicked: root.drawerChannel = "walk_in"
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: 8
                    rowSpacing: 6

                    OTextField {
                        id: drawerGuestName
                        objectName: "drawerGuestName"
                        Layout.fillWidth: true
                        label: "Имя гостя"
                        placeholderText: "Например: Алексей Ковалёв"
                    }

                    OTextField {
                        id: drawerGuestPhone
                        objectName: "drawerGuestPhone"
                        Layout.fillWidth: true
                        label: "Телефон (+375)"
                        placeholderText: "+375 (29) 123-45-67"
                        onTextEdited: root.updateDrawerPhoneLookup()
                        onEditingFinished: root.updateDrawerPhoneLookup()
                    }

                    OSpinBox {
                        id: drawerPartySpin
                        Layout.fillWidth: true
                        label: "Персон"
                        value: 2
                        from: 1
                        to: root.appController ? Math.max(1, root.appController.selectedTableCapacity) : 12
                        suffix: " чел."
                    }

                    OComboBox {
                        id: drawerOccasionCombo
                        Layout.fillWidth: true
                        label: "Повод визита"
                        model: ["Свидание", "Деловая встреча", "День рождения", "Семейный ужин", "Обычный визит"]
                    }
                }

                OTextField {
                    id: drawerCommentField
                    Layout.fillWidth: true
                    placeholderText: "Пожелание гостя, аллергия, детский стульчик, свеча..."
                }

                // Компактная CRM-подсказка в Drawer-форме
                Rectangle {
                    visible: !!(root.drawerMatchedGuest && root.drawerMatchedGuest.found)
                    Layout.fillWidth: true
                    implicitHeight: drawerCrmRow.implicitHeight + 8
                    radius: Theme.rSm
                    color: (root.drawerMatchedGuest && (root.drawerMatchedGuest.isBlacklisted || root.drawerMatchedGuest.hasAllergy))
                        ? Theme.statusSeatedBg
                        : ((root.drawerMatchedGuest && root.drawerMatchedGuest.isVip) ? Theme.vipGoldBg : Theme.statusFreeBg)
                    border.width: 1
                    border.color: (root.drawerMatchedGuest && (root.drawerMatchedGuest.isBlacklisted || root.drawerMatchedGuest.hasAllergy))
                        ? Theme.statusSeated
                        : ((root.drawerMatchedGuest && root.drawerMatchedGuest.isVip) ? Theme.vipGold : Theme.statusFree)

                    RowLayout {
                        id: drawerCrmRow
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 4
                        spacing: 6

                        Text {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            text: {
                                if (!root.drawerMatchedGuest || !root.drawerMatchedGuest.found) return ""
                                var parts = []
                                if (root.drawerMatchedGuest.isBlacklisted) parts.push("⛔ Чёрный список")
                                if (root.drawerMatchedGuest.isVip) parts.push("★ VIP")
                                if (root.drawerMatchedGuest.hasAllergy) parts.push("⚠ Аллергия")
                                parts.push("Визитов: " + (root.drawerMatchedGuest.visitsCount || 0))
                                if (root.drawerMatchedGuest.notes) parts.push(root.drawerMatchedGuest.notes)
                                return parts.join(" • ")
                            }
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }
                    }
                }

                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.borderSubtle }

                // Быстрое добавление блюд в предзаказ прямо внутри Drawer-панели
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Text {
                        text: "Предзаказ блюд:"
                        color: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSm
                        font.weight: Font.Bold
                    }

                    Item { Layout.fillWidth: true }

                    OButton {
                        compact: true
                        variant: "ghost"
                        iconName: "utensils"
                        text: "В витрину меню →"
                        onClicked: {
                            root.bookingDrawerOpen = false
                            if (root.appController) root.appController.currentPage = 3
                        }
                    }
                }

                OTextField {
                    id: drawerDishSearch
                    objectName: "drawerDishSearch"
                    Layout.fillWidth: true
                    placeholderText: "Быстрый фильтр блюд меню для добавления в чек..."
                }

                // Компактный пикер блюд
                ListView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 112
                    clip: true
                    spacing: 4
                    model: root.filteredDrawerDishes

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 32
                        radius: Theme.rSm
                        color: Theme.surfaceRaised
                        border.width: 1
                        border.color: Theme.borderSubtle

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 6
                            spacing: 6

                            Text {
                                Layout.fillWidth: true
                                text: modelData.label
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }

                            OButton {
                                objectName: "drawerAddDishBtn_" + modelData.dishId
                                compact: true
                                variant: "secondary"
                                iconName: "plus"
                                onClicked: if (root.appController) root.appController.addDishByIdToCart(modelData.dishId, 1)
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: root.filteredDrawerDishes.length === 0
                        text: "Подходящих блюд не найдено"
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: 11
                    }
                }

                // Текущие позиции корзины предзаказа
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 4
                    model: root.appController ? root.appController.preorderCartModel : null

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 30
                        radius: Theme.rSm
                        color: Theme.accentSubtle
                        border.width: 1
                        border.color: Qt.alpha(Theme.accent, 0.35)

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 6
                            spacing: 6

                            Text {
                                Layout.fillWidth: true
                                text: model.dishName + " ×" + model.quantity
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }

                            Text {
                                text: model.lineTotalText
                                color: Theme.accent
                                font.family: Theme.fontFamily
                                font.pixelSize: 11
                                font.weight: Font.Bold
                            }

                            OButton {
                                compact: true
                                variant: "ghost"
                                iconName: "close"
                                onClicked: if (root.appController) root.appController.preorderCartModel.removeAt(index)
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: !root.appController || root.appController.preorderCartModel.count === 0
                        text: "Корзина предзаказа пуста (необязательно)"
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: 11
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: "Итого по предзаказу:"
                        color: Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSm
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: (root.appController && root.appController.preorderCartModel)
                              ? root.appController.preorderCartModel.finalTotalText
                              : ("0.00 " + (root.appController ? root.appController.currencyCode : "BYN"))
                        color: Theme.accent
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontMd
                        font.weight: Font.Bold
                    }
                }

                OButton {
                    objectName: "drawerSubmitBtn"
                    Layout.fillWidth: true
                    variant: "primary"
                    iconName: "check"
                    text: root.drawerChannel === "walk_in" ? "Посадить гостей за стол" : "Подтвердить бронь на стол"
                    onClicked: {
                        if (!root.appController) return
                        if (root.appController.submitReservation(
                                root.drawerChannel,
                                drawerGuestName.text,
                                drawerGuestPhone.text,
                                drawerPartySpin.value,
                                root.appController.selectedTableId,
                                drawerOccasionCombo.displayText,
                                drawerCommentField.text)) {
                            drawerGuestName.text = ""
                            drawerGuestPhone.text = ""
                            drawerCommentField.text = ""
                            root.drawerMatchedGuest = ({ found: false })
                            desktopTableCard.resetQuickForm()
                            compactTableCard.resetQuickForm()
                            root.bookingDrawerOpen = false
                        }
                    }
                }
            }
        }
    }

    // Выдвижная шторка карточки стола (на узких окнах < 960px ИЛИ в развёрнутом режиме зала)
    Rectangle {
        id: tableDrawerOverlay
        objectName: "tableCardDrawerOverlay"
        visible: root.useDrawerForTableCard && root.drawerOpen
        anchors.fill: parent
        z: 35
        color: Theme.isDark ? "#880E0D0C" : "#55282018"

        MouseArea {
            anchors.fill: parent
            onClicked: root.drawerOpen = false
        }

        MultiEffect {
            source: compactTableCardWrap
            anchors.fill: compactTableCardWrap
            shadowEnabled: true
            shadowColor: Theme.isDark ? "#CC000000" : "#44281E14"
            shadowBlur: 0.75
            shadowHorizontalOffset: -10
        }

        Item {
            id: compactTableCardWrap
            width: Math.min(368, parent.width - 32)
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            anchors.right: parent.right
            anchors.margins: Theme.s2

            MouseArea { anchors.fill: parent }

            TableCard {
                id: compactTableCard
                objectName: "drawerTableCard"
                anchors.fill: parent
                elevated: true
                showCloseButton: true
                onCloseRequested: root.drawerOpen = false

                appController: root.appController
                tableId: root.appController ? root.appController.selectedTableId : 1
                tableCode: root.appController ? root.appController.selectedTableCode : "W1"
                tableZone: root.appController ? root.appController.selectedTableZone : ""
                tableCapacity: root.appController ? root.appController.selectedTableCapacity : 2
                depositText: root.appController ? root.appController.selectedTableDepositText : ""
                tableRating: root.appController ? root.appController.selectedTableRating : 0.0
                features: root.appController ? root.appController.selectedTableFeatures : []
                description: root.appController ? root.appController.selectedTableDescription : ""
                occupancy: root.appController ? root.appController.selectedTableOccupancy : 0
                statusText: root.appController ? root.appController.selectedTableStatusText : ""
                freeWindowText: root.appController ? root.appController.selectedTableFreeWindowText : ""
                guestBadge: root.appController ? root.appController.selectedTableGuestBadge : ""
                reviewsList: root.appController ? root.appController.selectedTableReviews : []
                activeReservation: root.appController ? root.appController.selectedTableActiveReservation : ({})

                onBookOnlineClicked: function(pName, pPhone, pParty) {
                    root.drawerOpen = false
                    root.openBookingDrawerPrefilled("online", pName, pPhone, pParty)
                }
                onSeatWalkInClicked: {
                    root.drawerOpen = false
                    root.openBookingDrawer("walk_in")
                }
                onReviewsRequested: function(tblId) {
                    root.drawerOpen = false
                    root.openTableReviewsRequested(tblId)
                }
                onRescheduleRequested: function(resId) {
                    root.drawerOpen = false
                    floorRescheduleDialog.openForReservation(resId)
                }
                onPreorderEditRequested: function(resId) {
                    root.drawerOpen = false
                    floorPreorderDialog.openForReservation(resId)
                }
                onCommentRequested: function(resId, code, gName, curText) {
                    root.drawerOpen = false
                    floorCommentDialog.targetResId = resId
                    floorCommentDialog.openWithText("Комментарий к брони " + code, "Гость: " + gName, curText)
                }
                onReceiptRequested: function(resId, code) {
                    root.drawerOpen = false
                    floorReceiptDialog.openForReservation(resId, code)
                }
            }
        }
    }
}
