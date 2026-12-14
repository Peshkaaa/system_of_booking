import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import Olkha.UI

Popup {
    id: root
    property var appController: null
    property int dishId: 0
    property var selectedTags: []
    property string currentImagePath: ""
    property bool galleryExpanded: false
    property var photoPresets: []

    readonly property bool isBuiltInDemoDish: dishId >= 1 && dishId <= 14
    readonly property string previewPhotoUrl: appController
        ? appController.resolveDishPhotoUrl(root.dishId, root.currentImagePath)
        : ""

    readonly property string photoStatusLabel: {
        var p = currentImagePath.trim()
        if (p.indexOf("custom:") === 0) return "Загружено пользовательское фото"
        if (p.indexOf("preset:") === 0) return "Выбрано из коллекции «Ольхи»"
        if (p === "none") return "Фото скрыто (векторная подача)"
        if (isBuiltInDemoDish) return "Штатное авторское фото меню"
        return "Векторная подача (фото не задано)"
    }

    readonly property var categoryOptions: [
        "Закуски",
        "Супы",
        "Горячее",
        "Десерты",
        "Напитки"
    ]

    readonly property var availableTags: [
        "хит шефа",
        "вегетарианское",
        "без глютена",
        "морепродукты",
        "легкое",
        "острое"
    ]

    function loadPresets() {
        if (appController && photoPresets.length === 0) {
            photoPresets = appController.builtInDishPhotoPresets()
        }
    }

    function openForCreate() {
        loadPresets()
        dishId = 0
        nameField.text = ""
        categoryCombo.currentIndex = 2 // Горячее
        priceField.text = "28.00"
        weightSpin.value = 260
        caloriesSpin.value = 380
        prepSpin.value = 18
        selectedTags = ["хит шефа"]
        descField.text = ""
        currentImagePath = ""
        galleryExpanded = false
        open()
    }

    function openForEdit(targetDishId) {
        if (!appController) return
        loadPresets()
        var d = appController.getDishDetails(targetDishId)
        if (!d || !d.id || d.id <= 0) return
        dishId = d.id
        nameField.text = d.name
        var cIdx = categoryOptions.indexOf(d.category)
        categoryCombo.currentIndex = cIdx >= 0 ? cIdx : 2
        priceField.text = Number(d.priceByn).toFixed(2)
        weightSpin.value = d.weightGrams
        caloriesSpin.value = d.calories
        prepSpin.value = d.prepTimeMin
        selectedTags = d.tags ? d.tags.slice() : []
        descField.text = d.description
        nameField.cursorPosition = 0
        descField.cursorPosition = 0
        currentImagePath = d.imagePath || ""
        galleryExpanded = false
        open()
    }

    function hasTag(tag) {
        return selectedTags.indexOf(tag) >= 0
    }

    function toggleTag(tag) {
        var copy = selectedTags.slice()
        var idx = copy.indexOf(tag)
        if (idx >= 0) copy.splice(idx, 1)
        else copy.push(tag)
        selectedTags = copy
    }

    FileDialog {
        id: photoFileDialog
        title: "Выберите фото блюда"
        fileMode: FileDialog.OpenFile
        nameFilters: ["Изображения (*.jpg *.jpeg *.png *.webp *.bmp)", "Все файлы (*)"]
        onAccepted: {
            if (!root.appController) return
            var importedToken = root.appController.importDishPhoto(selectedFile.toString())
            if (importedToken && importedToken.length > 0) {
                root.currentImagePath = importedToken
                root.galleryExpanded = false
            }
        }
    }

    anchors.centerIn: Overlay.overlay
    width: Math.min(540, Overlay.overlay ? Math.max(320, Overlay.overlay.width - 32) : 540)
    height: Math.min(
        editorCol.implicitHeight + topPadding + bottomPadding,
        Overlay.overlay ? Math.max(340, Overlay.overlay.height - 28) : 680)
    modal: true
    focus: true
    padding: Theme.s5
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    Overlay.modal: Rectangle {
        color: "#990E0D0C"
    }

    background: Rectangle {
        radius: Theme.rLg
        color: Theme.surface
        border.width: 1.5
        border.color: Theme.borderStrong
    }

    contentItem: Flickable {
        clip: true
        contentWidth: width
        contentHeight: editorCol.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

        ColumnLayout {
            id: editorCol
            width: parent.width
            spacing: Theme.s3

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s2

                Text {
                    Layout.fillWidth: true
                    text: root.dishId > 0
                        ? ("Редактирование блюда #" + root.dishId)
                        : ("Новое блюдо в меню «" + (root.appController ? root.appController.restaurantName : "Ольха") + "»")
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontXl
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }

                OButton {
                    compact: true
                    variant: "ghost"
                    iconName: "close"
                    onClicked: root.close()
                }
            }

            // Блок выбора и редактирования фото блюда
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: photoBlockCol.implicitHeight + 20
                radius: Theme.rMd
                color: Theme.surfaceRaised
                border.width: 1
                border.color: Theme.borderSubtle

                ColumnLayout {
                    id: photoBlockCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 10
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        ODishPhoto {
                            id: editorPhotoPreview
                            objectName: "dishEditorPhotoPreview"
                            Layout.preferredWidth: 78
                            Layout.preferredHeight: 78
                            Layout.alignment: Qt.AlignVCenter
                            photoUrl: root.previewPhotoUrl
                            category: categoryCombo.displayText
                            cornerRadius: Theme.rMd
                            imageScale: 1.06
                            activeEffect: root.opened
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Text {
                                text: "Фотография блюда"
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontMd
                                font.weight: Font.DemiBold
                            }

                            Text {
                                Layout.fillWidth: true
                                text: root.photoStatusLabel + " • JPG/PNG/WEBP авто-кадрируются в 480×480"
                                color: Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontXs
                                wrapMode: Text.WordWrap
                            }

                            Flow {
                                Layout.fillWidth: true
                                spacing: 6

                                OButton {
                                    objectName: "dishPhotoUploadBtn"
                                    compact: true
                                    variant: "secondary"
                                    iconName: "upload"
                                    text: "Загрузить файл…"
                                    onClicked: photoFileDialog.open()
                                }

                                OButton {
                                    objectName: "dishPhotoGalleryBtn"
                                    compact: true
                                    variant: root.galleryExpanded ? "primary" : "secondary"
                                    iconName: "image"
                                    text: root.galleryExpanded ? "Скрыть коллекцию" : "Коллекция (14)"
                                    onClicked: root.galleryExpanded = !root.galleryExpanded
                                }

                                OButton {
                                    objectName: "dishPhotoDefaultBtn"
                                    visible: root.isBuiltInDemoDish && root.currentImagePath.length > 0
                                    compact: true
                                    variant: "ghost"
                                    iconName: "refresh"
                                    text: "Штатное"
                                    tooltipText: "Вернуть штатное авторское фото этого блюда"
                                    onClicked: root.currentImagePath = ""
                                }

                                OButton {
                                    objectName: "dishPhotoClearBtn"
                                    visible: root.previewPhotoUrl.length > 0
                                    compact: true
                                    variant: "ghost"
                                    iconName: "trash"
                                    text: "Без фото"
                                    tooltipText: "Убрать фото и показать векторную подачу"
                                    onClicked: root.currentImagePath = root.isBuiltInDemoDish ? "none" : ""
                                }
                            }
                        }
                    }

                    // Горизонтальная лента из 14 встроенных фото «Ольхи»
                    Item {
                        visible: root.galleryExpanded
                        Layout.fillWidth: true
                        Layout.preferredHeight: 62

                        ListView {
                            id: presetGalleryList
                            anchors.fill: parent
                            orientation: ListView.Horizontal
                            spacing: 8
                            clip: true
                            model: root.photoPresets
                            ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }

                            delegate: Item {
                                id: presetCell
                                readonly property string pToken: modelData.token || ""
                                readonly property string pUrl: modelData.url || ""
                                readonly property string pLabel: modelData.label || ""
                                readonly property bool isChosen:
                                    root.currentImagePath === pToken ||
                                    (root.currentImagePath === "" && root.isBuiltInDemoDish && root.previewPhotoUrl === pUrl)

                                width: 54
                                height: 54

                                ODishPhoto {
                                    anchors.fill: parent
                                    photoUrl: presetCell.pUrl
                                    cornerRadius: Theme.rSm
                                    imageScale: 1.12
                                    hovered: presetMouse.containsMouse || presetCell.isChosen
                                    activeEffect: root.opened && root.galleryExpanded
                                }

                                Rectangle {
                                    visible: presetCell.isChosen
                                    anchors.fill: parent
                                    radius: Theme.rSm
                                    color: "transparent"
                                    border.width: 2
                                    border.color: Theme.accent
                                }

                                MouseArea {
                                    id: presetMouse
                                    objectName: "dishPresetItem_" + index
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.currentImagePath = presetCell.pToken
                                }

                                ToolTip {
                                    parent: presetCell
                                    visible: presetMouse.containsMouse && presetCell.pLabel.length > 0
                                    delay: 300
                                    padding: 6
                                    contentItem: Text {
                                        text: presetCell.pLabel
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
                            }
                        }
                    }
                }
            }

            OTextField {
                id: nameField
                Layout.fillWidth: true
                label: "Название блюда"
                placeholderText: "Например: Запечённый судак с лисичками и муссом из сельдерея"
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s3

                OComboBox {
                    id: categoryCombo
                    Layout.fillWidth: true
                    label: "Категория меню"
                    model: root.categoryOptions
                }

                OTextField {
                    id: priceField
                    Layout.preferredWidth: 150
                    label: "Цена (" + (root.appController ? root.appController.currencyCode : "BYN") + ")"
                    placeholderText: "34.00"
                    validator: DoubleValidator {
                        bottom: 0.01
                        top: 99999.99
                        decimals: 2
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s3

                OSpinBox {
                    id: weightSpin
                    Layout.fillWidth: true
                    label: "Выход порции (г)"
                    value: 250
                    from: 30
                    to: 1500
                    stepSize: 10
                    suffix: " г"
                }

                OSpinBox {
                    id: caloriesSpin
                    Layout.fillWidth: true
                    label: "Калорийность"
                    value: 350
                    from: 0
                    to: 2000
                    stepSize: 15
                    suffix: " ккал"
                }

                OSpinBox {
                    id: prepSpin
                    Layout.fillWidth: true
                    label: "Время подачи"
                    value: 15
                    from: 3
                    to: 90
                    stepSize: 5
                    suffix: " мин"
                }
            }

            Text {
                text: "Диетические и гастрономические теги:"
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSm
                font.weight: Font.Medium
            }

            Flow {
                Layout.fillWidth: true
                spacing: 6

                Repeater {
                    model: root.availableTags
                    delegate: OChip {
                        checkable: false
                        text: "#" + modelData
                        selected: root.hasTag(modelData)
                        onClicked: root.toggleTag(modelData)
                    }
                }
            }

            OTextField {
                id: descField
                Layout.fillWidth: true
                label: "Описание состава и подачи"
                placeholderText: "Ингредиенты, соус, особенности приготовления..."
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.s3

                Item { Layout.fillWidth: true }

                OButton {
                    variant: "secondary"
                    text: "Отмена"
                    onClicked: root.close()
                }

                OButton {
                    objectName: "dishEditorSaveBtn"
                    variant: "primary"
                    iconName: "check"
                    text: root.dishId > 0 ? "Сохранить изменения" : "Добавить в меню"
                    enabled: nameField.text.trim().length > 0
                    onClicked: {
                        if (!root.appController) return
                        var parsedPrice = parseFloat(priceField.text.replace(",", "."))
                        if (isNaN(parsedPrice) || parsedPrice <= 0) {
                            root.appController.showToast("Укажите корректную цену блюда больше 0", "error")
                            return
                        }
                        if (root.appController.saveDish(
                                root.dishId,
                                nameField.text,
                                categoryCombo.displayText,
                                parsedPrice,
                                weightSpin.value,
                                caloriesSpin.value,
                                prepSpin.value,
                                root.selectedTags,
                                descField.text,
                                root.currentImagePath)) {
                            root.close()
                        }
                    }
                }
            }
        }
    }
}
