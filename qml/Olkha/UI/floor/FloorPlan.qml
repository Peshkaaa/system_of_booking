import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.Effects
import Olkha.UI

Rectangle {
    id: root
    property var floorModel: null
    property var timelineModel: null
    property int selectedTableId: 1
    property string selectedTableCode: "W1"
    property int capacityFilter: 0
    property string searchQuery: ""
    property int viewMode: 0          // 0 = 2D-План, 1 = Шахматка дня
    property bool editMode: false     // Режим конструктора (Drag & Drop)
    property bool heatmapMode: false  // Тепловая карта выручки столов
    property bool liveFeedOpen: false // Боковая живая лента смены
    property bool expandedMode: false // Развёрнутый режим 2D-зала (скрыты 4 KPI и правая панель)
    property int liveFeedBadgeCount: 0
    property bool isManager: false
    property int openMinutes: 600
    property int closeMinutes: 1380
    property int selectedMinutes: 1140
    property int durationMinutes: 120
    property bool isToday: false
    property int currentClockMinutes: 0
    property bool isCompactLayout: false
    property bool showDrawerButton: false
    property real zoomFactor: 1.0

    // Фиксированная виртуальная сцена чертежа (16:10) для строго изотропного масштабирования
    readonly property real sceneW: 1120.0
    readonly property real sceneH: 700.0
    readonly property real baseScale: Math.max(
        0.25,
        Math.min(
            Math.max(120, floorViewport.width - 12) / sceneW,
            Math.max(120, floorViewport.height - 12) / sceneH))
    readonly property real effScale: baseScale * zoomFactor
    readonly property real scaledSceneW: sceneW * effScale
    readonly property real scaledSceneH: sceneH * effScale

    readonly property bool showModeLabels: root.width >= 620 && !root.isCompactLayout
    readonly property real toolbarButtonsNaturalWidth:
        viewSwitchBox.implicitWidth
        + floorLiveFeedBtn.implicitWidth + 6
        + (floorHeatmapBtn.visible ? floorHeatmapBtn.implicitWidth + 6 : 0)
        + (floorEditModeBtn.visible ? floorEditModeBtn.implicitWidth + 6 : 0)
        + (floorExpandBtn.visible ? floorExpandBtn.implicitWidth + 6 : 0)
        + 12
    readonly property bool twoRowToolbar:
        (showModeLabels && root.width < 1140)
        || (toolbarButtonsNaturalWidth + (root.showDrawerButton ? 460 : 385) > root.width)

    signal tableClicked(int tableId)
    signal slotClicked(int startMinutes)
    signal tableSlotClicked(int tableId, int startMinutes)
    signal capacityFilterSelected(int minCap)
    signal searchQueryEdited(string query)
    signal reservationRescheduled(int reservationId, int newTableId, int newStartMinutes, int newDurationMinutes)
    signal viewModeChangedRequested(int mode)
    signal editModeToggled(bool enabled)
    signal heatmapModeToggled(bool enabled)
    signal liveFeedToggled()
    signal expandedModeToggled(bool enabled)
    signal tableMoved(int tableId, double planX, double planY)
    signal addTableRequested()
    signal editTableRequested(int tableId)
    signal drawerRequested()

    color: Theme.surface
    radius: Theme.rLg
    border.width: 1
    border.color: Theme.borderSubtle
    clip: true
    Layout.minimumWidth: 380

    function setZoom(nextZoom) {
        zoomFactor = Math.max(0.85, Math.min(1.45, Math.round(nextZoom * 20) / 20))
    }

    function syncSearchFields() {
        if (mapSearchFieldInline.text !== root.searchQuery) {
            mapSearchFieldInline.text = root.searchQuery
        }
        if (mapSearchFieldBar.text !== root.searchQuery) {
            mapSearchFieldBar.text = root.searchQuery
        }
    }

    Component.onCompleted: syncSearchFields()
    onSearchQueryChanged: syncSearchFields()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.s3
        spacing: Theme.s2

        // ====================================================================
        // Верхняя панель инструментов зала (Лента / Теплокарта / Конструктор / Развернуть)
        // ====================================================================
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            // Адаптивный Flow: на стандартных шрифтах всё в одну линию, на широких/увеличенных — переносится без обрезки
            Flow {
                id: toolbarButtonsFlow
                Layout.fillWidth: root.twoRowToolbar
                spacing: 6

                // Переключатель (2D-План / Шахматка)
                Rectangle {
                    id: viewSwitchBox
                    radius: Theme.rMd
                    color: Theme.surfaceInput
                    border.width: 1
                    border.color: Theme.borderSubtle
                    implicitWidth: viewSwitchRow.implicitWidth + 6
                    implicitHeight: 32
                    width: implicitWidth
                    height: implicitHeight

                    Row {
                        id: viewSwitchRow
                        anchors.centerIn: parent
                        spacing: 4

                        OButton {
                            compact: true
                            implicitHeight: 26
                            variant: root.viewMode === 0 ? "primary" : "ghost"
                            iconName: "map"
                            text: "2D-План"
                            onClicked: root.viewModeChangedRequested(0)
                        }

                        OButton {
                            compact: true
                            implicitHeight: 26
                            variant: root.viewMode === 1 ? "primary" : "ghost"
                            iconName: "gantt"
                            text: "Шахматка"
                            onClicked: root.viewModeChangedRequested(1)
                        }
                    }
                }

                // 1. Живая лента смены (визиты + лист ожидания рядом с картой)
                OButton {
                    id: floorLiveFeedBtn
                    objectName: "floorLiveFeedBtn"
                    compact: true
                    implicitHeight: 32
                    variant: root.liveFeedOpen ? "primary" : "secondary"
                    iconName: "bell"
                    text: root.showModeLabels
                        ? ("Лента" + (root.liveFeedBadgeCount > 0 ? " (" + root.liveFeedBadgeCount + ")" : ""))
                        : (root.liveFeedBadgeCount > 0 ? String(root.liveFeedBadgeCount) : "")
                    tooltipText: "Живая лента смены: посадка гостей и лист ожидания рядом с картой"
                    onClicked: root.liveFeedToggled()
                }

                // 2. Тепловая карта выручки столов
                OButton {
                    id: floorHeatmapBtn
                    objectName: "floorHeatmapBtn"
                    visible: root.viewMode === 0
                    compact: true
                    implicitHeight: 32
                    variant: root.heatmapMode ? "primary" : "secondary"
                    iconName: "layers"
                    text: root.showModeLabels ? "Теплокарта" : ""
                    tooltipText: "Тепловая карта выручки и популярности столов за выбранный день"
                    onClicked: root.heatmapModeToggled(!root.heatmapMode)
                }

                // 3. Конструктор зала (только для управляющего)
                OButton {
                    id: floorEditModeBtn
                    objectName: "floorEditModeBtn"
                    visible: root.isManager && root.viewMode === 0
                    compact: true
                    implicitHeight: 32
                    variant: root.editMode ? "primary" : "secondary"
                    iconName: "move"
                    text: root.showModeLabels ? "Конструктор" : ""
                    tooltipText: "Конструктор зала: перетаскивание и настройка столов"
                    onClicked: root.editModeToggled(!root.editMode)
                }

                // 4. Развернуть зал на всю рабочую область (скрывает 4 KPI и правую панель TableCard)
                OButton {
                    id: floorExpandBtn
                    objectName: "floorExpandBtn"
                    visible: true
                    compact: true
                    implicitHeight: 32
                    variant: root.expandedMode ? "primary" : "secondary"
                    iconName: root.expandedMode ? "minimize" : "maximize"
                    text: root.showModeLabels ? (root.expandedMode ? "Свернуть" : "Развернуть") : ""
                    tooltipText: root.expandedMode
                        ? "Свернуть зал: вернуть KPI и постоянную панель стола справа"
                        : "Развернуть 2D-зал на всю рабочую область (карточка стола откроется по клику)"
                    onClicked: root.expandedModeToggled(!root.expandedMode)
                }
            }

            // Поиск в первой строке (на компактном окне или широком/развёрнутом экране)
            OTextField {
                id: mapSearchFieldInline
                objectName: "mapSearchFieldInline"
                visible: !root.twoRowToolbar && root.width >= 720
                Layout.preferredWidth: root.width >= 1140 ? 184 : 136
                Layout.minimumWidth: 105
                placeholderText: "Гость, тел., стол..."
                onTextEdited: root.searchQueryEdited(text)
            }

            Item {
                visible: !root.twoRowToolbar
                Layout.fillWidth: true
            }

            // Фильтр вместимости в первой строке (когда не вынесен во вторую полосу)
            RowLayout {
                visible: !root.twoRowToolbar && root.width >= 535
                spacing: 4

                Repeater {
                    model: [
                        { label: "Все", cap: 0 },
                        { label: "2+",  cap: 2 },
                        { label: "4+",  cap: 4 },
                        { label: "6+",  cap: 6 }
                    ]
                    delegate: OChip {
                        checkable: false
                        text: modelData.label
                        selected: root.capacityFilter === modelData.cap
                        onClicked: root.capacityFilterSelected(modelData.cap)
                    }
                }
            }

            OButton {
                objectName: "floorOpenDrawerBtn"
                visible: root.showDrawerButton
                Layout.alignment: Qt.AlignTop
                compact: true
                implicitHeight: 32
                variant: "primary"
                text: "#" + root.selectedTableId + " [" + root.selectedTableCode + "]"
                tooltipText: "Открыть карточку выбранного столика"
                onClicked: root.drawerRequested()
            }
        }

        // Компактная полоса поиска и фильтра вместимости (при видимых подписях кнопок на средней ширине)
        RowLayout {
            visible: root.twoRowToolbar
            Layout.fillWidth: true
            spacing: 8

            OTextField {
                id: mapSearchFieldBar
                objectName: "mapSearchFieldBar"
                Layout.preferredWidth: 250
                Layout.maximumWidth: 290
                Layout.fillWidth: true
                placeholderText: "Поиск на карте: гость, телефон или стол..."
                onTextEdited: root.searchQueryEdited(text)
            }

            Item { Layout.fillWidth: true }

            Text {
                text: "Вместимость:"
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontXs
                font.weight: Font.Medium
            }

            RowLayout {
                spacing: 4

                Repeater {
                    model: [
                        { label: "Все", cap: 0 },
                        { label: "2+",  cap: 2 },
                        { label: "4+",  cap: 4 },
                        { label: "6+",  cap: 6 }
                    ]
                    delegate: OChip {
                        checkable: false
                        text: modelData.label
                        selected: root.capacityFilter === modelData.cap
                        onClicked: root.capacityFilterSelected(modelData.cap)
                    }
                }
            }
        }

        // Информационная полоса и действия в режиме конструктора
        Rectangle {
            visible: root.editMode && root.viewMode === 0
            Layout.fillWidth: true
            implicitHeight: 36
            radius: Theme.rSm
            color: Theme.accentSubtle
            border.width: 1
            border.color: Theme.accent

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.s2
                anchors.rightMargin: 6
                spacing: 6

                OIcon { name: "move"; size: 13; iconColor: Theme.accent }
                Text {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: "Режим конструктора: перетаскивайте столы мышью • двойной клик — паспорт стола"
                    color: Theme.accent
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontXs
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }

                OButton {
                    visible: root.isManager
                    compact: true
                    variant: "success"
                    iconName: "plus"
                    text: root.width >= 760 ? "Новый стол" : "Стол"
                    tooltipText: "Добавить новый стол на схему"
                    onClicked: root.addTableRequested()
                }

                OButton {
                    visible: root.isManager
                    compact: true
                    variant: "secondary"
                    iconName: "edit"
                    text: root.width >= 760 ? "Паспорт" : ""
                    tooltipText: "Изменить параметры выбранного стола"
                    onClicked: root.editTableRequested(root.selectedTableId)
                }
            }
        }

        // ====================================================================
        // Основная область: Изотропный 2D-Архитектурный чертёж зала ИЛИ Шахматка дня
        // ====================================================================
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.viewMode

            // ----------------------------------------------------------------
            // Вкладка 0: Изотропный архитектурный интерьер ресторана (1120×700) + таймлайн
            // ----------------------------------------------------------------
            ColumnLayout {
                spacing: Theme.s2

                Rectangle {
                    id: floorViewport
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: Theme.rMd
                    color: Theme.isDark ? "#141210" : "#EAE3D7"
                    border.width: 1
                    border.color: root.editMode ? Theme.accent : Theme.borderSubtle
                    clip: true

                    Flickable {
                        id: mapFlick
                        anchors.fill: parent
                        contentWidth: Math.max(width, Math.ceil(root.scaledSceneW + 12))
                        contentHeight: Math.max(height, Math.ceil(root.scaledSceneH + 12))
                        boundsBehavior: Flickable.StopAtBounds
                        interactive: (contentWidth > width + 1 || contentHeight > height + 1) && !root.editMode
                        clip: true

                        WheelHandler {
                            acceptedModifiers: Qt.ControlModifier
                            onWheel: function(event) {
                                var delta = event.angleDelta.y > 0 ? 0.1 : -0.1
                                root.setZoom(root.zoomFactor + delta)
                                event.accepted = true
                            }
                        }

                        Item {
                            id: sceneContainer
                            width: mapFlick.contentWidth
                            height: mapFlick.contentHeight

                            // Изотропная виртуальная сцена 1120×700, центрированная внутри viewport
                            Item {
                                id: archScene
                                objectName: "floorArchScene"
                                width: root.sceneW
                                height: root.sceneH
                                x: Math.round((sceneContainer.width - root.scaledSceneW) * 0.5)
                                y: Math.round((sceneContainer.height - root.scaledSceneH) * 0.5)
                                transformOrigin: Item.TopLeft
                                scale: root.effScale

                                // ====================================================
                                // АРХИТЕКТУРНЫЙ ЧЕРТЁЖ ИНТЕРЬЕРА РЕСТОРАНА «ОЛЬХА» (1120×700)
                                // - 2 приватные VIP-ложи (VIP-1 Камин / VIP-2 Банкет) с раздвижной перегородкой
                                // - Вход • Хостес справа внизу у Контактного бара (B1/B2)
                                // - Тихая ниша (M4) в уединённой западной глубине зала вдали от входа
                                // ====================================================
                                Canvas {
                                    id: interiorBlueprintCanvas
                                    anchors.fill: parent
                                    antialiasing: true
                                    renderStrategy: Canvas.Cooperative

                                    Connections {
                                        target: Theme
                                        function onIsDarkChanged() { interiorBlueprintCanvas.requestPaint() }
                                    }

                                    onPaint: {
                                        var ctx = getContext("2d")
                                        ctx.reset()
                                        var w = width
                                        var h = height
                                        if (w < 80 || h < 80) return

                                        var dark = Theme.isDark
                                        var x0 = 14
                                        var y0 = 14
                                        var xW = w - 14
                                        var yH = h - 14
                                        var rw = xW - x0
                                        var rh = yH - y0

                                        // Архитектурные оси в координатах 1120×700
                                        var xSplitTop  = 548   // Панорамные окна | Терраса
                                        var xQuietWall = 236   // Тихая ниша (M4) | Основной зал
                                        var xVipSplit  = 296   // VIP-1 • КАМИН | VIP-2 • БАНКЕТ (раздвижная перегородка)
                                        var xVipRight  = 586   // VIP-2 | Основной зал (нижняя часть, M3)
                                        var xBar       = 840   // Основной зал | Контактный бар и Вход
                                        var yNorthRow  = 228   // Верхний ярус (Окна + Терраса)
                                        var ySouthRow  = 458   // Нижний ярус (VIP-1 + VIP-2 + M3)
                                        var yEntryZone = 580   // Граница между баром и входным вестибюлем
                                        var entryCenterX = 956 // Двустворчатый вход у Контактного бара
                                        var doorLeaf = 26

                                        function roundedRectPath(rx, ry, rWidth, rHeight, rad) {
                                            var r = Math.min(rad, rWidth * 0.5, rHeight * 0.5)
                                            ctx.beginPath()
                                            ctx.moveTo(rx + r, ry)
                                            ctx.lineTo(rx + rWidth - r, ry)
                                            ctx.quadraticCurveTo(rx + rWidth, ry, rx + rWidth, ry + r)
                                            ctx.lineTo(rx + rWidth, ry + rHeight - r)
                                            ctx.quadraticCurveTo(rx + rWidth, ry + rHeight, rx + rWidth - r, ry + rHeight)
                                            ctx.lineTo(rx + r, ry + rHeight)
                                            ctx.quadraticCurveTo(rx, ry + rHeight, rx, ry + rHeight - r)
                                            ctx.lineTo(rx, ry + r)
                                            ctx.quadraticCurveTo(rx, ry, rx + r, ry)
                                            ctx.closePath()
                                        }

                                        // 1. ЗОНИРОВАННЫЕ ПОКРЫТИЯ ПОЛА
                                        roundedRectPath(x0, y0, rw, rh, 14)
                                        ctx.fillStyle = dark ? "#181512" : "#EFE8DC"
                                        ctx.fill()

                                        // Сектор панорамных окон у Свислочи
                                        ctx.save()
                                        ctx.beginPath()
                                        ctx.rect(x0 + 2, y0 + 2, xSplitTop - x0 - 2, yNorthRow - y0 - 2)
                                        ctx.clip()
                                        var winGrad = ctx.createLinearGradient(0, y0, 0, yNorthRow)
                                        winGrad.addColorStop(0.0, dark ? "rgba(56, 114, 156, 0.25)" : "rgba(125, 178, 214, 0.32)")
                                        winGrad.addColorStop(1.0, dark ? "rgba(24, 34, 42, 0.08)" : "rgba(215, 232, 244, 0.12)")
                                        ctx.fillStyle = winGrad
                                        ctx.fillRect(x0, y0, xSplitTop - x0, yNorthRow - y0)
                                        ctx.restore()

                                        // Остеклённая терраса с пледами
                                        ctx.save()
                                        ctx.beginPath()
                                        ctx.rect(xSplitTop, y0 + 2, xW - xSplitTop - 2, yNorthRow - y0 - 2)
                                        ctx.clip()
                                        var terGrad = ctx.createLinearGradient(0, y0, 0, yNorthRow)
                                        terGrad.addColorStop(0.0, dark ? "rgba(62, 108, 70, 0.23)" : "rgba(148, 196, 154, 0.28)")
                                        terGrad.addColorStop(1.0, dark ? "rgba(26, 38, 28, 0.08)" : "rgba(220, 238, 222, 0.10)")
                                        ctx.fillStyle = terGrad
                                        ctx.fillRect(xSplitTop, y0, xW - xSplitTop, yNorthRow - y0)
                                        ctx.restore()

                                        // Тихая ниша (M4) — уютный мягкий акустический ковёр вдали от входа
                                        ctx.fillStyle = dark ? "rgba(62, 54, 46, 0.34)" : "rgba(226, 218, 206, 0.56)"
                                        ctx.fillRect(x0 + 2, yNorthRow, xQuietWall - x0 - 2, ySouthRow - yNorthRow)

                                        // VIP-1 • КАМИН (левая приватная ложа с живым дровяным камином)
                                        ctx.fillStyle = dark ? "rgba(56, 34, 24, 0.58)" : "rgba(242, 221, 208, 0.64)"
                                        ctx.fillRect(x0 + 2, ySouthRow, xVipSplit - x0 - 2, yH - ySouthRow - 2)

                                        var hearthX = (x0 + xVipSplit) * 0.5
                                        var hearthY = yH - 4
                                        ctx.save()
                                        ctx.beginPath()
                                        ctx.rect(x0 + 2, ySouthRow, xVipSplit - x0 - 2, yH - ySouthRow - 2)
                                        ctx.clip()
                                        var fireGlow = ctx.createRadialGradient(hearthX, hearthY, 6, hearthX, hearthY, 155)
                                        fireGlow.addColorStop(0.0, dark ? "rgba(238, 132, 64, 0.38)" : "rgba(217, 112, 52, 0.24)")
                                        fireGlow.addColorStop(0.55, dark ? "rgba(217, 126, 74, 0.12)" : "rgba(217, 112, 52, 0.07)")
                                        fireGlow.addColorStop(1.0, "rgba(0, 0, 0, 0)")
                                        ctx.fillStyle = fireGlow
                                        ctx.fillRect(x0 + 2, ySouthRow, xVipSplit - x0 - 2, yH - ySouthRow - 2)
                                        ctx.restore()

                                        // VIP-2 • БАНКЕТ (правая изолированная банкетная ложа)
                                        ctx.fillStyle = dark ? "rgba(48, 31, 24, 0.48)" : "rgba(236, 218, 206, 0.52)"
                                        ctx.fillRect(xVipSplit, ySouthRow, xVipRight - xVipSplit, yH - ySouthRow - 2)

                                        // Контактный бар (верхняя часть правого крыла)
                                        ctx.fillStyle = dark ? "rgba(30, 26, 35, 0.60)" : "rgba(231, 225, 237, 0.56)"
                                        ctx.fillRect(xBar, yNorthRow, xW - xBar - 2, yEntryZone - yNorthRow)

                                        // Приветственный вестибюль входа (нижняя часть правого крыла у бара)
                                        ctx.fillStyle = dark ? "rgba(42, 33, 26, 0.46)" : "rgba(238, 229, 218, 0.56)"
                                        ctx.fillRect(xBar, yEntryZone, xW - xBar - 2, yH - yEntryZone - 2)

                                        // 2. ТОНКАЯ ПЛИТОЧНАЯ / ПАРКЕТНАЯ РАЗМЕТКА ПОЛА
                                        ctx.strokeStyle = dark ? "rgba(255, 245, 230, 0.032)" : "rgba(60, 45, 30, 0.055)"
                                        ctx.lineWidth = 1
                                        var gridStep = 34
                                        for (var gx = x0 + gridStep; gx < xW; gx += gridStep) {
                                            ctx.beginPath(); ctx.moveTo(gx, y0 + 2); ctx.lineTo(gx, yH - 2); ctx.stroke()
                                        }
                                        for (var gy = y0 + gridStep; gy < yH; gy += gridStep) {
                                            ctx.beginPath(); ctx.moveTo(x0 + 2, gy); ctx.lineTo(xW - 2, gy); ctx.stroke()
                                        }

                                        // 3. ДЕТАЛЬНАЯ ДЕРЕВЯННАЯ СТОЙКА КОНТАКТНОГО БАРА (справа вдоль восточной стены)
                                        var barCounterW = 38
                                        var barCounterX = xW - barCounterW - 14
                                        var barTopY = yNorthRow + 28
                                        var barBotY = yEntryZone - 14
                                        var barH = barBotY - barTopY

                                        var barLed = ctx.createLinearGradient(barCounterX - 20, 0, barCounterX + 4, 0)
                                        barLed.addColorStop(0.0, "rgba(217, 126, 74, 0)")
                                        barLed.addColorStop(1.0, dark ? "rgba(217, 126, 74, 0.20)" : "rgba(192, 98, 49, 0.14)")
                                        ctx.fillStyle = barLed
                                        ctx.fillRect(barCounterX - 20, barTopY, 24, barH)

                                        roundedRectPath(barCounterX, barTopY, barCounterW, barH, 9)
                                        ctx.fillStyle = dark ? "#4A3123" : "#B88867"
                                        ctx.fill()
                                        ctx.lineWidth = 1.6
                                        ctx.strokeStyle = dark ? "#7A523B" : "#8C6245"
                                        ctx.stroke()

                                        // Барное оборудование (эспрессо-станция, ледогенератор, коктейльная станция)
                                        var eqX = barCounterX + 6
                                        var eqW = barCounterW - 12
                                        roundedRectPath(eqX, barTopY + 18, eqW, 44, 5)
                                        ctx.fillStyle = dark ? "#2C2927" : "#DED8D0"
                                        ctx.fill()
                                        ctx.strokeStyle = dark ? "#6E655F" : "#9E9488"
                                        ctx.lineWidth = 1.1
                                        ctx.stroke()

                                        roundedRectPath(eqX + 1, barTopY + barH * 0.43, eqW - 2, 50, 5)
                                        ctx.fillStyle = dark ? "#1D252B" : "#CFE0EC"
                                        ctx.fill()
                                        ctx.stroke()

                                        roundedRectPath(eqX, barBotY - 54, eqW, 36, 5)
                                        ctx.fillStyle = dark ? "#2E2723" : "#D6CBBF"
                                        ctx.fill()
                                        ctx.stroke()

                                        // 4. КАМЕННЫЙ ПОРТАЛ КАМИНА С ЖИВЫМ ОГНЁМ В ЛОЖЕ VIP-1
                                        var fpW = 112
                                        var fpH = 18
                                        roundedRectPath(hearthX - fpW * 0.5, yH - fpH - 3, fpW, fpH, 6)
                                        ctx.fillStyle = dark ? "#2D2420" : "#C9BCB0"
                                        ctx.fill()
                                        ctx.lineWidth = 1.5
                                        ctx.strokeStyle = dark ? "#6B5346" : "#8F7D6E"
                                        ctx.stroke()

                                        roundedRectPath(hearthX - fpW * 0.32, yH - fpH + 1, fpW * 0.64, fpH - 7, 4)
                                        ctx.fillStyle = "#E87A3D"
                                        ctx.fill()
                                        roundedRectPath(hearthX - fpW * 0.17, yH - fpH + 3, fpW * 0.34, fpH - 10, 3)
                                        ctx.fillStyle = "#FFD166"
                                        ctx.fill()

                                        // 5. КАПИТАЛЬНЫЕ СТЕНЫ, ОСТЕКЛЕНИЕ И ПЕРЕГОРОДКИ
                                        var wallCol = dark ? "#4E463E" : "#9C8F80"
                                        var glassCol = dark ? "#68B5E3" : "#3B82B0"
                                        var terraceGlassCol = dark ? "#76BD82" : "#3E874B"

                                        // 5а. Северный стеклянный фасад (панорамные окна + остекление террасы)
                                        ctx.lineWidth = 4.8
                                        ctx.lineCap = "round"
                                        ctx.strokeStyle = glassCol
                                        ctx.beginPath()
                                        ctx.moveTo(x0 + 16, y0 + 2)
                                        ctx.lineTo(xSplitTop - 6, y0 + 2)
                                        ctx.stroke()

                                        ctx.strokeStyle = terraceGlassCol
                                        ctx.beginPath()
                                        ctx.moveTo(xSplitTop + 6, y0 + 2)
                                        ctx.lineTo(xW - 16, y0 + 2)
                                        ctx.stroke()
                                        ctx.beginPath()
                                        ctx.moveTo(xW - 2, y0 + 16)
                                        ctx.lineTo(xW - 2, yNorthRow - 8)
                                        ctx.stroke()

                                        // Импосты стеклопакетов по северному фасаду
                                        ctx.fillStyle = dark ? "#2C2723" : "#8F8274"
                                        for (var mi = 1; mi < 8; ++mi) {
                                            var mx = x0 + (rw * mi) / 8
                                            ctx.fillRect(mx - 2.5, y0, 5, 7)
                                        }

                                        // 5б. Наружные капитальные стены (запад, восток бара, юг со входом справа)
                                        ctx.lineWidth = 5.0
                                        ctx.strokeStyle = wallCol
                                        // Западная стена
                                        ctx.beginPath()
                                        ctx.moveTo(x0 + 2, y0 + 14)
                                        ctx.lineTo(x0 + 2, yH - 14)
                                        ctx.stroke()
                                        // Восточная глухая стена за баром и входом
                                        ctx.beginPath()
                                        ctx.moveTo(xW - 2, yNorthRow + 4)
                                        ctx.lineTo(xW - 2, yH - 14)
                                        ctx.stroke()
                                        // Южная стена до входной группы (слева) и после входной группы (справа)
                                        ctx.beginPath()
                                        ctx.moveTo(x0 + 14, yH - 2)
                                        ctx.lineTo(entryCenterX - doorLeaf - 5, yH - 2)
                                        ctx.moveTo(entryCenterX + doorLeaf + 5, yH - 2)
                                        ctx.lineTo(xW - 14, yH - 2)
                                        ctx.stroke()

                                        // 5в. Внутренние перегородки с широкими архитектурными проходами
                                        ctx.lineWidth = 3.5
                                        ctx.strokeStyle = dark ? "#403830" : "#B4A899"

                                        // Перегородка между Панорамными окнами и Террасой (с проходом)
                                        ctx.beginPath()
                                        ctx.moveTo(xSplitTop, y0 + 5)
                                        ctx.lineTo(xSplitTop, y0 + 78)
                                        ctx.moveTo(xSplitTop, y0 + 152)
                                        ctx.lineTo(xSplitTop, yNorthRow)
                                        ctx.stroke()

                                        // Балюстрада между верхними зонами и Основным залом / Тихой нишей / Баром
                                        ctx.beginPath()
                                        ctx.moveTo(x0 + 5, yNorthRow)
                                        ctx.lineTo(xQuietWall, yNorthRow)
                                        ctx.moveTo(xQuietWall + 46, yNorthRow)
                                        ctx.lineTo(xSplitTop + 10, yNorthRow)
                                        ctx.moveTo(xSplitTop + 124, yNorthRow)
                                        ctx.lineTo(xBar - 28, yNorthRow)
                                        ctx.moveTo(xBar + 58, yNorthRow)
                                        ctx.lineTo(xW - 5, yNorthRow)
                                        ctx.stroke()

                                        // Акустическая перегородка Тихой ниши (M4) с уютным проходом из Основного зала
                                        ctx.lineWidth = 3.6
                                        ctx.strokeStyle = dark ? "#4B4239" : "#ABA092"
                                        ctx.beginPath()
                                        ctx.moveTo(xQuietWall, yNorthRow)
                                        ctx.lineTo(xQuietWall, yNorthRow + 68)
                                        ctx.moveTo(xQuietWall, ySouthRow - 68)
                                        ctx.lineTo(xQuietWall, ySouthRow)
                                        ctx.stroke()

                                        // Звукоизолированные стены двух VIP-лож (отдельный вход в VIP-1 и VIP-2 напрямую из Основного зала!)
                                        ctx.lineWidth = 4.4
                                        ctx.strokeStyle = dark ? "#654B3C" : "#A98975"
                                        ctx.beginPath()
                                        // Северная стена VIP-1: глухая вдоль Тихой ниши (14..236), отдельный дверной проём в Основной зал (x: 242..288)
                                        ctx.moveTo(x0 + 5, ySouthRow)
                                        ctx.lineTo(242, ySouthRow)
                                        ctx.moveTo(288, ySouthRow)
                                        ctx.lineTo(xVipSplit, ySouthRow)
                                        // Северная стена VIP-2 с отдельным дверным проёмом из Основного зала (x: 516..562)
                                        ctx.lineTo(516, ySouthRow)
                                        ctx.moveTo(562, ySouthRow)
                                        ctx.lineTo(xVipRight, ySouthRow)
                                        // Восточная капитальная стена VIP-2 (отделяет VIP-2 от M3)
                                        ctx.lineTo(xVipRight, yH - 5)
                                        ctx.stroke()

                                        // Лёгкие дуги приватных дверей VIP-1 и VIP-2 (открываются внутрь лож, не перекрывая текст и столы)
                                        ctx.save()
                                        ctx.strokeStyle = dark ? "rgba(217, 126, 74, 0.36)" : "rgba(169, 137, 117, 0.55)"
                                        ctx.lineWidth = 1.2
                                        ctx.beginPath()
                                        ctx.moveTo(242, ySouthRow); ctx.lineTo(242, ySouthRow + 24)
                                        ctx.arc(242, ySouthRow, 24, Math.PI * 0.5, 0, true)
                                        ctx.stroke()
                                        ctx.beginPath()
                                        ctx.moveTo(516, ySouthRow); ctx.lineTo(516, ySouthRow + 24)
                                        ctx.arc(516, ySouthRow, 24, Math.PI * 0.5, 0, true)
                                        ctx.stroke()
                                        ctx.restore()

                                        // РАЗДВИЖНАЯ ЗВУКОИЗОЛЯЦИОННАЯ ПЕРЕГОРОДКА МЕЖДУ VIP-1 И VIP-2 (пунктир + направляющие)
                                        ctx.save()
                                        // Тонкие боковые направляющие трека раздвижной двери
                                        ctx.strokeStyle = dark ? "rgba(217, 126, 74, 0.28)" : "rgba(169, 137, 117, 0.35)"
                                        ctx.lineWidth = 1.0
                                        ctx.beginPath()
                                        ctx.moveTo(xVipSplit - 4, ySouthRow + 6); ctx.lineTo(xVipSplit - 4, yH - 6)
                                        ctx.moveTo(xVipSplit + 4, ySouthRow + 6); ctx.lineTo(xVipSplit + 4, yH - 6)
                                        ctx.stroke()

                                        // Основной пунктир раздвижной звукоизоляционной перегородки
                                        ctx.strokeStyle = dark ? "#C88255" : "#A6653E"
                                        ctx.lineWidth = 3.0
                                        ctx.lineCap = "round"
                                        for (var dy = ySouthRow + 12; dy < yH - 14; dy += 18) {
                                            ctx.beginPath()
                                            ctx.moveTo(xVipSplit, dy)
                                            ctx.lineTo(xVipSplit, Math.min(yH - 12, dy + 10))
                                            ctx.stroke()
                                        }
                                        // Маркер-ручки раздвижных створок в центре перегородки
                                        ctx.fillStyle = dark ? "#D97E4A" : "#C06231"
                                        roundedRectPath(xVipSplit - 3.5, (ySouthRow + yH) * 0.5 - 12, 7, 24, 3)
                                        ctx.fill()
                                        ctx.restore()

                                        // Перегородка Контактного бара (с широкими проходами к залу и вестибюлю)
                                        ctx.lineWidth = 2.8
                                        ctx.strokeStyle = dark ? "#3B342E" : "#BFB4A6"
                                        ctx.beginPath()
                                        ctx.moveTo(xBar, yNorthRow)
                                        ctx.lineTo(xBar, yNorthRow + 68)
                                        ctx.moveTo(xBar, ySouthRow - 62)
                                        ctx.lineTo(xBar, ySouthRow + 62)
                                        ctx.stroke()

                                        // Несущие интерьерные колонны на пересечениях осей
                                        var pillars = [
                                            [xSplitTop, yNorthRow],
                                            [xQuietWall, yNorthRow],
                                            [xQuietWall, ySouthRow],
                                            [xVipSplit, ySouthRow],
                                            [xVipRight, ySouthRow],
                                            [xBar, yNorthRow]
                                        ]
                                        ctx.fillStyle = dark ? "#5C5146" : "#8F8173"
                                        for (var pi = 0; pi < pillars.length; ++pi) {
                                            roundedRectPath(pillars[pi][0] - 6, pillars[pi][1] - 6, 12, 12, 3)
                                            ctx.fill()
                                        }

                                        // 6. ДВУСТВОРЧАТАЯ ВХОДНАЯ ГРУППА СПРАВА У БАРА + СТОЙКА ХОСТЕС
                                        ctx.save()
                                        ctx.strokeStyle = dark ? "rgba(217, 126, 74, 0.58)" : "rgba(192, 98, 49, 0.58)"
                                        ctx.lineWidth = 1.4
                                        ctx.beginPath()
                                        ctx.arc(entryCenterX - doorLeaf, yH - 3, doorLeaf, -Math.PI * 0.5, 0, false)
                                        ctx.stroke()
                                        ctx.beginPath()
                                        ctx.arc(entryCenterX + doorLeaf, yH - 3, doorLeaf, -Math.PI, -Math.PI * 0.5, false)
                                        ctx.stroke()

                                        ctx.lineWidth = 2.6
                                        ctx.strokeStyle = dark ? "#D97E4A" : "#C06231"
                                        ctx.beginPath()
                                        ctx.moveTo(entryCenterX - doorLeaf, yH - 3)
                                        ctx.lineTo(entryCenterX - doorLeaf, yH - 3 - doorLeaf)
                                        ctx.moveTo(entryCenterX + doorLeaf, yH - 3)
                                        ctx.lineTo(entryCenterX + doorLeaf, yH - 3 - doorLeaf)
                                        ctx.stroke()
                                        ctx.restore()

                                        // Стойка ресепшн Хостес рядом со входом (встречает гостей на границе вестибюля и зала)
                                        var hostX = xBar + 16
                                        var hostY = yEntryZone + 24
                                        roundedRectPath(hostX, hostY, 46, 20, 5)
                                        ctx.fillStyle = dark ? "#4A3224" : "#C29474"
                                        ctx.fill()
                                        ctx.lineWidth = 1.2
                                        ctx.strokeStyle = dark ? "#8A5E45" : "#8F6548"
                                        ctx.stroke()
                                        // Мини-экран терминала на стойке хостес
                                        ctx.fillStyle = dark ? "#68B5E3" : "#2B6B94"
                                        ctx.fillRect(hostX + 14, hostY + 5, 18, 5)

                                        // 7. ЖИВЫЕ РАСТЕНИЯ В КАДКАХ (ОЛЬХА И ЗЕЛЕНЬ ИНТЕРЬЕРА)
                                        function drawPlanter(px, py, radius) {
                                            ctx.beginPath()
                                            ctx.ellipse(px - radius, py - radius, radius * 2, radius * 2)
                                            ctx.fillStyle = dark ? "#4A3022" : "#C48766"
                                            ctx.fill()
                                            ctx.lineWidth = 1.2
                                            ctx.strokeStyle = dark ? "#241811" : "#8C5D43"
                                            ctx.stroke()

                                            var leaves = 5
                                            for (var li = 0; li < leaves; ++li) {
                                                var ang = (li * Math.PI * 2) / leaves + 0.3
                                                var lx = px + Math.cos(ang) * (radius * 0.42)
                                                var ly = py + Math.sin(ang) * (radius * 0.42)
                                                var lr = radius * 0.56
                                                ctx.beginPath()
                                                ctx.ellipse(lx - lr, ly - lr, lr * 2, lr * 2)
                                                ctx.fillStyle = (li % 2 === 0)
                                                    ? (dark ? "#3F6E44" : "#5D9B63")
                                                    : (dark ? "#548C5A" : "#76B57C")
                                                ctx.fill()
                                            }
                                            ctx.beginPath()
                                            ctx.ellipse(px - radius * 0.35, py - radius * 0.35, radius * 0.7, radius * 0.7)
                                            ctx.fillStyle = dark ? "#6CA872" : "#8CC992"
                                            ctx.fill()
                                        }

                                        drawPlanter(xSplitTop - 22, y0 + 26, 10.5)
                                        drawPlanter(xW - 24, y0 + 26, 11.0)
                                        drawPlanter(xW - 24, yNorthRow - 24, 10.5)
                                        drawPlanter(x0 + 22, ySouthRow - 18, 9.0)
                                        drawPlanter(x0 + 22, yH - 22, 9.0)
                                        drawPlanter(xW - 26, yEntryZone + 26, 10.5)
                                    }
                                }

                                // Архитектурные подписи зон зала (в виртуальных координатах 1120×700)
                                Row {
                                    x: 28
                                    y: 25
                                    spacing: 6
                                    OIcon { name: "waves"; size: 14; iconColor: Theme.isDark ? "#8FC4E6" : "#25587A"; anchors.verticalCenter: parent.verticalCenter }
                                    Text {
                                        text: "ПАНОРАМНЫЕ ОКНА • СВИСЛОЧЬ"
                                        color: Theme.isDark ? "#8FC4E6" : "#25587A"
                                        font.family: Theme.fontFamily; font.pixelSize: 13; font.weight: Font.Bold; font.letterSpacing: 0.6
                                    }
                                }

                                Row {
                                    x: 564
                                    y: 25
                                    spacing: 6
                                    OIcon { name: "leaf"; size: 14; iconColor: Theme.isDark ? "#93CD9C" : "#2D6334"; anchors.verticalCenter: parent.verticalCenter }
                                    Text {
                                        text: "ОСТЕКЛЁННАЯ ТЕРРАСА С ПЛЕДАМИ"
                                        color: Theme.isDark ? "#93CD9C" : "#2D6334"
                                        font.family: Theme.fontFamily; font.pixelSize: 13; font.weight: Font.Bold; font.letterSpacing: 0.6
                                    }
                                }

                                Row {
                                    x: 28
                                    y: 239
                                    spacing: 5
                                    OIcon { name: "volume-x"; size: 13; iconColor: Theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                                    Text {
                                        text: "ТИХАЯ НИША"
                                        color: Theme.textSecondary
                                        font.family: Theme.fontFamily; font.pixelSize: 13; font.weight: Font.Bold; font.letterSpacing: 0.6
                                    }
                                }

                                Text {
                                    x: 254
                                    y: 239
                                    text: "ОСНОВНОЙ ЗАЛ"
                                    color: Theme.textMuted
                                    font.family: Theme.fontFamily; font.pixelSize: 13; font.weight: Font.Bold; font.letterSpacing: 0.6
                                }

                                Row {
                                    x: 856
                                    y: 239
                                    spacing: 5
                                    OIcon { name: "wine"; size: 13; iconColor: Theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                                    Text {
                                        text: "КОНТАКТНЫЙ БАР"
                                        color: Theme.textSecondary
                                        font.family: Theme.fontFamily; font.pixelSize: 13; font.weight: Font.Bold; font.letterSpacing: 0.6
                                    }
                                }

                                Row {
                                    x: 28
                                    y: 468
                                    spacing: 5
                                    OIcon { name: "flame"; size: 14; iconColor: Theme.accent; anchors.verticalCenter: parent.verticalCenter }
                                    Text {
                                        text: "VIP-1 • КАМИН"
                                        color: Theme.accent
                                        font.family: Theme.fontFamily; font.pixelSize: 13; font.weight: Font.Bold; font.letterSpacing: 0.5
                                    }
                                }

                                Row {
                                    x: 310
                                    y: 468
                                    spacing: 5
                                    OIcon { name: "crown"; size: 14; iconColor: Theme.vipGold; anchors.verticalCenter: parent.verticalCenter }
                                    Text {
                                        text: "VIP-2 • БАНКЕТ"
                                        color: Theme.vipGold
                                        font.family: Theme.fontFamily; font.pixelSize: 13; font.weight: Font.Bold; font.letterSpacing: 0.5
                                    }
                                }

                                // Маркер входной группы справа внизу у Контактного бара
                                Rectangle {
                                    x: 956 - width * 0.5
                                    y: 666
                                    width: entryBadgeTxt.implicitWidth + 14
                                    height: 20
                                    radius: 10
                                    color: Theme.isDark ? Qt.alpha("#1B1815", 0.94) : Qt.alpha("#FFFFFF", 0.94)
                                    border.width: 1
                                    border.color: Qt.alpha(Theme.accent, 0.55)

                                    Text {
                                        id: entryBadgeTxt
                                        anchors.centerIn: parent
                                        text: "▲ ВХОД • ХОСТЕС"
                                        color: Theme.accent
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 11
                                        font.weight: Font.Bold
                                        font.letterSpacing: 0.5
                                    }
                                }

                                // Сетка привязки конструктора (только в режиме редактирования)
                                Repeater {
                                    model: root.editMode ? 9 : 0
                                    delegate: Rectangle {
                                        x: ((index + 1) / 10.0) * root.sceneW
                                        width: 1
                                        height: root.sceneH
                                        color: Qt.alpha(Theme.accent, 0.14)
                                    }
                                }

                                // ====================================================
                                // СТОЛЫ ЗАЛА — ИЗОТРОПНАЯ МЕБЕЛЬ + ТЕПЛОКАРТА + ПРОГРЕСС ВИЗИТА
                                // ====================================================
                                Repeater {
                                    model: root.floorModel

                                    delegate: Item {
                                        id: tableItem
                                        objectName: "floorTable_" + model.tableId
                                        readonly property int tblId: model.tableId
                                        readonly property string tblCode: model.code
                                        readonly property string tblZone: model.zoneName
                                        readonly property string tblShape: model.shape
                                        readonly property int tblCapacity: model.capacity
                                        readonly property bool tblHasSofa: model.hasSofa
                                        readonly property int tblOccupancy: model.occupancy
                                        readonly property double tblRating: model.rating
                                        readonly property string tblGuestBadge: model.guestBadge
                                        readonly property string tblFreeWindow: model.freeWindowText
                                        readonly property bool tblSelected: model.isSelected
                                        readonly property bool tblMatchesFilter: model.matchesFilter
                                        readonly property bool tblSearchMatch: model.isSearchMatch
                                        readonly property double tblRevenueMajor: model.dayRevenueMajor
                                        readonly property string tblRevenueText: model.dayRevenueText
                                        readonly property int tblBookingsCount: model.dayBookingsCount
                                        readonly property double tblHeatRatio: model.heatRatio
                                        readonly property double tblVisitProgress: model.visitProgressRatio
                                        readonly property string tblActiveInterval: model.activeIntervalText
                                        readonly property int tblActiveParty: model.activePartySize
                                        readonly property string tblActiveOccasion: model.activeOccasion

                                        readonly property bool isRoundTbl: tblShape === "round"
                                        readonly property bool isBarTbl: tblShape === "bar"
                                        readonly property bool isSofaTbl: tblShape === "booth" || tblHasSofa

                                        // Круглые столы ВСЕГДА имеют строго равные стороны (calcW === calcH)
                                        readonly property real roundSide: Math.max(140, Math.min(176, Math.round(root.sceneH * Math.max(0.20, model.heightRatio))))
                                        readonly property real calcW: isRoundTbl
                                            ? roundSide
                                            : Math.max(134, Math.min(264, Math.round(root.sceneW * model.widthRatio)))
                                        readonly property real calcH: isRoundTbl
                                            ? roundSide
                                            : Math.max(106, Math.min(156, Math.round(root.sceneH * model.heightRatio)))

                                        readonly property real targetX: Math.max(18, Math.min(root.sceneW - calcW - 18, model.planX * root.sceneW - calcW * 0.5))
                                        readonly property real targetY: Math.max(42, Math.min(root.sceneH - calcH - 18, model.planY * root.sceneH - calcH * 0.5))

                                        // Равные поля вокруг круглых столов гарантируют идеальную окружность столешницы (tw === th)
                                        readonly property real padLeft: isRoundTbl ? 19 : (isBarTbl ? 22 : ((tblCapacity >= 6) ? 17 : 6))
                                        readonly property real padRight: isRoundTbl ? 19 : (isBarTbl ? 6 : ((tblCapacity >= 6) ? 17 : 6))
                                        readonly property real padTop: isRoundTbl ? 19 : (isBarTbl ? 6 : 18)
                                        readonly property real padBottom: isRoundTbl ? 19 : (isBarTbl ? 6 : 18)

                                        width: calcW
                                        height: calcH
                                        x: targetX
                                        y: targetY
                                        z: dragArea.drag.active ? 30 : (dragArea.containsMouse ? 25 : (tblSearchMatch ? 15 : (tblSelected ? 10 : 2)))
                                        opacity: tblMatchesFilter ? 1.0 : 0.22
                                        scale: dragArea.pressed && !root.editMode ? 0.975 : ((dragArea.containsMouse && !root.editMode) ? 1.028 : 1.0)

                                        Behavior on opacity { NumberAnimation { duration: 150 } }
                                        Behavior on scale { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }

                                        readonly property color heatAccentColor: {
                                            if (tblHeatRatio >= 0.75) return "#F28B30"
                                            if (tblHeatRatio >= 0.40) return "#E0B445"
                                            if (tblHeatRatio > 0.0)   return "#5CA4A9"
                                            return Theme.textMuted
                                        }

                                        readonly property color heatFillColor: {
                                            if (Theme.isDark) {
                                                if (tblHeatRatio >= 0.75) return "#422413"
                                                if (tblHeatRatio >= 0.40) return "#382D16"
                                                if (tblHeatRatio > 0.0)   return "#1B2E31"
                                                return "#211F1D"
                                            } else {
                                                if (tblHeatRatio >= 0.75) return "#FCE2CC"
                                                if (tblHeatRatio >= 0.40) return "#FBF0D1"
                                                if (tblHeatRatio > 0.0)   return "#DFF0F2"
                                                return "#EDE8E0"
                                            }
                                        }

                                        readonly property color statusAccent: {
                                            if (root.heatmapMode) return heatAccentColor
                                            if (tblOccupancy === 2) return Theme.statusSeated
                                            if (tblOccupancy === 1) return Theme.statusBooked
                                            return Theme.statusFree
                                        }

                                        readonly property color statusFill: {
                                            if (root.heatmapMode) return heatFillColor
                                            if (tblOccupancy === 2) return Theme.statusSeatedBg
                                            if (tblOccupancy === 1) return Theme.statusBookedBg
                                            return Theme.statusFreeBg
                                        }

                                        Connections {
                                            target: root.floorModel
                                            function onDataChanged() {
                                                if (!dragArea.drag.active) {
                                                    tableItem.x = tableItem.targetX
                                                    tableItem.y = tableItem.targetY
                                                }
                                                furnitureCanvas.requestPaint()
                                            }
                                        }

                                        Connections {
                                            target: Theme
                                            function onIsDarkChanged() { furnitureCanvas.requestPaint() }
                                        }

                                        Connections {
                                            target: root
                                            function onHeatmapModeChanged() { furnitureCanvas.requestPaint() }
                                        }

                                        onTargetXChanged: if (!dragArea.drag.active) x = targetX
                                        onTargetYChanged: if (!dragArea.drag.active) y = targetY
                                        onWidthChanged: furnitureCanvas.requestPaint()
                                        onHeightChanged: furnitureCanvas.requestPaint()
                                        onTblOccupancyChanged: furnitureCanvas.requestPaint()
                                        onTblSelectedChanged: furnitureCanvas.requestPaint()
                                        onTblSearchMatchChanged: furnitureCanvas.requestPaint()
                                        onTblCapacityChanged: furnitureCanvas.requestPaint()
                                        onTblShapeChanged: furnitureCanvas.requestPaint()
                                        onTblHasSofaChanged: furnitureCanvas.requestPaint()
                                        onTblHeatRatioChanged: furnitureCanvas.requestPaint()

                                        Canvas {
                                            id: furnitureCanvas
                                            anchors.fill: parent
                                            antialiasing: true
                                            renderStrategy: Canvas.Cooperative

                                            readonly property bool isHovered: dragArea.containsMouse
                                            onIsHoveredChanged: requestPaint()

                                            onPaint: {
                                                var ctx = getContext("2d")
                                                ctx.reset()
                                                var w = width
                                                var h = height
                                                if (w < 20 || h < 20) return

                                                var dark = Theme.isDark
                                                var chairSeatCol = dark ? "#3A342E" : "#D6CBBF"
                                                var chairBackCol = dark ? "#5C5147" : "#9E9082"
                                                var chairStroke  = dark ? "#24201C" : "#87796B"
                                                var sofaSeatCol  = dark ? "#5A3827" : "#D8A484"
                                                var sofaBackCol  = dark ? "#9E5A36" : "#B8663A"
                                                var sofaStroke   = dark ? "#2A1B13" : "#8C4D2A"
                                                var shadowCol    = dark ? "rgba(0,0,0,0.45)" : "rgba(40,30,20,0.16)"

                                                function drawRoundedRect(x, y, rw, rh, r) {
                                                    var rr = Math.min(r, rw * 0.5, rh * 0.5)
                                                    ctx.beginPath()
                                                    ctx.moveTo(x + rr, y)
                                                    ctx.lineTo(x + rw - rr, y)
                                                    ctx.quadraticCurveTo(x + rw, y, x + rw, y + rr)
                                                    ctx.lineTo(x + rw, y + rh - rr)
                                                    ctx.quadraticCurveTo(x + rw, y + rh, x + rw - rr, y + rh)
                                                    ctx.lineTo(x + rr, y + rh)
                                                    ctx.quadraticCurveTo(x, y + rh, x, y + rh - rr)
                                                    ctx.lineTo(x, y + rr)
                                                    ctx.quadraticCurveTo(x, y, x + rr, y)
                                                    ctx.closePath()
                                                }

                                                function drawChair(cx, cy, angleRad, sw, sd) {
                                                    ctx.save()
                                                    ctx.translate(cx, cy)
                                                    ctx.rotate(angleRad)
                                                    drawRoundedRect(-sw * 0.5, -sd * 0.5, sw, sd * 0.78, 4.5)
                                                    ctx.fillStyle = chairSeatCol
                                                    ctx.fill()
                                                    ctx.lineWidth = 1.2
                                                    ctx.strokeStyle = chairStroke
                                                    ctx.stroke()

                                                    ctx.beginPath()
                                                    ctx.moveTo(-sw * 0.52, sd * 0.14)
                                                    ctx.quadraticCurveTo(0, sd * 0.58, sw * 0.52, sd * 0.14)
                                                    ctx.lineTo(sw * 0.46, sd * 0.44)
                                                    ctx.quadraticCurveTo(0, sd * 0.84, -sw * 0.46, sd * 0.44)
                                                    ctx.closePath()
                                                    ctx.fillStyle = chairBackCol
                                                    ctx.fill()
                                                    ctx.strokeStyle = chairStroke
                                                    ctx.stroke()
                                                    ctx.restore()
                                                }

                                                function drawBarStool(cx, cy) {
                                                    ctx.save()
                                                    ctx.beginPath()
                                                    ctx.ellipse(cx - 9.5, cy - 9.5, 19, 19)
                                                    ctx.strokeStyle = dark ? "#685D52" : "#9E9183"
                                                    ctx.lineWidth = 1.2
                                                    ctx.stroke()

                                                    ctx.beginPath()
                                                    ctx.ellipse(cx - 7.0, cy - 7.0, 14, 14)
                                                    ctx.fillStyle = chairSeatCol
                                                    ctx.fill()
                                                    ctx.strokeStyle = chairStroke
                                                    ctx.stroke()

                                                    ctx.beginPath()
                                                    ctx.arc(cx, cy, 8.2, Math.PI * 0.62, Math.PI * 1.38, false)
                                                    ctx.lineWidth = 2.8
                                                    ctx.strokeStyle = chairBackCol
                                                    ctx.stroke()
                                                    ctx.restore()
                                                }

                                                function drawSofaBench(bx, by, bw, bh, isTop, cushions) {
                                                    ctx.save()
                                                    drawRoundedRect(bx, by, bw, bh, 5)
                                                    ctx.fillStyle = sofaSeatCol
                                                    ctx.fill()
                                                    ctx.lineWidth = 1.2
                                                    ctx.strokeStyle = sofaStroke
                                                    ctx.stroke()

                                                    var backH = Math.max(4.5, bh * 0.36)
                                                    var backY = isTop ? by : (by + bh - backH)
                                                    drawRoundedRect(bx, backY, bw, backH, 3.5)
                                                    ctx.fillStyle = sofaBackCol
                                                    ctx.fill()

                                                    var armW = 5.5
                                                    drawRoundedRect(bx, by, armW, bh, 2.5)
                                                    ctx.fill()
                                                    drawRoundedRect(bx + bw - armW, by, armW, bh, 2.5)
                                                    ctx.fill()

                                                    ctx.strokeStyle = sofaStroke
                                                    ctx.lineWidth = 1.1
                                                    var n = Math.max(2, cushions)
                                                    for (var i = 1; i < n; ++i) {
                                                        var sx = bx + armW + ((bw - armW * 2) * i) / n
                                                        ctx.beginPath()
                                                        ctx.moveTo(sx, isTop ? (by + backH) : by)
                                                        ctx.lineTo(sx, isTop ? (by + bh) : (by + bh - backH))
                                                        ctx.stroke()
                                                    }
                                                    ctx.restore()
                                                }

                                                var tx = tableItem.padLeft
                                                var ty = tableItem.padTop
                                                var tw = Math.max(48, w - tableItem.padLeft - tableItem.padRight)
                                                var th = Math.max(48, h - tableItem.padTop - tableItem.padBottom)
                                                var cx = tx + tw * 0.5
                                                var cy = ty + th * 0.5
                                                var cap = Math.max(1, tableItem.tblCapacity)

                                                // 1. МЕБЕЛЬ ВОКРУГ СТОЛА
                                                if (tableItem.isBarTbl) {
                                                    var stools = Math.min(4, Math.max(1, cap))
                                                    for (var si = 0; si < stools; ++si) {
                                                        var sy = ty + th * ((si + 0.5) / stools)
                                                        drawBarStool(tx - 10.5, sy)
                                                    }
                                                } else if (tableItem.isRoundTbl) {
                                                    var nChairs = Math.min(8, Math.max(2, cap))
                                                    var radCircle = Math.min(tw, th) * 0.5
                                                    for (var ci = 0; ci < nChairs; ++ci) {
                                                        var ang = (nChairs === 2)
                                                            ? (ci === 0 ? Math.PI : 0)
                                                            : ((ci * 2 * Math.PI / nChairs) - Math.PI * 0.75)
                                                        var chX = cx + Math.cos(ang) * (radCircle + 6.0)
                                                        var chY = cy + Math.sin(ang) * (radCircle + 6.0)
                                                        drawChair(chX, chY, ang - Math.PI * 0.5, nChairs <= 4 ? 25 : 21, 13)
                                                    }
                                                } else if (tableItem.isSofaTbl) {
                                                    var hasEnds = (cap >= 6)
                                                    var mainSeats = hasEnds ? Math.max(2, cap - 2) : cap
                                                    var topCush = Math.max(2, Math.ceil(mainSeats / 2))
                                                    var botCush = Math.max(2, Math.floor(mainSeats / 2))
                                                    var sofaW = tw * 0.86
                                                    var sofaX = cx - sofaW * 0.5

                                                    drawSofaBench(sofaX, 2, sofaW, 15, true, topCush)
                                                    drawSofaBench(sofaX, h - 17, sofaW, 15, false, botCush)

                                                    if (hasEnds) {
                                                        drawChair(tx - 6.5, cy, Math.PI * 0.5, 25, 13)
                                                        drawChair(tx + tw + 6.5, cy, -Math.PI * 0.5, 25, 13)
                                                    }
                                                } else {
                                                    var hasHeadChairs = (cap >= 6)
                                                    var edgeCap = hasHeadChairs ? (cap - 2) : cap
                                                    var topN = Math.max(1, Math.ceil(edgeCap / 2))
                                                    var botN = Math.max(1, Math.floor(edgeCap / 2))
                                                    var chairW = Math.min(28, Math.max(19, (tw - 18) / Math.max(topN, botN) - 8))

                                                    for (var ti = 0; ti < topN; ++ti) {
                                                        var tcx = tx + tw * ((ti + 0.5) / topN)
                                                        drawChair(tcx, ty - 6.5, Math.PI, chairW, 13)
                                                    }
                                                    if (cap > 1) {
                                                        for (var bi = 0; bi < botN; ++bi) {
                                                            var bcx = tx + tw * ((bi + 0.5) / botN)
                                                            drawChair(bcx, ty + th + 6.5, 0, chairW, 13)
                                                        }
                                                    }
                                                    if (hasHeadChairs) {
                                                        drawChair(tx - 6.5, cy, Math.PI * 0.5, 25, 13)
                                                        drawChair(tx + tw + 6.5, cy, -Math.PI * 0.5, 25, 13)
                                                    }
                                                }

                                                // 2. ТЕНЬ ПОД СТОЛЕШНИЦЕЙ
                                                ctx.save()
                                                ctx.fillStyle = shadowCol
                                                if (tableItem.isRoundTbl) {
                                                    var diam = Math.min(tw, th)
                                                    var rx0 = cx - diam * 0.5
                                                    var ry0 = cy - diam * 0.5
                                                    ctx.beginPath()
                                                    ctx.ellipse(rx0, ry0 + 3.5, diam, diam)
                                                    ctx.fill()
                                                } else {
                                                    drawRoundedRect(tx, ty + 3.5, tw, th, tableItem.isBarTbl ? 9 : 12)
                                                    ctx.fill()
                                                }
                                                ctx.restore()

                                                // 3. СТОЛЕШНИЦА С ОСВЕЩЕНИЕМ И ФАСКОЙ
                                                var baseFill = furnitureCanvas.isHovered
                                                    ? Qt.lighter(tableItem.statusFill, dark ? 1.18 : 1.04)
                                                    : tableItem.statusFill
                                                var centerGlow = Qt.lighter(baseFill, dark ? 1.28 : 1.06)
                                                var rimColor = (tableItem.tblSelected || tableItem.tblSearchMatch)
                                                    ? (tableItem.tblSearchMatch ? "#F5B841" : Theme.accent)
                                                    : tableItem.statusAccent

                                                var grad = ctx.createRadialGradient(cx, cy - th * 0.12, 5, cx, cy, Math.max(tw, th) * 0.65)
                                                grad.addColorStop(0.0, centerGlow)
                                                grad.addColorStop(1.0, baseFill)

                                                if (tableItem.isRoundTbl) {
                                                    var d = Math.min(tw, th)
                                                    var ox = cx - d * 0.5
                                                    var oy = cy - d * 0.5

                                                    ctx.beginPath()
                                                    ctx.ellipse(ox, oy, d, d)
                                                    ctx.fillStyle = grad
                                                    ctx.fill()
                                                    ctx.lineWidth = (tableItem.tblSelected || tableItem.tblSearchMatch) ? 2.8 : 1.8
                                                    ctx.strokeStyle = rimColor
                                                    ctx.stroke()

                                                    ctx.beginPath()
                                                    ctx.ellipse(ox + 5, oy + 5, Math.max(10, d - 10), Math.max(10, d - 10))
                                                    ctx.lineWidth = 1.1
                                                    ctx.strokeStyle = dark ? "rgba(255,248,238,0.10)" : "rgba(40,30,20,0.08)"
                                                    ctx.stroke()

                                                    if (tableItem.tblSelected || tableItem.tblSearchMatch) {
                                                        ctx.beginPath()
                                                        ctx.ellipse(ox - 4.5, oy - 4.5, d + 9, d + 9)
                                                        ctx.lineWidth = tableItem.tblSearchMatch ? 2.8 : 2.0
                                                        ctx.strokeStyle = tableItem.tblSearchMatch ? "#F5B841" : Qt.alpha(Theme.accent, 0.72)
                                                        ctx.stroke()
                                                    }
                                                } else {
                                                    var rad = tableItem.isBarTbl ? 9 : 12
                                                    drawRoundedRect(tx, ty, tw, th, rad)
                                                    ctx.fillStyle = grad
                                                    ctx.fill()
                                                    ctx.lineWidth = (tableItem.tblSelected || tableItem.tblSearchMatch) ? 2.8 : 1.8
                                                    ctx.strokeStyle = rimColor
                                                    ctx.stroke()

                                                    drawRoundedRect(tx + 4.5, ty + 4.5, Math.max(12, tw - 9), Math.max(12, th - 9), Math.max(5, rad - 3.5))
                                                    ctx.lineWidth = 1.1
                                                    ctx.strokeStyle = dark ? "rgba(255,248,238,0.10)" : "rgba(40,30,20,0.08)"
                                                    ctx.stroke()

                                                    if (!root.heatmapMode && tableItem.tblOccupancy === 2 && tableItem.tblVisitProgress > 0.01) {
                                                        var progTrackW = Math.max(20, tw - 22)
                                                        var progX = tx + 11
                                                        var progY = ty + th - 6
                                                        ctx.beginPath()
                                                        ctx.moveTo(progX, progY)
                                                        ctx.lineTo(progX + progTrackW, progY)
                                                        ctx.lineWidth = 2.5
                                                        ctx.strokeStyle = dark ? "rgba(255,255,255,0.12)" : "rgba(0,0,0,0.10)"
                                                        ctx.stroke()

                                                        ctx.beginPath()
                                                        ctx.moveTo(progX, progY)
                                                        ctx.lineTo(progX + progTrackW * tableItem.tblVisitProgress, progY)
                                                        ctx.lineWidth = 2.8
                                                        ctx.strokeStyle = Theme.statusSeated
                                                        ctx.stroke()
                                                    }

                                                    if (tableItem.tblSelected || tableItem.tblSearchMatch) {
                                                        drawRoundedRect(tx - 4.5, ty - 4.5, tw + 9, th + 9, rad + 3.5)
                                                        ctx.lineWidth = tableItem.tblSearchMatch ? 2.8 : 2.0
                                                        ctx.strokeStyle = tableItem.tblSearchMatch ? "#F5B841" : Qt.alpha(Theme.accent, 0.72)
                                                        ctx.stroke()
                                                    }
                                                }
                                            }
                                        }

                                        // Контент столешницы (чёткие подписи «2 чел.» / «4 чел.» без путаницы с часами)
                                        Item {
                                            id: tableSurface
                                            anchors.fill: parent
                                            anchors.leftMargin: tableItem.padLeft
                                            anchors.rightMargin: tableItem.padRight
                                            anchors.topMargin: tableItem.padTop
                                            anchors.bottomMargin: tableItem.padBottom

                                            // Вёрстка для круглых столов (центрированная внутри окружности)
                                            ColumnLayout {
                                                visible: tableItem.isRoundTbl
                                                anchors.centerIn: parent
                                                width: Math.max(64, tableSurface.width * 0.84)
                                                spacing: 3

                                                Row {
                                                    Layout.alignment: Qt.AlignHCenter
                                                    spacing: 4

                                                    Text {
                                                        text: tableItem.tblCode
                                                        color: Theme.textPrimary
                                                        font.family: Theme.fontFamily
                                                        font.pixelSize: 16
                                                        font.weight: Font.Bold
                                                        anchors.verticalCenter: parent.verticalCenter
                                                    }

                                                    Text {
                                                        text: "• " + tableItem.tblCapacity + " чел."
                                                        color: Theme.textSecondary
                                                        font.family: Theme.fontFamily
                                                        font.pixelSize: 12
                                                        font.weight: Font.Medium
                                                        anchors.verticalCenter: parent.verticalCenter
                                                    }
                                                }

                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 4

                                                    Item { Layout.fillWidth: true }

                                                    Rectangle {
                                                        width: 7
                                                        height: 7
                                                        radius: 3.5
                                                        color: tableItem.statusAccent
                                                    }

                                                    Text {
                                                        Layout.maximumWidth: Math.max(48, tableSurface.width * 0.72)
                                                        text: {
                                                            if (root.heatmapMode) return tableItem.tblRevenueText.split(" ")[0]
                                                            if (tableItem.tblOccupancy === 2) return tableItem.tblGuestBadge.length > 0 ? tableItem.tblGuestBadge : "Занят"
                                                            if (tableItem.tblOccupancy === 1) return tableItem.tblGuestBadge.length > 0 ? tableItem.tblGuestBadge : "Бронь"
                                                            return tableItem.tblFreeWindow.replace("свободен ", "своб. ")
                                                        }
                                                        color: tableItem.statusAccent
                                                        font.family: Theme.fontFamily
                                                        font.pixelSize: 12
                                                        font.weight: Font.Bold
                                                        elide: Text.ElideRight
                                                    }

                                                    Item { Layout.fillWidth: true }
                                                }

                                                Row {
                                                    visible: !root.heatmapMode && tableItem.tblRating > 0
                                                    Layout.alignment: Qt.AlignHCenter
                                                    spacing: 3
                                                    OIcon {
                                                        name: "star"
                                                        size: 11
                                                        iconColor: Theme.accent
                                                        anchors.verticalCenter: parent.verticalCenter
                                                    }
                                                    Text {
                                                        text: tableItem.tblRating.toFixed(1)
                                                        color: Theme.accent
                                                        font.family: Theme.fontFamily
                                                        font.pixelSize: 11
                                                        font.weight: Font.Bold
                                                    }
                                                }
                                            }

                                            // Вёрстка для прямоугольных, VIP-лож и барных столиков
                                            ColumnLayout {
                                                visible: !tableItem.isRoundTbl
                                                anchors.fill: parent
                                                anchors.leftMargin: tableItem.isBarTbl ? 8 : 11
                                                anchors.rightMargin: tableItem.isBarTbl ? 8 : 11
                                                anchors.topMargin: 9
                                                anchors.bottomMargin: 10
                                                spacing: 2

                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 4

                                                    Text {
                                                        text: tableItem.tblCode
                                                        color: Theme.textPrimary
                                                        font.family: Theme.fontFamily
                                                        font.pixelSize: 16
                                                        font.weight: Font.Bold
                                                    }

                                                    Text {
                                                        Layout.fillWidth: true
                                                        Layout.minimumWidth: 0
                                                        text: "• " + tableItem.tblCapacity + " чел."
                                                        color: Theme.textSecondary
                                                        font.family: Theme.fontFamily
                                                        font.pixelSize: 13
                                                        font.weight: Font.Medium
                                                        elide: Text.ElideRight
                                                    }

                                                    Row {
                                                        visible: !root.heatmapMode && tableItem.tblRating > 0 && !tableItem.isBarTbl
                                                        spacing: 3
                                                        OIcon {
                                                            name: "star"
                                                            size: 12
                                                            iconColor: Theme.accent
                                                            anchors.verticalCenter: parent.verticalCenter
                                                        }
                                                        Text {
                                                            text: tableItem.tblRating.toFixed(1)
                                                            color: Theme.accent
                                                            font.family: Theme.fontFamily
                                                            font.pixelSize: 12
                                                            font.weight: Font.Bold
                                                        }
                                                    }
                                                }

                                                Item { Layout.fillHeight: true }

                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    spacing: 5

                                                    Rectangle {
                                                        width: 7
                                                        height: 7
                                                        radius: 3.5
                                                        color: tableItem.statusAccent
                                                    }

                                                    Text {
                                                        Layout.fillWidth: true
                                                        Layout.minimumWidth: 0
                                                        text: {
                                                            if (root.heatmapMode) {
                                                                if (tableItem.isBarTbl) {
                                                                    return tableItem.tblRevenueText.split(" ")[0]
                                                                }
                                                                return tableItem.tblRevenueText
                                                            }
                                                            if (tableItem.tblOccupancy === 2) return tableItem.tblGuestBadge.length > 0 ? tableItem.tblGuestBadge : "Занят"
                                                            if (tableItem.tblOccupancy === 1) return tableItem.tblGuestBadge.length > 0 ? tableItem.tblGuestBadge : "Бронь"
                                                            if (tableItem.isBarTbl) return tableItem.tblFreeWindow.replace("свободен ", "своб. ")
                                                            return tableItem.tblFreeWindow
                                                        }
                                                        color: tableItem.statusAccent
                                                        font.family: Theme.fontFamily
                                                        font.pixelSize: tableItem.isBarTbl ? 12 : 13
                                                        font.weight: Font.Bold
                                                        elide: Text.ElideRight
                                                    }
                                                }
                                            }

                                            MouseArea {
                                                id: dragArea
                                                objectName: "floorDragArea_" + tableItem.tblId
                                                anchors.fill: parent
                                                hoverEnabled: true
                                                preventStealing: root.editMode
                                                cursorShape: root.editMode
                                                    ? (drag.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor)
                                                    : Qt.PointingHandCursor

                                                drag.target: root.editMode ? tableItem : null
                                                drag.axis: Drag.XAndYAxis
                                                drag.minimumX: 16
                                                drag.maximumX: Math.max(16, root.sceneW - tableItem.width - 16)
                                                drag.minimumY: 36
                                                drag.maximumY: Math.max(36, root.sceneH - tableItem.height - 16)

                                                property real pressX: 0
                                                property real pressY: 0

                                                onPressed: {
                                                    pressX = tableItem.x
                                                    pressY = tableItem.y
                                                    if (root.editMode) {
                                                        root.tableClicked(tableItem.tblId)
                                                    }
                                                }

                                                onClicked: {
                                                    if (!root.editMode) {
                                                        root.tableClicked(tableItem.tblId)
                                                    }
                                                }

                                                onReleased: {
                                                    if (root.editMode && (Math.abs(tableItem.x - pressX) > 3 || Math.abs(tableItem.y - pressY) > 3)) {
                                                        var normX = (tableItem.x + tableItem.width * 0.5) / root.sceneW
                                                        var normY = (tableItem.y + tableItem.height * 0.5) / root.sceneH
                                                        root.tableMoved(tableItem.tblId, normX, normY)
                                                    } else if (root.editMode) {
                                                        tableItem.x = tableItem.targetX
                                                        tableItem.y = tableItem.targetY
                                                    }
                                                }

                                                onCanceled: {
                                                    tableItem.x = tableItem.targetX
                                                    tableItem.y = tableItem.targetY
                                                }

                                                onDoubleClicked: {
                                                    if (root.editMode) {
                                                        root.editTableRequested(tableItem.tblId)
                                                    }
                                                }
                                            }

                                            // Единый стилизованный OToolTip при наведении на столик
                                            OToolTip {
                                                objectName: "floorTableTip_" + tableItem.tblId
                                                parent: tableSurface
                                                visible: dragArea.containsMouse && !dragArea.pressed && !root.editMode
                                                delay: 350
                                                maxWidth: 320
                                                text: {
                                                    var hdr = "Стол #" + tableItem.tblId + " [" + tableItem.tblCode + "] • " + tableItem.tblZone + " (до " + tableItem.tblCapacity + " чел.)"
                                                    var st = tableItem.tblActiveInterval.length > 0
                                                        ? ("\nСлот: " + tableItem.tblActiveInterval + " • " + tableItem.tblGuestBadge + (tableItem.tblActiveOccasion.length > 0 ? " (" + tableItem.tblActiveOccasion + ")" : ""))
                                                        : ("\nСейчас: " + tableItem.tblFreeWindow)
                                                    var rev = "\nВыручка за день: " + tableItem.tblRevenueText + " • Визитов: " + tableItem.tblBookingsCount
                                                    return hdr + st + rev
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    OEmptyState {
                        anchors.centerIn: parent
                        visible: !!(root.floorModel && root.floorModel.count === 0)
                        iconName: "map"
                        title: "На плане зала пока нет столиков"
                        subtitle: root.isManager
                            ? "Включите «Конструктор» и нажмите «+ Стол», чтобы добавить первый столик"
                            : "Обратитесь к управляющему для настройки схемы зала"
                        z: 12
                    }
                }

                // Вынесенная полоса легенды тепловой карты
                Rectangle {
                    visible: root.heatmapMode
                    Layout.fillWidth: true
                    implicitHeight: 28
                    radius: Theme.rSm
                    color: Theme.surfaceRaised
                    border.width: 1
                    border.color: Theme.border
                    clip: true

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.s2
                        anchors.rightMargin: Theme.s2
                        spacing: 8

                        Text {
                            text: "Выручка:"
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.Bold
                        }
                        Row {
                            spacing: 4
                            Rectangle { width: 8; height: 8; radius: 4; color: Theme.textMuted; anchors.verticalCenter: parent.verticalCenter }
                            Text { text: "0"; color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: 10 }
                        }
                        Row {
                            spacing: 4
                            Rectangle { width: 8; height: 8; radius: 4; color: "#5CA4A9"; anchors.verticalCenter: parent.verticalCenter }
                            Text { text: "Базовая"; color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: 10 }
                        }
                        Row {
                            spacing: 4
                            Rectangle { width: 8; height: 8; radius: 4; color: "#E0B445"; anchors.verticalCenter: parent.verticalCenter }
                            Text { text: "Средняя"; color: Theme.textMuted; font.family: Theme.fontFamily; font.pixelSize: 10 }
                        }
                        Row {
                            spacing: 4
                            Rectangle { width: 8; height: 8; radius: 4; color: "#F28B30"; anchors.verticalCenter: parent.verticalCenter }
                            Text { text: "Лидер"; color: Theme.textPrimary; font.family: Theme.fontFamily; font.pixelSize: 10; font.weight: Font.DemiBold }
                        }
                        Item { Layout.fillWidth: true }
                    }
                }

                // Нижняя интерактивная шкала занятости выбранного столика + встроенный пульт масштаба
                TableTimeline {
                    Layout.fillWidth: true
                    slotModel: root.timelineModel
                    tableId: root.selectedTableId
                    tableCode: root.selectedTableCode
                    showZoomControls: true
                    zoomFactor: root.zoomFactor
                    onSlotClicked: function(mins) {
                        root.slotClicked(mins)
                    }
                    onZoomOutRequested: root.setZoom(root.zoomFactor - 0.1)
                    onZoomResetRequested: root.zoomFactor = 1.0
                    onZoomInRequested: root.setZoom(root.zoomFactor + 0.1)
                }
            }

            // ----------------------------------------------------------------
            // Вкладка 1: Полноэкранная Шахматка дня (все столы × часы работы)
            // ----------------------------------------------------------------
            DayGanttView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                floorModel: root.floorModel
                openMinutes: root.openMinutes
                closeMinutes: root.closeMinutes
                selectedMinutes: root.selectedMinutes
                durationMinutes: root.durationMinutes
                selectedTableId: root.selectedTableId
                isToday: root.isToday
                currentClockMinutes: root.currentClockMinutes
                onTableSelected: function(tId) {
                    root.tableClicked(tId)
                }
                onTableSlotClicked: function(tId, sMins) {
                    root.tableSlotClicked(tId, sMins)
                }
                onReservationRescheduled: function(resId, newTblId, newStartMins, newDurMins) {
                    root.reservationRescheduled(resId, newTblId, newStartMins, newDurMins)
                }
            }
        }
    }
}
