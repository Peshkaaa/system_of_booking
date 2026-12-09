import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

Item {
    id: root
    property var appController: null
    property string selectedCategory: "Все категории"
    property string selectedTag: "Все теги"
    property int maxPriceFilter: 0

    readonly property string curCode: appController ? appController.currencyCode : "BYN"
    readonly property bool canEditMenu: !!(appController && appController.isManager)

    function applyFilters() {
        if (!appController) return
        appController.setMenuFilters(
            selectedCategory,
            selectedTag,
            menuSearchField.text,
            maxPriceFilter)
    }

    function openDishInfoById(targetDishId) {
        if (!appController) return
        var d = appController.getDishDetails(targetDishId)
        if (!d || !d.id) return
        var priceStr = Number(d.priceByn || 0).toFixed(2) + " " + curCode
        dishInfoPopup.openForDish(
            d.id,
            d.name || "",
            d.category || "",
            priceStr,
            d.description || "",
            d.weightGrams || 0,
            d.calories || 0,
            d.prepTimeMin || 0,
            0.0,
            d.tags || [])
    }

    function tagColor(tagStr) {
        if (tagStr === "хит шефа") return Theme.accent
        if (tagStr === "вегетарианское" || tagStr === "легкое") return Theme.statusFree
        if (tagStr === "без глютена") return Theme.vipGold
        if (tagStr === "морепродукты") return "#5BA4CF"
        if (tagStr === "острое") return Theme.statusSeated
        return Theme.textSecondary
    }

    function tagBg(tagStr) {
        if (tagStr === "хит шефа") return Theme.accentSubtle
        if (tagStr === "вегетарианское" || tagStr === "легкое") return Theme.statusFreeBg
        if (tagStr === "без глютена") return Theme.vipGoldBg
        if (tagStr === "морепродукты") return Theme.isDark ? "#182A36" : "#DFEFF9"
        if (tagStr === "острое") return Theme.statusSeatedBg
        return Theme.surface
    }

    DishEditorDialog {
        id: dishEditor
        appController: root.appController
    }

    ConfirmDialog {
        id: deleteDishConfirm
    }

    // Всплывающая карточка состава и описания блюда по клику на кнопку «?»
    Popup {
        id: dishInfoPopup
        objectName: "dishInfoPopup"
        property int infoDishId: 0
        property string infoName: ""
        property string infoCategory: ""
        property string infoPrice: ""
        property string infoDesc: ""
        property int infoWeight: 0
        property int infoCalories: 0
        property int infoPrepMin: 0
        property double infoRating: 0.0
        property var infoTags: []

        function openForDish(dId, dName, dCat, dPrice, dDesc, dWeight, dCal, dPrep, dRating, dTags) {
            infoDishId = dId
            infoName = dName
            infoCategory = dCat
            infoPrice = dPrice
            infoDesc = dDesc
            infoWeight = dWeight
            infoCalories = dCal
            infoPrepMin = dPrep
            infoRating = dRating
            infoTags = dTags || []
            open()
        }

        anchors.centerIn: Overlay.overlay
        width: Math.min(460, root.width - 40)
        padding: Theme.s5
        modal: true
        focus: true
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

        contentItem: ColumnLayout {
            spacing: Theme.s3

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Rectangle {
                    radius: 8
                    color: Theme.accentSubtle
                    border.width: 1
                    border.color: Qt.alpha(Theme.accent, 0.45)
                    implicitWidth: infoCatLbl.implicitWidth + 14
                    implicitHeight: 22

                    Text {
                        id: infoCatLbl
                        anchors.centerIn: parent
                        text: dishInfoPopup.infoCategory.toUpperCase()
                        color: Theme.accent
                        font.family: Theme.fontFamily
                        font.pixelSize: 10
                        font.weight: Font.Bold
                    }
                }

                Item { Layout.fillWidth: true }

                Text {
                    text: dishInfoPopup.infoPrice
                    color: Theme.accent
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontXl
                    font.weight: Font.Bold
                }

                OButton {
                    compact: true
                    variant: "ghost"
                    iconName: "close"
                    onClicked: dishInfoPopup.close()
                }
            }

            Text {
                Layout.fillWidth: true
                text: dishInfoPopup.infoName
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontLg
                font.weight: Font.Bold
                wrapMode: Text.WordWrap
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: infoDescText.implicitHeight + 20
                radius: Theme.rMd
                color: Theme.surfaceRaised
                border.width: 1
                border.color: Theme.borderSubtle

                Text {
                    id: infoDescText
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 10
                    text: dishInfoPopup.infoDesc.length > 0 ? dishInfoPopup.infoDesc : "Описание состава не указано"
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSm
                    wrapMode: Text.WordWrap
                }
            }

            Flow {
                visible: dishInfoPopup.infoTags.length > 0
                Layout.fillWidth: true
                spacing: 6

                Repeater {
                    model: dishInfoPopup.infoTags
                    delegate: Rectangle {
                        radius: 8
                        color: root.tagBg(modelData)
                        border.width: 1
                        border.color: Qt.alpha(root.tagColor(modelData), 0.45)
                        implicitWidth: popTagTxt.implicitWidth + 12
                        implicitHeight: 20

                        Text {
                            id: popTagTxt
                            anchors.centerIn: parent
                            text: modelData === "хит шефа" ? "✦ Хит шефа" : modelData
                            color: root.tagColor(modelData)
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.Bold
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Text {
                    Layout.fillWidth: true
                    text: dishInfoPopup.infoWeight + " г  •  " + dishInfoPopup.infoCalories + " ккал  •  ~" + dishInfoPopup.infoPrepMin + " мин"
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontSm
                }

                Row {
                    visible: dishInfoPopup.infoRating > 0
                    spacing: 3
                    OIcon {
                        name: "star"
                        size: 13
                        iconColor: Theme.vipGold
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        text: dishInfoPopup.infoRating.toFixed(1)
                        color: Theme.vipGold
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSm
                        font.weight: Font.Bold
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s2

                OButton {
                    Layout.fillWidth: true
                    variant: "secondary"
                    text: "Закрыть"
                    onClicked: dishInfoPopup.close()
                }

                OButton {
                    Layout.fillWidth: true
                    variant: "primary"
                    iconName: "plus"
                    text: "В предзаказ"
                    onClicked: {
                        if (root.appController && dishInfoPopup.infoDishId > 0) {
                            root.appController.addDishByIdToCart(dishInfoPopup.infoDishId, 1)
                        }
                        dishInfoPopup.close()
                    }
                }
            }
        }
    }

    Connections {
        target: root.appController
        function onAuthChanged() {
            if (root.appController && root.appController.isLocked) {
                dishEditor.close()
                deleteDishConfirm.close()
                dishInfoPopup.close()
            }
        }
    }

    OCard {
        anchors.fill: parent

        // Строка категорий и кнопки добавления блюда
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s2

            Flow {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 6

                Repeater {
                    model: ["Все категории", "Закуски", "Супы", "Горячее", "Десерты", "Напитки"]
                    delegate: OChip {
                        checkable: false
                        text: modelData
                        selected: root.selectedCategory === modelData
                        onClicked: {
                            root.selectedCategory = modelData
                            root.applyFilters()
                        }
                    }
                }
            }

            OButton {
                visible: root.canEditMenu
                Layout.alignment: Qt.AlignTop
                variant: "primary"
                iconName: "plus"
                text: "Добавить блюдо"
                onClicked: dishEditor.openForCreate()
            }
        }

        // Строка диетических тегов, поиска и лимита цены
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s2

            Flow {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 6

                Repeater {
                    model: ["Все теги", "хит шефа", "вегетарианское", "без глютена", "морепродукты", "легкое", "острое"]
                    delegate: OChip {
                        checkable: false
                        text: modelData === "Все теги" ? modelData : ("#" + modelData)
                        selected: root.selectedTag === modelData
                        onClicked: {
                            root.selectedTag = modelData
                            root.applyFilters()
                        }
                    }
                }
            }

            OTextField {
                id: menuSearchField
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 215
                Layout.minimumWidth: 130
                placeholderText: "Поиск блюда или ингредиента..."
                onTextEdited: root.applyFilters()
            }

            OSpinBox {
                controlled: true
                Layout.alignment: Qt.AlignTop
                value: root.maxPriceFilter
                from: 0
                to: 50000
                stepSize: 10
                suffix: root.maxPriceFilter === 0 ? (" " + root.curCode + " (все)") : (" " + root.curCode + " макс.")
                onValueModified: function(val) {
                    root.maxPriceFilter = val
                    root.applyFilters()
                }
            }
        }

        // Гастрономическая витрина блюд с векторными иллюстрациями подачи
        GridView {
            id: dishesGrid
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            cellWidth: Math.max(280, Math.floor(width / Math.max(1, Math.floor(width / 430))))
            cellHeight: 112
            model: root.appController ? root.appController.dishModel : null

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
            footer: Item {
                width: dishesGrid.width
                height: (root.appController && root.appController.preorderCartModel && root.appController.preorderCartModel.count > 0) ? 76 : 4
            }

            delegate: Item {
                id: dishDelegate
                readonly property int dId: model.dishId
                readonly property string dName: model.name
                readonly property string dCategory: model.category
                readonly property string dPriceText: model.priceText
                readonly property int dWeight: model.weightGrams
                readonly property int dCalories: model.calories
                readonly property int dPrepMin: model.prepTimeMin
                readonly property string dDesc: model.description
                readonly property double dRating: model.rating
                readonly property bool dChefHit: model.isChefHit
                readonly property var dTags: model.tagsList || []

                width: dishesGrid.cellWidth
                height: dishesGrid.cellHeight

                Rectangle {
                    id: dishCardRect
                    anchors.fill: parent
                    anchors.margins: 5
                    radius: Theme.rLg
                    color: dishCardHover.containsMouse ? Theme.surfaceHover : Theme.surfaceRaised
                    border.width: 1
                    border.color: dishCardHover.containsMouse ? Theme.borderStrong : Theme.borderSubtle
                    clip: true

                    Behavior on color { ColorAnimation { duration: 130 } }
                    Behavior on border.color { ColorAnimation { duration: 130 } }

                    MouseArea {
                        id: dishCardHover
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.NoButton
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 12

                        // ====================================================
                        // Авторский гастрономический медальон блюда (вид подачи сверху)
                        // ====================================================
                        Rectangle {
                            Layout.preferredWidth: 78
                            Layout.preferredHeight: 86
                            Layout.alignment: Qt.AlignVCenter
                            radius: Theme.rMd
                            clip: true
                            border.width: 1
                            border.color: Qt.alpha(Theme.borderStrong, 0.45)
                            color: {
                                var cat = dishDelegate.dCategory
                                if (Theme.isDark) {
                                    if (cat === "Горячее") return "#2B1D17"
                                    if (cat === "Закуски") return "#1D2822"
                                    if (cat === "Супы")    return "#2A2418"
                                    if (cat === "Десерты") return "#2B1E26"
                                    return "#19252E"
                                } else {
                                    if (cat === "Горячее") return "#F8E5DA"
                                    if (cat === "Закуски") return "#E2F1E6"
                                    if (cat === "Супы")    return "#F8EEDB"
                                    if (cat === "Десерты") return "#F6E3EE"
                                    return "#E0EEF8"
                                }
                            }

                            Canvas {
                                id: dishArtCanvas
                                anchors.fill: parent
                                antialiasing: true
                                renderStrategy: Canvas.Cooperative

                                Connections {
                                    target: Theme
                                    function onIsDarkChanged() { dishArtCanvas.requestPaint() }
                                }

                                onPaint: {
                                    var ctx = getContext("2d")
                                    ctx.reset()
                                    var w = width
                                    var h = height
                                    var cx = w * 0.5
                                    var cy = h * 0.39
                                    var s = Math.min(1.0, (h - 24) / 68.0)
                                    ctx.save()
                                    ctx.translate(cx, cy)
                                    ctx.scale(s, s)
                                    ctx.translate(-cx, -cy)
                                    var dark = Theme.isDark
                                    var cat = dishDelegate.dCategory

                                    // Тень под фарфоровой/сланцевой тарелкой
                                    ctx.beginPath()
                                    ctx.ellipse(cx - 31, cy - 29, 62, 62)
                                    ctx.fillStyle = dark ? "rgba(0,0,0,0.36)" : "rgba(40,25,15,0.12)"
                                    ctx.fill()

                                    // Тарелка подачи
                                    ctx.beginPath()
                                    ctx.ellipse(cx - 30, cy - 30, 60, 60)
                                    ctx.fillStyle = dark ? "#332E2A" : "#FFFFFF"
                                    ctx.fill()
                                    ctx.lineWidth = 1.2
                                    ctx.strokeStyle = dark ? "rgba(255,245,235,0.16)" : "rgba(60,45,30,0.12)"
                                    ctx.stroke()

                                    // Внутреннее зеркало тарелки
                                    ctx.beginPath()
                                    ctx.ellipse(cx - 22, cy - 22, 44, 44)
                                    ctx.strokeStyle = dark ? "rgba(255,245,235,0.08)" : "rgba(60,45,30,0.07)"
                                    ctx.lineWidth = 1
                                    ctx.stroke()

                                    if (cat === "Горячее") {
                                        // Стейк / филе с полосками гриля, веточкой розмарина и каплями демигласа
                                        ctx.beginPath()
                                        ctx.ellipse(cx - 16, cy - 11, 30, 21)
                                        ctx.fillStyle = "#9C4A2D"
                                        ctx.fill()
                                        ctx.strokeStyle = "#692D18"
                                        ctx.lineWidth = 1.2
                                        ctx.stroke()

                                        // Полоски гриля
                                        ctx.strokeStyle = "#4A1E0E"
                                        ctx.lineWidth = 1.6
                                        for (var gi = -8; gi <= 8; gi += 5) {
                                            ctx.beginPath()
                                            ctx.moveTo(cx + gi - 3, cy - 7)
                                            ctx.lineTo(cx + gi + 2, cy + 6)
                                            ctx.stroke()
                                        }
                                        // Веточка зелени и капли соуса
                                        ctx.strokeStyle = "#6FB06A"
                                        ctx.lineWidth = 1.8
                                        ctx.beginPath()
                                        ctx.moveTo(cx - 10, cy - 13); ctx.lineTo(cx + 9, cy - 15)
                                        ctx.stroke()
                                        ctx.fillStyle = "#D97E4A"
                                        ctx.beginPath(); ctx.ellipse(cx + 11, cy + 9, 5, 5); ctx.fill()
                                        ctx.beginPath(); ctx.ellipse(cx + 5, cy + 14, 3.5, 3.5); ctx.fill()
                                    } else if (cat === "Закуски") {
                                        // Авторский тартар / буррата в кулинарном кольце с муссом авокадо
                                        ctx.beginPath()
                                        ctx.ellipse(cx - 14, cy - 14, 28, 28)
                                        ctx.fillStyle = "#E07A5F"
                                        ctx.fill()
                                        ctx.beginPath()
                                        ctx.ellipse(cx - 8, cy - 8, 16, 16)
                                        ctx.fillStyle = "#81B29A"
                                        ctx.fill()
                                        ctx.beginPath()
                                        ctx.ellipse(cx - 3, cy - 3, 6, 6)
                                        ctx.fillStyle = "#F4F1DE"
                                        ctx.fill()
                                    } else if (cat === "Супы") {
                                        // Крем-суп с трюфельной спиралью сливок и зеленью
                                        ctx.beginPath()
                                        ctx.ellipse(cx - 18, cy - 18, 36, 36)
                                        ctx.fillStyle = "#C9965B"
                                        ctx.fill()
                                        ctx.strokeStyle = "#FFF5E4"
                                        ctx.lineWidth = 1.6
                                        ctx.beginPath()
                                        ctx.arc(cx, cy, 9, 0, Math.PI * 1.65, false)
                                        ctx.stroke()
                                        ctx.fillStyle = "#5E9E62"
                                        ctx.beginPath(); ctx.ellipse(cx - 3, cy - 3, 6, 6); ctx.fill()
                                    } else if (cat === "Десерты") {
                                        // Авторский десерт с фисташковым кремом и ягодой
                                        ctx.beginPath()
                                        ctx.moveTo(cx - 14, cy + 10)
                                        ctx.lineTo(cx + 14, cy + 10)
                                        ctx.lineTo(cx + 6, cy - 13)
                                        ctx.closePath()
                                        ctx.fillStyle = "#D4A373"
                                        ctx.fill()
                                        ctx.beginPath()
                                        ctx.ellipse(cx - 5, cy - 11, 10, 10)
                                        ctx.fillStyle = "#C94A5A"
                                        ctx.fill()
                                        ctx.beginPath()
                                        ctx.ellipse(cx + 4, cy - 6, 6, 6)
                                        ctx.fillStyle = "#8CB369"
                                        ctx.fill()
                                    } else {
                                        // Авторский коктейль / лимонад со льдом и долькой цитруса
                                        ctx.beginPath()
                                        ctx.ellipse(cx - 15, cy - 15, 30, 30)
                                        ctx.fillStyle = "#4EA8DE"
                                        ctx.fill()
                                        ctx.strokeStyle = "#BCE4FA"
                                        ctx.lineWidth = 1.5
                                        ctx.stroke()
                                        // Долька лайма/апельсина
                                        ctx.beginPath()
                                        ctx.arc(cx + 6, cy - 6, 8, 0, Math.PI * 1.2, false)
                                        ctx.fillStyle = "#F4A261"
                                        ctx.fill()
                                        // Кубики льда
                                        ctx.strokeStyle = "#FFFFFF"
                                        ctx.lineWidth = 1.2
                                        ctx.strokeRect(cx - 9, cy - 4, 8, 8)
                                        ctx.strokeRect(cx - 2, cy + 2, 7, 7)
                                    }
                                    ctx.restore()
                                }
                            }

                            // Компактная подпись категории внизу медальона
                            Rectangle {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                anchors.margins: 4
                                height: 18
                                radius: 6
                                color: Theme.isDark ? Qt.alpha("#12100E", 0.78) : Qt.alpha("#FFFFFF", 0.86)

                                Text {
                                    anchors.centerIn: parent
                                    text: dishDelegate.dCategory.toUpperCase()
                                    color: Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 8
                                    font.weight: Font.Bold
                                    font.letterSpacing: 0.6
                                }
                            }
                        }

                        // ====================================================
                        // Правая информационная часть карточки блюда
                        // ====================================================
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 4

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                Text {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: dishDelegate.dName
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontMd
                                    font.weight: Font.Bold
                                    elide: Text.ElideRight
                                }

                                Text {
                                    text: dishDelegate.dPriceText
                                    color: Theme.accent
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontLg
                                    font.weight: Font.Bold
                                }
                            }

                            // Цветные диетические и фирменные бейджи блюда
                            Row {
                                Layout.fillWidth: true
                                spacing: 5
                                clip: true

                                Repeater {
                                    model: dishDelegate.dTags
                                    delegate: Rectangle {
                                        radius: 8
                                        color: root.tagBg(modelData)
                                        border.width: 1
                                        border.color: Qt.alpha(root.tagColor(modelData), 0.45)
                                        implicitWidth: dTagTxt.implicitWidth + 10
                                        implicitHeight: 17

                                        Text {
                                            id: dTagTxt
                                            anchors.centerIn: parent
                                            text: modelData === "хит шефа" ? "✦ Хит шефа" : modelData
                                            color: root.tagColor(modelData)
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 9
                                            font.weight: Font.Bold
                                        }
                                    }
                                }
                            }

                            Item { Layout.fillHeight: true }

                            // Нижняя строка: граммовка/калории/тайминг, рейтинг и кнопки
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Text {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: dishDelegate.dWeight + "г • " + dishDelegate.dCalories + " ккал • " + dishDelegate.dPrepMin + "м"
                                    color: Theme.textMuted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                }

                                Row {
                                    visible: dishDelegate.dRating > 0
                                    spacing: 2
                                    OIcon {
                                        name: "star"
                                        size: 11
                                        iconColor: Theme.vipGold
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                    Text {
                                        text: dishDelegate.dRating.toFixed(1)
                                        color: Theme.vipGold
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 11
                                        font.weight: Font.Bold
                                    }
                                }

                                OButton {
                                    objectName: "dishInfoBtn_" + dishDelegate.dId
                                    compact: true
                                    variant: "secondary"
                                    iconName: "help"
                                    tooltipText: "Состав и описание блюда"
                                    onClicked: dishInfoPopup.openForDish(
                                        dishDelegate.dId,
                                        dishDelegate.dName,
                                        dishDelegate.dCategory,
                                        dishDelegate.dPriceText,
                                        dishDelegate.dDesc,
                                        dishDelegate.dWeight,
                                        dishDelegate.dCalories,
                                        dishDelegate.dPrepMin,
                                        dishDelegate.dRating,
                                        dishDelegate.dTags)
                                }

                                OButton {
                                    compact: true
                                    variant: "primary"
                                    iconName: "plus"
                                    text: "В предзаказ"
                                    onClicked: root.appController.addDishByIdToCart(dishDelegate.dId, 1)
                                }

                                OButton {
                                    visible: root.canEditMenu
                                    compact: true
                                    variant: "secondary"
                                    iconName: "edit"
                                    tooltipText: "Редактировать блюдо"
                                    onClicked: dishEditor.openForEdit(dishDelegate.dId)
                                }

                                OButton {
                                    visible: root.canEditMenu
                                    compact: true
                                    variant: "danger"
                                    iconName: "trash"
                                    tooltipText: "Скрыть блюдо из активного меню"
                                    onClicked: {
                                        var targetId = dishDelegate.dId
                                        var targetName = dishDelegate.dName
                                        deleteDishConfirm.openConfirm(
                                            "Скрыть блюдо из меню?",
                                            "Блюдо «" + targetName + "» будет выведено из активного меню. Прошлые чеки и предзаказы сохранятся.",
                                            "Скрыть блюдо",
                                            true,
                                            function() {
                                                root.appController.deleteDish(targetId)
                                            })
                                    }
                                }
                            }
                        }
                    }
                }
            }

            OEmptyState {
                anchors.fill: parent
                visible: root.appController && root.appController.dishModel.count === 0
                iconName: "utensils"
                title: "Блюда не найдены"
                subtitle: "Попробуйте сбросить фильтры категории, тега или максимальной цены"
            }
        }
    }
}
