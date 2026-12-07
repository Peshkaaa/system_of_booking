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
    property int liveFeedBadgeCount: 0
    property bool isManager: false
    property int openMinutes: 600
    property int closeMinutes: 1380
    property int selectedMinutes: 1140
    property int durationMinutes: 120
    property bool isToday: false
    property int currentClockMinutes: 0
    property bool showDrawerButton: false
    property real zoomFactor: 1.0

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

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.s3
        spacing: Theme.s2

        // ====================================================================
        // Верхняя панель инструментов зала
        // ====================================================================
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            // Переключатель (2D-План / Шахматка)
            Rectangle {
                radius: Theme.rMd
                color: Theme.surfaceInput
                border.width: 1
                border.color: Theme.borderSubtle
                implicitWidth: viewSwitchRow.implicitWidth + 6
                implicitHeight: 34

                RowLayout {
                    id: viewSwitchRow
                    anchors.centerIn: parent
                    spacing: 4

                    OButton {
                        compact: true
                        variant: root.viewMode === 0 ? "primary" : "ghost"
                        iconName: "map"
                        text: "2D-План"
                        onClicked: root.viewModeChangedRequested(0)
                    }

                    OButton {
                        compact: true
                        variant: root.viewMode === 1 ? "primary" : "ghost"
                        iconName: "gantt"
                        text: "Шахматка"
                        onClicked: root.viewModeChangedRequested(1)
                    }
                }
            }

            // Кнопка живой ленты смены (визиты + ожидание прямо рядом с картой)
            OButton {
                compact: true
                variant: root.liveFeedOpen ? "primary" : "secondary"
                iconName: "bell"
                text: root.width >= 820
                    ? ("Лента" + (root.liveFeedBadgeCount > 0 ? " (" + root.liveFeedBadgeCount + ")" : ""))
                    : (root.liveFeedBadgeCount > 0 ? String(root.liveFeedBadgeCount) : "")
                tooltipText: "Живая лента смены: посадка гостей и лист ожидания рядом с картой"
                onClicked: root.liveFeedToggled()
            }

            // Переключатель режима «Тепловая карта выручки»
            OButton {
                visible: root.viewMode === 0
                compact: true
                variant: root.heatmapMode ? "primary" : "secondary"
                iconName: "layers"
                text: root.width >= 940 ? "Выручка" : ""
                tooltipText: "Тепловая карта выручки и популярности столов за выбранный день"
                onClicked: root.heatmapModeToggled(!root.heatmapMode)
            }

            // Поиск гостя, телефона или стола
            OTextField {
                id: mapSearchField
                visible: root.width >= 720
                Layout.preferredWidth: root.width >= 1040 ? 180 : 132
                Layout.minimumWidth: 105
                text: root.searchQuery
                placeholderText: "Гость, тел., стол..."
                onTextEdited: root.searchQueryEdited(text)
            }

            Item { Layout.fillWidth: true }

            // Фильтр вместимости столов
            RowLayout {
                visible: root.width >= 520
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

            // Конструктор зала (для управляющего)
            OButton {
                visible: root.isManager && root.viewMode === 0
                compact: true
                variant: root.editMode ? "primary" : "secondary"
                iconName: "move"
                text: root.width >= 1080 ? "Конструктор" : ""
                tooltipText: "Конструктор зала: перетаскивание и настройка столов"
                onClicked: root.editModeToggled(!root.editMode)
            }

            OButton {
                visible: root.isManager && root.editMode && root.viewMode === 0
                compact: true
                variant: "success"
                iconName: "plus"
                text: "+ Стол"
                tooltipText: "Добавить новый стол на схему"
                onClicked: root.addTableRequested()
            }

            OButton {
                visible: root.isManager && root.editMode && root.viewMode === 0
                compact: true
                variant: "secondary"
                iconName: "edit"
                tooltipText: "Изменить параметры выбранного стола"
                onClicked: root.editTableRequested(root.selectedTableId)
            }

            OButton {
                visible: root.showDrawerButton
                compact: true
                variant: "primary"
                text: "#" + root.selectedTableId + " [" + root.selectedTableCode + "]"
                onClicked: root.drawerRequested()
            }
        }

        // Информационная полоса в режиме конструктора
        Rectangle {
            visible: root.editMode && root.viewMode === 0
            Layout.fillWidth: true
            implicitHeight: 28
            radius: Theme.rSm
            color: Theme.accentSubtle
            border.width: 1
            border.color: Theme.accent

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.s2
                anchors.rightMargin: Theme.s2
                spacing: 6

                OIcon { name: "move"; size: 13; iconColor: Theme.accent }
                Text {
                    Layout.fillWidth: true
                    text: "Режим конструктора: перетаскивайте столы мышью по чертежу • двойной клик открывает паспорт стола"
                    color: Theme.accent
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontXs
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
            }
        }

        // ====================================================================
        // Основная область: 2D-Архитектурный чертёж зала ИЛИ Шахматка дня
        // ====================================================================
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.viewMode

            // ----------------------------------------------------------------
            // Вкладка 0: Настоящий архитектурный интерьер ресторана + таймлайн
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
                        contentWidth: Math.max(width, Math.round(width * root.zoomFactor))
                        contentHeight: Math.max(height, Math.round(height * root.zoomFactor))
                        boundsBehavior: Flickable.StopAtBounds
                        interactive: root.zoomFactor > 1.01 && !root.editMode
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
                            id: archCanvas
                            width: mapFlick.contentWidth
                            height: mapFlick.contentHeight

                            // ====================================================
                            // ПОЛНОЦЕННЫЙ АРХИТЕКТУРНЫЙ ЧЕРТЁЖ ИНТЕРЬЕРА РЕСТОРАНА
                            // (Стены с толщиной, проёмы, панорамное остекление, камин с огнём,
                            //  деревянная барная стойка с кофемашиной и мойкой, входные двери и озеленение)
                            // ====================================================
                            Canvas {
                                id: interiorBlueprintCanvas
                                anchors.fill: parent
                                antialiasing: true
                                renderStrategy: Canvas.Cooperative

                                onWidthChanged: requestPaint()
                                onHeightChanged: requestPaint()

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
                                    var pad = 8
                                    var x0 = pad
                                    var y0 = pad
                                    var xW = w - pad
                                    var yH = h - pad
                                    var rw = xW - x0
                                    var rh = yH - y0

                                    // Ключевые архитектурные оси зала (строго согласованы с координатами 12 столов)
                                    var xSplitTop = x0 + rw * 0.488
                                    var xBar      = x0 + rw * 0.735
                                    var yNorthRow = y0 + rh * 0.338
                                    var ySouthRow = y0 + rh * 0.672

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
                                    // Основной зал и тихая ниша (тёплый дубовый паркет)
                                    roundedRectPath(x0, y0, rw, rh, 12)
                                    ctx.fillStyle = dark ? "#181512" : "#EFE8DC"
                                    ctx.fill()

                                    // Сектор панорамных окон у реки (холодный речной сланец + дневной свет от окна)
                                    ctx.save()
                                    ctx.beginPath()
                                    ctx.rect(x0 + 2, y0 + 2, xSplitTop - x0 - 2, yNorthRow - y0 - 2)
                                    ctx.clip()
                                    var winGrad = ctx.createLinearGradient(0, y0, 0, yNorthRow)
                                    winGrad.addColorStop(0.0, dark ? "rgba(56, 114, 156, 0.24)" : "rgba(125, 178, 214, 0.32)")
                                    winGrad.addColorStop(1.0, dark ? "rgba(24, 34, 42, 0.08)" : "rgba(215, 232, 244, 0.12)")
                                    ctx.fillStyle = winGrad
                                    ctx.fillRect(x0, y0, xSplitTop - x0, yNorthRow - y0)
                                    ctx.restore()

                                    // Остеклённая терраса с пледами (природный террасный камень с хвойным оттенком)
                                    ctx.save()
                                    ctx.beginPath()
                                    ctx.rect(xSplitTop, y0 + 2, xW - xSplitTop - 2, yNorthRow - y0 - 2)
                                    ctx.clip()
                                    var terGrad = ctx.createLinearGradient(0, y0, 0, yNorthRow)
                                    terGrad.addColorStop(0.0, dark ? "rgba(62, 108, 70, 0.22)" : "rgba(148, 196, 154, 0.28)")
                                    terGrad.addColorStop(1.0, dark ? "rgba(26, 38, 28, 0.08)" : "rgba(220, 238, 222, 0.10)")
                                    ctx.fillStyle = terGrad
                                    ctx.fillRect(xSplitTop, y0, xW - xSplitTop, yNorthRow - y0)
                                    ctx.restore()

                                    // VIP-каминная ложа (тёмный мореный орех + тёплый отсвет живого огня от камина)
                                    ctx.fillStyle = dark ? "rgba(52, 32, 23, 0.56)" : "rgba(242, 221, 208, 0.62)"
                                    ctx.fillRect(x0 + 2, ySouthRow, xSplitTop - x0 - 2, yH - ySouthRow - 2)

                                    var hearthX = x0 + (xSplitTop - x0) * 0.50
                                    var hearthY = yH - 4
                                    var fireGlow = ctx.createRadialGradient(hearthX, hearthY, 4, hearthX, hearthY, (xSplitTop - x0) * 0.42)
                                    fireGlow.addColorStop(0.0, dark ? "rgba(235, 128, 62, 0.34)" : "rgba(217, 112, 52, 0.22)")
                                    fireGlow.addColorStop(0.55, dark ? "rgba(217, 126, 74, 0.10)" : "rgba(217, 112, 52, 0.07)")
                                    fireGlow.addColorStop(1.0, "rgba(0, 0, 0, 0)")
                                    ctx.fillStyle = fireGlow
                                    ctx.fillRect(x0 + 2, ySouthRow, xSplitTop - x0 - 2, yH - ySouthRow - 2)

                                    // Зона контактного бара (каменная плитка бара)
                                    ctx.fillStyle = dark ? "rgba(30, 26, 33, 0.58)" : "rgba(231, 225, 237, 0.55)"
                                    ctx.fillRect(xBar, yNorthRow, xW - xBar - 2, yH - yNorthRow - 2)

                                    // 2. ТОНКАЯ ПЛИТОЧНАЯ / ПАРКЕТНАЯ РАЗМЕТКА ПОЛА
                                    ctx.strokeStyle = dark ? "rgba(255, 245, 230, 0.032)" : "rgba(60, 45, 30, 0.055)"
                                    ctx.lineWidth = 1
                                    var gridStep = 28
                                    for (var gx = x0 + gridStep; gx < xW; gx += gridStep) {
                                        ctx.beginPath(); ctx.moveTo(gx, y0 + 2); ctx.lineTo(gx, yH - 2); ctx.stroke()
                                    }
                                    for (var gy = y0 + gridStep; gy < yH; gy += gridStep) {
                                        ctx.beginPath(); ctx.moveTo(x0 + 2, gy); ctx.lineTo(xW - 2, gy); ctx.stroke()
                                    }

                                    // 3. ДЕТАЛЬНАЯ ДЕРЕВЯННАЯ СТОЙКА КОНТАКТНОГО БАРА (Г-образная со станциями бариста и бармена)
                                    var barCounterW = Math.max(24, Math.min(36, rw * 0.034))
                                    var barCounterX = xW - barCounterW - 10
                                    var barTopY = yNorthRow + 22
                                    var barBotY = yH - 18
                                    var barH = barBotY - barTopY

                                    // Подсветка пола вдоль стойки бара
                                    var barLed = ctx.createLinearGradient(barCounterX - 16, 0, barCounterX + 4, 0)
                                    barLed.addColorStop(0.0, "rgba(217, 126, 74, 0)")
                                    barLed.addColorStop(1.0, dark ? "rgba(217, 126, 74, 0.18)" : "rgba(192, 98, 49, 0.12)")
                                    ctx.fillStyle = barLed
                                    ctx.fillRect(barCounterX - 16, barTopY, 20, barH)

                                    // Основная массивная столешница бара из ольхи/ореха
                                    roundedRectPath(barCounterX, barTopY, barCounterW, barH, 8)
                                    ctx.fillStyle = dark ? "#4A3123" : "#B88867"
                                    ctx.fill()
                                    ctx.lineWidth = 1.4
                                    ctx.strokeStyle = dark ? "#7A523B" : "#8C6245"
                                    ctx.stroke()

                                    // Внутренняя рабочая кромка бармена + оборудование (кофемашина, мойка со льдом, пивная колонна)
                                    var eqX = barCounterX + 5
                                    var eqW = Math.max(12, barCounterW - 10)
                                    // Эспрессо-станция
                                    roundedRectPath(eqX, barTopY + 18, eqW, 34, 4)
                                    ctx.fillStyle = dark ? "#2C2927" : "#DED8D0"
                                    ctx.fill()
                                    ctx.strokeStyle = dark ? "#6E655F" : "#9E9488"
                                    ctx.lineWidth = 1
                                    ctx.stroke()
                                    // Ледогенератор / барная мойка
                                    roundedRectPath(eqX + 1, barTopY + barH * 0.46, eqW - 2, 40, 4)
                                    ctx.fillStyle = dark ? "#1D252B" : "#CFE0EC"
                                    ctx.fill()
                                    ctx.stroke()
                                    // Спид-рейл / коктейльная станция
                                    roundedRectPath(eqX, barBotY - 46, eqW, 30, 4)
                                    ctx.fillStyle = dark ? "#2E2723" : "#D6CBBF"
                                    ctx.fill()
                                    ctx.stroke()

                                    // 4. КАМЕННЫЙ ПОРТАЛ КАМИНА С ЖИВЫМ ОГНЁМ В VIP-ЗАЛЕ
                                    var fpW = Math.min(118, (xSplitTop - x0) * 0.34)
                                    var fpH = 16
                                    roundedRectPath(hearthX - fpW * 0.5, yH - fpH - 2, fpW, fpH, 6)
                                    ctx.fillStyle = dark ? "#2D2420" : "#C9BCB0"
                                    ctx.fill()
                                    ctx.lineWidth = 1.4
                                    ctx.strokeStyle = dark ? "#6B5346" : "#8F7D6E"
                                    ctx.stroke()

                                    // Топка с янтарным пламенем
                                    roundedRectPath(hearthX - fpW * 0.30, yH - fpH + 2, fpW * 0.60, fpH - 6, 4)
                                    ctx.fillStyle = "#E87A3D"
                                    ctx.fill()
                                    roundedRectPath(hearthX - fpW * 0.16, yH - fpH + 4, fpW * 0.32, fpH - 9, 3)
                                    ctx.fillStyle = "#FFD166"
                                    ctx.fill()

                                    // 5. КАПИТАЛЬНЫЕ СТЕНЫ, ОСТЕКЛЕНИЕ И ПЕРЕГОРОДКИ С ПРОЁМАМИ
                                    var wallCol = dark ? "#4B433B" : "#9C8F80"
                                    var glassCol = dark ? "#68B5E3" : "#3B82B0"
                                    var terraceGlassCol = dark ? "#76BD82" : "#3E874B"

                                    // 5а. Северный стеклянный фасад (панорамные окна + остекление террасы)
                                    ctx.lineWidth = 4
                                    ctx.strokeStyle = glassCol
                                    ctx.beginPath()
                                    ctx.moveTo(x0 + 14, y0 + 2)
                                    ctx.lineTo(xSplitTop - 6, y0 + 2)
                                    ctx.stroke()

                                    ctx.strokeStyle = terraceGlassCol
                                    ctx.beginPath()
                                    ctx.moveTo(xSplitTop + 6, y0 + 2)
                                    ctx.lineTo(xW - 14, y0 + 2)
                                    ctx.stroke()
                                    // Боковое восточное остекление террасы
                                    ctx.beginPath()
                                    ctx.moveTo(xW - 2, y0 + 14)
                                    ctx.lineTo(xW - 2, yNorthRow - 8)
                                    ctx.stroke()

                                    // Импосты (переплёты стеклопакетов) по северному фасаду
                                    ctx.fillStyle = dark ? "#2C2723" : "#8F8274"
                                    var mullions = 8
                                    for (var mi = 1; mi < mullions; ++mi) {
                                        var mx = x0 + (rw * mi) / mullions
                                        ctx.fillRect(mx - 2, y0, 4, 6)
                                    }

                                    // 5б. Наружные капитальные стены (запад, восток бара, юг с входной группой)
                                    var entryCenterX = x0 + rw * 0.615
                                    var doorLeaf = 22

                                    ctx.lineWidth = 4.5
                                    ctx.lineCap = "round"
                                    ctx.strokeStyle = wallCol
                                    // Западная стена
                                    ctx.beginPath()
                                    ctx.moveTo(x0 + 2, y0 + 12)
                                    ctx.lineTo(x0 + 2, yH - 12)
                                    ctx.stroke()
                                    // Восточная глухая стена за баром
                                    ctx.beginPath()
                                    ctx.moveTo(xW - 2, yNorthRow + 4)
                                    ctx.lineTo(xW - 2, yH - 12)
                                    ctx.stroke()
                                    // Южная стена до входной группы и после входной группы
                                    ctx.beginPath()
                                    ctx.moveTo(x0 + 12, yH - 2)
                                    ctx.lineTo(entryCenterX - doorLeaf - 4, yH - 2)
                                    ctx.moveTo(entryCenterX + doorLeaf + 4, yH - 2)
                                    ctx.lineTo(xW - 12, yH - 2)
                                    ctx.stroke()

                                    // 5в. Внутренние перегородки с широкими архитектурными проходами
                                    ctx.lineWidth = 3.2
                                    ctx.strokeStyle = dark ? "#3D362F" : "#B4A899"

                                    // Между Панорамными окнами и Террасой (с проходом посередине)
                                    ctx.beginPath()
                                    ctx.moveTo(xSplitTop, y0 + 4)
                                    ctx.lineTo(xSplitTop, y0 + (yNorthRow - y0) * 0.36)
                                    ctx.moveTo(xSplitTop, y0 + (yNorthRow - y0) * 0.72)
                                    ctx.lineTo(xSplitTop, yNorthRow)
                                    ctx.stroke()

                                    // Балюстрада между верхними зонами и Основным залом (два широких проёма)
                                    ctx.beginPath()
                                    ctx.moveTo(x0 + 4, yNorthRow)
                                    ctx.lineTo(x0 + rw * 0.16, yNorthRow)
                                    ctx.moveTo(x0 + rw * 0.31, yNorthRow)
                                    ctx.lineTo(x0 + rw * 0.62, yNorthRow)
                                    ctx.moveTo(x0 + rw * 0.78, yNorthRow)
                                    ctx.lineTo(xW - 4, yNorthRow)
                                    ctx.stroke()

                                    // Звукоизолированная стена VIP-каминной ложи (с дверным проёмом и стеклянной вставкой)
                                    ctx.lineWidth = 4.0
                                    ctx.strokeStyle = dark ? "#594336" : "#A98975"
                                    ctx.beginPath()
                                    ctx.moveTo(x0 + 4, ySouthRow)
                                    ctx.lineTo(x0 + (xSplitTop - x0) * 0.62, ySouthRow)
                                    ctx.moveTo(x0 + (xSplitTop - x0) * 0.86, ySouthRow)
                                    ctx.lineTo(xSplitTop, ySouthRow)
                                    ctx.lineTo(xSplitTop, ySouthRow + (yH - ySouthRow) * 0.38)
                                    ctx.moveTo(xSplitTop, ySouthRow + (yH - ySouthRow) * 0.72)
                                    ctx.lineTo(xSplitTop, yH - 4)
                                    ctx.stroke()

                                    // Лёгкая перегородка Контактного бара и Тихой ниши
                                    ctx.lineWidth = 2.5
                                    ctx.strokeStyle = dark ? "#38322C" : "#BFB4A6"
                                    ctx.beginPath()
                                    ctx.moveTo(xBar, yNorthRow)
                                    ctx.lineTo(xBar, yNorthRow + (yH - yNorthRow) * 0.24)
                                    ctx.moveTo(xBar, yNorthRow + (yH - yNorthRow) * 0.56)
                                    ctx.lineTo(xBar, yH - 28)
                                    ctx.stroke()

                                    // Несущие интерьерные колонны на пересечениях осей
                                    var pillars = [
                                        [xSplitTop, yNorthRow],
                                        [xBar, yNorthRow],
                                        [xSplitTop, ySouthRow]
                                    ]
                                    ctx.fillStyle = dark ? "#5C5146" : "#8F8173"
                                    for (var pi = 0; pi < pillars.length; ++pi) {
                                        roundedRectPath(pillars[pi][0] - 5, pillars[pi][1] - 5, 10, 10, 2.5)
                                        ctx.fill()
                                    }

                                    // 6. ДВУСТВОРЧАТАЯ ВХОДНАЯ ГРУППА С ДУГАМИ ОТКРЫВАНИЯ И СТОЙКОЙ ХОСТЕС
                                    ctx.save()
                                    ctx.strokeStyle = dark ? "rgba(217, 126, 74, 0.55)" : "rgba(192, 98, 49, 0.55)"
                                    ctx.lineWidth = 1.2
                                    // Дуги открывания двух дверей внутрь вестибюля
                                    ctx.beginPath()
                                    ctx.arc(entryCenterX - doorLeaf, yH - 3, doorLeaf, -Math.PI * 0.5, 0, false)
                                    ctx.stroke()
                                    ctx.beginPath()
                                    ctx.arc(entryCenterX + doorLeaf, yH - 3, doorLeaf, -Math.PI, -Math.PI * 0.5, false)
                                    ctx.stroke()
                                    // Полотна открытых дверей
                                    ctx.lineWidth = 2.2
                                    ctx.strokeStyle = dark ? "#D97E4A" : "#C06231"
                                    ctx.beginPath()
                                    ctx.moveTo(entryCenterX - doorLeaf, yH - 3)
                                    ctx.lineTo(entryCenterX - doorLeaf, yH - 3 - doorLeaf)
                                    ctx.moveTo(entryCenterX + doorLeaf, yH - 3)
                                    ctx.lineTo(entryCenterX + doorLeaf, yH - 3 - doorLeaf)
                                    ctx.stroke()
                                    ctx.restore()

                                    // Тумба-ресепшн Хостес рядом со входом
                                    var hostX = entryCenterX + doorLeaf + 14
                                    var hostY = yH - 28
                                    roundedRectPath(hostX, hostY, 34, 15, 4)
                                    ctx.fillStyle = dark ? "#4A3224" : "#C29474"
                                    ctx.fill()
                                    ctx.lineWidth = 1
                                    ctx.strokeStyle = dark ? "#8A5E45" : "#8F6548"
                                    ctx.stroke()
                                    // Мини-экран терминала на стойке хостес
                                    ctx.fillStyle = dark ? "#68B5E3" : "#2B6B94"
                                    ctx.fillRect(hostX + 10, hostY + 4, 14, 4)

                                    // 7. ЖИВЫЕ РАСТЕНИЯ В КАДКАХ (ОЛЬХА И ЗЕЛЕНЬ ИНТЕРЬЕРА — ВИД СВЕРХУ)
                                    function drawPlanter(px, py, radius) {
                                        // Терракотовая кадка
                                        ctx.beginPath()
                                        ctx.ellipse(px - radius, py - radius, radius * 2, radius * 2)
                                        ctx.fillStyle = dark ? "#4A3022" : "#C48766"
                                        ctx.fill()
                                        ctx.lineWidth = 1
                                        ctx.strokeStyle = dark ? "#241811" : "#8C5D43"
                                        ctx.stroke()

                                        // Многослойная крона листьев сверху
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

                                    drawPlanter(xSplitTop - 16, y0 + 18, 8.0)
                                    drawPlanter(xW - 18, y0 + 18, 8.5)
                                    drawPlanter(xW - 18, yNorthRow - 18, 8.5)
                                    drawPlanter(entryCenterX - doorLeaf - 16, yH - 16, 8.0)
                                    drawPlanter(x0 + 18, ySouthRow + 32, 7.5)
                                }
                            }

                            // Архитектурные подписи зон зала
                            Row {
                                x: parent.width * 0.022
                                y: parent.height * 0.028
                                spacing: 5
                                OIcon { name: "waves"; size: 12; iconColor: Theme.isDark ? "#8FC4E6" : "#25587A"; anchors.verticalCenter: parent.verticalCenter }
                                Text {
                                    text: archCanvas.width >= 620 ? "ПАНОРАМНЫЕ ОКНА • СВИСЛОЧЬ" : "ПАНОРАМНЫЕ ОКНА"
                                    color: Theme.isDark ? "#8FC4E6" : "#25587A"
                                    font.family: Theme.fontFamily; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 0.5
                                }
                            }

                            Row {
                                x: parent.width * 0.510
                                y: parent.height * 0.028
                                spacing: 5
                                OIcon { name: "leaf"; size: 12; iconColor: Theme.isDark ? "#93CD9C" : "#2D6334"; anchors.verticalCenter: parent.verticalCenter }
                                Text {
                                    text: archCanvas.width >= 620 ? "ОСТЕКЛЁННАЯ ТЕРРАСА С ПЛЕДАМИ" : "ТЕРРАСА"
                                    color: Theme.isDark ? "#93CD9C" : "#2D6334"
                                    font.family: Theme.fontFamily; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 0.5
                                }
                            }

                            Text {
                                x: parent.width * 0.022
                                y: parent.height * 0.355
                                text: "ОСНОВНОЙ ЗАЛ"
                                color: Theme.textMuted
                                font.family: Theme.fontFamily; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 0.6
                            }

                            Row {
                                x: parent.width * 0.024
                                y: parent.height * 0.688
                                spacing: 5
                                OIcon { name: "flame"; size: 12; iconColor: Theme.accent; anchors.verticalCenter: parent.verticalCenter }
                                Text {
                                    text: "VIP-КАМИННАЯ ЛОЖА"
                                    color: Theme.accent
                                    font.family: Theme.fontFamily; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 0.5
                                }
                            }

                            Text {
                                x: parent.width * 0.502
                                y: parent.height * 0.688
                                text: "ТИХАЯ НИША"
                                color: Theme.textMuted
                                font.family: Theme.fontFamily; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 0.6
                            }

                            Row {
                                x: parent.width * 0.748
                                y: parent.height * 0.355
                                spacing: 4
                                OIcon { name: "wine"; size: 11; iconColor: Theme.textSecondary; anchors.verticalCenter: parent.verticalCenter }
                                Text {
                                    text: archCanvas.width >= 620 ? "КОНТАКТНЫЙ БАР" : "БАР"
                                    color: Theme.textSecondary
                                    font.family: Theme.fontFamily; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 0.5
                                }
                            }

                            Rectangle {
                                x: parent.width * 0.615 - width * 0.5
                                anchors.bottom: parent.bottom
                                anchors.bottomMargin: 3
                                width: entryBadgeTxt.implicitWidth + 10
                                height: 15
                                radius: 7.5
                                color: Theme.isDark ? Qt.alpha("#1B1815", 0.92) : Qt.alpha("#FFFFFF", 0.92)
                                border.width: 1
                                border.color: Theme.borderSubtle

                                Text {
                                    id: entryBadgeTxt
                                    anchors.centerIn: parent
                                    text: "▲ ВХОД • ХОСТЕС"
                                    color: Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 8
                                    font.weight: Font.Bold
                                    font.letterSpacing: 0.5
                                }
                            }

                            // Сетка привязки конструктора (только в режиме редактирования)
                            Repeater {
                                model: root.editMode ? 9 : 0
                                delegate: Rectangle {
                                    x: ((index + 1) / 10.0) * archCanvas.width
                                    width: 1
                                    height: archCanvas.height
                                    color: Qt.alpha(Theme.accent, 0.14)
                                }
                            }

                            // ====================================================
                            // СТОЛЫ ЗАЛА — АРХИТЕКТУРНАЯ МЕБЕЛЬ + РЕЖИМ ТЕПЛОВОЙ КАРТЫ + ПРОГРЕСС ВИЗИТА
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

                                    readonly property real calcW: Math.max(76, Math.round(archCanvas.width * model.widthRatio))
                                    readonly property real calcH: Math.max(52, Math.round(archCanvas.height * model.heightRatio))
                                    readonly property real targetX: Math.max(10, Math.min(archCanvas.width - calcW - 10, model.planX * archCanvas.width - calcW * 0.5))
                                    readonly property real targetY: Math.max(24, Math.min(archCanvas.height - calcH - 10, model.planY * archCanvas.height - calcH * 0.5))
                                    readonly property bool compactTbl: calcH < 66 || calcW < 110

                                    readonly property bool isRoundTbl: tblShape === "round"
                                    readonly property bool isBarTbl: tblShape === "bar"
                                    readonly property bool isSofaTbl: tblShape === "booth" || tblHasSofa

                                    readonly property real padLeft: isRoundTbl ? 14 : (isBarTbl ? 15 : ((tblCapacity >= 6) ? 12 : 4))
                                    readonly property real padRight: isRoundTbl ? 14 : (isBarTbl ? 4 : ((tblCapacity >= 6) ? 12 : 4))
                                    readonly property real padTop: isRoundTbl ? (tblCapacity > 2 ? 11 : 6) : (isBarTbl ? 4 : 13)
                                    readonly property real padBottom: isRoundTbl ? (tblCapacity > 2 ? 11 : 6) : (isBarTbl ? 4 : 13)

                                    width: calcW
                                    height: calcH
                                    x: targetX
                                    y: targetY
                                    z: dragArea.drag.active ? 30 : (dragArea.containsMouse ? 25 : (tblSearchMatch ? 15 : (tblSelected ? 10 : 2)))
                                    opacity: tblMatchesFilter ? 1.0 : 0.22
                                    scale: dragArea.pressed && !root.editMode ? 0.975 : ((dragArea.containsMouse && !root.editMode) ? 1.028 : 1.0)

                                    Behavior on opacity { NumberAnimation { duration: 150 } }
                                    Behavior on scale { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }

                                    // Цвет ободка и столешницы (либо по статусу посадки, либо по тепловой карте выручки)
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
                                                drawRoundedRect(-sw * 0.5, -sd * 0.5, sw, sd * 0.78, 3.5)
                                                ctx.fillStyle = chairSeatCol
                                                ctx.fill()
                                                ctx.lineWidth = 1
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
                                                ctx.ellipse(cx - 7.5, cy - 7.5, 15, 15)
                                                ctx.strokeStyle = dark ? "#685D52" : "#9E9183"
                                                ctx.lineWidth = 1
                                                ctx.stroke()

                                                ctx.beginPath()
                                                ctx.ellipse(cx - 5.5, cy - 5.5, 11, 11)
                                                ctx.fillStyle = chairSeatCol
                                                ctx.fill()
                                                ctx.strokeStyle = chairStroke
                                                ctx.stroke()

                                                ctx.beginPath()
                                                ctx.arc(cx, cy, 6.6, Math.PI * 0.62, Math.PI * 1.38, false)
                                                ctx.lineWidth = 2.4
                                                ctx.strokeStyle = chairBackCol
                                                ctx.stroke()
                                                ctx.restore()
                                            }

                                            function drawSofaBench(bx, by, bw, bh, isTop, cushions) {
                                                ctx.save()
                                                drawRoundedRect(bx, by, bw, bh, 4)
                                                ctx.fillStyle = sofaSeatCol
                                                ctx.fill()
                                                ctx.lineWidth = 1
                                                ctx.strokeStyle = sofaStroke
                                                ctx.stroke()

                                                var backH = Math.max(3.5, bh * 0.36)
                                                var backY = isTop ? by : (by + bh - backH)
                                                drawRoundedRect(bx, backY, bw, backH, 3)
                                                ctx.fillStyle = sofaBackCol
                                                ctx.fill()

                                                var armW = 4.5
                                                drawRoundedRect(bx, by, armW, bh, 2)
                                                ctx.fill()
                                                drawRoundedRect(bx + bw - armW, by, armW, bh, 2)
                                                ctx.fill()

                                                ctx.strokeStyle = sofaStroke
                                                ctx.lineWidth = 1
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
                                            var tw = Math.max(40, w - tableItem.padLeft - tableItem.padRight)
                                            var th = Math.max(32, h - tableItem.padTop - tableItem.padBottom)
                                            var cx = tx + tw * 0.5
                                            var cy = ty + th * 0.5
                                            var cap = Math.max(1, tableItem.tblCapacity)

                                            // 1. МЕБЕЛЬ ВОКРУГ СТОЛА
                                            if (tableItem.isBarTbl) {
                                                var stools = Math.min(4, Math.max(1, cap))
                                                for (var si = 0; si < stools; ++si) {
                                                    var sy = ty + th * ((si + 0.5) / stools)
                                                    drawBarStool(tx - 6.5, sy)
                                                }
                                            } else if (tableItem.isRoundTbl) {
                                                var nChairs = Math.min(8, Math.max(2, cap))
                                                var rx = tw * 0.5
                                                var ry = th * 0.5
                                                for (var ci = 0; ci < nChairs; ++ci) {
                                                    var ang = (nChairs === 2)
                                                        ? (ci === 0 ? Math.PI : 0)
                                                        : ((ci * 2 * Math.PI / nChairs) - Math.PI * 0.75)
                                                    var chX = cx + Math.cos(ang) * (rx + 4.2)
                                                    var chY = cy + Math.sin(ang) * (ry + 4.2)
                                                    drawChair(chX, chY, ang - Math.PI * 0.5, nChairs <= 4 ? 19 : 16, 10)
                                                }
                                            } else if (tableItem.isSofaTbl) {
                                                var hasEnds = (cap >= 6)
                                                var mainSeats = hasEnds ? Math.max(2, cap - 2) : cap
                                                var topCush = Math.max(2, Math.ceil(mainSeats / 2))
                                                var botCush = Math.max(2, Math.floor(mainSeats / 2))
                                                var sofaW = tw * 0.86
                                                var sofaX = cx - sofaW * 0.5

                                                drawSofaBench(sofaX, 1.5, sofaW, 11.5, true, topCush)
                                                drawSofaBench(sofaX, h - 13, sofaW, 11.5, false, botCush)

                                                if (hasEnds) {
                                                    drawChair(tx - 4.5, cy, Math.PI * 0.5, 20, 10)
                                                    drawChair(tx + tw + 4.5, cy, -Math.PI * 0.5, 20, 10)
                                                }
                                            } else {
                                                var hasHeadChairs = (cap >= 6)
                                                var edgeCap = hasHeadChairs ? (cap - 2) : cap
                                                var topN = Math.max(1, Math.ceil(edgeCap / 2))
                                                var botN = Math.max(1, Math.floor(edgeCap / 2))
                                                var chairW = Math.min(22, Math.max(15, (tw - 14) / Math.max(topN, botN) - 6))

                                                for (var ti = 0; ti < topN; ++ti) {
                                                    var tcx = tx + tw * ((ti + 0.5) / topN)
                                                    drawChair(tcx, ty - 4.5, Math.PI, chairW, 10)
                                                }
                                                if (cap > 1) {
                                                    for (var bi = 0; bi < botN; ++bi) {
                                                        var bcx = tx + tw * ((bi + 0.5) / botN)
                                                        drawChair(bcx, ty + th + 4.5, 0, chairW, 10)
                                                    }
                                                }
                                                if (hasHeadChairs) {
                                                    drawChair(tx - 4.5, cy, Math.PI * 0.5, 20, 10)
                                                    drawChair(tx + tw + 4.5, cy, -Math.PI * 0.5, 20, 10)
                                                }
                                            }

                                            // 2. ТЕНЬ ПОД СТОЛЕШНИЦЕЙ
                                            ctx.save()
                                            ctx.fillStyle = shadowCol
                                            if (tableItem.isRoundTbl) {
                                                ctx.beginPath()
                                                ctx.ellipse(tx, ty + 3, tw, th)
                                                ctx.fill()
                                            } else {
                                                drawRoundedRect(tx, ty + 3, tw, th, tableItem.isBarTbl ? 7 : 10)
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

                                            var grad = ctx.createRadialGradient(cx, cy - th * 0.12, 4, cx, cy, Math.max(tw, th) * 0.65)
                                            grad.addColorStop(0.0, centerGlow)
                                            grad.addColorStop(1.0, baseFill)

                                            if (tableItem.isRoundTbl) {
                                                ctx.beginPath()
                                                ctx.ellipse(tx, ty, tw, th)
                                                ctx.fillStyle = grad
                                                ctx.fill()
                                                ctx.lineWidth = (tableItem.tblSelected || tableItem.tblSearchMatch) ? 2.4 : 1.5
                                                ctx.strokeStyle = rimColor
                                                ctx.stroke()

                                                ctx.beginPath()
                                                ctx.ellipse(tx + 4, ty + 4, Math.max(8, tw - 8), Math.max(8, th - 8))
                                                ctx.lineWidth = 1
                                                ctx.strokeStyle = dark ? "rgba(255,248,238,0.10)" : "rgba(40,30,20,0.08)"
                                                ctx.stroke()

                                                if (tableItem.tblSelected || tableItem.tblSearchMatch) {
                                                    ctx.beginPath()
                                                    ctx.ellipse(tx - 3.5, ty - 3.5, tw + 7, th + 7)
                                                    ctx.lineWidth = tableItem.tblSearchMatch ? 2.4 : 1.6
                                                    ctx.strokeStyle = tableItem.tblSearchMatch ? "#F5B841" : Qt.alpha(Theme.accent, 0.72)
                                                    ctx.stroke()
                                                }
                                            } else {
                                                var rad = tableItem.isBarTbl ? 7 : 10
                                                drawRoundedRect(tx, ty, tw, th, rad)
                                                ctx.fillStyle = grad
                                                ctx.fill()
                                                ctx.lineWidth = (tableItem.tblSelected || tableItem.tblSearchMatch) ? 2.4 : 1.5
                                                ctx.strokeStyle = rimColor
                                                ctx.stroke()

                                                drawRoundedRect(tx + 3.5, ty + 3.5, Math.max(10, tw - 7), Math.max(10, th - 7), Math.max(4, rad - 3))
                                                ctx.lineWidth = 1
                                                ctx.strokeStyle = dark ? "rgba(255,248,238,0.10)" : "rgba(40,30,20,0.08)"
                                                ctx.stroke()

                                                // Тонкий живой индикатор прогресса текущего визита вдоль нижней фаски занятого стола
                                                if (!root.heatmapMode && tableItem.tblOccupancy === 2 && tableItem.tblVisitProgress > 0.01) {
                                                    var progTrackW = Math.max(16, tw - 18)
                                                    var progX = tx + 9
                                                    var progY = ty + th - 4.5
                                                    ctx.beginPath()
                                                    ctx.moveTo(progX, progY)
                                                    ctx.lineTo(progX + progTrackW, progY)
                                                    ctx.lineWidth = 2
                                                    ctx.strokeStyle = dark ? "rgba(255,255,255,0.12)" : "rgba(0,0,0,0.10)"
                                                    ctx.stroke()

                                                    ctx.beginPath()
                                                    ctx.moveTo(progX, progY)
                                                    ctx.lineTo(progX + progTrackW * tableItem.tblVisitProgress, progY)
                                                    ctx.lineWidth = 2.2
                                                    ctx.strokeStyle = Theme.statusSeated
                                                    ctx.stroke()
                                                }

                                                if (tableItem.tblSelected || tableItem.tblSearchMatch) {
                                                    drawRoundedRect(tx - 3.5, ty - 3.5, tw + 7, th + 7, rad + 3)
                                                    ctx.lineWidth = tableItem.tblSearchMatch ? 2.4 : 1.6
                                                    ctx.strokeStyle = tableItem.tblSearchMatch ? "#F5B841" : Qt.alpha(Theme.accent, 0.72)
                                                    ctx.stroke()
                                                }
                                            }
                                        }
                                    }

                                    // Контент столешницы
                                    Item {
                                        id: tableSurface
                                        anchors.fill: parent
                                        anchors.leftMargin: tableItem.padLeft
                                        anchors.rightMargin: tableItem.padRight
                                        anchors.topMargin: tableItem.padTop
                                        anchors.bottomMargin: tableItem.padBottom

                                        ColumnLayout {
                                            anchors.fill: parent
                                            anchors.leftMargin: tableItem.isRoundTbl ? Math.max(6, Math.round(tableSurface.width * 0.14)) : (tableItem.isBarTbl ? 5 : 7)
                                            anchors.rightMargin: tableItem.isRoundTbl ? Math.max(6, Math.round(tableSurface.width * 0.14)) : (tableItem.isBarTbl ? 5 : 7)
                                            anchors.topMargin: tableItem.isRoundTbl ? Math.round(tableSurface.height * 0.22) : 5
                                            anchors.bottomMargin: tableItem.isRoundTbl ? Math.round(tableSurface.height * 0.22) : 6
                                            spacing: 1

                                            RowLayout {
                                                Layout.fillWidth: true
                                                spacing: 3

                                                Text {
                                                    text: tableItem.tblCode
                                                    color: Theme.textPrimary
                                                    font.family: Theme.fontFamily
                                                    font.pixelSize: tableItem.compactTbl ? 11 : Theme.fontMd
                                                    font.weight: Font.Bold
                                                }

                                                Text {
                                                    visible: !(tableItem.isRoundTbl && tableSurface.width < 68)
                                                    Layout.fillWidth: true
                                                    Layout.minimumWidth: 0
                                                    text: "• " + tableItem.tblCapacity + "ч"
                                                    color: Theme.textSecondary
                                                    font.family: Theme.fontFamily
                                                    font.pixelSize: 10
                                                    elide: Text.ElideRight
                                                }

                                                Row {
                                                    visible: !root.heatmapMode && tableItem.tblRating > 0 && (tableItem.isRoundTbl ? tableSurface.width >= 112 : tableSurface.width >= 96)
                                                    spacing: 2
                                                    OIcon {
                                                        name: "star"
                                                        size: 10
                                                        iconColor: Theme.accent
                                                        anchors.verticalCenter: parent.verticalCenter
                                                    }
                                                    Text {
                                                        text: tableItem.tblRating.toFixed(1)
                                                        color: Theme.accent
                                                        font.family: Theme.fontFamily
                                                        font.pixelSize: 10
                                                        font.weight: Font.Bold
                                                    }
                                                }
                                            }

                                            Item { Layout.fillHeight: true }

                                            RowLayout {
                                                Layout.fillWidth: true
                                                spacing: 3

                                                Rectangle {
                                                    visible: !(tableItem.isRoundTbl && tableSurface.width < 68)
                                                    width: 6
                                                    height: 6
                                                    radius: 3
                                                    color: tableItem.statusAccent
                                                }

                                                Text {
                                                    Layout.fillWidth: true
                                                    Layout.minimumWidth: 0
                                                    text: {
                                                        if (root.heatmapMode) {
                                                            if (tableSurface.width < 112) {
                                                                return tableItem.tblRevenueText.split(" ")[0]
                                                            }
                                                            return tableItem.tblRevenueText
                                                        }
                                                        if (tableItem.tblOccupancy === 2) return tableItem.tblGuestBadge.length > 0 ? tableItem.tblGuestBadge : "Занят"
                                                        if (tableItem.tblOccupancy === 1) return tableItem.tblGuestBadge.length > 0 ? tableItem.tblGuestBadge : "Бронь"
                                                        if (tableSurface.width < 94) return tableItem.tblFreeWindow.replace("свободен ", "своб. ")
                                                        return tableItem.tblFreeWindow
                                                    }
                                                    color: tableItem.statusAccent
                                                    font.family: Theme.fontFamily
                                                    font.pixelSize: (tableItem.isRoundTbl || tableItem.isBarTbl) && tableSurface.width < 112 ? 9 : 10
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
                                            drag.minimumX: 6
                                            drag.maximumX: Math.max(6, archCanvas.width - tableItem.width - 6)
                                            drag.minimumY: 22
                                            drag.maximumY: Math.max(22, archCanvas.height - tableItem.height - 6)

                                            property real pressX: 0
                                            property real pressY: 0

                                            onPressed: {
                                                pressX = tableItem.x
                                                pressY = tableItem.y
                                                root.tableClicked(tableItem.tblId)
                                            }

                                            onReleased: {
                                                if (root.editMode && (Math.abs(tableItem.x - pressX) > 3 || Math.abs(tableItem.y - pressY) > 3)) {
                                                    var normX = (tableItem.x + tableItem.width * 0.5) / Math.max(1, archCanvas.width)
                                                    var normY = (tableItem.y + tableItem.height * 0.5) / Math.max(1, archCanvas.height)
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

                                        // Всплывающая карточка при наведении на стол (выручка, интервал, повод, загрузка)
                                        ToolTip {
                                            visible: dragArea.containsMouse && !dragArea.pressed && !root.editMode
                                            delay: 350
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
                    }

                    // Компактный пульт масштабирования чертежа (справа снизу поверх чертежа)
                    Rectangle {
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        anchors.margins: 8
                        radius: 10
                        color: Theme.isDark ? Qt.alpha("#191714", 0.88) : Qt.alpha("#FFFFFF", 0.90)
                        border.width: 1
                        border.color: Theme.borderSubtle
                        implicitWidth: zoomRow.implicitWidth + 8
                        implicitHeight: 26
                        z: 20

                        RowLayout {
                            id: zoomRow
                            anchors.centerIn: parent
                            spacing: 2

                            OButton {
                                compact: true
                                variant: "ghost"
                                iconName: "zoom-out"
                                tooltipText: "Уменьшить масштаб (Ctrl + колесо)"
                                onClicked: root.setZoom(root.zoomFactor - 0.1)
                            }

                            Text {
                                text: Math.round(root.zoomFactor * 100) + "%"
                                color: root.zoomFactor !== 1.0 ? Theme.accent : Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: 10
                                font.weight: Font.Bold

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.zoomFactor = 1.0
                                }
                            }

                            OButton {
                                compact: true
                                variant: "ghost"
                                iconName: "zoom-in"
                                tooltipText: "Увеличить масштаб (Ctrl + колесо)"
                                onClicked: root.setZoom(root.zoomFactor + 0.1)
                            }
                        }
                    }
                }

                // Вынесенная полоса легенды тепловой карты (не перекрывает вход и кнопки масштаба)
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

                // Нижняя интерактивная шкала занятости выбранного столика
                TableTimeline {
                    Layout.fillWidth: true
                    slotModel: root.timelineModel
                    tableId: root.selectedTableId
                    tableCode: root.selectedTableCode
                    onSlotClicked: function(mins) {
                        root.slotClicked(mins)
                    }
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
