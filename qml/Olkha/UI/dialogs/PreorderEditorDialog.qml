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
    property string tableCode: ""
    property string tableZone: ""
    property string intervalText: ""
    property string channel: "online"
    property string channelLabel: ""
    property string statusLabel: ""
    property int discountPercent: 5
    property double minDepositMinor: 0
    property string depositText: ""

    property string selectedCategory: "Все"
    property var allDishes: []
    property var qtyByDishId: ({})
    property var stopListedItems: []
    property string saveErrorText: ""

    ListModel {
        id: selectedListModel
    }

    function syncSelectedListModel() {
        var desired = []
        for (var i = 0; i < allDishes.length; ++i) {
            var d = allDishes[i]
            var qty = qtyByDishId[String(d.dishId)] || 0
            if (qty > 0) {
                var unitMinor = Number(d.priceMinor || 0)
                desired.push({
                    dishId: d.dishId,
                    name: String(d.name || ""),
                    category: String(d.category || ""),
                    photoUrl: String(d.photoUrl || ""),
                    priceMinor: unitMinor,
                    quantity: qty,
                    lineTotalMinor: unitMinor * qty,
                    isStopListed: false
                })
            }
        }
        for (var j = 0; j < stopListedItems.length; ++j) {
            var s = stopListedItems[j]
            var sMinor = Number(s.unitPriceMinor || 0)
            desired.push({
                dishId: s.dishId,
                name: String(s.dishName || ""),
                category: String(s.category || ""),
                photoUrl: String(s.photoUrl || ""),
                priceMinor: sMinor,
                quantity: s.quantity,
                lineTotalMinor: sMinor * s.quantity,
                isStopListed: true
            })
        }

        if (desired.length === 0) {
            selectedListModel.clear()
            return
        }

        var desiredKeys = ({})
        for (var k = 0; k < desired.length; ++k) {
            desiredKeys[desired[k].dishId + "_" + (desired[k].isStopListed ? "1" : "0")] = true
        }
        for (var r = selectedListModel.count - 1; r >= 0; --r) {
            var curRow = selectedListModel.get(r)
            var rKey = curRow.dishId + "_" + (curRow.isStopListed ? "1" : "0")
            if (!desiredKeys[rKey]) {
                selectedListModel.remove(r, 1)
            }
        }

        for (var idx = 0; idx < desired.length; ++idx) {
            var item = desired[idx]
            var foundIdx = -1
            for (var m = 0; m < selectedListModel.count; ++m) {
                var row = selectedListModel.get(m)
                if (row.dishId === item.dishId && row.isStopListed === item.isStopListed) {
                    foundIdx = m
                    break
                }
            }
            if (foundIdx >= 0) {
                var existing = selectedListModel.get(foundIdx)
                if (existing.quantity !== item.quantity) {
                    selectedListModel.setProperty(foundIdx, "quantity", item.quantity)
                }
                if (existing.lineTotalMinor !== item.lineTotalMinor) {
                    selectedListModel.setProperty(foundIdx, "lineTotalMinor", item.lineTotalMinor)
                }
                if (existing.priceMinor !== item.priceMinor) {
                    selectedListModel.setProperty(foundIdx, "priceMinor", item.priceMinor)
                }
                if (existing.name !== item.name) {
                    selectedListModel.setProperty(foundIdx, "name", item.name)
                }
                if (foundIdx !== idx) {
                    selectedListModel.move(foundIdx, idx, 1)
                }
            } else {
                selectedListModel.insert(idx, item)
            }
        }
    }

    readonly property string currencyCode: appController ? appController.currencyCode : "BYN"
    readonly property int effectiveDiscountPct: (channel === "online") ? discountPercent : 0

    function formatMinor(minorVal) {
        var v = Math.round(minorVal || 0)
        var sign = v < 0 ? "-" : ""
        var absV = Math.abs(v)
        var maj = Math.floor(absV / 100)
        var frac = absV % 100
        return sign + maj + "." + (frac < 10 ? "0" + frac : String(frac)) + " " + currencyCode
    }

    function qtyForDish(dishId) {
        var key = String(dishId)
        return qtyByDishId[key] !== undefined ? qtyByDishId[key] : 0
    }

    function setDishQty(dishId, nextQty) {
        var clamped = Math.max(0, Math.min(99, Math.round(nextQty)))
        var next = Object.assign({}, qtyByDishId)
        var key = String(dishId)
        if (clamped <= 0) {
            delete next[key]
        } else {
            next[key] = clamped
        }
        qtyByDishId = next
        saveErrorText = ""
        syncSelectedListModel()
    }

    function changeDishQty(dishId, delta) {
        setDishQty(dishId, qtyForDish(dishId) + delta)
    }

    function removeStopListed(dishId) {
        var next = []
        for (var i = 0; i < stopListedItems.length; ++i) {
            if (stopListedItems[i].dishId !== dishId) {
                next.push(stopListedItems[i])
            }
        }
        stopListedItems = next
        saveErrorText = ""
        syncSelectedListModel()
    }

    function clearSelection() {
        qtyByDishId = ({})
        stopListedItems = []
        saveErrorText = ""
        selectedListModel.clear()
    }

    function openForReservation(resId) {
        if (!appController || resId <= 0) return
        var d = appController.getReservationDetails(resId)
        if (!d || !d.found) return
        if (!d.canEditPreorder) {
            appController.showToast("Редактировать блюда можно только для активных и посаженных визитов.", "warning")
            return
        }

        reservationId = d.id
        bookingCode = d.bookingCode || ""
        guestName = d.guestName || ""
        tableCode = d.tableCode || ""
        tableZone = d.tableZone || ""
        intervalText = d.intervalText || ""
        channel = d.channel || "online"
        channelLabel = d.channelLabel || ""
        statusLabel = d.statusLabel || ""
        discountPercent = d.discountPercent !== undefined ? d.discountPercent : (channel === "online" ? appController.onlineDiscountPercent : 0)
        minDepositMinor = d.minDepositMinor !== undefined ? Number(d.minDepositMinor) : 0
        depositText = d.depositText || ""

        selectedCategory = "Все"
        dishSearchField.text = ""
        allDishes = appController.allDishOptions()

        var activeIds = ({})
        for (var i = 0; i < allDishes.length; ++i) {
            activeIds[String(allDishes[i].dishId)] = true
        }

        var initialQty = ({})
        var stopped = []
        var existingItems = d.items || []
        for (var j = 0; j < existingItems.length; ++j) {
            var it = existingItems[j]
            var idKey = String(it.dishId)
            if (activeIds[idKey]) {
                initialQty[idKey] = (initialQty[idKey] || 0) + (it.quantity || 1)
            } else {
                stopped.push({
                    dishId: it.dishId,
                    dishName: it.dishName || ("Блюдо #" + it.dishId),
                    quantity: it.quantity || 1,
                    unitPriceMinor: Number(it.unitPriceMinor || 0),
                    category: it.category || "",
                    photoUrl: it.photoUrl || ""
                })
            }
        }
        qtyByDishId = initialQty
        stopListedItems = stopped
        saveErrorText = ""
        syncSelectedListModel()
        open()
    }

    readonly property var filteredCatalog: {
        var q = dishSearchField.text.trim().toLowerCase()
        var out = []
        for (var i = 0; i < allDishes.length; ++i) {
            var d = allDishes[i]
            if (selectedCategory !== "Все" && d.category !== selectedCategory) {
                continue
            }
            if (q.length > 0) {
                var n = (d.name || "").toLowerCase()
                var c = (d.category || "").toLowerCase()
                if (n.indexOf(q) < 0 && c.indexOf(q) < 0) continue
            }
            out.push(d)
        }
        return out
    }

    readonly property var selectedItemsList: {
        var out = []
        for (var i = 0; i < allDishes.length; ++i) {
            var d = allDishes[i]
            var qty = qtyByDishId[String(d.dishId)] || 0
            if (qty > 0) {
                var unitMinor = Number(d.priceMinor || 0)
                out.push({
                    dishId: d.dishId,
                    name: d.name,
                    category: d.category || "",
                    photoUrl: d.photoUrl || "",
                    priceMinor: unitMinor,
                    quantity: qty,
                    lineTotalMinor: unitMinor * qty,
                    isStopListed: false
                })
            }
        }
        for (var j = 0; j < stopListedItems.length; ++j) {
            var s = stopListedItems[j]
            var sMinor = Number(s.unitPriceMinor || 0)
            out.push({
                dishId: s.dishId,
                name: s.dishName,
                category: s.category || "",
                photoUrl: s.photoUrl || "",
                priceMinor: sMinor,
                quantity: s.quantity,
                lineTotalMinor: sMinor * s.quantity,
                isStopListed: true
            })
        }
        return out
    }

    readonly property int totalPortionsCount: {
        var sum = 0
        for (var i = 0; i < selectedItemsList.length; ++i) {
            sum += selectedItemsList[i].quantity
        }
        return sum
    }

    readonly property double rawSubtotalMinor: {
        var sum = 0
        for (var i = 0; i < selectedItemsList.length; ++i) {
            sum += selectedItemsList[i].lineTotalMinor
        }
        return sum
    }

    readonly property double preorderTotalMinor: {
        if (effectiveDiscountPct <= 0) return rawSubtotalMinor
        return Math.floor((rawSubtotalMinor * (100 - effectiveDiscountPct) + 50) / 100)
    }

    readonly property double discountMinor: rawSubtotalMinor - preorderTotalMinor
    readonly property double finalTotalMinor: Math.max(preorderTotalMinor, minDepositMinor)
    readonly property bool depositApplied: minDepositMinor > 0 && minDepositMinor > preorderTotalMinor

    function buildSavePayload() {
        var payload = []
        for (var i = 0; i < selectedItemsList.length; ++i) {
            var it = selectedItemsList[i]
            payload.push({
                dishId: it.dishId,
                dishName: it.name,
                quantity: it.quantity
            })
        }
        return payload
    }

    anchors.centerIn: Overlay.overlay
    width: Math.min(860, Overlay.overlay ? Math.max(600, Overlay.overlay.width - 36) : 860)
    height: Math.min(640, Overlay.overlay ? Math.max(460, Overlay.overlay.height - 36) : 640)
    modal: true
    focus: true
    padding: Theme.s4
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    Overlay.modal: Rectangle {
        color: Theme.isDark ? "#A60A0908" : "#66241E18"
    }

    background: Rectangle {
        radius: Theme.rXl
        color: Theme.surface
        border.width: 1.5
        border.color: Qt.alpha(Theme.accent, 0.55)
        clip: true

        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: parent.radius
            anchors.rightMargin: parent.radius
            height: 1
            color: Theme.sheenTop
        }
    }

    contentItem: ColumnLayout {
        spacing: Theme.s3

        // ====================================================================
        // ШАПКА МОДАЛЬНОГО ОКНА
        // ====================================================================
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s3

            Rectangle {
                Layout.preferredWidth: 38
                Layout.preferredHeight: 38
                radius: 11
                color: Theme.accentSubtle
                border.width: 1
                border.color: Theme.accent

                OIcon {
                    anchors.centerIn: parent
                    name: "utensils"
                    size: 18
                    iconColor: Theme.accent
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 2

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Text {
                        text: "Блюда и дозаказ • " + root.bookingCode
                        color: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontLg
                        font.weight: Font.Bold
                    }

                    Rectangle {
                        radius: 8
                        color: root.channel === "online" ? Theme.accentSubtle : Theme.statusFreeBg
                        border.width: 1
                        border.color: root.channel === "online" ? Qt.alpha(Theme.accent, 0.55) : Qt.alpha(Theme.statusFree, 0.55)
                        implicitWidth: chBadgeTxt.implicitWidth + 12
                        implicitHeight: 20

                        Text {
                            id: chBadgeTxt
                            anchors.centerIn: parent
                            text: root.channel === "online"
                                ? (root.effectiveDiscountPct > 0 ? ("Онлайн −" + root.effectiveDiscountPct + "%") : "Онлайн")
                                : "Walk-in • без скидки"
                            color: root.channel === "online" ? Theme.accent : Theme.statusFree
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.Bold
                        }
                    }

                    Item { Layout.fillWidth: true }
                }

                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: root.guestName + " • Стол [" + root.tableCode + "] (" + root.tableZone + ") • " + root.intervalText + " • " + root.statusLabel
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontXs
                    elide: Text.ElideRight
                }
            }

            OButton {
                compact: true
                variant: "ghost"
                iconName: "close"
                tooltipText: "Закрыть без сохранения"
                onClicked: root.close()
            }
        }

        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.borderSubtle }

        // ====================================================================
        // ОСНОВНАЯ ОБЛАСТЬ: КАТАЛОГ БЛЮД СЛЕВА + СОСТАВ ЗАКАЗА СПРАВА
        // ====================================================================
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.s3

            // ЛЕВАЯ ЧАСТЬ: ПОИСК, КАТЕГОРИИ И КАТАЛОГ БЛЮД
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 460
                Layout.minimumWidth: 260
                spacing: Theme.s2

                OTextField {
                    id: dishSearchField
                    objectName: "preorderSearchField"
                    Layout.fillWidth: true
                    placeholderText: "Поиск блюда по названию или категории..."
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: 5

                    Repeater {
                        model: ["Все", "Закуски", "Супы", "Горячее", "Десерты", "Напитки"]
                        delegate: OChip {
                            checkable: false
                            text: modelData
                            selected: root.selectedCategory === modelData
                            onClicked: root.selectedCategory = modelData
                        }
                    }
                }

                ListView {
                    id: catalogList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 6
                    model: root.filteredCatalog

                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: Rectangle {
                        readonly property int dId: modelData.dishId
                        readonly property int curQty: root.qtyForDish(dId)
                        width: catalogList.width
                        height: 60
                        radius: Theme.rMd
                        color: curQty > 0
                            ? (Theme.isDark ? "#282019" : "#FFF8F2")
                            : (catRowHover.containsMouse ? Theme.surfaceHover : Theme.surfaceRaised)
                        border.width: curQty > 0 ? 1.2 : 1
                        border.color: curQty > 0 ? Qt.alpha(Theme.accent, 0.72) : Theme.borderSubtle

                        MouseArea {
                            id: catRowHover
                            anchors.fill: parent
                            hoverEnabled: true
                            acceptedButtons: Qt.NoButton
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 10

                            ODishPhoto {
                                Layout.preferredWidth: 44
                                Layout.preferredHeight: 44
                                Layout.alignment: Qt.AlignVCenter
                                photoUrl: modelData.photoUrl || ""
                                category: modelData.category || ""
                                cornerRadius: Theme.rSm
                                imageScale: 1.12
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: modelData.name
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSm
                                    font.weight: Font.Bold
                                    elide: Text.ElideRight
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Text {
                                        text: modelData.category + " • " + (modelData.weightGrams || 0) + " г"
                                        color: Theme.textMuted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 10
                                    }

                                    Text {
                                        text: modelData.priceText
                                        color: Theme.accent
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontXs
                                        font.weight: Font.Bold
                                    }

                                    Item { Layout.fillWidth: true }
                                }
                            }

                            // Счётчик − / qty / +
                            RowLayout {
                                spacing: 4

                                OButton {
                                    objectName: "preorderMinus_" + dId
                                    compact: true
                                    variant: "secondary"
                                    text: "−"
                                    enabled: curQty > 0
                                    onClicked: root.changeDishQty(dId, -1)
                                }

                                Text {
                                    Layout.preferredWidth: 24
                                    horizontalAlignment: Text.AlignHCenter
                                    text: String(curQty)
                                    color: curQty > 0 ? Theme.accent : Theme.textMuted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSm
                                    font.weight: curQty > 0 ? Font.Bold : Font.Medium
                                }

                                OButton {
                                    objectName: "preorderPlus_" + dId
                                    compact: true
                                    variant: curQty > 0 ? "primary" : "secondary"
                                    text: "+"
                                    onClicked: root.changeDishQty(dId, 1)
                                }
                            }
                        }
                    }

                    OEmptyState {
                        anchors.centerIn: parent
                        width: parent.width - 24
                        visible: root.filteredCatalog.length === 0
                        iconName: "search"
                        title: "Блюда не найдены"
                        subtitle: "Измените поисковый запрос или категорию меню"
                    }
                }
            }

            // ПРАВАЯ ЧАСТЬ: ВЫБРАННЫЕ БЛЮДА И ЖИВОЙ ПЕРЕСЧЁТ СУММЫ
            Rectangle {
                Layout.preferredWidth: 332
                Layout.minimumWidth: 265
                Layout.fillHeight: true
                radius: Theme.rLg
                color: Theme.surfaceRaised
                border.width: 1
                border.color: Theme.border
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: Theme.s3
                    spacing: Theme.s2

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Text {
                            Layout.fillWidth: true
                            text: "Состав заказа (" + root.totalPortionsCount + " шт.)"
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontMd
                            font.weight: Font.Bold
                            elide: Text.ElideRight
                        }

                        OButton {
                            visible: root.selectedItemsList.length > 0
                            compact: true
                            variant: "ghost"
                            text: "Очистить"
                            onClicked: root.clearSelection()
                        }
                    }

                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.borderSubtle }

                    ListView {
                        id: selectedList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 5
                        model: selectedListModel

                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        delegate: Rectangle {
                            width: selectedList.width
                            height: model.isStopListed ? 54 : 44
                            radius: Theme.rSm
                            color: model.isStopListed ? Theme.statusSeatedBg : Theme.surface
                            border.width: 1
                            border.color: model.isStopListed ? Theme.statusSeated : Theme.borderSubtle

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 7
                                anchors.rightMargin: 6
                                spacing: 7

                                ODishPhoto {
                                    Layout.preferredWidth: 30
                                    Layout.preferredHeight: 30
                                    Layout.alignment: Qt.AlignVCenter
                                    photoUrl: model.photoUrl || ""
                                    category: model.category || ""
                                    cornerRadius: 15
                                    imageScale: 1.15
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    spacing: 1

                                    Text {
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        text: model.name
                                        color: Theme.textPrimary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontXs
                                        font.weight: Font.DemiBold
                                        elide: Text.ElideRight
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: model.isStopListed
                                            ? "В стоп-листе — удалите перед сохранением"
                                            : ("×" + model.quantity + " • " + root.formatMinor(model.lineTotalMinor))
                                        color: model.isStopListed ? Theme.statusSeated : Theme.accent
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 10
                                        font.weight: Font.Bold
                                        elide: Text.ElideRight
                                    }
                                }

                                OButton {
                                    visible: !model.isStopListed
                                    compact: true
                                    variant: "ghost"
                                    text: "−"
                                    onClicked: root.changeDishQty(model.dishId, -1)
                                }

                                OButton {
                                    visible: !model.isStopListed
                                    compact: true
                                    variant: "ghost"
                                    text: "+"
                                    onClicked: root.changeDishQty(model.dishId, 1)
                                }

                                OButton {
                                    objectName: "preorderRemoveStopListed_" + model.dishId
                                    visible: model.isStopListed
                                    compact: true
                                    variant: "danger"
                                    iconName: "close"
                                    tooltipText: "Убрать позицию из стоп-листа"
                                    onClicked: root.removeStopListed(model.dishId)
                                }
                            }
                        }

                        OEmptyState {
                            anchors.centerIn: parent
                            width: parent.width - 16
                            visible: selectedListModel.count === 0
                            iconName: "utensils"
                            title: "Блюда не выбраны"
                            subtitle: "Нажмите «+» на блюдах слева, чтобы сформировать или дополнить заказ"
                        }
                    }

                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.border }

                    // Живой расчёт стоимости с учётом скидки 5% (только online) и депозита стола
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "Подытог блюд:"
                                color: Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: root.formatMinor(root.rawSubtotalMinor)
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                font.weight: Font.DemiBold
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: root.channel === "online"
                                    ? (root.effectiveDiscountPct > 0 ? ("Онлайн-скидка (−" + root.effectiveDiscountPct + "%):") : "Онлайн-скидка:")
                                    : "Скидка Walk-in:"
                                color: root.channel === "online" && root.discountMinor > 0 ? Theme.statusFree : Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: (root.channel === "online" && root.discountMinor > 0)
                                    ? ("−" + root.formatMinor(root.discountMinor))
                                    : (root.channel === "walk_in" ? "Без скидки" : "0.00 " + root.currencyCode)
                                color: root.channel === "online" && root.discountMinor > 0 ? Theme.statusFree : Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                font.weight: Font.Bold
                            }
                        }

                        RowLayout {
                            visible: root.minDepositMinor > 0
                            Layout.fillWidth: true
                            Text {
                                text: root.depositApplied ? "Применён депозит стола:" : "Мин. депозит стола:"
                                color: root.depositApplied ? Theme.accent : Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                font.weight: root.depositApplied ? Font.DemiBold : Font.Normal
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: root.formatMinor(root.minDepositMinor)
                                color: root.depositApplied ? Theme.accent : Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                font.weight: Font.Bold
                            }
                        }

                        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.borderSubtle }

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "Итого к зачёту:"
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSm
                                font.weight: Font.Bold
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                objectName: "preorderFinalTotalText"
                                text: root.finalTotalMinor > 0 ? root.formatMinor(root.finalTotalMinor) : "По меню"
                                color: Theme.accent
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontLg
                                font.weight: Font.Bold
                            }
                        }
                    }
                }
            }
        }

        // ====================================================================
        // НИЖНЯЯ ПАНЕЛЬ ДЕЙСТВИЙ (с встроенным предупреждением стоп-листа / ошибок)
        // ====================================================================
        Rectangle {
            objectName: "preorderStopListBanner"
            visible: root.stopListedItems.length > 0 || root.saveErrorText.length > 0
            Layout.fillWidth: true
            implicitHeight: errBannerRow.implicitHeight + 12
            radius: Theme.rSm
            color: Theme.statusSeatedBg
            border.width: 1
            border.color: Theme.statusSeated

            RowLayout {
                id: errBannerRow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 6
                spacing: 6

                OIcon { name: "alert"; size: 14; iconColor: Theme.statusSeated }

                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: root.stopListedItems.length > 0
                        ? ("Уберите позиции из стоп-листа (" + root.stopListedItems.length + " шт.) кнопкой × справа, чтобы сохранить заказ.")
                        : root.saveErrorText
                    color: Theme.statusSeated
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontXs
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s2

            Text {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                text: "После сохранения автоматически обновятся пречек, QR-код, факт-выручка и теплокарта"
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: 11
                elide: Text.ElideRight
            }

            OButton {
                variant: "secondary"
                text: "Отмена"
                onClicked: root.close()
            }

            OButton {
                objectName: "preorderSaveBtn"
                variant: "primary"
                iconName: "check"
                text: "Сохранить блюда"
                enabled: root.stopListedItems.length === 0
                tooltipText: root.stopListedItems.length > 0
                    ? "Сначала уберите позиции из стоп-листа"
                    : "Сохранить обновлённый состав блюд"
                onClicked: {
                    if (!root.appController || root.reservationId <= 0) return
                    root.saveErrorText = ""
                    if (root.appController.updateReservationPreorder(root.reservationId, root.buildSavePayload())) {
                        root.close()
                    } else {
                        root.saveErrorText = root.appController.toastMessage || "Не удалось сохранить изменения заказа."
                    }
                }
            }
        }
    }
}
