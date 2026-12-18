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
    property bool hasAnyAvailableTable: true
    property var matchedGuest: ({ found: false })
    property bool dishPickerExpanded: false
    property bool _refreshingCombos: false
    property bool _skipNextDraftAutoPick: false

    function shortChefDishTitle(fullName) {
        var s = String(fullName || "").trim()
        if (s.indexOf("Тартар") === 0) return "Тартар с манго"
        if (s.indexOf("Фермерская буррата") === 0) return "Буррата с песто"
        if (s.indexOf("Стейк Рибай") === 0) return "Стейк Рибай"
        if (s.indexOf("Авторские драники") === 0) return "Драники с щёчкой"
        if (s.indexOf("Утиная грудка") === 0) return "Утиная грудка"
        if (s.indexOf("Фисташковый тирамису") === 0) return "Тирамису"
        if (s.indexOf("Крем-суп") === 0) return "Крем-суп боровики"
        return s.length > 18 ? (s.slice(0, 17) + "…") : s
    }

    readonly property var chefHitDishes: {
        var hits = []
        var maxCount = root.height < 640 ? 2 : 4
        for (var i = 0; i < currentDishOptions.length && hits.length < maxCount; ++i) {
            if (currentDishOptions[i].isChefHit) {
                hits.push(currentDishOptions[i])
            }
        }
        if (hits.length === 0) {
            for (var j = 0; j < currentDishOptions.length && hits.length < maxCount; ++j) {
                hits.push(currentDishOptions[j])
            }
        }
        return hits
    }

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

    function refreshBookingCombos(autoPickFree) {
        if (!appController || _refreshingCombos) return
        var shouldAutoPick = (autoPickFree !== false)
        _refreshingCombos = true
        try {
            currentTableOptions = appController.tableOptionsForSlot(
                appController.draftPartySize,
                appController.selectedDate,
                appController.selectedMinutes,
                appController.durationMinutes,
                0)
            var foundIdx = -1
            var firstAvailIdx = -1
            for (var i = 0; i < currentTableOptions.length; ++i) {
                if (firstAvailIdx < 0 && currentTableOptions[i].available) {
                    firstAvailIdx = i
                }
                if (currentTableOptions[i].tableId === appController.draftTableId) {
                    foundIdx = i
                }
            }
            hasAnyAvailableTable = (firstAvailIdx >= 0)

            var targetIdx = -1
            if (shouldAutoPick) {
                if (foundIdx >= 0 && currentTableOptions[foundIdx].available) {
                    targetIdx = foundIdx
                } else if (firstAvailIdx >= 0) {
                    targetIdx = firstAvailIdx
                } else if (foundIdx >= 0) {
                    targetIdx = foundIdx
                } else if (currentTableOptions.length > 0) {
                    targetIdx = 0
                }
            } else {
                if (foundIdx >= 0) {
                    targetIdx = foundIdx
                } else if (firstAvailIdx >= 0) {
                    targetIdx = firstAvailIdx
                } else if (currentTableOptions.length > 0) {
                    targetIdx = 0
                }
            }

            tableCombo.currentIndex = targetIdx
            if (shouldAutoPick && targetIdx >= 0 && targetIdx < currentTableOptions.length) {
                var chosenId = currentTableOptions[targetIdx].tableId
                if (appController.draftTableId !== chosenId && currentTableOptions[targetIdx].available) {
                    appController.draftTableId = chosenId
                }
            }
            currentDishOptions = appController.allDishOptions()
        } finally {
            _refreshingCombos = false
        }
    }

    function openPreorderEditor(resId) {
        bookingPreorderDialog.openForReservation(resId)
    }

    function openReservationInfo(resId) {
        if (!appController || resId <= 0) return
        root.selectedReservationId = resId
        reservationInfoPopup.openForReservation(resId)
    }

    function closeReservationInfo() {
        reservationInfoPopup.close()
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

    Component.onCompleted: refreshBookingCombos(true)
    onVisibleChanged: if (visible) refreshBookingCombos(true)

    Connections {
        target: root.appController
        function onDateTimeFilterChanged() { root.refreshBookingCombos(true) }
        function onSummaryChanged() {
            root.refreshBookingCombos(true)
            if (reservationInfoPopup.opened && reservationInfoPopup.targetResId > 0) {
                reservationInfoPopup.refreshDetails()
            }
        }
        function onDraftBookingChanged() {
            if (!root.appController) return
            var autoPick = !root._skipNextDraftAutoPick
            root._skipNextDraftAutoPick = false
            var occ = root.appController.draftOccasion
            if (occ && occ.length > 0 && occasionCombo.model) {
                for (var i = 0; i < occasionCombo.model.length; ++i) {
                    if (occasionCombo.model[i] === occ) {
                        occasionCombo.currentIndex = i
                        break
                    }
                }
            }
            root.refreshBookingCombos(autoPick)
        }
        function onAuthChanged() {
            if (root.appController && root.appController.isLocked) {
                guestNameField.text = ""
                guestPhoneField.text = ""
                commentField.text = ""
                root.matchedGuest = ({ found: false })
                rescheduleDialog.close()
                bookingPreorderDialog.close()
                editCommentDialog.close()
                receiptDialog.close()
                confirmActionDialog.close()
                reservationInfoPopup.close()
            }
        }
        function onFiltersReset() {
            searchBox.text = ""
            root.activeStatusFilter = "all"
            root.activeChannelFilter = "all"
            root.selectedReservationId = 0
            guestNameField.text = ""
            guestPhoneField.text = ""
            commentField.text = ""
            root.matchedGuest = ({ found: false })
            dishQuickSearch.text = ""
            root.dishPickerExpanded = false
            rescheduleDialog.close()
            bookingPreorderDialog.close()
            editCommentDialog.close()
            receiptDialog.close()
            confirmActionDialog.close()
            reservationInfoPopup.close()
        }
    }

    RescheduleDialog {
        id: rescheduleDialog
        appController: root.appController
    }

    PreorderEditorDialog {
        id: bookingPreorderDialog
        objectName: "bookingPreorderDialog"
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

    // Модальное окно подробностей брони «?» (в стиле dishInfoPopup из MenuPage.qml)
    Popup {
        id: reservationInfoPopup
        objectName: "reservationInfoPopup"
        property int targetResId: 0
        property var details: ({ found: false })

        function refreshDetails() {
            if (!root.appController || targetResId <= 0) {
                details = ({ found: false })
                return
            }
            var d = root.appController.getReservationDetails(targetResId)
            if (!d || !d.found) {
                details = ({ found: false })
                close()
                return
            }
            details = d
        }

        function openForReservation(resId) {
            targetResId = resId
            refreshDetails()
            if (details && details.found) {
                open()
            }
        }

        anchors.centerIn: Overlay.overlay
        width: Math.min(540, Overlay.overlay ? Math.max(360, Overlay.overlay.width - 32) : 540)
        height: Math.min(
            resInfoCol.implicitHeight + topPadding + bottomPadding,
            Overlay.overlay ? Math.max(340, Overlay.overlay.height - 28) : 660)
        modal: true
        focus: true
        padding: Theme.s5
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        Overlay.modal: Rectangle {
            color: Theme.isDark ? "#990A0908" : "#66241E18"
        }

        background: Rectangle {
            radius: Theme.rXl
            color: Theme.surface
            border.width: 1.5
            border.color: Qt.alpha(Theme.accent, 0.55)
        }

        contentItem: Flickable {
            clip: true
            contentWidth: width
            contentHeight: resInfoCol.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            ColumnLayout {
                id: resInfoCol
                width: parent.width
                spacing: Theme.s3

                // 1. Шапка: код брони, статус, канал, CRM-бейджи (в переносящемся Flow) и закреплённая кнопка закрытия
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Flow {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 6

                        Text {
                            text: reservationInfoPopup.details.bookingCode || ""
                            color: Theme.accent
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXl
                            font.weight: Font.Bold
                        }

                        OStatusPill {
                            status: reservationInfoPopup.details.status || "confirmed"
                            label: reservationInfoPopup.details.statusLabel || ""
                        }

                        OChip {
                            checkable: false
                            interactive: false
                            selected: false
                            text: reservationInfoPopup.details.channelLabel || ""
                        }

                        Rectangle {
                            visible: !!(reservationInfoPopup.details.guestIsVip)
                            radius: 8
                            color: Theme.vipGoldBg
                            border.width: 1
                            border.color: Qt.alpha(Theme.vipGold, 0.6)
                            implicitWidth: popVipLbl.implicitWidth + 10
                            implicitHeight: 20

                            Text {
                                id: popVipLbl
                                anchors.centerIn: parent
                                text: "★ VIP"
                                color: Theme.vipGold
                                font.family: Theme.fontFamily
                                font.pixelSize: 10
                                font.weight: Font.Bold
                            }
                        }

                        Rectangle {
                            visible: !!(reservationInfoPopup.details.guestHasAllergy)
                            radius: 8
                            color: Theme.statusSeatedBg
                            border.width: 1
                            border.color: Theme.statusSeated
                            implicitWidth: popAllergyLbl.implicitWidth + 10
                            implicitHeight: 20

                            Text {
                                id: popAllergyLbl
                                anchors.centerIn: parent
                                text: "⚠ Аллергия"
                                color: Theme.statusSeated
                                font.family: Theme.fontFamily
                                font.pixelSize: 10
                                font.weight: Font.Bold
                            }
                        }

                        Rectangle {
                            visible: !!(reservationInfoPopup.details.isOverdue)
                            radius: 8
                            color: Theme.statusSeatedBg
                            border.width: 1
                            border.color: Theme.statusSeated
                            implicitWidth: popOverdueLbl.implicitWidth + 10
                            implicitHeight: 20

                            Text {
                                id: popOverdueLbl
                                anchors.centerIn: parent
                                text: "Опаздывает"
                                color: Theme.statusSeated
                                font.family: Theme.fontFamily
                                font.pixelSize: 10
                                font.weight: Font.Bold
                            }
                        }
                    }

                    OButton {
                        objectName: "resInfoCloseBtn"
                        Layout.alignment: Qt.AlignTop
                        compact: true
                        variant: "ghost"
                        iconName: "close"
                        tooltipText: "Закрыть"
                        onClicked: reservationInfoPopup.close()
                    }
                }

                // 2. Сводка визита и контакты гостя (телефон, канал, повод, CRM, полное пожелание)
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: guestMetaCol.implicitHeight + 20
                    radius: Theme.rMd
                    color: Theme.surfaceRaised
                    border.width: 1
                    border.color: Theme.borderSubtle

                    ColumnLayout {
                        id: guestMetaCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 10
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            OIcon { name: "map"; size: 14; iconColor: Theme.accent }
                            Text {
                                Layout.fillWidth: true
                                text: "Стол #" + (reservationInfoPopup.details.tableId || 0)
                                      + " [" + (reservationInfoPopup.details.tableCode || "") + "] • "
                                      + (reservationInfoPopup.details.tableZone || "")
                                      + " • " + (reservationInfoPopup.details.partySize || 0) + " чел."
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSm
                                font.weight: Font.Bold
                                elide: Text.ElideRight
                            }

                            Text {
                                text: (reservationInfoPopup.details.visitDate || "") + " • " + (reservationInfoPopup.details.intervalText || "")
                                color: Theme.accent
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                font.weight: Font.Bold
                            }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.borderSubtle }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            OIcon { name: "user"; size: 14; iconColor: Theme.textSecondary }
                            Text {
                                Layout.fillWidth: true
                                text: (reservationInfoPopup.details.guestName || "")
                                      + "   •   " + ((reservationInfoPopup.details.guestPhone && reservationInfoPopup.details.guestPhone.length > 0)
                                                     ? reservationInfoPopup.details.guestPhone
                                                     : "телефон не указан")
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSm
                                font.weight: Font.DemiBold
                                wrapMode: Text.WordWrap
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            OIcon { name: "sparkles"; size: 13; iconColor: Theme.textMuted }
                            Text {
                                Layout.fillWidth: true
                                text: "Повод: " + (reservationInfoPopup.details.occasion || "Обычный визит")
                                      + "   •   Канал: " + (reservationInfoPopup.details.channelLabel || "")
                                color: Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                wrapMode: Text.WordWrap
                            }
                        }

                        Rectangle {
                            visible: !!(reservationInfoPopup.details.guestNotes && reservationInfoPopup.details.guestNotes.length > 0)
                            Layout.fillWidth: true
                            implicitHeight: crmNoteTxt.implicitHeight + 12
                            radius: Theme.rSm
                            color: reservationInfoPopup.details.guestHasAllergy ? Theme.statusSeatedBg : Theme.surface
                            border.width: 1
                            border.color: reservationInfoPopup.details.guestHasAllergy ? Theme.statusSeated : Theme.borderSubtle

                            Text {
                                id: crmNoteTxt
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 6
                                text: "CRM-профиль: " + (reservationInfoPopup.details.guestNotes || "")
                                color: reservationInfoPopup.details.guestHasAllergy ? Theme.statusSeated : Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                font.weight: reservationInfoPopup.details.guestHasAllergy ? Font.Bold : Font.Medium
                                wrapMode: Text.WordWrap
                            }
                        }

                        RowLayout {
                            visible: !!(reservationInfoPopup.details.comment && reservationInfoPopup.details.comment.length > 0)
                            Layout.fillWidth: true
                            spacing: 6

                            OIcon { name: "message"; size: 13; iconColor: Theme.accent; Layout.alignment: Qt.AlignTop; Layout.topMargin: 2 }
                            Text {
                                Layout.fillWidth: true
                                text: "Пожелание: " + (reservationInfoPopup.details.comment || "")
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                font.italic: true
                                wrapMode: Text.WordWrap
                            }
                        }
                    }
                }

                // 3. Список блюд предзаказа с фото ODishPhoto
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        OIcon { name: "utensils"; size: 14; iconColor: Theme.accent }
                        Text {
                            Layout.fillWidth: true
                            text: reservationInfoPopup.details.hasPreorder
                                ? ("Предзаказ блюд (" + (reservationInfoPopup.details.totalPortions || 0) + " шт.)")
                                : "Предзаказ блюд"
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSm
                            font.weight: Font.Bold
                        }

                        OButton {
                            visible: !!(reservationInfoPopup.details.canEditPreorder)
                            compact: true
                            variant: "ghost"
                            iconName: "edit"
                            text: "Изменить блюда"
                            onClicked: {
                                var rId = reservationInfoPopup.targetResId
                                reservationInfoPopup.close()
                                bookingPreorderDialog.openForReservation(rId)
                            }
                        }
                    }

                    Repeater {
                        model: reservationInfoPopup.details.items || []
                        delegate: Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: 44
                            radius: Theme.rSm
                            color: Theme.surfaceRaised
                            border.width: 1
                            border.color: modelData.isActive === false ? Theme.statusSeated : Theme.borderSubtle

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 6
                                anchors.rightMargin: 10
                                spacing: 8

                                ODishPhoto {
                                    Layout.preferredWidth: 32
                                    Layout.preferredHeight: 32
                                    Layout.alignment: Qt.AlignVCenter
                                    photoUrl: modelData.photoUrl || ""
                                    category: modelData.category || ""
                                    cornerRadius: Theme.rSm
                                    imageScale: 1.12
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    spacing: 0

                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.dishName || ""
                                        color: Theme.textPrimary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontXs
                                        font.weight: Font.DemiBold
                                        elide: Text.ElideRight
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: (modelData.unitPriceText || "") + " × " + (modelData.quantity || 1)
                                              + (modelData.isActive === false ? " • стоп-лист" : "")
                                        color: modelData.isActive === false ? Theme.statusSeated : Theme.textMuted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 10
                                        elide: Text.ElideRight
                                    }
                                }

                                Text {
                                    text: modelData.lineTotalText || ""
                                    color: Theme.accent
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSm
                                    font.weight: Font.Bold
                                }
                            }
                        }
                    }

                    Text {
                        visible: !(reservationInfoPopup.details.hasPreorder)
                        Layout.fillWidth: true
                        text: "Предзаказ блюд не оформлен (оплата по меню в зале)."
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontXs
                    }
                }

                // 4. Расчёт скидки онлайн, депозита стола и итога
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: pricingCol.implicitHeight + 16
                    radius: Theme.rMd
                    color: Theme.surfaceRaised
                    border.width: 1
                    border.color: Qt.alpha(Theme.accent, 0.45)

                    ColumnLayout {
                        id: pricingCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 8
                        spacing: 4

                        RowLayout {
                            visible: !!(reservationInfoPopup.details.hasPreorder)
                            Layout.fillWidth: true
                            Text {
                                text: "Подытог блюд:"
                                color: Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: reservationInfoPopup.details.rawSubtotalText || ""
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                font.weight: Font.DemiBold
                            }
                        }

                        RowLayout {
                            visible: !!(reservationInfoPopup.details.hasDiscount)
                            Layout.fillWidth: true
                            Text {
                                text: "Скидка онлайн (" + (reservationInfoPopup.details.discountPercent || 0) + "%):"
                                color: Theme.statusFree
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: "−" + (reservationInfoPopup.details.discountAmountText || "")
                                color: Theme.statusFree
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                font.weight: Font.Bold
                            }
                        }

                        RowLayout {
                            visible: !!(reservationInfoPopup.details.hasDeposit)
                            Layout.fillWidth: true
                            Text {
                                text: reservationInfoPopup.details.depositApplied
                                    ? "Минимальный депозит стола (применён):"
                                    : "Минимальный депозит стола:"
                                color: reservationInfoPopup.details.depositApplied ? Theme.vipGold : Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                font.weight: reservationInfoPopup.details.depositApplied ? Font.DemiBold : Font.Normal
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: reservationInfoPopup.details.depositText || ""
                                color: reservationInfoPopup.details.depositApplied ? Theme.vipGold : Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                font.weight: Font.Bold
                            }
                        }

                        Rectangle {
                            visible: !!(reservationInfoPopup.details.hasPreorder || reservationInfoPopup.details.hasDeposit)
                            Layout.fillWidth: true
                            height: 1
                            color: Theme.borderSubtle
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "Итого по визиту:"
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSm
                                font.weight: Font.Bold
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: reservationInfoPopup.details.finalTotalText || ""
                                color: Theme.accent
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontLg
                                font.weight: Font.Bold
                            }
                        }
                    }
                }

                // 5. Вторичные и операционные действия
                Flow {
                    Layout.fillWidth: true
                    spacing: 6

                    OButton {
                        visible: !!(reservationInfoPopup.details.canCheckIn)
                        compact: true
                        variant: "success"
                        iconName: "check"
                        text: "Check-in"
                        onClicked: {
                            if (root.appController) root.appController.checkInReservation(reservationInfoPopup.targetResId)
                            reservationInfoPopup.refreshDetails()
                        }
                    }

                    OButton {
                        visible: !!(reservationInfoPopup.details.canCheckOut)
                        compact: true
                        variant: "primary"
                        iconName: "check"
                        text: "Check-out"
                        onClicked: {
                            if (root.appController) root.appController.checkOutReservation(reservationInfoPopup.targetResId)
                            reservationInfoPopup.close()
                        }
                    }

                    OButton {
                        objectName: "resInfoRescheduleBtn"
                        visible: !!(reservationInfoPopup.details.canReschedule)
                        compact: true
                        variant: "secondary"
                        iconName: "clock"
                        text: "Перенос"
                        onClicked: {
                            var rId = reservationInfoPopup.targetResId
                            reservationInfoPopup.close()
                            rescheduleDialog.openForReservation(rId)
                        }
                    }

                    OButton {
                        objectName: "resInfoCommentBtn"
                        compact: true
                        variant: "secondary"
                        iconName: "edit"
                        text: "Коммент."
                        onClicked: {
                            var rId = reservationInfoPopup.targetResId
                            var code = reservationInfoPopup.details.bookingCode || ""
                            var gName = reservationInfoPopup.details.guestName || ""
                            var cmt = reservationInfoPopup.details.comment || ""
                            reservationInfoPopup.close()
                            editCommentDialog.targetResId = rId
                            editCommentDialog.openWithText("Комментарий к брони " + code, "Гость: " + gName, cmt)
                        }
                    }

                    OButton {
                        compact: true
                        variant: "secondary"
                        iconName: "receipt"
                        text: "Чек и QR"
                        onClicked: {
                            var rId = reservationInfoPopup.targetResId
                            var code = reservationInfoPopup.details.bookingCode || ""
                            reservationInfoPopup.close()
                            receiptDialog.openForReservation(rId, code)
                        }
                    }

                    OButton {
                        objectName: "resInfoNoShowBtn"
                        visible: !!(reservationInfoPopup.details.canMarkNoShow)
                        compact: true
                        variant: "secondary"
                        iconName: "ban"
                        text: "Неявка"
                        tooltipText: "Отметить неявку гостя (No-show) и освободить стол"
                        onClicked: {
                            var rId = reservationInfoPopup.targetResId
                            var rCode = reservationInfoPopup.details.bookingCode || ""
                            var gName = reservationInfoPopup.details.guestName || ""
                            reservationInfoPopup.close()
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

                    OButton {
                        objectName: "resInfoCancelBtn"
                        visible: !!(reservationInfoPopup.details.canCancel)
                        compact: true
                        variant: "danger"
                        iconName: "close"
                        text: "Отменить"
                        onClicked: {
                            var rId = reservationInfoPopup.targetResId
                            reservationInfoPopup.close()
                            if (root.appController) root.appController.cancelReservation(rId)
                        }
                    }
                }
            }
        }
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
            padding: root.height < 540 ? 10 : (root.height < 620 ? 11 : Theme.s4)
            contentSpacing: root.height < 540 ? 6 : (root.height < 620 ? 6 : Theme.s2)
            title: "Оформление визита и предзаказ"
            subtitle: "Слот: " + (root.appController ? (root.appController.selectedDate + " • " + root.appController.selectedTimeText + " (" + root.appController.durationText + ")") : "")

            Flickable {
                id: bookingFormFlick
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: width
                contentHeight: bookingFormInnerCol.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                interactive: contentHeight > height + 1

                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                ColumnLayout {
                    id: bookingFormInnerCol
                    width: bookingFormFlick.width
                    height: Math.max(implicitHeight, bookingFormFlick.height)
                    spacing: root.height < 540 ? 5 : (root.height < 620 ? 6 : Theme.s2)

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
                        id: onlineSegRect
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
                                iconColor: onlineSegRect.isOn ? Theme.accent : Theme.textSecondary
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            Text {
                                text: "Онлайн (−" + (root.appController ? root.appController.onlineDiscountPercent : 5) + "%)"
                                color: onlineSegRect.isOn ? Theme.accent : Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSm
                                font.weight: onlineSegRect.isOn ? Font.Bold : Font.Medium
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
                        id: walkSegRect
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
                                iconColor: walkSegRect.isWalk ? Theme.statusFree : Theme.textSecondary
                                anchors.verticalCenter: parent.verticalCenter
                            }
                            Text {
                                text: "В зале (Walk-in)"
                                color: walkSegRect.isWalk ? Theme.statusFree : Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSm
                                font.weight: walkSegRect.isWalk ? Font.Bold : Font.Medium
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
                color: (root.matchedGuest && (root.matchedGuest.isBlacklisted || root.matchedGuest.hasAllergy))
                    ? Theme.statusSeatedBg
                    : ((root.matchedGuest && root.matchedGuest.isVip) ? Theme.vipGoldBg : Theme.statusFreeBg)
                border.width: 1
                border.color: (root.matchedGuest && (root.matchedGuest.isBlacklisted || root.matchedGuest.hasAllergy))
                    ? Theme.statusSeated
                    : ((root.matchedGuest && root.matchedGuest.isVip) ? Theme.vipGold : Theme.statusFree)

                RowLayout {
                    id: crmRow
                    anchors.fill: parent
                    anchors.margins: 5
                    spacing: 6

                    OIcon {
                        name: (root.matchedGuest && root.matchedGuest.isBlacklisted)
                            ? "ban"
                            : ((root.matchedGuest && root.matchedGuest.hasAllergy)
                                ? "alert"
                                : ((root.matchedGuest && root.matchedGuest.isVip) ? "crown" : "user"))
                        size: 14
                        iconColor: (root.matchedGuest && (root.matchedGuest.isBlacklisted || root.matchedGuest.hasAllergy))
                            ? Theme.statusSeated
                            : ((root.matchedGuest && root.matchedGuest.isVip) ? Theme.vipGold : Theme.statusFree)
                    }

                    Text {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        text: {
                            if (!root.matchedGuest || !root.matchedGuest.found) return ""
                            if (root.matchedGuest.isBlacklisted) {
                                return "⛔ Чёрный список! " + (root.matchedGuest.notes || "Бронирование заблокировано")
                            }
                            var tags = []
                            if (root.matchedGuest.isVip) tags.push("★ VIP")
                            if (root.matchedGuest.hasAllergy) tags.push("⚠ Аллергия")
                            if (tags.length === 0) tags.push("Постоянный гость")
                            var extra = root.matchedGuest.notes ? (" • " + root.matchedGuest.notes) : ""
                            return tags.join(" • ") + " (визитов: " + root.matchedGuest.visitsCount + ")" + extra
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
                        root._skipNextDraftAutoPick = false
                        if (root.appController) root.appController.draftPartySize = val
                        root.refreshBookingCombos(true)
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
                objectName: "bookingTableCombo"
                Layout.fillWidth: true
                label: "Столик зала (автовыбор свободного стола)"
                model: root.currentTableOptions
                textRole: "label"
                valueRole: "tableId"
                onActivated: function(idx) {
                    if (root.appController && currentValue !== undefined && root.appController.draftTableId !== currentValue) {
                        root._skipNextDraftAutoPick = true
                        root.appController.draftTableId = currentValue
                    }
                }
            }

            Text {
                visible: root.currentTableOptions.length > 0 && !root.hasAnyAvailableTable
                Layout.fillWidth: true
                text: "Все подходящие столы заняты на выбранный слот — добавьте гостя «В ожидание»"
                color: Theme.statusBooked
                font.family: Theme.fontFamily
                font.pixelSize: 10
                font.weight: Font.DemiBold
                elide: Text.ElideRight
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
                Layout.minimumHeight: root.height < 540 ? 86 : 112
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
                                height: 34
                                radius: 5
                                color: quickDishMouse.containsMouse ? Theme.surfaceHover : "transparent"

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 6
                                    anchors.rightMargin: 4
                                    spacing: 7

                                    ODishPhoto {
                                        Layout.preferredWidth: 24
                                        Layout.preferredHeight: 24
                                        Layout.alignment: Qt.AlignVCenter
                                        photoUrl: modelData.photoUrl || ""
                                        category: modelData.category || ""
                                        cornerRadius: 12
                                        imageScale: 1.15
                                    }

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
                                        Layout.preferredWidth: 22
                                        Layout.preferredHeight: 22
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
                        id: cartItemsListView
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 5
                        model: root.appController ? root.appController.preorderCartModel : null

                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        delegate: Rectangle {
                            width: cartItemsListView.width
                            height: 38
                            radius: Theme.rSm
                            color: Theme.surface
                            border.width: 1
                            border.color: Theme.border

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 6
                                anchors.rightMargin: Theme.s2
                                spacing: 7

                                ODishPhoto {
                                    Layout.preferredWidth: 28
                                    Layout.preferredHeight: 28
                                    Layout.alignment: Qt.AlignVCenter
                                    photoUrl: model.photoUrl || ""
                                    category: model.category || ""
                                    cornerRadius: 14
                                    imageScale: 1.15
                                }

                                Text {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: model.dishName
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontXs
                                    font.weight: Font.Medium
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

                        // Когда корзина пуста — 2–4 компактных чипа «Хитов шефа» для добавления в 1 клик
                        ColumnLayout {
                            id: emptyCartChefCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            y: Math.max(0, Math.round((parent.height - implicitHeight) * 0.5))
                            visible: !!(root.appController && root.appController.preorderCartModel && root.appController.preorderCartModel.count === 0)
                            spacing: 6

                            Text {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                text: root.chefHitDishes.length > 0
                                    ? "Корзина пуста • Хиты шефа в 1 клик:"
                                    : "Корзина предзаказа пуста (необязательно)"
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                            }

                            GridLayout {
                                visible: root.chefHitDishes.length > 0
                                Layout.fillWidth: true
                                columns: 2
                                columnSpacing: 5
                                rowSpacing: 5

                                Repeater {
                                    model: root.chefHitDishes
                                    delegate: Rectangle {
                                        objectName: "chefHitQuickChip_" + modelData.dishId
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        implicitHeight: 28
                                        radius: 14
                                        color: hitChipMouse.containsMouse ? Theme.accentSubtle : Theme.surface
                                        border.width: 1
                                        border.color: hitChipMouse.containsMouse ? Theme.accent : Theme.border
                                        clip: true

                                        Behavior on color { ColorAnimation { duration: 110 } }
                                        Behavior on border.color { ColorAnimation { duration: 110 } }

                                        RowLayout {
                                            anchors.fill: parent
                                            anchors.leftMargin: 4
                                            anchors.rightMargin: 7
                                            spacing: 5

                                            ODishPhoto {
                                                Layout.preferredWidth: 20
                                                Layout.preferredHeight: 20
                                                Layout.alignment: Qt.AlignVCenter
                                                photoUrl: modelData.photoUrl || ""
                                                category: modelData.category || ""
                                                cornerRadius: 10
                                                imageScale: 1.15
                                                showBorder: false
                                            }

                                            Text {
                                                Layout.fillWidth: true
                                                Layout.minimumWidth: 0
                                                text: root.shortChefDishTitle(modelData.name)
                                                color: Theme.textPrimary
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 10
                                                font.weight: Font.DemiBold
                                                elide: Text.ElideRight
                                            }

                                            OIcon {
                                                name: "plus"
                                                size: 10
                                                iconColor: Theme.accent
                                            }
                                        }

                                        MouseArea {
                                            id: hitChipMouse
                                            anchors.fill: parent
                                            hoverEnabled: true
                                            cursorShape: Qt.PointingHandCursor
                                            onClicked: {
                                                if (root.appController) {
                                                    root.appController.addDishByIdToCart(modelData.dishId, 1)
                                                }
                                            }
                                        }

                                        OToolTip {
                                            visible: hitChipMouse.containsMouse
                                            delay: 350
                                            text: "Добавить «" + modelData.name + "» (" + modelData.priceText + ")"
                                        }
                                    }
                                }
                            }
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
                }
            }

            // Кнопки подтверждения брони или добавления в Лист ожидания (всегда закреплены внизу формы)
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s2

                OButton {
                    objectName: "bookingSubmitBtn"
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
            spacing: root.height < 480 ? Theme.s2 : Theme.s4

            // 1. Журнал бронирований и посадки
            OCard {
                Layout.fillWidth: true
                Layout.fillHeight: true
                padding: root.height < 480 ? 10 : Theme.s4
                contentSpacing: root.height < 480 ? 6 : Theme.s2
                title: "Журнал бронирований и посадки на " + (root.appController ? root.appController.selectedDate : "")
                subtitle: root.height < 480 ? "" : "Фильтрация по статусу, поиск по гостю или телефону и управление визитом в 1 клик"

                // Строка поиска и чипов фильтра статуса
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    OTextField {
                        id: searchBox
                        objectName: "journalSearchBox"
                        Layout.fillWidth: true
                        Layout.minimumWidth: 80
                        placeholderText: "Поиск: BK-..., QR-пропуск, имя, телефон..."
                        onTextEdited: {
                            if (root.appController) {
                                root.appController.setReservationFilters(text, root.activeStatusFilter, root.activeChannelFilter)
                            }
                        }
                        onEditingFinished: {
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
                                objectName: "journalStatusChip_" + modelData.val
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

                // Список броней (лёгкие 2-строчные карточки + окно подробностей «?»)
                ListView {
                    id: reservationsListView
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 6
                    model: root.appController ? root.appController.reservationsModel : null

                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: Rectangle {
                        id: resCardRect
                        width: ListView.view.width
                        implicitHeight: resDelegateCol.implicitHeight + 18
                        radius: Theme.rMd
                        color: root.selectedReservationId === model.reservationId
                            ? Theme.surfaceHover
                            : (cardClickArea.containsMouse ? Theme.surfaceHover : Theme.surfaceRaised)
                        border.width: root.selectedReservationId === model.reservationId ? 1.5 : 1
                        border.color: root.selectedReservationId === model.reservationId
                            ? Theme.accent
                            : (cardClickArea.containsMouse ? Theme.borderStrong : Theme.border)
                        clip: true

                        Behavior on color { ColorAnimation { duration: 110 } }
                        Behavior on border.color { ColorAnimation { duration: 110 } }

                        // Клик по самой карточке открывает окно подробностей «?»
                        MouseArea {
                            id: cardClickArea
                            objectName: "journalCardClick_" + model.reservationId
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.openReservationInfo(model.reservationId)
                        }

                        ColumnLayout {
                            id: resDelegateCol
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.leftMargin: Theme.s3
                            anchors.rightMargin: Theme.s3
                            anchors.topMargin: 9
                            anchors.bottomMargin: 9
                            spacing: 6

                            // Строка 1: код, статус, бейджи (VIP / Аллергия / Опаздывает), стол • интервал • персоны и сумма справа
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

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
                                    visible: !!(model.guestIsVip)
                                    radius: 8
                                    color: Theme.vipGoldBg
                                    border.width: 1
                                    border.color: Qt.alpha(Theme.vipGold, 0.55)
                                    implicitWidth: journalVipLbl.implicitWidth + 10
                                    implicitHeight: 20

                                    Text {
                                        id: journalVipLbl
                                        anchors.centerIn: parent
                                        text: "★ VIP"
                                        color: Theme.vipGold
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 10
                                        font.weight: Font.Bold
                                    }
                                }

                                Rectangle {
                                    id: journalAllergyPill
                                    visible: !!(model.guestHasAllergy)
                                    radius: 8
                                    color: Theme.statusSeatedBg
                                    border.width: 1
                                    border.color: Theme.statusSeated
                                    implicitWidth: journalAllergyLbl.implicitWidth + 10
                                    implicitHeight: 20

                                    Text {
                                        id: journalAllergyLbl
                                        anchors.centerIn: parent
                                        text: "⚠ Аллергия"
                                        color: Theme.statusSeated
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 10
                                        font.weight: Font.Bold
                                    }

                                    MouseArea {
                                        id: journalAllergyHover
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        acceptedButtons: Qt.NoButton
                                    }

                                    OToolTip {
                                        parent: journalAllergyPill
                                        visible: journalAllergyHover.containsMouse
                                        delay: 200
                                        borderColor: Theme.statusSeated
                                        text: (model.guestNotes && model.guestNotes.length > 0)
                                            ? model.guestNotes
                                            : (model.comment || "У гостя отмечена аллергия")
                                    }
                                }

                                Rectangle {
                                    visible: !!(model.isOverdue)
                                    radius: 8
                                    color: Theme.statusSeatedBg
                                    border.width: 1
                                    border.color: Theme.statusSeated
                                    implicitWidth: overdueLbl.implicitWidth + 10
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

                                Text {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: "Стол [" + model.tableCode + "] • " + model.intervalText + " • " + model.partySize + " чел."
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSm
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

                            // Строка 2: имя гостя + компактные маркеры (предзаказ/пожелание) и главные действия справа
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                OIcon { name: "user"; size: 13; iconColor: Theme.textMuted }

                                Text {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: model.guestName
                                    color: Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSm
                                    font.weight: Font.Medium
                                    elide: Text.ElideRight
                                }

                                // Компактный маркер наличия предзаказа
                                Rectangle {
                                    id: preorderMarker
                                    visible: model.preorderCount > 0
                                    radius: 7
                                    color: Theme.surface
                                    border.width: 1
                                    border.color: Theme.borderSubtle
                                    implicitWidth: preMarkRow.implicitWidth + 10
                                    implicitHeight: 22

                                    Row {
                                        id: preMarkRow
                                        anchors.centerIn: parent
                                        spacing: 3
                                        OIcon { name: "utensils"; size: 10; iconColor: Theme.accent; anchors.verticalCenter: parent.verticalCenter }
                                        Text {
                                            text: String(model.preorderCount)
                                            color: Theme.textSecondary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 10
                                            font.weight: Font.Bold
                                        }
                                    }

                                    MouseArea {
                                        id: preMarkHover
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        acceptedButtons: Qt.NoButton
                                    }

                                    OToolTip {
                                        parent: preorderMarker
                                        visible: preMarkHover.containsMouse
                                        delay: 250
                                        text: "Предзаказ: " + model.preorderSummary
                                    }
                                }

                                // Компактный маркер наличия пожелания
                                Rectangle {
                                    id: commentMarker
                                    visible: !!(model.comment && model.comment.length > 0)
                                    radius: 7
                                    color: Theme.surface
                                    border.width: 1
                                    border.color: Theme.borderSubtle
                                    implicitWidth: 22
                                    implicitHeight: 22

                                    OIcon {
                                        anchors.centerIn: parent
                                        name: "message"
                                        size: 11
                                        iconColor: Theme.textSecondary
                                    }

                                    MouseArea {
                                        id: cmtMarkHover
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        acceptedButtons: Qt.NoButton
                                    }

                                    OToolTip {
                                        parent: commentMarker
                                        visible: cmtMarkHover.containsMouse
                                        delay: 250
                                        text: "Пожелание: " + model.comment
                                    }
                                }

                                OButton {
                                    visible: model.canCheckIn
                                    compact: true
                                    variant: "success"
                                    iconName: "check"
                                    text: "Check-in"
                                    onClicked: root.appController.checkInReservation(model.reservationId)
                                }

                                OButton {
                                    visible: model.canCheckOut
                                    compact: true
                                    variant: "primary"
                                    iconName: "check"
                                    text: "Check-out"
                                    onClicked: root.appController.checkOutReservation(model.reservationId)
                                }

                                OButton {
                                    objectName: "journalPreorderBtn_" + model.reservationId
                                    visible: model.canEditPreorder
                                    compact: true
                                    variant: "secondary"
                                    iconName: "utensils"
                                    text: "Блюда"
                                    tooltipText: "Добавить или изменить блюда предзаказа / дозаказа"
                                    onClicked: bookingPreorderDialog.openForReservation(model.reservationId)
                                }

                                OButton {
                                    compact: true
                                    variant: "secondary"
                                    iconName: "receipt"
                                    text: "Чек"
                                    tooltipText: "Открыть пречек с QR-кодом"
                                    onClicked: receiptDialog.openForReservation(model.reservationId, model.bookingCode)
                                }

                                OButton {
                                    objectName: "journalInfoBtn_" + model.reservationId
                                    compact: true
                                    variant: "secondary"
                                    iconName: "help"
                                    tooltipText: "Подробности брони, предзаказ и доп. действия"
                                    onClicked: root.openReservationInfo(model.reservationId)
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
                Layout.preferredHeight: root.height < 480 ? 104 : (root.height < 620 ? 140 : 182)
                padding: root.height < 480 ? 10 : Theme.s4
                contentSpacing: root.height < 480 ? 5 : Theme.s2
                title: "Лист ожидания на " + (root.appController ? root.appController.selectedDate : "")
                subtitle: root.height < 480 ? "" : "Автоматический подбор лучшего свободного столика при освобождении места"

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
