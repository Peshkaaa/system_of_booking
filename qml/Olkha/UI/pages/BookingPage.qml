import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

Item {
    id: root
    property var appController: null
    property int selectedReservationId: 0
    property string activeStatusFilter: "all"
    property string activeChannelFilter: "all"
    property var currentTableOptions: []
    property var currentDishOptions: []
    property var matchedGuest: ({ found: false })
    property bool dishPickerExpanded: false

    readonly property var filteredQuickDishes: {
        var q = dishQuickSearch.text.trim().toLowerCase()
        var out = []
        for (var i = 0; i < currentDishOptions.length; ++i) {
            var d = currentDishOptions[i]
            if (q.length === 0 ||
                (d.name && d.name.toLowerCase().indexOf(q) >= 0) ||
                (d.category && d.category.toLowerCase().indexOf(q) >= 0)) {
                out.push(d)
            }
        }
        return out
    }

    function refreshBookingCombos() {
        if (!appController) return
        currentTableOptions = appController.tableOptionsForSlot(
            appController.draftPartySize,
            appController.selectedDate,
            appController.selectedMinutes,
            appController.durationMinutes,
            0)
        var foundIdx = -1
        for (var i = 0; i < currentTableOptions.length; ++i) {
            if (currentTableOptions[i].tableId === appController.draftTableId) {
                foundIdx = i
                break
            }
        }
        tableCombo.currentIndex = foundIdx >= 0 ? foundIdx : (currentTableOptions.length > 0 ? 0 : -1)
        currentDishOptions = appController.allDishOptions()
    }

    function updatePhoneCrmLookup() {
        if (!appController) return
        var raw = guestPhoneField.text.trim()
        if (raw.length < 7) {
            matchedGuest = ({ found: false })
            return
        }
        var prof = appController.lookupGuestProfileByPhone(raw)
        matchedGuest = prof
        if (prof.found && guestNameField.text.trim().length === 0) {
            guestNameField.text = prof.name
        }
    }

    function prefillGuest(name, phone) {
        guestNameField.text = name || ""
        guestPhoneField.text = phone || ""
        updatePhoneCrmLookup()
    }

    Component.onCompleted: refreshBookingCombos()
    onVisibleChanged: if (visible) refreshBookingCombos()

    Connections {
        target: root.appController
        function onDateTimeFilterChanged() { root.refreshBookingCombos() }
        function onSummaryChanged() { root.refreshBookingCombos() }
        function onDraftBookingChanged() {
            if (!root.appController) return
            var occ = root.appController.draftOccasion
            if (occ && occ.length > 0 && occasionCombo.model) {
                for (var i = 0; i < occasionCombo.model.length; ++i) {
                    if (occasionCombo.model[i] === occ) {
                        occasionCombo.currentIndex = i
                        break
                    }
                }
            }
            root.refreshBookingCombos()
        }
        function onAuthChanged() {
            if (root.appController && root.appController.isLocked) {
                rescheduleDialog.close()
                editCommentDialog.close()
                receiptDialog.close()
                confirmActionDialog.close()
            }
        }
    }

    RescheduleDialog {
        id: rescheduleDialog
        appController: root.appController
    }

    CommentDialog {
        id: editCommentDialog
        property int targetResId: 0
        onAccepted: function(newText) {
            if (root.appController && targetResId > 0) {
                root.appController.updateReservationComment(targetResId, newText)
            }
        }
    }

    ReceiptDialog {
        id: receiptDialog
        appController: root.appController
    }

    ConfirmDialog {
        id: confirmActionDialog
    }

    RowLayout {
        anchors.fill: parent
        spacing: Theme.s4

        // ====================================================================
        // ЛЕВАЯ КОЛОНКА: Оформление брони / Walk-in и Корзина предзаказа
        // ====================================================================
        OCard {
            Layout.preferredWidth: root.width < 1060 ? 385 : 416
            Layout.maximumWidth: 430
            Layout.fillHeight: true
            padding: root.height < 620 ? 11 : Theme.s4
            contentSpacing: root.height < 620 ? 6 : Theme.s2
            title: "Оформление визита и предзаказ"
            subtitle: "Слот: " + (root.appController ? (root.appController.selectedDate + " • " + root.appController.selectedTimeText + " (" + root.appController.durationText + ")") : "")

            // Спокойный сегментированный переключатель канала (главный акцент остаётся на кнопке подтверждения)
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: root.height < 620 ? 34 : 38
                radius: Theme.rMd
                color: Theme.surfaceInput
                border.width: 1
                border.color: Theme.border

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 3
                    spacing: 4

                    Rectangle {
                        readonly property bool isOn: root.appController && root.appController.draftChannel === "online"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: Theme.rSm
                        color: isOn ? Theme.accentSubtle : (onlineSegMouse.containsMouse ? Theme.surfaceHover : "transparent")
                        border.width: isOn ? 1 : 0
                        border.color: Theme.accent

                        Row {
                            anchors.centerIn: parent
                            spacing: 6
                            OIcon {
                                name: "calendar"
                                size: 14
                                iconColor: parent.parent.isOn ? Theme.accent : Theme.textSecondary
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            Text {
                                text: "Онлайн (−" + (root.appController ? root.appController.onlineDiscountPercent : 5) + "%)"
                                color: parent.parent.isOn ? Theme.accent : Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSm
                                font.weight: parent.parent.isOn ? Font.Bold : Font.Medium
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }

                        MouseArea {
                            id: onlineSegMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: if (root.appController) root.appController.draftChannel = "online"
                        }
                    }

                    Rectangle {
                        readonly property bool isWalk: root.appController && root.appController.draftChannel === "walk_in"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        radius: Theme.rSm
                        color: isWalk ? Theme.statusFreeBg : (walkSegMouse.containsMouse ? Theme.surfaceHover : "transparent")
                        border.width: isWalk ? 1 : 0
                        border.color: Theme.statusFree

                        Row {
                            anchors.centerIn: parent
                            spacing: 6
                            OIcon {
                                name: "users"
                                size: 14
                                iconColor: parent.parent.isWalk ? Theme.statusFree : Theme.textSecondary
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            Text {
                                text: "В зале (Walk-in)"
                                color: parent.parent.isWalk ? Theme.statusFree : Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSm
                                font.weight: parent.parent.isWalk ? Font.Bold : Font.Medium
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }

                        MouseArea {
                            id: walkSegMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: if (root.appController) root.appController.draftChannel = "walk_in"
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s2

                OTextField {
                    id: guestNameField
                    Layout.fillWidth: true
                    label: "Имя и фамилия гостя"
                    placeholderText: "Например: Ковалёв Алексей"
                }

                OTextField {
                    id: guestPhoneField
                    Layout.preferredWidth: 174
                    label: "Телефон (код +375)"
                    placeholderText: "+375 (29) 123-45-67"
                    onTextEdited: root.updatePhoneCrmLookup()
                    onEditingFinished: root.updatePhoneCrmLookup()
                }
            }

            // Баннер мгновенного распознавания гостя по базе CRM
            Rectangle {
                visible: !!(root.matchedGuest && root.matchedGuest.found)
                Layout.fillWidth: true
                implicitHeight: crmRow.implicitHeight + 10
                radius: Theme.rSm
                color: (root.matchedGuest && root.matchedGuest.isBlacklisted)
                    ? Theme.statusSeatedBg
                    : ((root.matchedGuest && root.matchedGuest.isVip) ? Theme.accentSubtle : Theme.statusFreeBg)
                border.width: 1
                border.color: (root.matchedGuest && root.matchedGuest.isBlacklisted)
                    ? Theme.statusSeated
                    : ((root.matchedGuest && root.matchedGuest.isVip) ? Theme.accent : Theme.statusFree)

                RowLayout {
                    id: crmRow
                    anchors.fill: parent
                    anchors.margins: 5
                    spacing: 6

                    OIcon {
                        name: (root.matchedGuest && root.matchedGuest.isBlacklisted)
                            ? "ban"
                            : ((root.matchedGuest && root.matchedGuest.isVip) ? "crown" : "user")
                        size: 14
                        iconColor: (root.matchedGuest && root.matchedGuest.isBlacklisted)
                            ? Theme.statusSeated
                            : ((root.matchedGuest && root.matchedGuest.isVip) ? Theme.accent : Theme.statusFree)
                    }

                    Text {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        text: {
                            if (!root.matchedGuest || !root.matchedGuest.found) return ""
                            if (root.matchedGuest.isBlacklisted) {
                                return "ВНИМАНИЕ: Чёрный список! " + (root.matchedGuest.notes || "Бронирование заблокировано")
                            }
                            var tag = root.matchedGuest.isVip ? "VIP-гость" : "Постоянный гость"
                            var extra = root.matchedGuest.notes ? (" • " + root.matchedGuest.notes) : ""
                            return tag + " (визитов: " + root.matchedGuest.visitsCount + ")" + extra
                        }
                        color: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s3

                OSpinBox {
                    id: partySpin
                    controlled: true
                    label: "Число персон"
                    value: root.appController ? root.appController.draftPartySize : 2
                    from: 1
                    to: 20
                    suffix: " чел."
                    onValueModified: function(val) {
                        if (root.appController) root.appController.draftPartySize = val
                        root.refreshBookingCombos()
                    }
                }

                OComboBox {
                    id: occasionCombo
                    Layout.fillWidth: true
                    label: "Повод визита"
                    model: ["Свидание", "Деловая встреча", "День рождения", "Семейный ужин", "Обычный визит"]
                }
            }

            OComboBox {
                id: tableCombo
                Layout.fillWidth: true
                label: "Столик зала (с проверкой вместимости и занятости)"
                model: root.currentTableOptions
                textRole: "label"
                valueRole: "tableId"
                onActivated: function(idx) {
                    if (root.appController && currentValue !== undefined) {
                        root.appController.draftTableId = currentValue
                    }
                }
            }

            OTextField {
                id: commentField
                Layout.fillWidth: true
                label: "Особые пожелания гостя"
                placeholderText: "Детский стульчик, аллергия, комплимент от шефа, свеча..."
            }

            // Блок предзаказа по меню
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 112
                radius: Theme.rMd
                color: Theme.surfaceRaised
                border.width: 1
                border.color: Theme.border
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: root.height < 620 ? 8 : Theme.s3
                    spacing: root.height < 620 ? 4 : Theme.s2

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: "Корзина предзаказа (" + (root.appController ? root.appController.currencyCode : "BYN") + ")"
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSm
                            font.weight: Font.Bold
                        }
                        Item { Layout.fillWidth: true }
                        OButton {
                            compact: true
                            variant: "ghost"
                            text: "Очистить"
                            visible: root.appController && root.appController.preorderCartModel.count > 0
                            onClicked: root.appController.preorderCartModel.clear()
                        }
                    }

                    // Быстрый поиск блюд для предзаказа (вместо узкого обрезанного выпадающего списка)
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.s2

                        OTextField {
                            id: dishQuickSearch
                            Layout.fillWidth: true
                            placeholderText: "Поиск блюда для предзаказа..."
                        }

                        OButton {
                            compact: true
                            variant: root.dishPickerExpanded ? "secondary" : "ghost"
                            iconName: "utensils"
                            text: root.dishPickerExpanded ? "Скрыть" : "Меню"
                            tooltipText: "Показать или скрыть список блюд для быстрого добавления"
                            onClicked: root.dishPickerExpanded = !root.dishPickerExpanded
                        }
                    }

                    // Выпадающий список найденных блюд с полными названиями и ценой
                    Rectangle {
                        visible: root.dishPickerExpanded || dishQuickSearch.text.trim().length > 0
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(118, Math.max(36, quickDishList.contentHeight + 8))
                        radius: Theme.rSm
                        color: Theme.surface
                        border.width: 1
                        border.color: Theme.border
                        clip: true

                        ListView {
                            id: quickDishList
                            anchors.fill: parent
                            anchors.margins: 4
                            clip: true
                            spacing: 3
                            model: root.filteredQuickDishes

                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                            delegate: Rectangle {
                                width: quickDishList.width
                                height: 30
                                radius: 5
                                color: quickDishMouse.containsMouse ? Theme.surfaceHover : "transparent"

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 6
                                    anchors.rightMargin: 4
                                    spacing: 6

                                    Text {
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        text: modelData.name
                                        color: Theme.textPrimary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontXs
                                        font.weight: Font.Medium
                                        elide: Text.ElideRight
                                    }

                                    Text {
                                        text: modelData.priceText
                                        color: Theme.accent
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 11
                                        font.weight: Font.Bold
                                    }

                                    Rectangle {
                                        width: 22
                                        height: 22
                                        radius: 5
                                        color: Theme.accentSubtle
                                        border.width: 1
                                        border.color: Theme.accent

                                        OIcon {
                                            anchors.centerIn: parent
                                            name: "plus"
                                            size: 11
                                            iconColor: Theme.accent
                                        }
                                    }
                                }

                                MouseArea {
                                    id: quickDishMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        if (root.appController) {
                                            root.appController.addDishByIdToCart(modelData.dishId, 1)
                                        }
                                    }
                                }
                            }

                            Text {
                                anchors.centerIn: parent
                                visible: root.filteredQuickDishes.length === 0
                                text: "Блюдо не найдено"
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                            }
                        }
                    }

                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 4
                        model: root.appController ? root.appController.preorderCartModel : null

                        delegate: Rectangle {
                            width: ListView.view.width
                            height: 32
                            radius: Theme.rSm
                            color: Theme.surface
                            border.width: 1
                            border.color: Theme.border

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: Theme.s2
                                anchors.rightMargin: Theme.s2
                                spacing: 6

                                Text {
                                    Layout.fillWidth: true
                                    text: model.dishName
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontXs
                                    elide: Text.ElideRight
                                }

                                OButton {
                                    compact: true
                                    variant: "ghost"
                                    text: "−"
                                    onClicked: root.appController.preorderCartModel.changeQuantityAt(index, -1)
                                }

                                Text {
                                    text: "×" + model.quantity
                                    color: Theme.accent
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontXs
                                    font.weight: Font.Bold
                                }

                                OButton {
                                    compact: true
                                    variant: "ghost"
                                    text: "+"
                                    onClicked: root.appController.preorderCartModel.changeQuantityAt(index, 1)
                                }

                                Text {
                                    text: model.lineTotalText
                                    color: Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontXs
                                    font.weight: Font.DemiBold
                                }
                            }
                        }

                        Text {
                            anchors.centerIn: parent
                            visible: root.appController && root.appController.preorderCartModel.count === 0
                            text: "Корзина предзаказа пуста (необязательно)"
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: {
                                if (!root.appController || !root.appController.preorderCartModel) return "Оплата в зале"
                                if (!root.appController.preorderCartModel.isOnline) return "Оплата в зале"
                                if (root.appController.onlineDiscountPercent <= 0) return "Онлайн-предзаказ (без скидки)"
                                return "Скидка онлайн " + root.appController.onlineDiscountPercent + "%: −" + root.appController.preorderCartModel.discountText
                            }
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                        }
                        Item { Layout.fillWidth: true }
                        Text {
                            text: "Итого: " + (root.appController ? root.appController.preorderCartModel.finalTotalText : "0.00")
                            color: Theme.accent
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontMd
                            font.weight: Font.Bold
                        }
                    }
                }
            }

            // Кнопки подтверждения брони или добавления в Лист ожидания
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s2

                OButton {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 150
                    compact: root.height < 620
                    variant: "primary"
                    iconName: "check"
                    text: (root.appController && root.appController.draftChannel === "walk_in")
                        ? "Посадить за стол"
                        : "Подтвердить бронь"
                    onClicked: {
                        if (!root.appController) return
                        var tId = tableCombo.currentValue !== undefined ? tableCombo.currentValue : root.appController.draftTableId
                        if (root.appController.submitReservation(
                                root.appController.draftChannel,
                                guestNameField.text,
                                guestPhoneField.text,
                                partySpin.value,
                                tId,
                                occasionCombo.displayText,
                                commentField.text)) {
                            guestNameField.text = ""
                            guestPhoneField.text = ""
                            commentField.text = ""
                            root.matchedGuest = ({ found: false })
                        }
                    }
                }

                OButton {
                    compact: root.height < 620
                    variant: "secondary"
                    iconName: "clock"
                    text: "В ожидание"
                    onClicked: {
                        if (!root.appController) return
                        if (root.appController.addWaitlist(
                                guestNameField.text,
                                guestPhoneField.text,
                                partySpin.value,
                                commentField.text)) {
                            guestNameField.text = ""
                            guestPhoneField.text = ""
                            commentField.text = ""
                            root.matchedGuest = ({ found: false })
                        }
                    }
                }
            }
        }

        // ====================================================================
        // ПРАВАЯ КОЛОНКА: Журнал броней за дату и Лист ожидания за выбранный день
        // ====================================================================
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.s4

            // 1. Журнал бронирований и посадки
            OCard {
                Layout.fillWidth: true
                Layout.fillHeight: true
                title: "Журнал бронирований и посадки на " + (root.appController ? root.appController.selectedDate : "")
                subtitle: "Фильтрация по статусу, поиск по гостю или телефону и управление визитом в 1 клик"

                // Строка поиска и чипов фильтра статуса
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    OTextField {
                        id: searchBox
                        Layout.fillWidth: true
                        Layout.minimumWidth: 80
                        placeholderText: "Поиск: BK-..., имя, телефон..."
                        onTextEdited: {
                            if (root.appController) {
                                root.appController.setReservationFilters(text, root.activeStatusFilter, root.activeChannelFilter)
                            }
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.maximumWidth: implicitWidth
                        spacing: 5

                        Repeater {
                            model: [
                                { label: "Все",       val: "all" },
                                { label: "Бронь",     val: "confirmed" },
                                { label: "За столом", val: "seated" },
                                { label: "Закрыты",   val: "completed" },
                                { label: "Отменены",  val: "cancelled" }
                            ]
                            delegate: OChip {
                                checkable: false
                                text: modelData.label
                                selected: root.activeStatusFilter === modelData.val
                                onClicked: {
                                    root.activeStatusFilter = modelData.val
                                    if (root.appController) {
                                        root.appController.setReservationFilters(searchBox.text, root.activeStatusFilter, root.activeChannelFilter)
                                    }
                                }
                            }
                        }
                    }
                }

                // Список броней
                ListView {
                    id: reservationsListView
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: Theme.s2
                    model: root.appController ? root.appController.reservationsModel : null

                    delegate: Rectangle {
                        width: ListView.view.width
                        implicitHeight: resDelegateCol.implicitHeight + Theme.s4
                        radius: Theme.rMd
                        color: root.selectedReservationId === model.reservationId ? Theme.surfaceHover : Theme.surfaceRaised
                        border.width: root.selectedReservationId === model.reservationId ? 1.5 : 1
                        border.color: root.selectedReservationId === model.reservationId ? Theme.accent : Theme.border
                        clip: true

                        ColumnLayout {
                            id: resDelegateCol
                            anchors.fill: parent
                            anchors.margins: Theme.s3
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.s2

                                Text {
                                    text: model.bookingCode
                                    color: Theme.accent
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontMd
                                    font.weight: Font.Bold
                                }

                                OStatusPill {
                                    status: model.status
                                    label: model.statusLabel
                                }

                                Rectangle {
                                    visible: !!(model.isOverdue)
                                    radius: 9
                                    color: Theme.statusSeatedBg
                                    border.width: 1
                                    border.color: Theme.statusSeated
                                    implicitWidth: overdueLbl.implicitWidth + 12
                                    implicitHeight: 20

                                    Text {
                                        id: overdueLbl
                                        anchors.centerIn: parent
                                        text: "Опаздывает"
                                        color: Theme.statusSeated
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 10
                                        font.weight: Font.Bold
                                    }
                                }

                                OChip {
                                    checkable: false
                                    interactive: false
                                    selected: false
                                    text: model.channelLabel
                                }

                                Text {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: "Стол #" + model.tableId + " [" + model.tableCode + "] • " + model.intervalText + " • " + model.partySize + " чел."
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontMd
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                }

                                Text {
                                    text: model.totalAmountText
                                    color: Theme.accent
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontMd
                                    font.weight: Font.Bold
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.s2

                                OIcon { name: "user"; size: 13; iconColor: Theme.textMuted }

                                Text {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: model.guestName + " (" + model.guestPhone + ") • " + model.occasion
                                    color: Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSm
                                    elide: Text.ElideRight
                                }

                                OIcon { name: "utensils"; size: 12; iconColor: Theme.textMuted }

                                Text {
                                    text: model.preorderSummary
                                    color: Theme.textMuted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontXs
                                    elide: Text.ElideRight
                                    Layout.maximumWidth: 230
                                    Layout.minimumWidth: 0
                                    Layout.preferredWidth: Math.min(implicitWidth, 230)
                                }
                            }

                            RowLayout {
                                visible: !!(model.comment && model.comment.length > 0)
                                Layout.fillWidth: true
                                spacing: 6

                                OIcon { name: "message"; size: 12; iconColor: Theme.textMuted }

                                Text {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: "Пожелание: " + model.comment
                                    color: Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontXs
                                    font.italic: true
                                    elide: Text.ElideRight
                                }
                            }

                            // Кнопки управления визитом прямо в карточке
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Flow {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    spacing: 6

                                    OButton {
                                        compact: true
                                        variant: "success"
                                        iconName: "check"
                                        text: "Check-in"
                                        enabled: model.canCheckIn
                                        onClicked: root.appController.checkInReservation(model.reservationId)
                                    }

                                    OButton {
                                        compact: true
                                        variant: "secondary"
                                        iconName: "receipt"
                                        text: "Check-out"
                                        enabled: model.canCheckOut
                                        onClicked: root.appController.checkOutReservation(model.reservationId)
                                    }

                                    OButton {
                                        compact: true
                                        variant: "secondary"
                                        iconName: "clock"
                                        text: "Перенос"
                                        enabled: model.canReschedule
                                        onClicked: rescheduleDialog.openForReservation(model.reservationId)
                                    }

                                    OButton {
                                        compact: true
                                        variant: "secondary"
                                        iconName: "edit"
                                        text: "Коммент."
                                        onClicked: {
                                            editCommentDialog.targetResId = model.reservationId
                                            editCommentDialog.openWithText(
                                                "Комментарий к брони " + model.bookingCode,
                                                "Гость: " + model.guestName,
                                                model.comment)
                                        }
                                    }

                                    OButton {
                                        compact: true
                                        variant: "secondary"
                                        iconName: "receipt"
                                        text: "Чек"
                                        onClicked: receiptDialog.openForReservation(model.reservationId, model.bookingCode)
                                    }

                                    OButton {
                                        visible: model.canMarkNoShow
                                        compact: true
                                        variant: "secondary"
                                        iconName: "ban"
                                        text: "Неявка"
                                        tooltipText: "Отметить неявку гостя (No-show) и освободить стол"
                                        onClicked: {
                                            var rId = model.reservationId
                                            var rCode = model.bookingCode
                                            var gName = model.guestName
                                            confirmActionDialog.openConfirm(
                                                "Отметить неявку по брони " + rCode + "?",
                                                "Бронь гостя «" + gName + "» будет отменена, стол освободится, а в CRM-карточке гостя увеличится счётчик неявок (No-show).",
                                                "Подтвердить неявку",
                                                true,
                                                function() {
                                                    root.appController.markReservationNoShow(rId)
                                                })
                                        }
                                    }
                                }

                                OButton {
                                    Layout.alignment: Qt.AlignTop
                                    compact: true
                                    variant: "danger"
                                    iconName: "close"
                                    text: "Отменить"
                                    enabled: model.canCancel
                                    onClicked: root.appController.cancelReservation(model.reservationId)
                                }
                            }
                        }
                    }

                    OEmptyState {
                        anchors.fill: parent
                        visible: root.appController && root.appController.reservationsModel.count === 0
                        iconName: "calendar"
                        title: "Записей не найдено"
                        subtitle: "На выбранную дату или по заданному фильтру бронирований нет"
                    }
                }
            }

            // 2. Лист ожидания (Waitlist) на выбранную дату
            OCard {
                Layout.fillWidth: true
                Layout.preferredHeight: root.height < 620 ? 140 : 182
                title: "Лист ожидания на " + (root.appController ? root.appController.selectedDate : "")
                subtitle: "Автоматический подбор лучшего свободного столика при освобождении места"

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 6
                    model: root.appController ? root.appController.waitlistModel : null

                    delegate: Rectangle {
                        width: ListView.view.width
                        height: 44
                        radius: Theme.rMd
                        color: Theme.surfaceRaised
                        border.width: 1
                        border.color: Theme.border

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Theme.s3
                            anchors.rightMargin: Theme.s3
                            spacing: Theme.s2

                            Text {
                                Layout.fillWidth: true
                                text: "#" + model.waitlistId + " • " + model.guestName + " (" + model.guestPhone + ")"
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSm
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }

                            OChip {
                                checkable: false
                                interactive: false
                                selected: true
                                iconName: "clock"
                                text: model.preferredTimeText + " • " + model.partySize + " чел."
                            }

                            OButton {
                                compact: true
                                variant: "success"
                                iconName: "check"
                                text: "Посадить"
                                onClicked: root.appController.seatFromWaitlist(model.waitlistId, 0)
                            }

                            OButton {
                                compact: true
                                variant: "danger"
                                iconName: "trash"
                                text: "Удалить"
                                onClicked: {
                                    var wId = model.waitlistId
                                    var gName = model.guestName
                                    confirmActionDialog.openConfirm(
                                        "Удалить из листа ожидания?",
                                        "Гость «" + gName + "» будет удалён из очереди ожидания.",
                                        "Удалить",
                                        true,
                                        function() {
                                            root.appController.removeFromWaitlist(wId)
                                        })
                                }
                            }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: root.appController && root.appController.waitlistModel.count === 0
                        text: "Лист ожидания на выбранную дату пуст — все гости размещены"
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSm
                    }
                }
            }
        }
    }
}
