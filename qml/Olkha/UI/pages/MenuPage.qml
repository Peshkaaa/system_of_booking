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
            Number(d.rating || 0.0),
            d.tags || [],
            d.photoUrl || "")
    }

    function openDishEditorById(targetDishId) {
        dishEditor.openForEdit(targetDishId)
    }

    function openDishEditorForCreate() {
        dishEditor.openForCreate()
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
        objectName: "dishEditorDialog"
        appController: root.appController
    }

    ConfirmDialog {
        id: deleteDishConfirm
    }

    // Всплывающая карточка состава и описания блюда по клику на фото или кнопку «?»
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
        property string infoPhotoUrl: ""

        function openForDish(dId, dName, dCat, dPrice, dDesc, dWeight, dCal, dPrep, dRating, dTags, dPhotoUrl) {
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
            infoPhotoUrl = dPhotoUrl || ""
            open()
        }

        anchors.centerIn: Overlay.overlay
        readonly property real maxPopupWidthForHeight: Overlay.overlay ? Math.max(320, Overlay.overlay.height - 300) : 400
        width: Math.min(400, maxPopupWidthForHeight, root.width - 40)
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

            // Полное квадратное 1:1 фото блюда целиком без обрезки (+ векторный фолбэк)
            ODishPhoto {
                id: popupHeroBox
                Layout.fillWidth: true
                Layout.preferredHeight: hasPhoto ? Math.max(200, dishInfoPopup.availableWidth) : 116
                photoUrl: dishInfoPopup.infoPhotoUrl
                category: dishInfoPopup.infoCategory
                cornerRadius: Theme.rLg
                heroBackdrop: true
                activeEffect: dishInfoPopup.opened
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
                readonly property string dPhotoUrl: model.photoUrl || ""

                width: dishesGrid.cellWidth
                height: dishesGrid.cellHeight

                Rectangle {
                    id: dishCardRect
                    anchors.fill: parent
                    anchors.margins: 5
                    radius: Theme.rLg
                    color: (dishCardHover.containsMouse || dishThumbMouse.containsMouse) ? Theme.surfaceHover : Theme.surfaceRaised
                    border.width: 1
                    border.color: (dishCardHover.containsMouse || dishThumbMouse.containsMouse) ? Theme.borderStrong : Theme.borderSubtle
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
                        // Авторское фото блюда в едином стиле «Ольхи» (+ векторный фолбэк)
                        // ====================================================
                        ODishPhoto {
                            id: dishThumbBox
                            Layout.preferredWidth: 82
                            Layout.preferredHeight: 86
                            Layout.alignment: Qt.AlignVCenter
                            photoUrl: dishDelegate.dPhotoUrl
                            category: dishDelegate.dCategory
                            cornerRadius: Theme.rMd
                            imageScale: 1.15
                            imageOffsetY: -5
                            hovered: dishThumbMouse.containsMouse
                            showBottomGradient: true
                            bottomLabel: dishDelegate.dCategory.toUpperCase()

                            // Ненавязчивый индикатор увеличения по наведению
                            Rectangle {
                                anchors.top: parent.top
                                anchors.right: parent.right
                                anchors.margins: 4
                                width: 18
                                height: 18
                                radius: 9
                                color: "#BF12100E"
                                border.width: 1
                                border.color: Qt.alpha(Theme.accent, 0.65)
                                opacity: dishThumbMouse.containsMouse ? 1.0 : 0.0
                                visible: opacity > 0.01

                                Behavior on opacity { NumberAnimation { duration: 130 } }

                                OIcon {
                                    anchors.centerIn: parent
                                    name: "zoom-in"
                                    size: 10
                                    iconColor: "#F5EFE6"
                                }
                            }

                            ToolTip {
                                parent: dishThumbBox
                                visible: dishThumbMouse.containsMouse
                                delay: 500
                                timeout: 3500
                                margins: 8
                                padding: 7

                                contentItem: Text {
                                    text: "Открыть фото и состав блюда"
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontXs
                                }

                                background: Rectangle {
                                    color: Theme.surfaceRaised
                                    border.width: 1
                                    border.color: Theme.borderStrong
                                    radius: Theme.rSm
                                }
                            }

                            // Кликабельная область миниатюры открывает попап блюда
                            MouseArea {
                                id: dishThumbMouse
                                objectName: "dishThumbBtn_" + dishDelegate.dId
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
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
                                    dishDelegate.dTags,
                                    dishDelegate.dPhotoUrl)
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
                                        dishDelegate.dTags,
                                        dishDelegate.dPhotoUrl)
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
