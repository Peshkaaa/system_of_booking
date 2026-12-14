import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

Item {
    id: root
    property var appController: null
    property int activeTab: 0 // 0 = Подбор столика, 1 = Гастрономический сомелье

    function coursesLabel(n) {
        var m10 = n % 10
        var m100 = n % 100
        if (m10 === 1 && m100 !== 11) return n + " КУРС"
        if (m10 >= 2 && m10 <= 4 && (m100 < 12 || m100 > 14)) return n + " КУРСА"
        return n + " КУРСОВ"
    }

    function shortReasonText(raw) {
        var s = String(raw || "").trim()
        if (s.indexOf("Точное совпадение вместимости") === 0) return "Точно по числу гостей"
        if (s.indexOf("Комфортный запас мест") === 0) return "Комфортный запас мест"
        if (s.indexOf("Панорамный вид") === 0) return "Панорамный вид"
        if (s.indexOf("Тихое уединённое") === 0) return "Тихая зона"
        if (s.indexOf("Высокий рейтинг гостей") === 0) return "Высокий рейтинг"
        if (s.indexOf("Живой камин") === 0) return "У камина"
        return s
    }

    function triggerTableSearch() {
        if (!appController) return
        appController.runTableRecommendations(
            recPartySpin.value,
            recOccasionCombo.displayText,
            recZoneCombo.displayText,
            chipWindow.selected,
            chipQuiet.selected,
            chipOutlet.selected,
            chipSofa.selected)
    }

    function triggerMenuSearch() {
        if (!appController) return
        appController.runMenuRecommendations(
            budgetSpin.value,
            dietCombo.displayText,
            chipNoSpicy.selected,
            maxCalSpin.value)
    }

    Connections {
        target: root.appController
        function onDateTimeFilterChanged() { root.triggerTableSearch() }
        function onSummaryChanged() { root.triggerTableSearch() }
        function onSettingsChanged() {
            root.triggerTableSearch()
            root.triggerMenuSearch()
        }
    }

    onVisibleChanged: {
        if (visible) {
            triggerTableSearch()
            triggerMenuSearch()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.s2

        // Чистый переключатель двух независимых режимов без визуальной перегрузки
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s2

            OChip {
                objectName: "recTabTables"
                checkable: false
                iconName: "sparkles"
                text: "Подбор столика (" + (root.appController && root.appController.tableRecModel ? root.appController.tableRecModel.count : 0) + ")"
                selected: root.activeTab === 0
                onClicked: root.activeTab = 0
            }

            OChip {
                objectName: "recTabSommelier"
                checkable: false
                iconName: "utensils"
                text: "Гастрономический сомелье (" + (root.appController && root.appController.menuSetModel ? root.appController.menuSetModel.count : 0) + ")"
                selected: root.activeTab === 1
                onClicked: root.activeTab = 1
            }

            Item { Layout.fillWidth: true }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.activeTab

            // ================================================================
            // ВКЛАДКА 0: Умный подбор столика на всю ширину
            // ================================================================
            OCard {
                Layout.fillWidth: true
                Layout.fillHeight: true

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.s2

                    OSpinBox {
                        id: recPartySpin
                        label: "Гостей"
                        value: 2
                        from: 1
                        to: 20
                        suffix: " чел."
                        onValueModified: root.triggerTableSearch()
                    }

                    OComboBox {
                        id: recOccasionCombo
                        Layout.fillWidth: true
                        Layout.maximumWidth: 230
                        label: "Повод визита"
                        model: ["Свидание", "Деловая встреча", "День рождения", "Семейный ужин", "Обычный визит"]
                        onActivated: root.triggerTableSearch()
                    }

                    OComboBox {
                        id: recZoneCombo
                        Layout.fillWidth: true
                        Layout.maximumWidth: 230
                        label: "Зона зала"
                        model: ["Любая зона", "Панорамные окна", "Летняя терраса", "Основной зал", "VIP-каминная", "Барная зона"]
                        onActivated: root.triggerTableSearch()
                    }

                    Flow {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.alignment: Qt.AlignBottom
                        spacing: 6

                        OChip {
                            id: chipWindow
                            iconName: "waves"
                            text: "У окна"
                            onClicked: root.triggerTableSearch()
                        }
                        OChip {
                            id: chipQuiet
                            iconName: "volume-x"
                            text: "Тихая"
                            onClicked: root.triggerTableSearch()
                        }
                        OChip {
                            id: chipOutlet
                            iconName: "plug"
                            text: "220В"
                            onClicked: root.triggerTableSearch()
                        }
                        OChip {
                            id: chipSofa
                            iconName: "sofa"
                            text: "Диваны"
                            onClicked: root.triggerTableSearch()
                        }
                    }

                    OButton {
                        Layout.alignment: Qt.AlignBottom
                        variant: "primary"
                        iconName: "sparkles"
                        text: "Подобрать"
                        onClicked: root.triggerTableSearch()
                    }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: Theme.borderSubtle }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: Theme.s2
                    model: root.appController ? root.appController.tableRecModel : null

                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    footer: Item {
                        width: 1
                        height: (root.appController && root.appController.preorderCartModel && root.appController.preorderCartModel.count > 0) ? 74 : 4
                    }

                    delegate: Rectangle {
                        id: recCard
                        readonly property int scoreVal: model.matchScore
                        readonly property bool isBest: index === 0
                        readonly property var topReasons: (model.reasonsList || []).slice(0, 3)

                        width: ListView.view.width
                        implicitHeight: Math.max(82, tblRecCol.implicitHeight + Theme.s4)
                        radius: Theme.rLg
                        color: isBest ? (Theme.isDark ? "#27201A" : "#FFFBF6") : Theme.surfaceRaised
                        border.width: isBest ? 1.5 : 1
                        border.color: isBest ? Theme.accent : Theme.borderSubtle
                        clip: true

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: Theme.s3
                            spacing: Theme.s4

                            // Радиальный Ring-индикатор совпадения (0..99%)
                            Item {
                                Layout.preferredWidth: 58
                                Layout.preferredHeight: 58
                                Layout.alignment: Qt.AlignVCenter

                                Canvas {
                                    id: ringCanvas
                                    anchors.fill: parent
                                    antialiasing: true
                                    renderStrategy: Canvas.Cooperative

                                    Connections {
                                        target: Theme
                                        function onIsDarkChanged() { ringCanvas.requestPaint() }
                                    }

                                    onPaint: {
                                        var ctx = getContext("2d")
                                        ctx.reset()
                                        var cx = width * 0.5
                                        var cy = height * 0.5
                                        var r = 24
                                        var ratio = Math.max(0.05, Math.min(1.0, recCard.scoreVal / 100.0))

                                        ctx.beginPath()
                                        ctx.arc(cx, cy, r, 0, Math.PI * 2)
                                        ctx.lineWidth = 4.5
                                        ctx.strokeStyle = Theme.isDark ? "rgba(255,255,255,0.08)" : "rgba(0,0,0,0.08)"
                                        ctx.stroke()

                                        var startAng = -Math.PI * 0.5
                                        var endAng = startAng + Math.PI * 2 * ratio
                                        ctx.beginPath()
                                        ctx.arc(cx, cy, r, startAng, endAng, false)
                                        ctx.lineWidth = 4.8
                                        ctx.lineCap = "round"
                                        ctx.strokeStyle = recCard.scoreVal >= 85
                                            ? Theme.accent
                                            : (recCard.scoreVal >= 65 ? Theme.vipGold : Theme.statusFree)
                                        ctx.stroke()
                                    }
                                }

                                ColumnLayout {
                                    anchors.centerIn: parent
                                    spacing: -1

                                    Text {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: recCard.scoreVal + "%"
                                        color: recCard.isBest ? Theme.accent : Theme.textPrimary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontMd
                                        font.weight: Font.Bold
                                    }

                                    Text {
                                        Layout.alignment: Qt.AlignHCenter
                                        text: recCard.isBest ? "ЛУЧШИЙ" : "MATCH"
                                        color: recCard.isBest ? Theme.accent : Theme.textMuted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 8
                                        font.weight: Font.Bold
                                    }
                                }
                            }

                            ColumnLayout {
                                id: tblRecCol
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    Text {
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        text: "Стол #" + model.tableId + " [" + model.code + "]  •  " + model.zone
                                        color: Theme.textPrimary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontLg
                                        font.weight: Font.Bold
                                        elide: Text.ElideRight
                                    }

                                    OChip {
                                        checkable: false
                                        interactive: false
                                        selected: false
                                        text: "до " + model.capacity + " чел."
                                    }

                                    Row {
                                        visible: model.avgRating > 0
                                        spacing: 3
                                        OIcon {
                                            name: "star"
                                            size: 13
                                            iconColor: Theme.vipGold
                                            anchors.verticalCenter: parent.verticalCenter
                                        }
                                        Text {
                                            text: model.avgRating.toFixed(1)
                                            color: Theme.vipGold
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontSm
                                            font.weight: Font.Bold
                                        }
                                    }
                                }

                                // Одна компактная строка: статус доступности + до 3 коротких тегов-преимуществ
                                Flow {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Rectangle {
                                        radius: 8
                                        color: Theme.statusFreeBg
                                        border.width: 1
                                        border.color: Qt.alpha(Theme.statusFree, 0.4)
                                        implicitWidth: winTxt.implicitWidth + 12
                                        implicitHeight: 22

                                        Text {
                                            id: winTxt
                                            anchors.centerIn: parent
                                            text: "Свободен " + model.freeWindowText + " • " + model.minDepositText
                                            color: Theme.statusFree
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 11
                                            font.weight: Font.DemiBold
                                        }
                                    }

                                    Repeater {
                                        model: recCard.topReasons
                                        delegate: Rectangle {
                                            radius: 8
                                            color: Theme.surface
                                            border.width: 1
                                            border.color: Theme.borderSubtle
                                            implicitWidth: rsnRow.implicitWidth + 12
                                            implicitHeight: 22

                                            Row {
                                                id: rsnRow
                                                anchors.centerIn: parent
                                                spacing: 4
                                                OIcon { name: "check"; size: 10; iconColor: Theme.accent; anchors.verticalCenter: parent.verticalCenter }
                                                Text {
                                                    text: root.shortReasonText(modelData)
                                                    color: Theme.textSecondary
                                                    font.family: Theme.fontFamily
                                                    font.pixelSize: 11
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            OButton {
                                variant: recCard.isBest ? "primary" : "secondary"
                                iconName: "check"
                                text: "Выбрать стол"
                                onClicked: root.appController.applyRecommendedTable(index)
                            }
                        }
                    }

                    OEmptyState {
                        anchors.fill: parent
                        visible: root.appController && root.appController.tableRecModel.count === 0
                        iconName: "search"
                        title: "Нет свободных столов под критерии"
                        subtitle: "Измените время визита или снимите часть фильтров"
                    }
                }
            }

            // ================================================================
            // ВКЛАДКА 1: Гастрономический сомелье на всю ширину
            // ================================================================
            OCard {
                Layout.fillWidth: true
                Layout.fillHeight: true

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.s3

                    OSpinBox {
                        id: budgetSpin
                        label: "Макс. бюджет (" + (root.appController ? root.appController.currencyCode : "BYN") + ")"
                        value: 90
                        from: 25
                        to: 50000
                        stepSize: 10
                        suffix: " " + (root.appController ? root.appController.currencyCode : "BYN")
                        onValueModified: root.triggerMenuSearch()
                    }

                    OComboBox {
                        id: dietCombo
                        Layout.fillWidth: true
                        Layout.maximumWidth: 240
                        label: "Диетический профиль"
                        model: ["Все теги", "вегетарианское", "без глютена", "морепродукты", "легкое", "хит шефа"]
                        onActivated: root.triggerMenuSearch()
                    }

                    OSpinBox {
                        id: maxCalSpin
                        label: "Лимит ккал (0 = все)"
                        value: 0
                        from: 0
                        to: 2500
                        stepSize: 100
                        suffix: " ккал"
                        onValueModified: root.triggerMenuSearch()
                    }

                    OChip {
                        id: chipNoSpicy
                        Layout.alignment: Qt.AlignBottom
                        iconName: "leaf"
                        text: "Без острого"
                        onClicked: root.triggerMenuSearch()
                    }

                    Item { Layout.fillWidth: true }

                    OButton {
                        Layout.alignment: Qt.AlignBottom
                        variant: "primary"
                        iconName: "utensils"
                        text: "Сформировать сеты"
                        onClicked: root.triggerMenuSearch()
                    }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: Theme.borderSubtle }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: Theme.s3
                    model: root.appController ? root.appController.menuSetModel : null

                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    footer: Item {
                        width: 1
                        height: (root.appController && root.appController.preorderCartModel && root.appController.preorderCartModel.count > 0) ? 74 : 4
                    }

                    delegate: Rectangle {
                        id: setCard
                        readonly property var courses: model.dishesList || []
                        width: ListView.view.width
                        implicitHeight: menuSetCol.implicitHeight + Theme.s4
                        radius: Theme.rLg
                        color: Theme.surfaceRaised
                        border.width: 1
                        border.color: index === 0 ? Qt.alpha(Theme.accent, 0.55) : Theme.borderSubtle
                        clip: true

                        ColumnLayout {
                            id: menuSetCol
                            anchors.fill: parent
                            anchors.margins: Theme.s4
                            spacing: 10

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 10

                                Rectangle {
                                    radius: 8
                                    color: Theme.accentSubtle
                                    border.width: 1
                                    border.color: Qt.alpha(Theme.accent, 0.45)
                                    implicitWidth: courseCntTxt.implicitWidth + 12
                                    implicitHeight: 22

                                    Text {
                                        id: courseCntTxt
                                        anchors.centerIn: parent
                                        text: root.coursesLabel(setCard.courses.length)
                                        color: Theme.accent
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 10
                                        font.weight: Font.Bold
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: model.title
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontLg
                                    font.weight: Font.Bold
                                    elide: Text.ElideRight
                                }

                                Text {
                                    text: model.totalPriceText
                                    color: Theme.accent
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontXl
                                    font.weight: Font.Bold
                                }
                            }

                            // Чистый таймлайн курсов подачи на всю ширину экрана с авторскими миниатюрами блюд
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 7

                                Repeater {
                                    model: setCard.courses
                                    delegate: RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 10

                                        Rectangle {
                                            width: 24
                                            height: 24
                                            radius: 12
                                            color: Theme.surface
                                            border.width: 1.2
                                            border.color: Theme.accent

                                            Text {
                                                anchors.centerIn: parent
                                                text: String(index + 1)
                                                color: Theme.accent
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 11
                                                font.weight: Font.Bold
                                            }
                                        }

                                        ODishPhoto {
                                            Layout.preferredWidth: 38
                                            Layout.preferredHeight: 38
                                            photoUrl: modelData.photoUrl || ""
                                            category: modelData.category || ""
                                            cornerRadius: Theme.rSm
                                            imageScale: 1.12
                                        }

                                        Rectangle {
                                            radius: 6
                                            color: Theme.surface
                                            border.width: 1
                                            border.color: Theme.borderSubtle
                                            implicitWidth: Math.max(76, courseCatTxt.implicitWidth + 14)
                                            implicitHeight: 22

                                            Text {
                                                id: courseCatTxt
                                                anchors.centerIn: parent
                                                text: modelData.category
                                                color: Theme.textSecondary
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 11
                                                font.weight: Font.DemiBold
                                            }
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            Layout.minimumWidth: 0
                                            text: modelData.name
                                            color: Theme.textPrimary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontMd
                                            font.weight: Font.Medium
                                            elide: Text.ElideRight
                                        }

                                        Text {
                                            text: modelData.calories + " ккал"
                                            color: Theme.textMuted
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontXs
                                        }

                                        Text {
                                            text: modelData.priceText
                                            color: Theme.textPrimary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.fontMd
                                            font.weight: Font.Bold
                                        }
                                    }
                                }
                            }

                            Rectangle { Layout.fillWidth: true; height: 1; color: Theme.borderSubtle }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.s2

                                OChip {
                                    checkable: false
                                    interactive: false
                                    selected: false
                                    iconName: "flame"
                                    text: model.totalCalories + " ккал"
                                }

                                OChip {
                                    checkable: false
                                    interactive: false
                                    selected: false
                                    iconName: "clock"
                                    text: "~" + model.maxPrepTimeMin + " мин"
                                }

                                Item { Layout.fillWidth: true }

                                OButton {
                                    compact: true
                                    variant: "primary"
                                    iconName: "plus"
                                    text: "Весь сет в предзаказ"
                                    onClicked: root.appController.applyRecommendedMenuSet(index)
                                }
                            }
                        }
                    }

                    OEmptyState {
                        anchors.fill: parent
                        visible: root.appController && root.appController.menuSetModel.count === 0
                        iconName: "utensils"
                        title: "Не удалось собрать сет"
                        subtitle: "Увеличьте максимальный бюджет или снимите лимит ккал"
                    }
                }
            }
        }
    }
}
