import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

OCard {
    id: root
    property var appController: null
    property int tableId: 1
    property string tableCode: "W1"
    property string tableZone: ""
    property int tableCapacity: 2
    property string depositText: ""
    property double tableRating: 0.0
    property var features: []
    property string description: ""
    property int occupancy: 0
    property string statusText: ""
    property string freeWindowText: ""
    property string guestBadge: ""
    property var reviewsList: []
    property var activeReservation: ({})

    signal bookOnlineClicked(string prefillName, string prefillPhone, int prefillParty)
    signal seatWalkInClicked()
    signal reviewsRequested(int tableId)
    signal rescheduleRequested(int reservationId)
    signal preorderEditRequested(int reservationId)
    signal commentRequested(int reservationId, string bookingCode, string guestName, string currentComment)
    signal receiptRequested(int reservationId, string bookingCode)

    property var quickMatchedGuest: ({ found: false })
    readonly property bool hasActiveVisit: !!(activeReservation && activeReservation.hasActive)

    function resetQuickForm() {
        quickNameField.text = ""
        quickNameField.errorText = ""
        quickPhoneField.text = ""
        quickMatchedGuest = ({ found: false })
    }

    onHasActiveVisitChanged: {
        if (hasActiveVisit) {
            resetQuickForm()
        }
    }

    Connections {
        target: root.appController
        function onAuthChanged() {
            if (root.appController && root.appController.isLocked) {
                root.resetQuickForm()
            }
        }
        function onFiltersReset() {
            root.resetQuickForm()
        }
    }

    function updateQuickPhoneLookup() {
        if (!root.appController) return
        var raw = quickPhoneField.text.trim()
        if (raw.length < 7) {
            quickMatchedGuest = ({ found: false })
            return
        }
        var prof = root.appController.lookupGuestProfileByPhone(raw)
        quickMatchedGuest = prof || ({ found: false })
        if (prof && prof.found && quickNameField.text.trim().length === 0) {
            quickNameField.text = prof.name
            quickNameField.errorText = ""
        }
    }

    onTableIdChanged: {
        if (quickPartySpin.value > tableCapacity) {
            quickPartySpin.value = Math.max(1, tableCapacity)
        }
        quickNameField.errorText = ""
        if (quickPhoneField.text.trim().length < 7) {
            quickMatchedGuest = ({ found: false })
        }
    }

    title: tableId > 0 ? ("Столик #" + tableId + " [" + tableCode + "]") : "Столик не выбран"
    subtitle: tableId > 0 ? (tableZone + " • вместимость до " + tableCapacity + " персон") : "Нет активных столиков в зале"

    // ========================================================================
    // 1. Индикатор текущего статуса и рейтинга стола
    // ========================================================================
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: statusCol.implicitHeight + Theme.s3
        radius: Theme.rMd
        color: {
            if (root.occupancy === 2) return Theme.statusSeatedBg
            if (root.occupancy === 1) return Theme.statusBookedBg
            return Theme.statusFreeBg
        }
        border.width: 1
        border.color: {
            if (root.occupancy === 2) return Theme.statusSeated
            if (root.occupancy === 1) return Theme.statusBooked
            return Theme.statusFree
        }

        ColumnLayout {
            id: statusCol
            anchors.fill: parent
            anchors.margins: Theme.s2
            spacing: 2

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Rectangle {
                    width: 8
                    height: 8
                    radius: 4
                    color: {
                        if (root.occupancy === 2) return Theme.statusSeated
                        if (root.occupancy === 1) return Theme.statusBooked
                        return Theme.statusFree
                    }
                }

                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: root.statusText
                    color: {
                        if (root.occupancy === 2) return Theme.statusSeated
                        if (root.occupancy === 1) return Theme.statusBooked
                        return Theme.statusFree
                    }
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontMd
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }

                Rectangle {
                    id: tableRatingBtn
                    objectName: "tableRatingReviewsBtn"
                    visible: root.tableRating > 0
                    radius: 8
                    color: ratingMouse.containsMouse ? Theme.accentSubtle : "transparent"
                    border.width: ratingMouse.containsMouse ? 1 : 0
                    border.color: Qt.alpha(Theme.accent, 0.55)
                    implicitWidth: ratingRow.implicitWidth + 10
                    implicitHeight: 22

                    Row {
                        id: ratingRow
                        anchors.centerIn: parent
                        spacing: 3
                        OIcon {
                            name: "star"
                            size: 12
                            iconColor: Theme.accent
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Text {
                            text: root.tableRating.toFixed(2)
                            color: Theme.accent
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSm
                            font.weight: Font.Bold
                        }
                    }

                    MouseArea {
                        id: ratingMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (root.tableId > 0) root.reviewsRequested(root.tableId)
                        }
                    }

                    OToolTip {
                        parent: tableRatingBtn
                        visible: ratingMouse.containsMouse
                        delay: 250
                        text: "Открыть отзывы об этом столике"
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                text: root.freeWindowText
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontXs
                elide: Text.ElideRight
            }
        }
    }

    // ========================================================================
    // 2А. КОНТЕКСТ ЗАНЯТОГО / ЗАБРОНИРОВАННОГО СТОЛА: Управление визитом здесь
    // ========================================================================
    Rectangle {
        visible: root.hasActiveVisit
        Layout.fillWidth: true
        implicitHeight: activeCol.implicitHeight + Theme.s4
        radius: Theme.rMd
        color: Theme.surfaceRaised
        border.width: 1
        border.color: Theme.accent
        clip: true

        ColumnLayout {
            id: activeCol
            anchors.fill: parent
            anchors.margins: Theme.s3
            spacing: 6

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Text {
                    text: root.activeReservation.bookingCode || ""
                    color: Theme.accent
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontMd
                    font.weight: Font.Bold
                }

                OStatusPill {
                    status: root.activeReservation.status || "confirmed"
                    label: root.activeReservation.statusLabel || ""
                }

                Item { Layout.fillWidth: true }

                Text {
                    text: root.activeReservation.totalAmountText || ""
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSm
                    font.weight: Font.Bold
                }
            }

            Text {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                text: (root.activeReservation.guestName || "") + " (" + (root.activeReservation.guestPhone || "-") + ")"
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSm
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            // CRM-бейджи гостя (VIP / Аллергия) прямо на карточке активной брони
            Flow {
                visible: !!(root.activeReservation.guestIsVip || root.activeReservation.guestHasAllergy)
                Layout.fillWidth: true
                spacing: 5

                Rectangle {
                    objectName: "tableCardVipBadge"
                    visible: !!root.activeReservation.guestIsVip
                    radius: 8
                    color: Theme.vipGoldBg
                    border.width: 1
                    border.color: Qt.alpha(Theme.vipGold, 0.6)
                    implicitWidth: activeVipTxt.implicitWidth + 12
                    implicitHeight: 20

                    Text {
                        id: activeVipTxt
                        anchors.centerIn: parent
                        text: "★ VIP"
                        color: Theme.vipGold
                        font.family: Theme.fontFamily
                        font.pixelSize: 10
                        font.weight: Font.Bold
                    }
                }

                Rectangle {
                    id: activeAllergyPill
                    objectName: "tableCardAllergyBadge"
                    visible: !!root.activeReservation.guestHasAllergy
                    radius: 8
                    color: Theme.statusSeatedBg
                    border.width: 1
                    border.color: Theme.statusSeated
                    implicitWidth: activeAllergyTxt.implicitWidth + 12
                    implicitHeight: 20

                    Text {
                        id: activeAllergyTxt
                        anchors.centerIn: parent
                        text: "⚠ Аллергия"
                        color: Theme.statusSeated
                        font.family: Theme.fontFamily
                        font.pixelSize: 10
                        font.weight: Font.Bold
                    }

                    MouseArea {
                        id: activeAllergyHover
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.NoButton
                    }

                    OToolTip {
                        parent: activeAllergyPill
                        visible: activeAllergyHover.containsMouse
                        delay: 200
                        borderColor: Theme.statusSeated
                        text: (root.activeReservation.guestNotes && root.activeReservation.guestNotes.length > 0)
                            ? root.activeReservation.guestNotes
                            : (root.activeReservation.comment || "У гостя отмечена аллергия в профиле CRM")
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                text: (root.activeReservation.intervalText || "") + " • " + (root.activeReservation.partySize || 2) + " чел. • " + (root.activeReservation.occasion || "")
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontXs
                elide: Text.ElideRight
            }

            Text {
                visible: !!(root.activeReservation.preorderSummary && root.activeReservation.preorderSummary !== "Без предзаказа")
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                text: "Предзаказ: " + (root.activeReservation.preorderSummary || "")
                color: Theme.accent
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontXs
                elide: Text.ElideRight
            }

            Text {
                visible: !!(root.activeReservation.comment && root.activeReservation.comment.length > 0)
                Layout.fillWidth: true
                text: "Пожелание: " + (root.activeReservation.comment || "")
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: 11
                font.italic: true
                wrapMode: Text.WordWrap
            }

            Flow {
                Layout.fillWidth: true
                spacing: 6

                OButton {
                    visible: !!root.activeReservation.canCheckIn
                    compact: true
                    variant: "success"
                    iconName: "check"
                    text: "Check-in"
                    onClicked: if (root.appController) root.appController.checkInReservation(root.activeReservation.reservationId)
                }

                OButton {
                    visible: !!root.activeReservation.canCheckOut
                    compact: true
                    variant: "primary"
                    iconName: "check"
                    text: "Check-out"
                    onClicked: if (root.appController) root.appController.checkOutReservation(root.activeReservation.reservationId)
                }

                OButton {
                    objectName: "tableCardPreorderBtn"
                    visible: !!root.activeReservation.canEditPreorder
                    compact: true
                    variant: "secondary"
                    iconName: "utensils"
                    text: "Блюда"
                    tooltipText: "Добавить или изменить блюда предзаказа / дозаказа"
                    onClicked: root.preorderEditRequested(root.activeReservation.reservationId)
                }

                OButton {
                    visible: !!root.activeReservation.canReschedule
                    compact: true
                    variant: "secondary"
                    iconName: "clock"
                    text: "Перенос"
                    onClicked: root.rescheduleRequested(root.activeReservation.reservationId)
                }

                OButton {
                    compact: true
                    variant: "secondary"
                    iconName: "edit"
                    text: "Коммент."
                    onClicked: root.commentRequested(
                        root.activeReservation.reservationId,
                        root.activeReservation.bookingCode,
                        root.activeReservation.guestName,
                        root.activeReservation.comment || "")
                }

                OButton {
                    compact: true
                    variant: "secondary"
                    iconName: "receipt"
                    text: "Чек"
                    onClicked: root.receiptRequested(
                        root.activeReservation.reservationId,
                        root.activeReservation.bookingCode)
                }

                OButton {
                    visible: !!root.activeReservation.canMarkNoShow
                    compact: true
                    variant: "secondary"
                    iconName: "ban"
                    text: "Неявка"
                    onClicked: if (root.appController) root.appController.markReservationNoShow(root.activeReservation.reservationId)
                }

                OButton {
                    visible: !!root.activeReservation.canCancel
                    compact: true
                    variant: "danger"
                    iconName: "close"
                    text: "Отменить"
                    onClicked: if (root.appController) root.appController.cancelReservation(root.activeReservation.reservationId)
                }
            }
        }
    }

    // ========================================================================
    // 2Б. КОНТЕКСТ СВОБОДНОГО СТОЛА: Мгновенная посадка и бронь без смены экрана
    // ========================================================================
    Rectangle {
        visible: !root.hasActiveVisit && root.tableId > 0
        Layout.fillWidth: true
        implicitHeight: quickFormCol.implicitHeight + Theme.s4
        radius: Theme.rMd
        color: Theme.surfaceRaised
        border.width: 1
        border.color: Theme.border
        clip: true

        ColumnLayout {
            id: quickFormCol
            anchors.fill: parent
            anchors.margins: Theme.s3
            spacing: 6

            Text {
                Layout.fillWidth: true
                text: "Быстрое оформление на " + (root.appController ? root.appController.selectedTimeText : "19:00")
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSm
                font.weight: Font.Bold
                elide: Text.ElideRight
            }

            OTextField {
                id: quickNameField
                objectName: "quickNameField"
                Layout.fillWidth: true
                placeholderText: "Имя гостя (для Walk-in необязательно)"
                onTextEdited: errorText = ""
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                OTextField {
                    id: quickPhoneField
                    objectName: "quickPhoneField"
                    Layout.fillWidth: true
                    placeholderText: "+375 (29) 123-45-67"
                    onTextEdited: root.updateQuickPhoneLookup()
                    onEditingFinished: root.updateQuickPhoneLookup()
                }

                OSpinBox {
                    id: quickPartySpin
                    value: Math.min(2, Math.max(1, root.tableCapacity))
                    from: 1
                    to: Math.max(1, root.tableCapacity)
                    suffix: " чел."
                }
            }

            // Мгновенная CRM-подсказка по телефону (VIP / Аллергия / Чёрный список / визиты)
            Rectangle {
                objectName: "quickGuestCrmBanner"
                visible: !!(root.quickMatchedGuest && root.quickMatchedGuest.found)
                Layout.fillWidth: true
                implicitHeight: quickCrmCol.implicitHeight + 10
                radius: Theme.rSm
                color: (root.quickMatchedGuest && (root.quickMatchedGuest.isBlacklisted || root.quickMatchedGuest.hasAllergy))
                    ? Theme.statusSeatedBg
                    : ((root.quickMatchedGuest && root.quickMatchedGuest.isVip) ? Theme.vipGoldBg : Theme.statusFreeBg)
                border.width: 1
                border.color: (root.quickMatchedGuest && (root.quickMatchedGuest.isBlacklisted || root.quickMatchedGuest.hasAllergy))
                    ? Theme.statusSeated
                    : ((root.quickMatchedGuest && root.quickMatchedGuest.isVip) ? Theme.vipGold : Theme.statusFree)

                ColumnLayout {
                    id: quickCrmCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 5
                    spacing: 3

                    Flow {
                        Layout.fillWidth: true
                        spacing: 5

                        Text {
                            visible: !!(root.quickMatchedGuest && root.quickMatchedGuest.isBlacklisted)
                            text: "⛔ Чёрный список"
                            color: Theme.statusSeated
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.Bold
                        }

                        Text {
                            visible: !!(root.quickMatchedGuest && root.quickMatchedGuest.isVip)
                            text: "★ VIP"
                            color: Theme.vipGold
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.Bold
                        }

                        Text {
                            visible: !!(root.quickMatchedGuest && root.quickMatchedGuest.hasAllergy)
                            text: "⚠ Аллергия"
                            color: Theme.statusSeated
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.Bold
                        }

                        Text {
                            text: "Визитов: " + (root.quickMatchedGuest && root.quickMatchedGuest.visitsCount !== undefined
                                ? root.quickMatchedGuest.visitsCount : 0)
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                        }
                    }

                    Text {
                        visible: !!(root.quickMatchedGuest && root.quickMatchedGuest.notes && root.quickMatchedGuest.notes.length > 0)
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        text: root.quickMatchedGuest ? (root.quickMatchedGuest.notes || "") : ""
                        color: Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                OButton {
                    Layout.fillWidth: true
                    compact: true
                    variant: "success"
                    iconName: "users"
                    text: "Посадить (Walk-in)"
                    onClicked: {
                        if (!root.appController) return
                        quickNameField.errorText = ""
                        if (root.appController.quickSubmitOnSelectedTable(
                                "walk_in",
                                quickNameField.text,
                                quickPhoneField.text,
                                quickPartySpin.value,
                                "Обычный визит",
                                "")) {
                            quickNameField.text = ""
                            quickPhoneField.text = ""
                            root.quickMatchedGuest = ({ found: false })
                        }
                    }
                }

                OButton {
                    Layout.fillWidth: true
                    compact: true
                    variant: "primary"
                    iconName: "calendar"
                    text: "Быстрая бронь"
                    tooltipText: "Забронировать стол сразу по имени (без предзаказа)"
                    onClicked: {
                        if (!root.appController) return
                        if (quickNameField.text.trim().length === 0) {
                            quickNameField.errorText = "Укажите имя гостя для быстрой брони"
                            quickNameField.forceActiveFocus()
                            return
                        }
                        quickNameField.errorText = ""
                        if (root.appController.quickSubmitOnSelectedTable(
                                "online",
                                quickNameField.text,
                                quickPhoneField.text,
                                quickPartySpin.value,
                                "Обычный визит",
                                "")) {
                            quickNameField.text = ""
                            quickPhoneField.text = ""
                            root.quickMatchedGuest = ({ found: false })
                        }
                    }
                }
            }

            OButton {
                Layout.fillWidth: true
                compact: true
                variant: "secondary"
                iconName: "utensils"
                text: "С предзаказом и поводом →"
                tooltipText: "Открыть форму с предзаказом блюд, поводом и комментарием"
                onClicked: {
                    quickNameField.errorText = ""
                    root.bookOnlineClicked(quickNameField.text, quickPhoneField.text, quickPartySpin.value)
                }
            }
        }
    }

    // ========================================================================
    // 3. Паспорт столика: описание, депозит и удобства
    // ========================================================================
    Text {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        text: root.description
        color: Theme.textSecondary
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontXs
        wrapMode: Text.WordWrap
    }

    RowLayout {
        visible: root.tableId > 0
        Layout.fillWidth: true
        spacing: 6
        Text {
            text: "Депозит:"
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontXs
        }
        Text {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            text: root.depositText
            color: Theme.accent
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontXs
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }
    }

    Flow {
        visible: root.tableId > 0 && root.features.length > 0
        Layout.fillWidth: true
        spacing: 5

        Repeater {
            model: root.features
            delegate: OChip {
                checkable: false
                interactive: false
                selected: true
                text: modelData
            }
        }
    }

    Item { Layout.fillHeight: true }
}
