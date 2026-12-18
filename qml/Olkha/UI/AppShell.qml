import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.Effects
import Olkha.UI

Rectangle {
    id: root
    property var appController: null
    property bool isFullScreen: false
    signal toggleFullScreenRequested()

    readonly property bool isCompactWindow: width < Theme.bpCompact
    readonly property bool isShortWindow: height < 820
    readonly property bool isUltraShort: height < 720
    readonly property bool navCollapsed: isCompactWindow || (appController ? appController.sidebarCollapsed : false)
    readonly property bool isLocked: appController ? appController.isLocked : false
    readonly property int activePage: appController ? appController.currentPage : 0
    readonly property bool isFloorExpanded: appController ? appController.floorExpandedMode : false
    readonly property bool isSommelierTab: activePage === 2 && recommendPageView && recommendPageView.activeTab === 1
    readonly property bool showKpiHeader: activePage === 0 && !isFloorExpanded
    readonly property bool showContextHeader: activePage >= 1
    readonly property bool showTimeBar: activePage === 0 || activePage === 1 || (activePage === 2 && !isSommelierTab)
    readonly property string currency: appController ? appController.currencyCode : "BYN"
    readonly property int cartPosCount: (appController && appController.preorderCartModel) ? appController.preorderCartModel.count : 0
    readonly property int cartTotalDishes: (appController && appController.preorderCartModel) ? appController.preorderCartModel.totalDishesCount : 0
    readonly property bool showFloatingCart: !isLocked && activePage !== 1 && cartPosCount > 0

    readonly property string contextHeaderTitle: {
        if (activePage === 1) return "Запись гостей, предзаказ и журнал смены"
        if (activePage === 2) return isSommelierTab
            ? "Гастрономический сомелье — подбор сетов блюд"
            : "Умный подбор столика и гастрономический сомелье"
        if (activePage === 3) return "Авторское меню ресторана (" + currency + ")"
        if (activePage === 4) return "База гостей, VIP-лояльность и история визитов"
        if (activePage === 5) return "Отзывы гостей, загрузка зала и аналитика выручки"
        if (activePage === 6) return "Настройки ресторана, персонал, резервные копии и журнал действий"
        return ""
    }

    readonly property string contextHeaderIcon: {
        if (activePage === 1) return "calendar"
        if (activePage === 2) return isSommelierTab ? "utensils" : "sparkles"
        if (activePage === 3) return "utensils"
        if (activePage === 4) return "users"
        if (activePage === 5) return "chart"
        if (activePage === 6) return "settings"
        return "leaf"
    }

    function openCommandPalette() {
        if (root.isLocked) return
        commandPalettePopup.openPalette()
    }

    function closeCommandPalette() {
        commandPalettePopup.close()
    }

    function openReceiptPreview(resId: int, bookingCode: string) {
        if (root.isLocked) return
        shellPreviewReceipt.openForReservation(resId, bookingCode)
    }

    function closeReceiptPreview() {
        shellPreviewReceipt.close()
    }

    function executeSearchItem(item) {
        if (!item || !root.appController) return
        commandPalettePopup.close()
        var k = item.kind
        if (k === "action") {
            var act = item.actionKey
            if (act === "toggle_feed") {
                root.appController.currentPage = 0
                root.appController.floorViewMode = 0
                root.appController.floorLiveFeedOpen = !root.appController.floorLiveFeedOpen
            } else if (act === "toggle_heatmap") {
                root.appController.currentPage = 0
                root.appController.floorViewMode = 0
                root.appController.floorHeatmapMode = !root.appController.floorHeatmapMode
            } else if (act === "new_booking") {
                root.appController.currentPage = 1
            } else if (act === "open_recommend") {
                root.appController.currentPage = 2
            } else if (act === "toggle_theme") {
                root.appController.isDarkTheme = !root.appController.isDarkTheme
            } else if (act === "lock") {
                root.appController.lockTerminal()
            } else if (act === "qr_checkin") {
                root.appController.currentPage = 0
                root.appController.floorViewMode = 0
                root.appController.capacityFilter = 0
                root.appController.floorSearchQuery = ""
                if (item.visitDate && item.visitDate.length > 0 && root.appController.selectedDate !== item.visitDate) {
                    root.appController.selectedDate = item.visitDate
                }
                if (item.extraId !== undefined && item.extraId >= 0) {
                    root.appController.selectedMinutes = item.extraId
                }
                if (item.tableId > 0) {
                    root.appController.selectedTableId = item.tableId
                }
                if (item.targetId > 0) {
                    root.appController.checkInReservation(item.targetId)
                }
            }
        } else if (k === "table") {
            root.appController.currentPage = 0
            root.appController.floorViewMode = 0
            root.appController.capacityFilter = 0
            root.appController.floorSearchQuery = ""
            root.appController.selectedTableId = item.targetId
        } else if (k === "reservation") {
            root.appController.currentPage = 0
            root.appController.floorViewMode = 0
            root.appController.capacityFilter = 0
            root.appController.floorSearchQuery = ""
            if (item.visitDate && item.visitDate.length > 0 && root.appController.selectedDate !== item.visitDate) {
                root.appController.selectedDate = item.visitDate
            }
            if (item.extraId !== undefined && item.extraId >= 0) {
                root.appController.selectedMinutes = item.extraId
            }
            if (item.targetId > 0) {
                root.appController.selectedTableId = item.targetId
            }
        } else if (k === "guest") {
            root.appController.currentPage = 4
            guestsPageView.loadGuestProfile(item.targetId)
        } else if (k === "dish") {
            root.appController.addDishByIdToCart(item.targetId, 1)
        }
    }

    color: Theme.bg

    Connections {
        target: root.appController
        function onIsDarkThemeChanged() {
            if (root.appController) {
                Theme.isDark = root.appController.isDarkTheme
            }
        }
        function onAuthChanged() {
            if (root.isLocked) {
                commandPalettePopup.close()
                headerCalendarPopup.close()
                shellPreviewReceipt.close()
            }
        }
        function onFiltersReset() {
            commandPalettePopup.close()
            headerCalendarPopup.close()
            shellPreviewReceipt.close()
        }
    }

    Component.onCompleted: {
        if (root.appController) {
            Theme.isDark = root.appController.isDarkTheme
        }
    }

    // Горячие клавиши переключения экранов (Ctrl+1..7), командной палитры (Ctrl+K) и блокировки смены (Ctrl+L)
    Shortcut { sequence: "Ctrl+1"; enabled: !root.isLocked; onActivated: if (root.appController) root.appController.currentPage = 0 }
    Shortcut { sequence: "Ctrl+2"; enabled: !root.isLocked; onActivated: if (root.appController) root.appController.currentPage = 1 }
    Shortcut { sequence: "Ctrl+3"; enabled: !root.isLocked; onActivated: if (root.appController) root.appController.currentPage = 2 }
    Shortcut { sequence: "Ctrl+4"; enabled: !root.isLocked; onActivated: if (root.appController) root.appController.currentPage = 3 }
    Shortcut { sequence: "Ctrl+5"; enabled: !root.isLocked; onActivated: if (root.appController) root.appController.currentPage = 4 }
    Shortcut { sequence: "Ctrl+6"; enabled: !root.isLocked; onActivated: if (root.appController) root.appController.currentPage = 5 }
    Shortcut { sequence: "Ctrl+7"; enabled: !root.isLocked; onActivated: if (root.appController) root.appController.currentPage = 6 }
    Shortcut { sequence: "Ctrl+L"; enabled: !root.isLocked; onActivated: if (root.appController) root.appController.lockTerminal() }
    Shortcut { sequence: "Ctrl+K"; enabled: !root.isLocked; onActivated: root.openCommandPalette() }

    // Интерактивный календарь выбора даты смены
    OCalendarPopup {
        id: headerCalendarPopup
        anchors.centerIn: Overlay.overlay
        appController: root.appController
        onDatePicked: function(isoDate) {
            if (root.appController) root.appController.selectedDate = isoDate
        }
    }

    ReceiptDialog {
        id: shellPreviewReceipt
        appController: root.appController
    }

    // ========================================================================
    // Глобальная командная палитра Ctrl+K (поиск гостей, броней, столов, блюд и команд)
    // ========================================================================
    Popup {
        id: commandPalettePopup
        property var resultsModel: []
        property int currentIdx: 0

        function openPalette() {
            cmdSearchInput.text = ""
            refreshResults()
            open()
            cmdSearchInput.forceActiveFocus()
        }

        function refreshResults() {
            if (!root.appController) {
                resultsModel = []
                currentIdx = 0
                return
            }
            resultsModel = root.appController.globalSearch(cmdSearchInput.text)
            currentIdx = 0
        }

        x: Math.round((root.width - width) * 0.5)
        y: Math.min(76, Math.max(24, Math.round(root.height * 0.08)))
        width: Math.min(640, root.width - 40)
        height: Math.min(470, root.height - 96)
        modal: true
        focus: true
        padding: 0
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        Overlay.modal: Rectangle {
            color: Theme.isDark ? "#99090807" : "#66241E18"
        }

        background: Rectangle {
            id: cmdBg
            radius: Theme.rXl
            color: Theme.isDark ? "#1E1B18" : "#FFFFFF"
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
            spacing: 0

            // Верхняя строка ввода запроса
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 54
                color: "transparent"

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 14
                    spacing: 10

                    OIcon {
                        name: "search"
                        size: 18
                        iconColor: Theme.accent
                    }

                    TextField {
                        id: cmdSearchInput
                        objectName: "cmdSearchInput"
                        Layout.fillWidth: true
                        placeholderText: "Поиск гостя, брони BK-..., QR-пропуска OLKHA|..., стола [V1] или блюда..."
                        placeholderTextColor: Theme.textMuted
                        color: Theme.textPrimary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontMd
                        selectByMouse: true
                        background: null
                        onTextChanged: commandPalettePopup.refreshResults()

                        Keys.onDownPressed: {
                            if (commandPalettePopup.resultsModel.length > 0) {
                                commandPalettePopup.currentIdx = (commandPalettePopup.currentIdx + 1) % commandPalettePopup.resultsModel.length
                                cmdResultsList.positionViewAtIndex(commandPalettePopup.currentIdx, ListView.Contain)
                            }
                        }
                        Keys.onUpPressed: {
                            if (commandPalettePopup.resultsModel.length > 0) {
                                commandPalettePopup.currentIdx = (commandPalettePopup.currentIdx - 1 + commandPalettePopup.resultsModel.length) % commandPalettePopup.resultsModel.length
                                cmdResultsList.positionViewAtIndex(commandPalettePopup.currentIdx, ListView.Contain)
                            }
                        }
                        Keys.onReturnPressed: {
                            if (commandPalettePopup.resultsModel.length > 0 &&
                                commandPalettePopup.currentIdx >= 0 &&
                                commandPalettePopup.currentIdx < commandPalettePopup.resultsModel.length) {
                                root.executeSearchItem(commandPalettePopup.resultsModel[commandPalettePopup.currentIdx])
                            }
                        }
                        Keys.onEnterPressed: {
                            if (commandPalettePopup.resultsModel.length > 0 &&
                                commandPalettePopup.currentIdx >= 0 &&
                                commandPalettePopup.currentIdx < commandPalettePopup.resultsModel.length) {
                                root.executeSearchItem(commandPalettePopup.resultsModel[commandPalettePopup.currentIdx])
                            }
                        }
                    }

                    Rectangle {
                        radius: 6
                        color: Theme.surfaceRaised
                        border.width: 1
                        border.color: Theme.border
                        implicitWidth: 34
                        implicitHeight: 22

                        Text {
                            anchors.centerIn: parent
                            text: "ESC"
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.Bold
                        }
                    }
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: Theme.borderSubtle }

            ListView {
                id: cmdResultsList
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: 8
                clip: true
                spacing: 4
                model: commandPalettePopup.resultsModel

                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                delegate: Rectangle {
                    readonly property bool isHighlighted: index === commandPalettePopup.currentIdx
                    width: cmdResultsList.width
                    height: 48
                    radius: Theme.rMd
                    color: isHighlighted ? Theme.accentSubtle : (cmdRowMouse.containsMouse ? Theme.surfaceHover : "transparent")
                    border.width: isHighlighted ? 1 : 0
                    border.color: Qt.alpha(Theme.accent, 0.55)

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 10

                        Rectangle {
                            width: 30
                            height: 30
                            radius: 8
                            color: isHighlighted ? Qt.alpha(Theme.accent, 0.22) : Theme.surfaceRaised
                            border.width: 1
                            border.color: isHighlighted ? Theme.accent : Theme.borderSubtle

                            OIcon {
                                anchors.centerIn: parent
                                name: modelData.icon || "search"
                                size: 15
                                iconColor: isHighlighted ? Theme.accent : Theme.textSecondary
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 1

                            Text {
                                Layout.fillWidth: true
                                text: modelData.title || ""
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSm
                                font.weight: Font.Bold
                                elide: Text.ElideRight
                            }

                            Text {
                                Layout.fillWidth: true
                                text: modelData.subtitle || ""
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                        }

                        Rectangle {
                            readonly property bool isPositiveBadge: modelData.kind === "dish" || modelData.actionKey === "qr_checkin"
                            radius: 8
                            color: isPositiveBadge ? Theme.statusFreeBg : Theme.surfaceRaised
                            border.width: 1
                            border.color: isPositiveBadge ? Qt.alpha(Theme.statusFree, 0.55) : Theme.borderSubtle
                            implicitWidth: cmdBadgeLbl.implicitWidth + 12
                            implicitHeight: 20

                            Text {
                                id: cmdBadgeLbl
                                anchors.centerIn: parent
                                text: modelData.badge || ""
                                color: parent.isPositiveBadge ? Theme.statusFree : Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: 9
                                font.weight: Font.Bold
                            }
                        }
                    }

                    MouseArea {
                        id: cmdRowMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onEntered: commandPalettePopup.currentIdx = index
                        onClicked: root.executeSearchItem(modelData)
                    }
                }

                Text {
                    anchors.centerIn: parent
                    visible: commandPalettePopup.resultsModel.length === 0
                    text: "Ничего не найдено по вашему запросу"
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSm
                }
            }

            Rectangle { Layout.fillWidth: true; height: 1; color: Theme.borderSubtle }

            // Подсказка горячих клавиш в подвале командной палитры
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 14
                Layout.rightMargin: 14
                Layout.topMargin: 7
                Layout.bottomMargin: 7
                spacing: 12

                Text {
                    text: "↑↓ Навигация   •   Enter Выполнить / Перейти   •   Ctrl+K Открыть отовсюду"
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: 10
                }
                Item { Layout.fillWidth: true }
                Text {
                    text: "Найдено: " + commandPalettePopup.resultsModel.length
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: 10
                }
            }
        }
    }

    Item {
        id: shellWorkspace
        anchors.fill: parent
        layer.enabled: root.isLocked
        layer.effect: MultiEffect {
            blurEnabled: true
            blur: 0.72
            blurMax: 36
            saturation: -0.25
            brightness: Theme.isDark ? -0.18 : -0.10
        }

        // Атмосферное радиальное освещение фона (убирает плоскую серость и добавляет глубину слоёв)
        Canvas {
            id: ambientBgCanvas
            anchors.fill: parent
            z: 0
            renderStrategy: Canvas.Cooperative
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            Connections {
                target: Theme
                function onIsDarkChanged() { ambientBgCanvas.requestPaint() }
            }
            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                if (width < 40 || height < 40) return
                var g1 = ctx.createRadialGradient(width * 0.24, height * 0.06, 10, width * 0.24, height * 0.06, width * 0.52)
                g1.addColorStop(0.0, Theme.isDark ? "rgba(217, 126, 74, 0.085)" : "rgba(192, 98, 49, 0.055)")
                g1.addColorStop(1.0, "rgba(0, 0, 0, 0)")
                ctx.fillStyle = g1
                ctx.fillRect(0, 0, width, height)

                var g2 = ctx.createRadialGradient(width * 0.88, height * 0.92, 10, width * 0.88, height * 0.92, width * 0.46)
                g2.addColorStop(0.0, Theme.isDark ? "rgba(75, 138, 184, 0.06)" : "rgba(75, 138, 184, 0.045)")
                g2.addColorStop(1.0, "rgba(0, 0, 0, 0)")
                ctx.fillStyle = g2
                ctx.fillRect(0, 0, width, height)
            }
        }

        RowLayout {
            anchors.fill: parent
            z: 1
            spacing: 0

            // ================================================================
            // 1. ЛЕВАЯ БОКОВАЯ ПАНЕЛЬ НАВИГАЦИИ (АДАПТИВНАЯ 244px / 72px)
            // ================================================================
            Rectangle {
                id: sidebar
                Layout.preferredWidth: root.navCollapsed ? 72 : 254
                Layout.minimumWidth: root.navCollapsed ? 72 : 254
                Layout.maximumWidth: root.navCollapsed ? 72 : 254
                Layout.fillHeight: true
                color: Theme.bgSidebar
                border.width: 1
                border.color: Theme.borderSubtle
                clip: true

                Behavior on Layout.preferredWidth { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: root.navCollapsed ? 8 : (root.isUltraShort ? 8 : Theme.s3)
                    spacing: root.isUltraShort ? 4 : (root.isShortWindow ? 6 : Theme.s2)

                    // Логотип и бренд ресторана
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.s2

                        Item {
                            visible: root.navCollapsed
                            Layout.fillWidth: true
                        }

                        Rectangle {
                            width: 36
                            height: 36
                            implicitWidth: 36
                            implicitHeight: 36
                            Layout.preferredWidth: 36
                            Layout.preferredHeight: 36
                            radius: 10
                            color: Theme.accentSubtle
                            border.width: 1.5
                            border.color: Theme.accent

                            OIcon {
                                anchors.centerIn: parent
                                name: "leaf"
                                size: 19
                                iconColor: Theme.accent
                            }

                            MouseArea {
                                id: logoMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (root.appController && !root.isCompactWindow) {
                                        root.appController.sidebarCollapsed = !root.appController.sidebarCollapsed
                                    }
                                }
                            }

                            OToolTip {
                                visible: root.navCollapsed && logoMouse.containsMouse
                                delay: 300
                                text: root.appController ? root.appController.restaurantName : "Ольха"
                            }
                        }

                        Item {
                            visible: root.navCollapsed
                            Layout.fillWidth: true
                        }

                        ColumnLayout {
                            visible: !root.navCollapsed
                            Layout.fillWidth: true
                            spacing: 0

                            Text {
                                Layout.fillWidth: true
                                text: root.appController ? root.appController.restaurantName.toUpperCase() : "ОЛЬХА"
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: 18
                                font.weight: Font.Bold
                                font.letterSpacing: 1.8
                                elide: Text.ElideRight
                            }

                            Text {
                                Layout.fillWidth: true
                                text: root.appController
                                    ? (root.appController.restaurantSubtitle.toUpperCase() + " (" + root.currency + ")")
                                    : "РЕСТОРАН • МИНСК (BYN)"
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: 10
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }
                        }

                        OButton {
                            visible: !root.navCollapsed && !root.isCompactWindow
                            compact: true
                            variant: "ghost"
                            iconName: "panel-left"
                            tooltipText: "Свернуть боковую панель"
                            onClicked: {
                                if (root.appController) {
                                    root.appController.sidebarCollapsed = !root.appController.sidebarCollapsed
                                }
                            }
                        }
                    }

                    // Кнопка быстрого вызова командной палитры Ctrl+K прямо из сайдбара
                    Rectangle {
                        Layout.fillWidth: true
                        height: root.isUltraShort ? 30 : 34
                        radius: Theme.rMd
                        color: sidebarCmdMouse.containsMouse ? Theme.surfaceHover : Theme.surface
                        border.width: 1
                        border.color: sidebarCmdMouse.containsMouse ? Theme.borderStrong : Theme.borderSubtle

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: root.navCollapsed ? 0 : 10
                            anchors.rightMargin: root.navCollapsed ? 0 : 8
                            spacing: 8

                            Item { visible: root.navCollapsed; Layout.fillWidth: true }
                            OIcon { name: "search"; size: 14; iconColor: Theme.accent }
                            Item { visible: root.navCollapsed; Layout.fillWidth: true }

                            Text {
                                visible: !root.navCollapsed
                                Layout.fillWidth: true
                                text: "Быстрый поиск..."
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                elide: Text.ElideRight
                            }

                            Rectangle {
                                visible: !root.navCollapsed
                                radius: 5
                                color: Theme.surfaceRaised
                                border.width: 1
                                border.color: Theme.border
                                implicitWidth: ctrlKLbl.implicitWidth + 8
                                implicitHeight: 18

                                Text {
                                    id: ctrlKLbl
                                    anchors.centerIn: parent
                                    text: "Ctrl+K"
                                    color: Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 9
                                    font.weight: Font.Bold
                                }
                            }
                        }

                        MouseArea {
                            id: sidebarCmdMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.openCommandPalette()
                        }

                        OToolTip {
                            visible: root.navCollapsed && sidebarCmdMouse.containsMouse
                            delay: 250
                            text: "Глобальный поиск и команды (Ctrl+K)"
                        }
                    }

                    // Кнопка разворачивания меню в свёрнутом состоянии
                    OButton {
                        visible: root.navCollapsed && !root.isCompactWindow
                        Layout.fillWidth: true
                        compact: true
                        variant: "ghost"
                        iconName: "panel-left"
                        tooltipText: "Развернуть боковую панель"
                        onClicked: {
                            if (root.appController) {
                                root.appController.sidebarCollapsed = false
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: Theme.borderSubtle
                    }

                    // Пункты навигации (7 экранов, пункт 6 доступен Управляющему)
                    Repeater {
                        model: [
                            { idx: 0, icon: "map",      title: "2D-Карта зала",      hint: "Ctrl+1", managerOnly: false, showCartBadge: false },
                            { idx: 1, icon: "calendar", title: "Запись и Хостес",    hint: "Ctrl+2", managerOnly: false, showCartBadge: true  },
                            { idx: 2, icon: "sparkles", title: "Рекомендации",       hint: "Ctrl+3", managerOnly: false, showCartBadge: false },
                            { idx: 3, icon: "utensils", title: "Меню (" + root.currency + ")", hint: "Ctrl+4", managerOnly: false, showCartBadge: false },
                            { idx: 4, icon: "users",    title: "База гостей",        hint: "Ctrl+5", managerOnly: false, showCartBadge: false },
                            { idx: 5, icon: "chart",    title: "Отзывы и Аналитика", hint: "Ctrl+6", managerOnly: false, showCartBadge: false },
                            { idx: 6, icon: "settings", title: "Настройки и Аудит",  hint: "Ctrl+7", managerOnly: true,  showCartBadge: false }
                        ]

                        delegate: Rectangle {
                            readonly property bool isAllowed: !modelData.managerOnly || (root.appController && root.appController.isManager)
                            readonly property bool isCurrent: root.appController && root.appController.currentPage === modelData.idx
                            visible: isAllowed
                            Layout.fillWidth: true
                            height: root.isUltraShort ? 33 : (root.isShortWindow ? 36 : 40)
                            radius: Theme.rMd
                            color: isCurrent ? Theme.accentSubtle : (navMouse.containsMouse ? Theme.surfaceHover : "transparent")
                            border.width: isCurrent ? 1 : 0
                            border.color: Qt.alpha(Theme.accent, 0.65)

                            Behavior on color { ColorAnimation { duration: 130 } }

                            Rectangle {
                                visible: isCurrent
                                anchors.left: parent.left
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.leftMargin: 3
                                width: 3
                                height: parent.height * 0.52
                                radius: 1.5
                                color: Theme.accent
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: root.navCollapsed ? 0 : 10
                                anchors.rightMargin: root.navCollapsed ? 0 : 8
                                spacing: root.navCollapsed ? 0 : Theme.s2

                                Item {
                                    visible: root.navCollapsed
                                    Layout.fillWidth: true
                                }

                                OIcon {
                                    name: modelData.icon
                                    size: 17
                                    iconColor: isCurrent ? Theme.accent : Theme.textSecondary
                                    Layout.alignment: Qt.AlignVCenter
                                }

                                Item {
                                    visible: root.navCollapsed
                                    Layout.fillWidth: true
                                }

                                Text {
                                    visible: !root.navCollapsed
                                    Layout.fillWidth: true
                                    text: modelData.title
                                    color: isCurrent ? Theme.textPrimary : Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontMd
                                    font.weight: isCurrent ? Font.Bold : Font.Medium
                                    elide: Text.ElideRight
                                }

                                // Живой счётчик блюд в корзине на разделе «Запись и Хостес»
                                Rectangle {
                                    visible: !root.navCollapsed && modelData.showCartBadge && root.cartTotalDishes > 0
                                    radius: 9
                                    color: Theme.accent
                                    implicitWidth: Math.max(18, navCartBadgeTxt.implicitWidth + 8)
                                    implicitHeight: 18

                                    Text {
                                        id: navCartBadgeTxt
                                        anchors.centerIn: parent
                                        text: String(root.cartTotalDishes)
                                        color: Theme.accentText
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 10
                                        font.weight: Font.Bold
                                    }
                                }

                                Text {
                                    visible: !root.navCollapsed && isCurrent && !(modelData.showCartBadge && root.cartTotalDishes > 0)
                                    text: modelData.hint
                                    color: Theme.accent
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 10
                                }
                            }

                            MouseArea {
                                id: navMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    if (root.appController) {
                                        root.appController.currentPage = modelData.idx
                                    }
                                }
                            }

                            OToolTip {
                                visible: root.navCollapsed && navMouse.containsMouse
                                delay: 250
                                text: modelData.title + " (" + modelData.hint + ")"
                            }
                        }
                    }

                    Item { Layout.fillHeight: true }

                    // Карточка активной смены персонала + блокировка терминала по PIN
                    Rectangle {
                        visible: !root.navCollapsed
                        Layout.fillWidth: true
                        implicitHeight: root.isUltraShort ? 38 : 44
                        radius: Theme.rMd
                        color: Theme.surface
                        border.width: 1
                        border.color: Theme.borderSubtle

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 6
                            spacing: 8

                            Rectangle {
                                width: 26
                                height: 26
                                radius: 13
                                color: (root.appController && root.appController.isManager) ? Theme.vipGoldBg : Theme.statusFreeBg
                                border.width: 1
                                border.color: (root.appController && root.appController.isManager) ? Theme.vipGold : Theme.statusFree

                                OIcon {
                                    anchors.centerIn: parent
                                    name: (root.appController && root.appController.isManager) ? "shield" : "user"
                                    size: 13
                                    iconColor: (root.appController && root.appController.isManager) ? Theme.vipGold : Theme.statusFree
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0

                                Text {
                                    Layout.fillWidth: true
                                    text: root.appController ? root.appController.currentStaffName : ""
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 11
                                    font.weight: Font.Bold
                                    elide: Text.ElideRight
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: root.appController ? root.appController.currentStaffRoleLabel : ""
                                    color: Theme.textMuted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 10
                                    elide: Text.ElideRight
                                }
                            }

                            OButton {
                                compact: true
                                variant: "ghost"
                                iconName: "lock"
                                tooltipText: "Заблокировать терминал (Ctrl+L)"
                                onClicked: if (root.appController) root.appController.lockTerminal()
                            }
                        }
                    }

                    OButton {
                        visible: root.navCollapsed
                        Layout.fillWidth: true
                        compact: true
                        variant: "secondary"
                        iconName: "lock"
                        tooltipText: (root.appController ? (root.appController.currentStaffName + " • ") : "") + "Заблокировать смену (Ctrl+L)"
                        onClicked: if (root.appController) root.appController.lockTerminal()
                    }

                    OButton {
                        Layout.fillWidth: true
                        compact: root.navCollapsed || root.isShortWindow
                        variant: "secondary"
                        iconName: root.isFullScreen ? "minimize" : "maximize"
                        text: root.navCollapsed ? "" : (root.isFullScreen ? "Оконный режим (F11)" : "Во весь экран (F11)")
                        tooltipText: root.navCollapsed ? (root.isFullScreen ? "Оконный режим (F11)" : "Во весь экран (F11)") : ""
                        onClicked: root.toggleFullScreenRequested()
                    }

                    OButton {
                        Layout.fillWidth: true
                        compact: root.navCollapsed || root.isShortWindow
                        variant: "secondary"
                        iconName: Theme.isDark ? "sun" : "moon"
                        text: root.navCollapsed ? "" : (Theme.isDark ? "Светлая тема («День»)" : "Тёмная тема («Вечер»)")
                        tooltipText: root.navCollapsed ? (Theme.isDark ? "Светлая тема («День»)" : "Тёмная тема («Вечер»)") : ""
                        onClicked: {
                            if (root.appController) {
                                root.appController.isDarkTheme = !root.appController.isDarkTheme
                            }
                        }
                    }

                    OButton {
                        Layout.fillWidth: true
                        compact: root.navCollapsed || root.isShortWindow
                        variant: "ghost"
                        iconName: "refresh"
                        text: root.navCollapsed ? "" : "Обновить данные"
                        tooltipText: root.navCollapsed ? "Обновить данные" : ""
                        onClicked: {
                            if (root.appController) {
                                root.appController.refreshAll()
                                root.appController.showToast("Данные смены обновлены", "info")
                            }
                        }
                    }
                }
            }

            // ================================================================
            // 2. ПРАВАЯ РАБОЧАЯ ОБЛАСТЬ (Контекстная шапка + Стек 7 страниц)
            // ================================================================
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: root.isShortWindow ? 10 : Theme.s4
                spacing: root.isShortWindow ? 8 : Theme.s3

                // 2.1. Операционная KPI-шапка (только на главном экране 2D-Карта зала и не в развёрнутом режиме)
                GridLayout {
                    id: kpiHeaderGrid
                    objectName: "kpiHeaderGrid"
                    visible: root.showKpiHeader
                    Layout.fillWidth: true
                    columns: root.isCompactWindow ? 2 : 4
                    rowSpacing: root.isShortWindow ? 6 : Theme.s2
                    columnSpacing: root.isShortWindow ? 8 : Theme.s3

                    OKpiCard {
                        Layout.fillWidth: true
                        compact: root.isShortWindow
                        iconName: "circle-dot"
                        title: "СВОБОДНО СТОЛОВ"
                        valueText: root.appController ? root.appController.kpiFreeTablesValue : "10 из 12"
                        subtitle: root.appController ? root.appController.kpiFreeTablesSub : ""
                        accentColor: Theme.statusFree
                    }

                    OKpiCard {
                        Layout.fillWidth: true
                        compact: root.isShortWindow
                        iconName: "users"
                        title: "СЕЙЧАС В ЗАЛЕ И ЗА ДЕНЬ"
                        valueText: root.appController ? root.appController.kpiSeatedValue : "2 стол."
                        subtitle: root.appController ? root.appController.kpiSeatedSub : ""
                        accentColor: Theme.statusSeated
                    }

                    OKpiCard {
                        Layout.fillWidth: true
                        compact: root.isShortWindow
                        iconName: "hourglass"
                        title: "ЛИСТ ОЖИДАНИЯ"
                        valueText: root.appController ? root.appController.kpiWaitlistValue : "0 групп"
                        subtitle: root.appController ? root.appController.kpiWaitlistSub : ""
                        accentColor: Theme.statusBooked
                    }

                    OKpiCard {
                        Layout.fillWidth: true
                        compact: root.isShortWindow
                        iconName: "credit-card"
                        title: "ВЫРУЧКА (ФАКТ / ПРОГНОЗ)"
                        valueText: root.appController ? root.appController.kpiRevenueValue : ("0.00 " + root.currency)
                        subtitle: root.appController ? root.appController.kpiRevenueSub : ""
                        accentColor: Theme.accent
                    }
                }

                // 2.2. Компактная одна строка заголовка для экранов 1..6 (Запись, Рекомендации, Меню, Гости, Аналитика, Настройки)
                Rectangle {
                    id: contextHeaderBar
                    objectName: "contextHeaderBar"
                    visible: root.showContextHeader
                    Layout.fillWidth: true
                    implicitHeight: 44
                    radius: Theme.rLg
                    color: Theme.surface
                    border.width: 1
                    border.color: Theme.borderSubtle
                    clip: true

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.s3
                        anchors.rightMargin: Theme.s3
                        spacing: Theme.s2

                        OIcon {
                            name: root.contextHeaderIcon
                            size: 16
                            iconColor: Theme.accent
                        }

                        Text {
                            Layout.fillWidth: true
                            text: root.contextHeaderTitle
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSm
                            font.weight: Font.Bold
                            elide: Text.ElideRight
                        }

                        // На экране Аналитики (5) оставляем быстрый переключатель даты отчёта
                        RowLayout {
                            visible: root.activePage === 5
                            spacing: 4

                            OButton {
                                compact: true
                                variant: "secondary"
                                iconName: "chevron-left"
                                onClicked: if (root.appController) root.appController.stepDays(-1)
                            }

                            OButton {
                                compact: true
                                variant: "secondary"
                                iconName: "calendar"
                                text: root.appController ? root.appController.selectedDate : ""
                                onClicked: {
                                    if (root.appController) {
                                        headerCalendarPopup.openForDate(root.appController.selectedDate)
                                    }
                                }
                            }

                            OButton {
                                compact: true
                                variant: "secondary"
                                iconName: "chevron-right"
                                onClicked: if (root.appController) root.appController.stepDays(1)
                            }
                        }

                        OButton {
                            objectName: "ctxHeaderSearchBtn"
                            compact: true
                            variant: "secondary"
                            iconName: "search"
                            text: root.isCompactWindow ? "" : "Ctrl+K"
                            tooltipText: "Глобальный поиск и быстрые команды (Ctrl+K)"
                            onClicked: root.openCommandPalette()
                        }

                        Rectangle {
                            visible: !root.isCompactWindow
                            radius: 10
                            color: Theme.statusFreeBg
                            border.width: 1
                            border.color: Qt.alpha(Theme.statusFree, 0.4)
                            implicitWidth: freeQuickLbl.implicitWidth + 14
                            implicitHeight: 24

                            Text {
                                id: freeQuickLbl
                                anchors.centerIn: parent
                                text: "Свободно: " + (root.appController ? root.appController.kpiFreeTablesValue : "")
                                color: Theme.statusFree
                                font.family: Theme.fontFamily
                                font.pixelSize: 11
                                font.weight: Font.Bold
                            }
                        }

                        Rectangle {
                            visible: !root.isCompactWindow
                            radius: 10
                            color: Theme.accentSubtle
                            border.width: 1
                            border.color: Qt.alpha(Theme.accent, 0.4)
                            implicitWidth: revQuickLbl.implicitWidth + 14
                            implicitHeight: 24

                            Text {
                                id: revQuickLbl
                                anchors.centerIn: parent
                                text: "Выручка: " + (root.appController ? root.appController.kpiRevenueValue : "")
                                color: Theme.accent
                                font.family: Theme.fontFamily
                                font.pixelSize: 11
                                font.weight: Font.Bold
                            }
                        }
                    }
                }

                // 2.3. Операционная панель «Машина времени» (Зал, Запись и Подбор столика; скрыта на Сомелье и экранах 3..6)
                Rectangle {
                    id: timeMachineBar
                    objectName: "timeMachineBar"
                    visible: root.showTimeBar
                    Layout.fillWidth: true
                    implicitHeight: root.isShortWindow ? 44 : 50
                    radius: Theme.rLg
                    color: Theme.surface
                    border.width: 1
                    border.color: Theme.borderSubtle
                    clip: true

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.s3
                        anchors.rightMargin: Theme.s3
                        spacing: root.isCompactWindow ? 6 : Theme.s2

                        Text {
                            visible: !root.isCompactWindow
                            text: "Дата:"
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSm
                            font.weight: Font.Medium
                        }

                        OButton {
                            compact: true
                            variant: "secondary"
                            iconName: "chevron-left"
                            tooltipText: "Предыдущий день"
                            onClicked: if (root.appController) root.appController.stepDays(-1)
                        }

                        OButton {
                            compact: true
                            variant: "secondary"
                            iconName: "calendar"
                            text: root.appController ? root.appController.selectedDate : ""
                            tooltipText: "Открыть календарь"
                            onClicked: {
                                if (root.appController) {
                                    headerCalendarPopup.openForDate(root.appController.selectedDate)
                                }
                            }
                        }

                        OButton {
                            compact: true
                            variant: "secondary"
                            iconName: "chevron-right"
                            tooltipText: "Следующий день"
                            onClicked: if (root.appController) root.appController.stepDays(1)
                        }

                        OButton {
                            compact: true
                            variant: "ghost"
                            text: "Сегодня"
                            onClicked: if (root.appController) root.appController.jumpToTodayAndEvening()
                        }

                        Rectangle { width: 1; height: 22; color: Theme.borderSubtle }

                        Text {
                            visible: !root.isCompactWindow
                            text: "Время:"
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSm
                            font.weight: Font.Medium
                        }

                        OButton {
                            compact: true
                            variant: "secondary"
                            text: "−30м"
                            onClicked: if (root.appController) root.appController.stepTimeSlots(-1)
                        }

                        Rectangle {
                            radius: Theme.rSm
                            color: Theme.accentSubtle
                            border.width: 1
                            border.color: Theme.accent
                            implicitWidth: Math.max(66, timeBadgeTxt.implicitWidth + 16)
                            implicitHeight: 30

                            Text {
                                id: timeBadgeTxt
                                anchors.centerIn: parent
                                text: root.appController ? root.appController.selectedTimeText : "19:00"
                                color: Theme.accent
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontMd
                                font.weight: Font.Bold
                            }
                        }

                        OButton {
                            compact: true
                            variant: "secondary"
                            text: "+30м"
                            onClicked: if (root.appController) root.appController.stepTimeSlots(1)
                        }

                        Text {
                            visible: !root.isCompactWindow
                            text: root.appController ? root.appController.openTimeText : "10:00"
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                        }

                        Slider {
                            id: timeSlider
                            Layout.fillWidth: true
                            Layout.minimumWidth: 48
                            from: root.appController ? root.appController.openMinutes : 600
                            to: root.appController ? root.appController.lastSlotMinutes : 1350
                            stepSize: 30
                            snapMode: Slider.SnapAlways
                            value: root.appController ? root.appController.selectedMinutes : 1140

                            background: Rectangle {
                                x: timeSlider.leftPadding
                                y: timeSlider.topPadding + timeSlider.availableHeight / 2 - height / 2
                                implicitWidth: 120
                                implicitHeight: 6
                                width: timeSlider.availableWidth
                                height: implicitHeight
                                radius: 3
                                color: Theme.surfaceInput

                                Rectangle {
                                    width: timeSlider.visualPosition * parent.width
                                    height: parent.height
                                    color: Theme.accent
                                    radius: 3
                                }
                            }

                            handle: Rectangle {
                                x: timeSlider.leftPadding + timeSlider.visualPosition * (timeSlider.availableWidth - width)
                                y: timeSlider.topPadding + timeSlider.availableHeight / 2 - height / 2
                                implicitWidth: 18
                                implicitHeight: 18
                                radius: 9
                                color: timeSlider.pressed ? Theme.accentPressed : Theme.accent
                                border.width: 2
                                border.color: Theme.surface
                            }

                            onMoved: {
                                if (root.appController) {
                                    root.appController.setSelectedMinutesDebounced(Math.round(value))
                                }
                            }
                        }

                        Text {
                            visible: !root.isCompactWindow
                            text: root.appController ? root.appController.closeTimeText : "23:00"
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                        }

                        Rectangle { width: 1; height: 22; color: Theme.borderSubtle }

                        Text {
                            visible: !root.isCompactWindow
                            text: "Визит:"
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontSm
                            font.weight: Font.Medium
                        }

                        OSpinBox {
                            objectName: "durationSpinBox"
                            controlled: true
                            value: root.appController ? root.appController.durationMinutes : 120
                            from: 30
                            to: root.appController ? root.appController.maxDurationMinutes : 240
                            stepSize: 30
                            suffix: " мин"
                            onValueModified: function(val) {
                                if (root.appController) root.appController.durationMinutes = val
                            }
                        }
                    }
                }

                // 2.4. Стек из 7 экранов приложения с плавным появлением при переключении
                StackLayout {
                    id: pagesStack
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: root.activePage

                    onCurrentIndexChanged: pageFadeAnim.restart()

                    ParallelAnimation {
                        id: pageFadeAnim
                        NumberAnimation { target: pagesStack; property: "opacity"; from: 0.86; to: 1.0; duration: 150; easing.type: Easing.OutCubic }
                    }

                    FloorPage {
                        id: floorPageView
                        objectName: "floorPageView"
                        appController: root.appController
                        onOpenTableReviewsRequested: function(tblId) {
                            if (!root.appController) return
                            reviewsPageView.openFilteredByTable(tblId)
                            root.appController.currentPage = 5
                        }
                    }

                    BookingPage {
                        id: bookingPageView
                        objectName: "bookingPageView"
                        appController: root.appController
                    }

                    RecommendPage {
                        id: recommendPageView
                        objectName: "recommendPageView"
                        appController: root.appController
                    }

                    MenuPage {
                        objectName: "menuPageView"
                        appController: root.appController
                    }

                    GuestsPage {
                        id: guestsPageView
                        objectName: "guestsPageView"
                        appController: root.appController
                        onBookForGuestRequested: function(gName, gPhone) {
                            bookingPageView.prefillGuest(gName, gPhone)
                            if (root.appController) root.appController.currentPage = 1
                        }
                    }

                    ReviewsPage {
                        id: reviewsPageView
                        objectName: "reviewsPageView"
                        appController: root.appController
                    }

                    SettingsPage {
                        objectName: "settingsPageView"
                        appController: root.appController
                    }
                }
            }
        }
    }

    // ========================================================================
    // Сквозная плавающая стеклянная панель предзаказа (связывает Меню, Сомелье и Зал с Бронью)
    // ========================================================================
    MultiEffect {
        visible: floatingCartBar.visible
        source: floatingCartBar
        anchors.fill: floatingCartBar
        shadowEnabled: true
        shadowColor: Theme.isDark ? "#CC000000" : "#33281E14"
        shadowBlur: 0.7
        shadowVerticalOffset: 10
        z: 249
    }

    Rectangle {
        id: floatingCartBar
        visible: root.showFloatingCart
        z: 250
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 16
        width: Math.min(680, parent.width - 40)
        height: 52
        radius: 26
        color: Theme.isDark ? Qt.alpha("#221E1A", 0.96) : Qt.alpha("#FFFFFF", 0.97)
        border.width: 1.5
        border.color: Theme.accent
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

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 10
            spacing: 10

            Rectangle {
                width: 32
                height: 32
                radius: 16
                color: Theme.accentSubtle
                border.width: 1
                border.color: Theme.accent

                OIcon {
                    anchors.centerIn: parent
                    name: "utensils"
                    size: 15
                    iconColor: Theme.accent
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0

                Text {
                    Layout.fillWidth: true
                    text: "Корзина предзаказа: " + root.cartTotalDishes + " шт. (" + root.cartPosCount + " поз.)"
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSm
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }

                Text {
                    Layout.fillWidth: true
                    text: {
                        var cart = root.appController ? root.appController.preorderCartModel : null
                        if (!cart) return ""
                        var hasDiscount = cart.isOnline && root.appController.onlineDiscountPercent > 0
                        return (hasDiscount ? "Итого со скидкой онлайн: " : "Итого по предзаказу: ") + cart.finalTotalText
                    }
                    color: Theme.accent
                    font.family: Theme.fontFamily
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
            }

            OButton {
                compact: true
                variant: "ghost"
                iconName: "trash"
                text: root.isCompactWindow ? "" : "Очистить"
                tooltipText: "Очистить корзину предзаказа"
                onClicked: if (root.appController && root.appController.preorderCartModel) root.appController.preorderCartModel.clear()
            }

            OButton {
                compact: true
                variant: "primary"
                iconName: "calendar"
                text: "Привязать к брони →"
                onClicked: if (root.appController) root.appController.currentPage = 1
            }
        }
    }

    // Экран блокировки смены по PIN-коду персонала (поверх размытого рабочего пространства)
    PinLockScreen {
        anchors.fill: parent
        z: 280
        visible: root.isLocked
        appController: root.appController
    }

    // Всплывающее Toast-уведомление внизу экрана (автоматически поднимается над плавающей корзиной)
    OToast {
        z: 300
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: root.showFloatingCart ? 78 : Theme.s5
        Behavior on anchors.bottomMargin { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        active: root.appController ? root.appController.toastVisible : false
        message: root.appController ? root.appController.toastMessage : ""
        kind: root.appController ? root.appController.toastKind : "info"
        actionLabel: root.appController ? root.appController.toastActionLabel : ""
        onActionTriggered: if (root.appController) root.appController.triggerToastAction()
        onDismissed: if (root.appController) root.appController.dismissToast()
    }
}
