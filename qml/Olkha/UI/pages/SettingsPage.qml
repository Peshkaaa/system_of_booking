import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

Item {
    id: root
    property var appController: null
    property int activeSubTab: 0
    property var openOptions: []
    property var closeOptions: []
    property var currencyOptions: ["BYN", "RUB", "USD", "EUR"]
    property var roleOptions: [
        { role: "hostess", label: "Хостес (операционная смена)" },
        { role: "manager", label: "Управляющий (полный доступ)" }
    ]

    property int pinEditStaffId: 0
    property string pinEditStaffName: ""

    readonly property bool isCompact: width < 960

    function syncFromController() {
        if (!appController) return
        restNameField.text = appController.restaurantName
        restSubtitleField.text = appController.restaurantSubtitle

        var cIdx = currencyOptions.indexOf(appController.currencyCode)
        currencyCombo.currentIndex = cIdx >= 0 ? cIdx : 0

        discountSpin.value = appController.onlineDiscountPercent
        avgCheckSpin.value = Math.round(appController.avgCheckMajor)

        openOptions = appController.openingTimeOptions()
        var targetOpen = appController.openMinutes
        var oIdx = 0
        for (var i = 0; i < openOptions.length; ++i) {
            if (openOptions[i].minutes === targetOpen) {
                oIdx = i
                break
            }
        }
        openTimeCombo.currentIndex = oIdx
        rebuildCloseOptions(targetOpen, appController.closeMinutes)
    }

    function rebuildCloseOptions(openMins, preferredCloseMins) {
        if (!appController) return
        closeOptions = appController.closingTimeOptions(openMins)
        var cIdx = 0
        for (var j = 0; j < closeOptions.length; ++j) {
            if (closeOptions[j].minutes === preferredCloseMins) {
                cIdx = j
                break
            }
        }
        closeTimeCombo.currentIndex = cIdx
    }

    Component.onCompleted: syncFromController()
    onVisibleChanged: if (visible) syncFromController()

    Connections {
        target: root.appController
        function onSettingsChanged() { root.syncFromController() }
        function onAuthChanged() {
            if (root.appController && root.appController.isLocked) {
                pinChangePopup.close()
                restoreBackupConfirm.close()
            }
        }
        function onFiltersReset() {
            auditSearchField.text = ""
            pinChangePopup.close()
        }
    }

    ConfirmDialog {
        id: restoreBackupConfirm
        objectName: "settingsConfirmDialog"
    }

    // Модальное окно смены PIN-кода сотрудника
    Popup {
        id: pinChangePopup
        anchors.centerIn: Overlay.overlay
        width: 360
        padding: Theme.s5
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        Overlay.modal: Rectangle {
            color: "#88090807"
        }

        background: Rectangle {
            radius: Theme.rXl
            color: Theme.surface
            border.width: 1.5
            border.color: Theme.borderStrong
        }

        contentItem: ColumnLayout {
            spacing: Theme.s3

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s2

                OIcon { name: "lock"; size: 18; iconColor: Theme.accent }

                Text {
                    Layout.fillWidth: true
                    text: "Смена PIN-кода"
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontLg
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }
            }

            Text {
                Layout.fillWidth: true
                text: "Сотрудник: " + root.pinEditStaffName
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSm
                wrapMode: Text.WordWrap
            }

            OTextField {
                id: changePinField
                Layout.fillWidth: true
                label: "Новый PIN-код (от 4 до 8 цифр)"
                placeholderText: "Введите 4–8 цифр"
                echoMode: TextInput.Password
                maximumLength: 8
                validator: RegularExpressionValidator { regularExpression: /^[0-9]{0,8}$/ }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s2

                OButton {
                    Layout.fillWidth: true
                    variant: "secondary"
                    text: "Отмена"
                    onClicked: pinChangePopup.close()
                }

                OButton {
                    Layout.fillWidth: true
                    variant: "primary"
                    iconName: "check"
                    text: "Сохранить PIN"
                    onClicked: {
                        if (!root.appController) return
                        if (root.appController.changeStaffPin(root.pinEditStaffId, changePinField.text)) {
                            changePinField.text = ""
                            pinChangePopup.close()
                        }
                    }
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.s2

        // Переключатель 3 вкладок раздела Управляющего
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s2

            OChip {
                checkable: false
                iconName: "settings"
                text: "Ресторан и База данных"
                selected: root.activeSubTab === 0
                onClicked: root.activeSubTab = 0
            }

            OChip {
                checkable: false
                iconName: "shield"
                text: "Персонал и PIN-доступ"
                selected: root.activeSubTab === 1
                onClicked: root.activeSubTab = 1
            }

            OChip {
                checkable: false
                iconName: "history"
                text: root.appController && root.appController.auditModel
                    ? ("Журнал аудита (" + root.appController.auditModel.count + ")")
                    : "Журнал аудита"
                selected: root.activeSubTab === 2
                onClicked: root.activeSubTab = 2
            }

            Item { Layout.fillWidth: true }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.activeSubTab

            // ================================================================
            // ВКЛАДКА 0: НАСТРОЙКИ РЕСТОРАНА И РЕЗЕРВНОЕ КОПИРОВАНИЕ SQLITE
            // ================================================================
            RowLayout {
                spacing: Theme.s3

                OCard {
                    Layout.preferredWidth: 500
                    Layout.minimumWidth: 340
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: Theme.s2

                        Text {
                            Layout.fillWidth: true
                            text: "Параметры ресторана и расписания"
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontLg
                            font.weight: Font.Bold
                            elide: Text.ElideRight
                        }

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 2
                            columnSpacing: Theme.s2
                            rowSpacing: 8

                            OTextField {
                                id: restNameField
                                Layout.fillWidth: true
                                label: "Название ресторана"
                                placeholderText: "Ольха"
                            }

                            OTextField {
                                id: restSubtitleField
                                Layout.fillWidth: true
                                label: "Подзаголовок / Город"
                                placeholderText: "Ресторан • Минск"
                            }

                            OComboBox {
                                id: currencyCombo
                                Layout.fillWidth: true
                                label: "Валюта расчётов"
                                model: root.currencyOptions
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: "Скидка на онлайн-предзаказ"
                                    color: Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontXs
                                    font.weight: Font.Medium
                                    elide: Text.ElideRight
                                }

                                OSpinBox {
                                    id: discountSpin
                                    Layout.fillWidth: true
                                    from: 0
                                    to: 50
                                    stepSize: 1
                                    value: 5
                                    suffix: " %"
                                }
                            }

                            OComboBox {
                                id: openTimeCombo
                                Layout.fillWidth: true
                                label: "Открытие зала"
                                model: root.openOptions
                                textRole: "label"
                                valueRole: "minutes"
                                onActivated: function(idx) {
                                    if (idx >= 0 && idx < root.openOptions.length) {
                                        var curClose = (closeTimeCombo.currentIndex >= 0 && closeTimeCombo.currentIndex < root.closeOptions.length)
                                            ? root.closeOptions[closeTimeCombo.currentIndex].minutes
                                            : 1380
                                        root.rebuildCloseOptions(root.openOptions[idx].minutes, curClose)
                                    }
                                }
                            }

                            OComboBox {
                                id: closeTimeCombo
                                Layout.fillWidth: true
                                label: "Закрытие (+1 — после полуночи)"
                                model: root.closeOptions
                                textRole: "label"
                                valueRole: "minutes"
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: Theme.s2

                            Text {
                                Layout.fillWidth: true
                                text: "Прогноз среднего чека на 1 гостя (без предзаказа):"
                                color: Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSm
                                wrapMode: Text.WordWrap
                            }

                            OSpinBox {
                                id: avgCheckSpin
                                from: 0
                                to: 50000
                                stepSize: 5
                                value: 55
                                suffix: " " + currencyCombo.displayText
                            }
                        }

                        Item { Layout.fillHeight: true }

                        OButton {
                            Layout.fillWidth: true
                            variant: "primary"
                            iconName: "check"
                            text: "Сохранить и применить настройки"
                            onClicked: {
                                if (!root.appController) return
                                var openM = (openTimeCombo.currentIndex >= 0 && openTimeCombo.currentIndex < root.openOptions.length)
                                    ? root.openOptions[openTimeCombo.currentIndex].minutes
                                    : 600
                                var closeM = (closeTimeCombo.currentIndex >= 0 && closeTimeCombo.currentIndex < root.closeOptions.length)
                                    ? root.closeOptions[closeTimeCombo.currentIndex].minutes
                                    : 1380
                                root.appController.saveRestaurantSettings(
                                    restNameField.text,
                                    restSubtitleField.text,
                                    currencyCombo.displayText,
                                    openM,
                                    closeM,
                                    discountSpin.value,
                                    avgCheckSpin.value)
                            }
                        }
                    }
                }

                OCard {
                    Layout.preferredWidth: 460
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

                            OIcon { name: "database"; size: 18; iconColor: Theme.accent }

                            Text {
                                Layout.fillWidth: true
                                text: "Хранилище данных и резервные копии"
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontLg
                                font.weight: Font.Bold
                                elide: Text.ElideRight
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: dbInfoCol.implicitHeight + 18
                            radius: Theme.rMd
                            color: Theme.surfaceRaised
                            border.width: 1
                            border.color: Theme.border

                            ColumnLayout {
                                id: dbInfoCol
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 9
                                spacing: 4

                                Text {
                                    Layout.fillWidth: true
                                    text: "База данных защищена • схема v" + (root.appController ? root.appController.dbSchemaVersion : 3)
                                          + " (журнал WAL и контроль целостности)"
                                    color: Theme.statusFree
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSm
                                    font.weight: Font.Bold
                                    wrapMode: Text.WordWrap
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: root.appController ? root.appController.dbDisplayPath : ""
                                    color: Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 11
                                    wrapMode: Text.WrapAnywhere
                                }
                            }
                        }

                        OButton {
                            Layout.fillWidth: true
                            variant: "primary"
                            iconName: "database"
                            text: "Создать резервную копию сейчас"
                            onClicked: if (root.appController) root.appController.createManualBackup()
                        }

                        OButton {
                            objectName: "resetDemoDataBtn"
                            Layout.fillWidth: true
                            variant: "secondary"
                            iconName: "refresh"
                            text: "Обновить демо-данные на сегодня"
                            tooltipText: "Создать страховочный бэкап и пересоздать свежую демо-смену на сегодняшнюю дату"
                            onClicked: {
                                restoreBackupConfirm.openConfirm(
                                    "Обновить демо-данные на сегодня?",
                                    "Текущие бронирования, гости, отзывы и правки меню будут заменены свежей демо-сменой на сегодняшнюю дату. Сотрудники, PIN-коды и журнал аудита сохранятся, а перед сбросом автоматически создастся страховочная резервная копия.",
                                    "Обновить на сегодня",
                                    true,
                                    function() {
                                        if (root.appController) root.appController.resetDemoDataToToday()
                                    })
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "Сохранённые снимки базы (до 7 копий, со страховочными — до 10):"
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                            font.weight: Font.DemiBold
                            wrapMode: Text.WordWrap
                        }

                        ListView {
                            id: backupsList
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 6
                            model: root.appController ? root.appController.backupFiles : []

                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                            OEmptyState {
                                anchors.centerIn: parent
                                width: parent.width - 24
                                visible: backupsList.count === 0
                                iconName: "database"
                                title: "Резервных копий пока нет"
                                subtitle: "Нажмите кнопку выше или перезапустите приложение для создания снимка."
                            }

                            delegate: Rectangle {
                                id: backupRowRect
                                readonly property string fullEntry: modelData
                                readonly property string fileNameOnly: {
                                    var norm = fullEntry.replace(/\\/g, "/")
                                    var idx = norm.lastIndexOf("/")
                                    return idx >= 0 ? norm.slice(idx + 1) : norm
                                }
                                width: backupsList.width
                                height: 40
                                radius: Theme.rSm
                                color: Theme.surfaceRaised
                                border.width: 1
                                border.color: Theme.border

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 6
                                    spacing: 8

                                    OIcon { name: "check"; size: 14; iconColor: Theme.statusFree }

                                    Text {
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        text: backupRowRect.fileNameOnly
                                        color: Theme.textPrimary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSm
                                        font.weight: Font.Medium
                                        elide: Text.ElideMiddle
                                    }

                                    OButton {
                                        compact: true
                                        variant: "secondary"
                                        iconName: "refresh"
                                        text: "Восстановить"
                                        tooltipText: "Откатить базу данных к этой резервной копии"
                                        onClicked: {
                                            var entryStr = backupRowRect.fullEntry
                                            var labelStr = backupRowRect.fileNameOnly
                                            restoreBackupConfirm.openConfirm(
                                                "Восстановить базу из копии?",
                                                "Текущая база будет заменена снимком «" + labelStr + "». Перед откатом автоматически создастся страховочная копия текущего состояния.",
                                                "Восстановить",
                                                true,
                                                function() {
                                                    if (root.appController) root.appController.restoreBackup(entryStr)
                                                })
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ================================================================
            // ВКЛАДКА 1: СОТРУДНИКИ, РОЛИ ДОСТУПА (RBAC) И PIN-КОДЫ
            // ================================================================
            RowLayout {
                spacing: Theme.s3

                OCard {
                    Layout.preferredWidth: 500
                    Layout.minimumWidth: 340
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: Theme.s2

                        Text {
                            Layout.fillWidth: true
                            text: "Сотрудники терминала и права доступа"
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontLg
                            font.weight: Font.Bold
                            elide: Text.ElideRight
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "PIN-коды защищены криптографическим хешированием PBKDF2-HMAC-SHA256 с солью"
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                            wrapMode: Text.WordWrap
                        }

                        ListView {
                            id: staffList
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 8
                            model: root.appController ? root.appController.staffModel : null

                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                            delegate: Rectangle {
                                width: staffList.width
                                height: 58
                                radius: Theme.rMd
                                color: Theme.surfaceRaised
                                border.width: 1
                                border.color: model.isActive ? Theme.border : Qt.alpha(Theme.statusSeated, 0.45)
                                opacity: model.isActive ? 1.0 : 0.72

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 10
                                    spacing: 8

                                    Rectangle {
                                        width: 34
                                        height: 34
                                        radius: 10
                                        color: model.role === "manager" ? Theme.accentSubtle : Theme.surfaceInput
                                        border.width: 1
                                        border.color: model.role === "manager" ? Theme.accent : Theme.border

                                        OIcon {
                                            anchors.centerIn: parent
                                            name: model.role === "manager" ? "shield" : "user"
                                            size: 16
                                            iconColor: model.role === "manager" ? Theme.accent : Theme.textSecondary
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2

                                        Text {
                                            Layout.fillWidth: true
                                            text: model.name
                                            color: Theme.textPrimary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontMd
                                            font.weight: Font.Bold
                                            elide: Text.ElideRight
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            text: model.roleLabel + (model.isActive ? " • Активен" : " • Доступ закрыт")
                                            color: model.isActive ? Theme.textSecondary : Theme.statusSeated
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 11
                                            elide: Text.ElideRight
                                        }
                                    }

                                    OButton {
                                        compact: true
                                        variant: "secondary"
                                        iconName: "lock"
                                        text: "PIN"
                                        tooltipText: "Сменить PIN-код сотрудника"
                                        onClicked: {
                                            root.pinEditStaffId = model.staffId
                                            root.pinEditStaffName = model.name
                                            changePinField.text = ""
                                            pinChangePopup.open()
                                        }
                                    }

                                    OButton {
                                        compact: true
                                        variant: model.isActive ? "danger" : "secondary"
                                        iconName: model.isActive ? "ban" : "check"
                                        text: model.isActive ? "Блок." : "Вкл."
                                        onClicked: {
                                            if (root.appController) {
                                                root.appController.toggleStaffActive(model.staffId, !model.isActive)
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                OCard {
                    Layout.preferredWidth: 460
                    Layout.minimumWidth: 320
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: Theme.s2

                        Text {
                            Layout.fillWidth: true
                            text: "Регистрация сотрудника"
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontLg
                            font.weight: Font.Bold
                            elide: Text.ElideRight
                        }

                        OTextField {
                            id: newStaffNameField
                            Layout.fillWidth: true
                            label: "Имя сотрудника"
                            placeholderText: "Например: Дарья М."
                        }

                        OComboBox {
                            id: newStaffRoleCombo
                            Layout.fillWidth: true
                            label: "Роль доступа в терминале"
                            model: root.roleOptions
                            textRole: "label"
                            valueRole: "role"
                        }

                        OTextField {
                            id: newStaffPinField
                            Layout.fillWidth: true
                            label: "Индивидуальный PIN-код (4–8 цифр)"
                            placeholderText: "Например: 2580"
                            echoMode: TextInput.Password
                            maximumLength: 8
                            validator: RegularExpressionValidator { regularExpression: /^[0-9]{0,8}$/ }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            implicitHeight: rbacHintCol.implicitHeight + 18
                            radius: Theme.rMd
                            color: Theme.surfaceRaised
                            border.width: 1
                            border.color: Theme.border

                            ColumnLayout {
                                id: rbacHintCol
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 9
                                spacing: 4

                                Text {
                                    Layout.fillWidth: true
                                    text: "Матрица прав ролей:"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSm
                                    font.weight: Font.Bold
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: "• Хостес: бронирования, Walk-in, Check-in/Check-out, перенос, лист ожидания, VIP-пометки гостей и печать чеков.\n• Управляющий: конструктор схемы зала, редактирование цен меню, чёрный список гостей, ответы/модерация отзывов, настройки БД и аудит."
                                    color: Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }

                        Item { Layout.fillHeight: true }

                        OButton {
                            Layout.fillWidth: true
                            variant: "primary"
                            iconName: "plus"
                            text: "Добавить сотрудника"
                            onClicked: {
                                if (!root.appController) return
                                var roleStr = (newStaffRoleCombo.currentIndex >= 0 && newStaffRoleCombo.currentIndex < root.roleOptions.length)
                                    ? root.roleOptions[newStaffRoleCombo.currentIndex].role
                                    : "hostess"
                                if (root.appController.addStaffMember(newStaffNameField.text, roleStr, newStaffPinField.text)) {
                                    newStaffNameField.text = ""
                                    newStaffPinField.text = ""
                                }
                            }
                        }
                    }
                }
            }

            // ================================================================
            // ВКЛАДКА 2: ЖУРНАЛ АУДИТА ДЕЙСТВИЙ ПЕРСОНАЛА
            // ================================================================
            OCard {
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
                                text: "Журнал безопасности и аудита действий"
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontLg
                                font.weight: Font.Bold
                                elide: Text.ElideRight
                            }

                            Text {
                                Layout.fillWidth: true
                                text: "Хронологический протокол входов в смену, отмен, правок меню, схемы зала и экспорта документов"
                                color: Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                elide: Text.ElideRight
                            }
                        }

                        OTextField {
                            id: auditSearchField
                            objectName: "auditSearchField"
                            Layout.preferredWidth: 300
                            Layout.minimumWidth: 180
                            placeholderText: "Фильтр по сотруднику, действию, объекту..."
                            onTextChanged: if (root.appController) root.appController.setAuditSearch(text)
                        }
                    }

                    ListView {
                        id: auditList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 6
                        model: root.appController ? root.appController.auditModel : null

                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        OEmptyState {
                            anchors.centerIn: parent
                            width: 380
                            visible: auditList.count === 0
                            iconName: "history"
                            title: "Записи аудита не найдены"
                            subtitle: "Очистите строку поиска, чтобы отобразить последние 250 событий смены."
                        }

                        delegate: Rectangle {
                            width: auditList.width
                            height: auditItemCol.implicitHeight + 14
                            radius: Theme.rSm
                            color: Theme.surfaceRaised
                            border.width: 1
                            border.color: Theme.border

                            ColumnLayout {
                                id: auditItemCol
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 7
                                spacing: 3

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    Text {
                                        text: model.createdAt
                                        color: Theme.textMuted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 11
                                        font.weight: Font.DemiBold
                                    }

                                    Rectangle {
                                        radius: 8
                                        color: model.staffRole === "manager" ? Theme.accentSubtle : Theme.surfaceInput
                                        border.width: 1
                                        border.color: model.staffRole === "manager" ? Qt.alpha(Theme.accent, 0.5) : Theme.border
                                        implicitWidth: staffBadgeLbl.implicitWidth + 12
                                        implicitHeight: 19

                                        Text {
                                            id: staffBadgeLbl
                                            anchors.centerIn: parent
                                            text: model.staffName + " • " + model.staffRoleLabel
                                            color: model.staffRole === "manager" ? Theme.accent : Theme.textSecondary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 10
                                            font.weight: Font.Bold
                                        }
                                    }

                                    Text {
                                        text: model.action
                                        color: Theme.textPrimary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSm
                                        font.weight: Font.Bold
                                    }

                                    Text {
                                        visible: model.entityId.length > 0
                                        text: "[" + model.entityType + ": " + model.entityId + "]"
                                        color: Theme.accent
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 11
                                    }

                                    Item { Layout.fillWidth: true }
                                }

                                Text {
                                    visible: model.details.length > 0
                                    Layout.fillWidth: true
                                    text: model.details
                                    color: Theme.textSecondary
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
