import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

Popup {
    id: root
    property var appController: null
    property int tableId: 0
    signal deleteRequested(int tableId, string tableCode)

    readonly property var zoneOptions: [
        "Панорамные окна",
        "Летняя терраса",
        "Основной зал",
        "VIP-каминная",
        "Барная зона"
    ]

    readonly property var shapeOptions: [
        { val: "rect",  label: "Прямоугольный стол" },
        { val: "round", label: "Круглый столик" },
        { val: "booth", label: "Диванная ложа (Booth)" },
        { val: "bar",   label: "Барная посадка" }
    ]

    function openForCreate() {
        tableId = 0
        codeField.text = "M5"
        zoneCombo.currentIndex = 2
        capSpin.value = 4
        shapeCombo.currentIndex = 0
        depositField.text = "0.00"
        chipWindow.selected = false
        chipQuiet.selected = false
        chipSofa.selected = false
        chipOutlet.selected = true
        descField.text = "Уютный столик в основном зале"
        open()
    }

    function openForEdit(targetId) {
        if (!appController) return
        var t = appController.getTableDetails(targetId)
        if (!t || !t.id || t.id <= 0) return
        tableId = t.id
        codeField.text = t.code
        var zIdx = zoneOptions.indexOf(t.zone)
        zoneCombo.currentIndex = zIdx >= 0 ? zIdx : 2
        capSpin.value = t.capacity
        var sIdx = 0
        for (var i = 0; i < shapeOptions.length; ++i) {
            if (shapeOptions[i].val === t.shape) {
                sIdx = i
                break
            }
        }
        shapeCombo.currentIndex = sIdx
        depositField.text = Number(t.minDepositMajor || 0).toFixed(2)
        chipWindow.selected = !!t.nearWindow
        chipQuiet.selected = !!t.isQuiet
        chipSofa.selected = !!t.hasSofa
        chipOutlet.selected = !!t.hasOutlet
        descField.text = t.description || ""
        open()
    }

    anchors.centerIn: Overlay.overlay
    width: Math.min(500, Overlay.overlay ? Math.max(320, Overlay.overlay.width - 32) : 500)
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

    contentItem: ColumnLayout {
        spacing: Theme.s3

        Text {
            Layout.fillWidth: true
            text: root.tableId > 0
                ? ("Настройка стола #" + root.tableId + " [" + codeField.text + "]")
                : "Добавление нового стола на план зала"
            color: Theme.textPrimary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontXl
            font.weight: Font.Bold
            elide: Text.ElideRight
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s3

            OTextField {
                id: codeField
                Layout.preferredWidth: 110
                label: "Код стола"
                placeholderText: "W3, M5..."
                maximumLength: 8
            }

            OComboBox {
                id: zoneCombo
                Layout.fillWidth: true
                label: "Архитектурная зона зала"
                model: root.zoneOptions
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s3

            OSpinBox {
                id: capSpin
                label: "Вместимость"
                value: 4
                from: 1
                to: 20
                suffix: " чел."
            }

            OComboBox {
                id: shapeCombo
                Layout.fillWidth: true
                label: "Форма стола и посадки"
                model: root.shapeOptions
                textRole: "label"
                valueRole: "val"
            }

            OTextField {
                id: depositField
                Layout.preferredWidth: 120
                label: "Депозит (" + (root.appController ? root.appController.currencyCode : "BYN") + ")"
                placeholderText: "0.00"
                validator: DoubleValidator {
                    bottom: 0.0
                    top: 99999.99
                    decimals: 2
                }
            }
        }

        Text {
            text: "Особенности и оснащение стола:"
            color: Theme.textSecondary
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontXs
            font.weight: Font.Medium
        }

        Flow {
            Layout.fillWidth: true
            spacing: 6

            OChip { id: chipWindow; iconName: "waves";    text: "У панорамного окна" }
            OChip { id: chipQuiet;  iconName: "volume-x"; text: "Тихая зона" }
            OChip { id: chipSofa;   iconName: "sofa";     text: "Мягкие диваны" }
            OChip { id: chipOutlet; iconName: "plug";     text: "Розетка 220В / USB" }
        }

        OTextField {
            id: descField
            Layout.fillWidth: true
            label: "Описание расположения для хостес и гостей"
            placeholderText: "Вид, освещение, приватность..."
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s2

            OButton {
                visible: root.tableId > 0
                variant: "danger"
                iconName: "trash"
                text: "Удалить стол"
                onClicked: {
                    var idToDel = root.tableId
                    var codeStr = codeField.text
                    root.close()
                    root.deleteRequested(idToDel, codeStr)
                }
            }

            Item { Layout.fillWidth: true }

            OButton {
                variant: "secondary"
                text: "Отмена"
                onClicked: root.close()
            }

            OButton {
                variant: "primary"
                iconName: "check"
                text: root.tableId > 0 ? "Сохранить" : "Добавить стол"
                enabled: codeField.text.trim().length > 0
                onClicked: {
                    if (!root.appController) return
                    var dep = parseFloat(depositField.text.replace(",", "."))
                    if (isNaN(dep) || dep < 0) dep = 0.0
                    var sh = shapeCombo.currentValue || "rect"
                    if (root.appController.saveTable(
                            root.tableId,
                            codeField.text,
                            zoneCombo.displayText,
                            capSpin.value,
                            sh,
                            dep,
                            chipOutlet.selected,
                            chipQuiet.selected,
                            chipSofa.selected,
                            chipWindow.selected,
                            descField.text)) {
                        root.close()
                    }
                }
            }
        }
    }
}
