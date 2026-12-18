import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

Item {
    id: root
    property var appController: null
    property int selectedGuestId: 0
    property string activeFilterMode: "all"
    property bool editVip: false
    property bool editBlacklisted: false
    property var guestHistory: []
    property string statVisitsText: "0"
    property string statSpentText: "0.00 " + currency
    property string statLastVisitText: "—"

    signal bookForGuestRequested(string guestName, string guestPhone)

    readonly property bool isCompact: width < 960
    readonly property bool isManager: appController ? appController.isManager : false
    readonly property string currency: appController ? appController.currencyCode : "BYN"

    function initialsFor(fullName) {
        if (!fullName || fullName.trim().length === 0) return "ГС"
        var clean = fullName.replace(/\(.*?\)/g, "").trim()
        var parts = clean.split(/\s+/)
        if (parts.length >= 2) {
            return (parts[0].charAt(0) + parts[1].charAt(0)).toUpperCase()
        }
        return clean.slice(0, 2).toUpperCase()
    }

    function hasAllergyWarning(notes) {
        if (!notes) return false
        var low = notes.toLowerCase()
        return low.indexOf("аллерг") >= 0 || low.indexOf("арахис") >= 0 || low.indexOf("орех") >= 0
            || low.indexOf("лактоз") >= 0 || low.indexOf("глютен") >= 0 || low.indexOf("непереносим") >= 0
    }

    function extractHighlightTags(notes) {
        if (!notes || notes.trim().length === 0) return []
        var low = notes.toLowerCase()
        var tags = []
        if (hasAllergyWarning(notes)) {
            tags.push({ label: "⚠ Аллергия / Диета", kind: "danger" })
        }
        if (low.indexOf("окн") >= 0 || low.indexOf("w1") >= 0 || low.indexOf("w2") >= 0) {
            tags.push({ label: "Панорамное окно", kind: "accent" })
        }
        if (low.indexOf("камин") >= 0 || low.indexOf("vip") >= 0 || low.indexOf("тих") >= 0) {
            tags.push({ label: "Тихая / Камин", kind: "gold" })
        }
        if (low.indexOf("детск") >= 0 || low.indexOf("семь") >= 0) {
            tags.push({ label: "Семья / Дети", kind: "green" })
        }
        if (low.indexOf("без цен") >= 0 || low.indexOf("вин") >= 0 || low.indexOf("рыб") >= 0) {
            tags.push({ label: "Особый сервис", kind: "neutral" })
        }
        return tags
    }

    function applyFilters() {
        if (!appController) return
        appController.setGuestFilters(searchField.text, activeFilterMode)
    }

    function selectFirstGuestIfAvailable() {
        if (!appController || !appController.guestModel) return
        if (selectedGuestId <= 0 && appController.guestModel.count > 0) {
            var idx = appController.guestModel.index(0, 0)
            var gid = appController.guestModel.data(idx, Qt.UserRole + 1)
            if (gid > 0) {
                loadGuestProfile(gid)
            }
        } else if (selectedGuestId > 0) {
            loadGuestProfile(selectedGuestId)
        }
    }

    function startNewGuest() {
        selectedGuestId = 0
        nameField.text = ""
        phoneField.text = ""
        editVip = false
        editBlacklisted = false
        noShowSpin.value = 0
        notesField.text = ""
        statVisitsText = "0"
        statSpentText = "0.00 " + currency
        statLastVisitText = "—"
        guestHistory = []
    }

    function loadGuestProfile(guestId) {
        if (!appController || guestId <= 0) {
            startNewGuest()
            return
        }
        var d = appController.getGuestDetails(guestId)
        if (!d || !d.id || d.id <= 0) {
            startNewGuest()
            return
        }
        selectedGuestId = d.id
        nameField.text = d.name || ""
        phoneField.text = d.phone || ""
        editVip = Boolean(d.isVip)
        editBlacklisted = Boolean(d.isBlacklisted)
        noShowSpin.value = d.noShowCount !== undefined ? d.noShowCount : 0
        notesField.text = d.notes || ""
        statVisitsText = String(d.visitsCount !== undefined ? d.visitsCount : 0)
        statSpentText = d.totalSpentText || ("0.00 " + currency)
        statLastVisitText = (d.lastVisitDate && d.lastVisitDate.length > 0) ? d.lastVisitDate : "—"
        guestHistory = appController.getGuestReservations(d.id)
    }

    Component.onCompleted: selectFirstGuestIfAvailable()
    onVisibleChanged: if (visible) selectFirstGuestIfAvailable()

    Connections {
        target: root.appController
        function onGuestsSummaryChanged() {
            if (root.selectedGuestId > 0) {
                root.loadGuestProfile(root.selectedGuestId)
            }
        }
        function onSummaryChanged() {
            if (root.selectedGuestId > 0) {
                root.guestHistory = root.appController.getGuestReservations(root.selectedGuestId)
            }
        }
        function onAuthChanged() {
            if (root.appController && root.appController.isLocked) {
                guestReceiptDialog.close()
            }
        }
        function onFiltersReset() {
            root.activeFilterMode = "all"
            searchField.text = ""
            root.startNewGuest()
            guestReceiptDialog.close()
            if (root.visible) {
                Qt.callLater(root.selectFirstGuestIfAvailable)
            }
        }
    }

    ReceiptDialog {
        id: guestReceiptDialog
        appController: root.appController
    }

    RowLayout {
        anchors.fill: parent
        spacing: Theme.s3

        // ====================================================================
        // ЛЕВАЯ КОЛОНКА: LUXURY CRM РЕЕСТР ГОСТЕЙ С АВАТАРАМИ И ДЕТЕКТОРОМ АЛЛЕРГИЙ
        // ====================================================================
        OCard {
            Layout.preferredWidth: root.isCompact ? 375 : 460
            Layout.minimumWidth: 320
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: Theme.s2

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.s2

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        Text {
                            Layout.fillWidth: true
                            text: "Клуб гостей «" + (root.appController ? root.appController.restaurantName : "Ольха") + "» (CRM)"
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontLg
                            font.weight: Font.Bold
                            elide: Text.ElideRight
                        }

                        Text {
                            Layout.fillWidth: true
                            text: root.appController
                                ? ("В базе: " + root.appController.guestsTotalCount
                                   + " • VIP-клуб: " + root.appController.guestsVipCount
                                   + " • Стоп-лист: " + root.appController.guestsBlacklistedCount)
                                : ""
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                            elide: Text.ElideRight
                        }
                    }

                    OButton {
                        compact: true
                        variant: "primary"
                        iconName: "plus"
                        text: root.isCompact ? "Новый" : "Новый гость"
                        onClicked: root.startNewGuest()
                    }
                }

                OTextField {
                    id: searchField
                    objectName: "guestsSearchField"
                    Layout.fillWidth: true
                    placeholderText: "Поиск по имени, телефону (+375), аллергии или заметке..."
                    onTextChanged: root.applyFilters()
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: [
                            { key: "all",       label: "Все гости",      icon: "users" },
                            { key: "vip",       label: "VIP",            icon: "crown" },
                            { key: "regular",   label: "Постоянные (2+)", icon: "star" },
                            { key: "blacklist", label: "Чёрный список",  icon: "ban" }
                        ]
                        delegate: OChip {
                            objectName: "guestFilterChip_" + modelData.key
                            checkable: false
                            text: modelData.label
                            iconName: modelData.icon
                            selected: root.activeFilterMode === modelData.key
                            onClicked: {
                                root.activeFilterMode = modelData.key
                                root.applyFilters()
                            }
                        }
                    }
                }

                ListView {
                    id: guestsList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 8
                    model: root.appController ? root.appController.guestModel : null

                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    OEmptyState {
                        anchors.centerIn: parent
                        width: parent.width - 32
                        visible: guestsList.count === 0
                        iconName: "users"
                        title: "Гости не найдены"
                        subtitle: "Измените параметры фильтрации или создайте карточку нового гостя."
                    }

                    delegate: Rectangle {
                        id: guestCard
                        readonly property bool isSelected: model.guestId === root.selectedGuestId
                        readonly property var smartTags: root.extractHighlightTags(model.notes)
                        readonly property color ringColor: model.isBlacklisted
                            ? Theme.statusSeated
                            : (model.isVip ? Theme.vipGold : (model.visitsCount >= 2 ? Theme.statusFree : Theme.borderStrong))

                        width: guestsList.width
                        height: guestRowMain.implicitHeight + 20
                        radius: Theme.rLg
                        color: isSelected
                            ? Theme.accentSubtle
                            : (guestMouse.containsMouse ? Theme.surfaceHover : Theme.surfaceRaised)
                        border.width: isSelected ? 1.5 : 1
                        border.color: isSelected
                            ? Theme.accent
                            : (model.isBlacklisted ? Qt.alpha(Theme.statusSeated, 0.55) : Theme.borderSubtle)

                        RowLayout {
                            id: guestRowMain
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: 10
                            spacing: 10

                            // Аватар с инициалами и статусным кольцом лояльности
                            Rectangle {
                                Layout.preferredWidth: 42
                                Layout.preferredHeight: 42
                                Layout.alignment: Qt.AlignTop
                                radius: 21
                                color: model.isBlacklisted
                                    ? Theme.statusSeatedBg
                                    : (model.isVip ? Theme.vipGoldBg : Theme.surface)
                                border.width: 2
                                border.color: guestCard.ringColor

                                Text {
                                    anchors.centerIn: parent
                                    text: root.initialsFor(model.name)
                                    color: model.isBlacklisted
                                        ? Theme.statusSeated
                                        : (model.isVip ? Theme.vipGold : Theme.textPrimary)
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 13
                                    font.weight: Font.Bold
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Text {
                                        Layout.fillWidth: true
                                        text: model.name
                                        color: Theme.textPrimary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontMd
                                        font.weight: Font.Bold
                                        elide: Text.ElideRight
                                    }

                                    Rectangle {
                                        visible: model.isVip
                                        radius: 8
                                        color: Theme.vipGoldBg
                                        border.width: 1
                                        border.color: Qt.alpha(Theme.vipGold, 0.55)
                                        implicitWidth: vipBadgeText.implicitWidth + 10
                                        implicitHeight: 18

                                        Text {
                                            id: vipBadgeText
                                            anchors.centerIn: parent
                                            text: "♛ VIP"
                                            color: Theme.vipGold
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 9
                                            font.weight: Font.Bold
                                        }
                                    }

                                    Rectangle {
                                        visible: model.isBlacklisted
                                        radius: 8
                                        color: Theme.statusSeatedBg
                                        border.width: 1
                                        border.color: Qt.alpha(Theme.statusSeated, 0.55)
                                        implicitWidth: blBadgeText.implicitWidth + 10
                                        implicitHeight: 18

                                        Text {
                                            id: blBadgeText
                                            anchors.centerIn: parent
                                            text: "СТОП"
                                            color: Theme.statusSeated
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 9
                                            font.weight: Font.Bold
                                        }
                                    }

                                    Text {
                                        text: model.totalSpentText
                                        color: Theme.accent
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSm
                                        font.weight: Font.Bold
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    Text {
                                        text: model.phone
                                        color: Theme.textSecondary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontXs
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        horizontalAlignment: Text.AlignRight
                                        text: "Визитов: " + model.visitsCount
                                              + (model.noShowCount > 0 ? (" • Неявок: " + model.noShowCount) : "")
                                        color: model.noShowCount > 0 ? Theme.statusBooked : Theme.textMuted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 11
                                        elide: Text.ElideRight
                                    }
                                }

                                // Умные плашки аллергий и предпочтений
                                Row {
                                    visible: guestCard.smartTags.length > 0
                                    Layout.fillWidth: true
                                    spacing: 5
                                    clip: true

                                    Repeater {
                                        model: guestCard.smartTags
                                        delegate: Rectangle {
                                            readonly property color tCol: {
                                                if (modelData.kind === "danger") return Theme.statusSeated
                                                if (modelData.kind === "gold")   return Theme.vipGold
                                                if (modelData.kind === "green")  return Theme.statusFree
                                                if (modelData.kind === "accent") return Theme.accent
                                                return Theme.textSecondary
                                            }
                                            readonly property color tBg: {
                                                if (modelData.kind === "danger") return Theme.statusSeatedBg
                                                if (modelData.kind === "gold")   return Theme.vipGoldBg
                                                if (modelData.kind === "green")  return Theme.statusFreeBg
                                                if (modelData.kind === "accent") return Theme.accentSubtle
                                                return Theme.surface
                                            }
                                            radius: 7
                                            color: tBg
                                            border.width: 1
                                            border.color: Qt.alpha(tCol, 0.5)
                                            implicitWidth: smTagLbl.implicitWidth + 10
                                            implicitHeight: 17

                                            Text {
                                                id: smTagLbl
                                                anchors.centerIn: parent
                                                text: modelData.label
                                                color: parent.tCol
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 9
                                                font.weight: Font.Bold
                                            }
                                        }
                                    }
                                }

                                Text {
                                    visible: model.notes.length > 0
                                    Layout.fillWidth: true
                                    text: model.notes
                                    color: Theme.textMuted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                }
                            }
                        }

                        MouseArea {
                            id: guestMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.loadGuestProfile(model.guestId)
                        }
                    }
                }
            }
        }

        // ====================================================================
        // ПРАВАЯ КОЛОНКА: КАРТОЧКА ПРОФИЛЯ ГОСТЯ И ТАЙМЛАЙН ВИЗИТОВ
        // ====================================================================
        OCard {
            Layout.preferredWidth: 520
            Layout.minimumWidth: 360
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: Theme.s2

                // Шапка гостя с крупным аватаром и статусом лояльности
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.s3

                    Rectangle {
                        width: 50
                        height: 50
                        radius: 25
                        color: root.editBlacklisted
                            ? Theme.statusSeatedBg
                            : (root.editVip ? Theme.vipGoldBg : Theme.accentSubtle)
                        border.width: 2
                        border.color: root.editBlacklisted
                            ? Theme.statusSeated
                            : (root.editVip ? Theme.vipGold : Theme.accent)

                        Text {
                            anchors.centerIn: parent
                            text: root.initialsFor(nameField.text)
                            color: root.editBlacklisted
                                ? Theme.statusSeated
                                : (root.editVip ? Theme.vipGold : Theme.accent)
                            font.family: Theme.fontFamily
                            font.pixelSize: 16
                            font.weight: Font.Bold
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Text {
                                Layout.fillWidth: true
                                text: root.selectedGuestId > 0
                                    ? (nameField.text.trim().length > 0 ? nameField.text : ("Гость #" + root.selectedGuestId))
                                    : "Создание карточки гостя"
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontLg
                                font.weight: Font.Bold
                                elide: Text.ElideRight
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: root.selectedGuestId > 0
                                ? ("Карточка лояльности #" + root.selectedGuestId + " • предпочтения, диета и таймлайн визитов")
                                : "Заполните имя, телефон и особые предпочтения нового гостя"
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                            elide: Text.ElideRight
                        }
                    }

                    OButton {
                        visible: root.selectedGuestId > 0 && !root.editBlacklisted
                        compact: true
                        variant: "primary"
                        iconName: "calendar"
                        text: "Оформить визит"
                        onClicked: {
                            root.bookForGuestRequested(nameField.text.trim(), phoneField.text.trim())
                        }
                    }
                }

                // Красный сигнальный баннер медицинского предупреждения (при упоминании аллергии в заметках)
                Rectangle {
                    visible: root.hasAllergyWarning(notesField.text)
                    Layout.fillWidth: true
                    implicitHeight: allergyRow.implicitHeight + 12
                    radius: Theme.rMd
                    color: Theme.statusSeatedBg
                    border.width: 1
                    border.color: Theme.statusSeated

                    RowLayout {
                        id: allergyRow
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        spacing: 8

                        OIcon { name: "alert"; size: 15; iconColor: Theme.statusSeated }
                        Text {
                            Layout.fillWidth: true
                            text: "Внимание для кухни и зала: " + notesField.text
                            color: Theme.statusSeated
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                            font.weight: Font.Bold
                            elide: Text.ElideRight
                        }
                    }
                }

                // Сводная полоса метрик гостя (LTV, Визиты, Последний визит)
                Rectangle {
                    visible: root.selectedGuestId > 0
                    Layout.fillWidth: true
                    implicitHeight: 48
                    radius: Theme.rMd
                    color: Theme.surfaceRaised
                    border.width: 1
                    border.color: Theme.borderSubtle

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.s3
                        anchors.rightMargin: Theme.s3
                        spacing: Theme.s3

                        ColumnLayout {
                            spacing: 1
                            Text { text: "ВИЗИТОВ"; color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: 9; font.weight: Font.Bold }
                            Text { text: root.statVisitsText; color: Theme.textPrimary; font.family: Theme.fontFamily; font.pixelSize: Theme.fontMd; font.weight: Font.Bold }
                        }

                        Rectangle { width: 1; height: 26; color: Theme.borderSubtle }

                        ColumnLayout {
                            spacing: 1
                            Text { text: "ЦЕННОСТЬ (LTV)"; color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: 9; font.weight: Font.Bold }
                            Text { text: root.statSpentText; color: Theme.accent; font.family: Theme.fontFamily; font.pixelSize: Theme.fontMd; font.weight: Font.Bold }
                        }

                        Rectangle { width: 1; height: 26; color: Theme.borderSubtle }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1
                            Text { text: "ПОСЛЕДНИЙ ВИЗИТ"; color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: 9; font.weight: Font.Bold }
                            Text {
                                Layout.fillWidth: true
                                text: root.statLastVisitText
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontMd
                                font.weight: Font.Bold
                                elide: Text.ElideRight
                            }
                        }
                    }
                }

                // Поля редактирования профиля
                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: Theme.s2
                    rowSpacing: 8

                    OTextField {
                        id: nameField
                        Layout.fillWidth: true
                        label: "Имя и фамилия гостя"
                        placeholderText: "Например: Алексей Ковалёв"
                    }

                    OTextField {
                        id: phoneField
                        Layout.fillWidth: true
                        label: "Мобильный телефон (+375)"
                        placeholderText: "+375 (29) 655-12-34"
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.s2

                    OChip {
                        checkable: false
                        iconName: "crown"
                        text: "VIP-клуб"
                        selected: root.editVip
                        onClicked: root.editVip = !root.editVip
                    }

                    OChip {
                        checkable: false
                        iconName: "ban"
                        text: root.isManager ? "Чёрный список" : "Чёрный список (Упр.)"
                        selected: root.editBlacklisted
                        enabled: root.isManager
                        opacity: root.isManager ? 1.0 : 0.6
                        onClicked: if (root.isManager) root.editBlacklisted = !root.editBlacklisted
                    }

                    Item { Layout.fillWidth: true }

                    Text {
                        text: "Неявок:"
                        color: Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSm
                    }

                    OSpinBox {
                        id: noShowSpin
                        from: 0
                        to: 99
                        stepSize: 1
                        value: 0
                    }

                    OButton {
                        variant: "secondary"
                        iconName: "check"
                        text: root.selectedGuestId > 0 ? "Сохранить" : "Создать"
                        onClicked: {
                            if (!root.appController) return
                            var ok = root.appController.saveGuestProfile(
                                root.selectedGuestId,
                                nameField.text,
                                phoneField.text,
                                root.editVip,
                                root.editBlacklisted,
                                noShowSpin.value,
                                notesField.text)
                            if (ok && root.selectedGuestId <= 0) {
                                var prof = root.appController.lookupGuestProfileByPhone(phoneField.text)
                                if (prof && prof.found) {
                                    root.loadGuestProfile(prof.guestId)
                                }
                            }
                        }
                    }
                }

                OTextField {
                    id: notesField
                    Layout.fillWidth: true
                    label: "Предпочтения, аллергии и служебные заметки"
                    placeholderText: "Любимый столик у окна, аллергия на орехи, предпочитает сухое белое..."
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: Theme.borderSubtle }

                Text {
                    Layout.fillWidth: true
                    text: "Хронология визитов гостя (" + root.guestHistory.length + ")"
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSm
                    font.weight: Font.Bold
                }

                // Вертикальный таймлайн истории визитов
                ListView {
                    id: historyList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 6
                    model: root.guestHistory

                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    OEmptyState {
                        anchors.centerIn: parent
                        width: parent.width - 24
                        visible: historyList.count === 0
                        iconName: "history"
                        title: root.selectedGuestId > 0 ? "Визитов пока нет" : "Выберите гостя из списка"
                        subtitle: root.selectedGuestId > 0
                            ? "Все оформленные брони и посадки этого гостя появятся в таймлайне автоматически."
                            : "Нажмите на карточку гостя слева, чтобы открыть досье и историю посещений."
                    }

                    delegate: Item {
                        width: historyList.width
                        height: histCard.implicitHeight

                        RowLayout {
                            anchors.fill: parent
                            spacing: 10

                            // Левая ось таймлайна
                            Item {
                                Layout.preferredWidth: 16
                                Layout.fillHeight: true

                                Rectangle {
                                    visible: index < root.guestHistory.length - 1
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    y: 16
                                    width: 2
                                    height: parent.height
                                    color: Theme.border
                                }

                                Rectangle {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    y: 10
                                    width: 10
                                    height: 10
                                    radius: 5
                                    color: Theme.accent
                                    border.width: 2
                                    border.color: Theme.surface
                                }
                            }

                            Rectangle {
                                id: histCard
                                Layout.fillWidth: true
                                implicitHeight: histRowCol.implicitHeight + 16
                                radius: Theme.rMd
                                color: Theme.surfaceRaised
                                border.width: 1
                                border.color: Theme.borderSubtle

                                ColumnLayout {
                                    id: histRowCol
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    anchors.margins: 8
                                    spacing: 3

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 6

                                        Text {
                                            text: modelData.bookingCode
                                            color: Theme.accent
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontSm
                                            font.weight: Font.Bold
                                        }

                                        OStatusPill {
                                            status: modelData.status
                                            label: modelData.statusLabel
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.visitDate + " • " + modelData.intervalText + " • [" + modelData.tableCode + "]"
                                            color: Theme.textPrimary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontSm
                                            elide: Text.ElideRight
                                        }

                                        Text {
                                            text: modelData.amountText
                                            color: Theme.accent
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontSm
                                            font.weight: Font.Bold
                                        }

                                        OButton {
                                            compact: true
                                            variant: "secondary"
                                            iconName: "qr"
                                            text: "Пречек"
                                            tooltipText: "Открыть визуальный пречек с QR-кодом"
                                            onClicked: guestReceiptDialog.openForReservation(modelData.reservationId, modelData.bookingCode)
                                        }
                                    }

                                    Text {
                                        visible: modelData.occasion && modelData.occasion.length > 0
                                        Layout.fillWidth: true
                                        text: "Персон: " + modelData.partySize + " чел. • Повод: " + modelData.occasion
                                        color: Theme.textMuted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 11
                                        elide: Text.ElideRight
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
