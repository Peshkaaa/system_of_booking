import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

Item {
    id: root
    property var appController: null

    function coursesLabel(n) {
        var m10 = n % 10
        var m100 = n % 100
        if (m10 === 1 && m100 !== 11) return n + " КУРС"
        if (m10 >= 2 && m10 <= 4 && (m100 < 12 || m100 > 14)) return n + " КУРСА"
        return n + " КУРСОВ"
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

    RowLayout {
        anchors.fill: parent
        spacing: Theme.s4

        // ====================================================================
        // ЛЕВАЯ ПОЛОВИНА: Умный подбор столика с радиальной шкалой совпадения
        // ====================================================================
        OCard {
            Layout.fillWidth: true
            Layout.fillHeight: true
            title: "Умный подбор столика"
            subtitle: "Многофакторный скоринг (0..99 баллов) с учётом повода визита, удобств и рейтинга отзывов"

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s2

                OSpinBox {
                    id: recPartySpin
                    label: "Число гостей"
                    value: 2
                    from: 1
                    to: 20
                    suffix: " чел."
                    onValueModified: root.triggerTableSearch()
                }

                OComboBox {
                    id: recOccasionCombo
                    Layout.fillWidth: true
                    label: "Повод визита"
                    model: ["Свидание", "Деловая встреча", "День рождения", "Семейный ужин", "Обычный визит"]
                    onActivated: root.triggerTableSearch()
                }

                OComboBox {
                    id: recZoneCombo
                    Layout.fillWidth: true
                    label: "Предпочтительная зона"
                    model: ["Любая зона", "Панорамные окна", "Летняя терраса", "Основной зал", "VIP-каминная", "Барная зона"]
                    onActivated: root.triggerTableSearch()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 6

                Flow {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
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
                    Layout.alignment: Qt.AlignTop
                    compact: true
                    variant: "primary"
                    iconName: "sparkles"
                    text: "Подобрать"
                    onClicked: root.triggerTableSearch()
                }
            }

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
                    readonly property var reasonsArr: model.reasonsList || []

                    width: ListView.view.width
                    implicitHeight: tblRecCol.implicitHeight + Theme.s4
                    radius: Theme.rLg
                    color: isBest ? (Theme.isDark ? "#27201A" : "#FFFBF6") : Theme.surfaceRaised
                    border.width: isBest ? 1.5 : 1
                    border.color: isBest ? Theme.accent : Theme.borderSubtle
                    clip: true

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: Theme.s3
                        spacing: Theme.s3

                        // Векторный радиальный Ring-индикатор совпадения (0..99%)
                        Item {
                            Layout.preferredWidth: 60
                            Layout.preferredHeight: 60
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
                                    var r = 25
                                    var ratio = Math.max(0.05, Math.min(1.0, recCard.scoreVal / 100.0))

                                    // Фоновое кольцо
                                    ctx.beginPath()
                                    ctx.arc(cx, cy, r, 0, Math.PI * 2)
                                    ctx.lineWidth = 4.5
                                    ctx.strokeStyle = Theme.isDark ? "rgba(255,255,255,0.08)" : "rgba(0,0,0,0.08)"
                                    ctx.stroke()

                                    // Активная дуга оценки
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
                            spacing: 4

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Text {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: "Стол #" + model.tableId + " [" + model.code + "] • " + model.zone
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontMd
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
                                        size: 12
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

                            Text {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                text: "Окно посадки: " + model.freeWindowText + " • Депозит: " + model.minDepositText
                                color: Theme.statusFree
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }

                            // Наглядные чипы преимуществ стола
                            Flow {
                                Layout.fillWidth: true
                                spacing: 5

                                Repeater {
                                    model: recCard.reasonsArr
                                    delegate: Rectangle {
                                        radius: 8
                                        color: Theme.surface
                                        border.width: 1
                                        border.color: Theme.borderSubtle
                                        implicitWidth: Math.min(280, rsnRow.implicitWidth + 10)
                                        implicitHeight: 20

                                        Row {
                                            id: rsnRow
                                            anchors.centerIn: parent
                                            spacing: 4
                                            OIcon { name: "check"; size: 10; iconColor: Theme.accent; anchors.verticalCenter: parent.verticalCenter }
                                            Text {
                                                width: Math.min(implicitWidth, 252)
                                                text: modelData
                                                color: Theme.textSecondary
                                                font.family: Theme.fontFamily
                                                font.pixelSize: 10
                                                elide: Text.ElideRight
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        OButton {
                            compact: true
                            variant: recCard.isBest ? "primary" : "secondary"
                            text: "Выбрать"
                            onClicked: root.appController.applyRecommendedTable(index)
                        }
                    }
                }

                OEmptyState {
                    anchors.fill: parent
                    visible: root.appController && root.appController.tableRecModel.count === 0
                    iconName: "search"
                    title: "Нет свободных столов под критерии"
                    subtitle: "Попробуйте изменить время визита или ослабить фильтры удобств"
                }
            }
        }

        // ====================================================================
        // ПРАВАЯ ПОЛОВИНА: Гастрономический сомелье с дегустационным таймлайном курсов
        // ====================================================================
        OCard {
            Layout.fillWidth: true
            Layout.fillHeight: true
            title: "Гастрономический сомелье «" + (root.appController ? root.appController.restaurantName : "Ольха") + "»"
            subtitle: "Дегустационная подача курсов (закуска/суп → основное → напиток/десерт) под ваш бюджет"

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
                    label: "Диетический профиль"
                    model: ["Все теги", "вегетарианское", "без глютена", "морепродукты", "легкое", "хит шефа"]
                    onActivated: root.triggerMenuSearch()
                }

                OSpinBox {
                    id: maxCalSpin
                    label: "Лимит ккал (0 = без лим.)"
                    value: 0
                    from: 0
                    to: 2500
                    stepSize: 100
                    suffix: " ккал"
                    onValueModified: root.triggerMenuSearch()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s2

                OChip {
                    id: chipNoSpicy
                    iconName: "leaf"
                    text: "Исключить острое"
                    onClicked: root.triggerMenuSearch()
                }

                Item { Layout.fillWidth: true }

                OButton {
                    variant: "primary"
                    iconName: "utensils"
                    text: "Сформировать сеты"
                    onClicked: root.triggerMenuSearch()
                }
            }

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
                        anchors.margins: Theme.s3
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Rectangle {
                                radius: 8
                                color: Theme.accentSubtle
                                border.width: 1
                                border.color: Qt.alpha(Theme.accent, 0.45)
                                implicitWidth: courseCntTxt.implicitWidth + 10
                                implicitHeight: 20

                                Text {
                                    id: courseCntTxt
                                    anchors.centerIn: parent
                                    text: root.coursesLabel(setCard.courses.length)
                                    color: Theme.accent
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 9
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
                                font.pixelSize: Theme.fontLg
                                font.weight: Font.Bold
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            text: model.explanation
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                            wrapMode: Text.WordWrap
                        }

                        // Дегустационный таймлайн курсов подачи
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4

                            Repeater {
                                model: setCard.courses
                                delegate: RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    // Номер курса в кружке
                                    Rectangle {
                                        width: 22
                                        height: 22
                                        radius: 11
                                        color: Theme.surface
                                        border.width: 1.2
                                        border.color: Theme.accent

                                        Text {
                                            anchors.centerIn: parent
                                            text: String(index + 1)
                                            color: Theme.accent
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 10
                                            font.weight: Font.Bold
                                        }
                                    }

                                    Rectangle {
                                        radius: 6
                                        color: Theme.surface
                                        border.width: 1
                                        border.color: Theme.borderSubtle
                                        implicitWidth: Math.max(66, courseCatTxt.implicitWidth + 12)
                                        implicitHeight: 20

                                        Text {
                                            id: courseCatTxt
                                            anchors.centerIn: parent
                                            text: modelData.category
                                            color: Theme.textSecondary
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 10
                                            font.weight: Font.DemiBold
                                        }
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        text: modelData.name
                                        color: Theme.textPrimary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSm
                                        font.weight: Font.Medium
                                        elide: Text.ElideRight
                                    }

                                    Text {
                                        text: modelData.calories + " ккал"
                                        color: Theme.textMuted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 10
                                    }

                                    Text {
                                        text: modelData.priceText
                                        color: Theme.textPrimary
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontSm
                                        font.weight: Font.Bold
                                    }
                                }
                            }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.borderSubtle }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: Theme.s2

                            Flow {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                spacing: 6

                                OChip {
                                    checkable: false
                                    interactive: false
                                    selected: false
                                    iconName: "flame"
                                    text: model.totalCalories + " ккал суммарно"
                                }

                                OChip {
                                    checkable: false
                                    interactive: false
                                    selected: false
                                    iconName: "clock"
                                    text: "подача ~" + model.maxPrepTimeMin + " мин"
                                }
                            }

                            OButton {
                                Layout.alignment: Qt.AlignVCenter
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
                    subtitle: "Увеличьте максимальный бюджет или ослабьте ограничение по калориям"
                }
            }
        }
    }
}
