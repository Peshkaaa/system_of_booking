import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.Effects
import Olkha.UI

Rectangle {
    id: root
    property var appController: null
    property string enteredPin: ""
    property bool showFirstRunHint: false
    property string selectedStaffHint: ""
    property string liveClockText: Qt.formatTime(new Date(), "hh:mm")
    property string liveDateText: Qt.formatDate(new Date(), "dd.MM.yyyy")

    readonly property bool wideTerminal: width >= 860

    // Глубокая полупрозрачная вуаль поверх размытого через MultiEffect зала
    color: Theme.isDark ? Qt.alpha("#0A0908", 0.64) : Qt.alpha("#EDE5D8", 0.58)
    focus: visible

    Timer {
        interval: 15000
        running: root.visible
        repeat: true
        triggeredOnStart: true
        onTriggered: {
            var now = new Date()
            root.liveClockText = Qt.formatTime(now, "hh:mm")
            root.liveDateText = Qt.formatDate(now, "dd.MM.yyyy")
        }
    }

    onVisibleChanged: {
        if (visible) {
            enteredPin = ""
            showFirstRunHint = false
            selectedStaffHint = ""
            forceActiveFocus()
        }
    }

    function initialsFor(fullName) {
        if (!fullName || fullName.trim().length === 0) return "ОЛ"
        var parts = fullName.trim().split(/\s+/)
        if (parts.length >= 2) {
            return (parts[0].charAt(0) + parts[1].charAt(0)).toUpperCase()
        }
        return parts[0].slice(0, 2).toUpperCase()
    }

    function appendDigit(d) {
        if (enteredPin.length >= 8) return
        enteredPin += d
        if (appController && enteredPin.length >= 4) {
            if (appController.trySilentPinLogin(enteredPin, selectedStaffHint)) {
                enteredPin = ""
                showFirstRunHint = false
                selectedStaffHint = ""
            }
        }
    }

    function backspacePin() {
        if (enteredPin.length > 0) {
            enteredPin = enteredPin.slice(0, enteredPin.length - 1)
        }
    }

    function submitPin() {
        if (!appController || enteredPin.length < 4) {
            shakeAnim.restart()
            return
        }
        var ok = appController.loginWithPin(enteredPin)
        if (!ok) {
            enteredPin = ""
            shakeAnim.restart()
        } else {
            enteredPin = ""
            showFirstRunHint = false
            selectedStaffHint = ""
        }
    }

    Keys.onPressed: function(event) {
        if (event.key >= Qt.Key_0 && event.key <= Qt.Key_9) {
            appendDigit(String.fromCharCode(event.key))
            event.accepted = true
        } else if (event.key === Qt.Key_Backspace) {
            backspacePin()
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            submitPin()
            event.accepted = true
        }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: root.forceActiveFocus()
    }

    // Мягкая глубокая тень под терминальной станцией входа
    MultiEffect {
        source: loginCard
        anchors.fill: loginCard
        shadowEnabled: true
        shadowColor: Theme.isDark ? "#DD000000" : "#44281E14"
        shadowBlur: 0.85
        shadowVerticalOffset: 18
        shadowHorizontalOffset: 0
        z: 0
    }

    Rectangle {
        id: loginCard
        z: 1
        width: root.wideTerminal ? Math.min(760, root.width - 48) : 396
        implicitHeight: Math.max(root.wideTerminal ? 456 : 0, mainRow.implicitHeight + Theme.s6 * 2)
        anchors.centerIn: parent
        radius: 22
        color: Theme.isDark ? Qt.alpha("#1B1815", 0.95) : Qt.alpha("#FFFFFF", 0.96)
        border.width: 1
        border.color: Theme.isDark ? Qt.alpha(Theme.accent, 0.42) : Theme.borderStrong
        clip: true

        // Мягкое тёплое атмосферное свечение внутри терминала (строго внутри скруглённых границ, без выхода наружу)
        Canvas {
            id: pinGlowCanvas
            visible: root.wideTerminal
            anchors.fill: parent
            anchors.margins: 2
            renderStrategy: Canvas.Cooperative
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            Connections {
                target: Theme
                function onIsDarkChanged() { pinGlowCanvas.requestPaint() }
            }
            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                if (width < 40 || height < 40) return
                var g = ctx.createRadialGradient(90, 70, 8, 90, 70, 240)
                g.addColorStop(0.0, Theme.isDark ? "rgba(217, 126, 74, 0.12)" : "rgba(192, 98, 49, 0.07)")
                g.addColorStop(1.0, "rgba(0, 0, 0, 0)")
                ctx.fillStyle = g
                ctx.fillRect(0, 0, width, height)
            }
        }

        // Тонкий световой блик по верхнему краю
        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: parent.radius
            anchors.rightMargin: parent.radius
            height: 1
            color: Theme.sheenTop
        }

        SequentialAnimation {
            id: shakeAnim
            NumberAnimation { target: loginCard; property: "anchors.horizontalCenterOffset"; from: 0; to: -10; duration: 45 }
            NumberAnimation { target: loginCard; property: "anchors.horizontalCenterOffset"; from: -10; to: 10; duration: 75 }
            NumberAnimation { target: loginCard; property: "anchors.horizontalCenterOffset"; from: 10; to: -6; duration: 60 }
            NumberAnimation { target: loginCard; property: "anchors.horizontalCenterOffset"; from: -6; to: 0; duration: 50 }
        }

        RowLayout {
            id: mainRow
            anchors.fill: parent
            anchors.margins: Theme.s6
            spacing: Theme.s6

            // ================================================================
            // ЛЕВОЕ КРЫЛО ТЕРМИНАЛА: Часы смены, пульс зала и профили персонала
            // ================================================================
            ColumnLayout {
                visible: root.wideTerminal
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 320
                spacing: Theme.s3

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.s3

                    Rectangle {
                        width: 46
                        height: 46
                        radius: 14
                        color: Theme.accentSubtle
                        border.width: 1.5
                        border.color: Theme.accent

                        OIcon {
                            anchors.centerIn: parent
                            name: "leaf"
                            size: 22
                            iconColor: Theme.accent
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1

                        Text {
                            Layout.fillWidth: true
                            text: root.appController ? root.appController.restaurantName.toUpperCase() : "ОЛЬХА"
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: 20
                            font.weight: Font.Bold
                            font.letterSpacing: 2.4
                            elide: Text.ElideRight
                        }

                        Text {
                            Layout.fillWidth: true
                            text: root.appController
                                ? (root.appController.restaurantSubtitle + " • Смена " + root.appController.selectedDate)
                                : "Ресторан • Минск"
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                            elide: Text.ElideRight
                        }
                    }
                }

                // Крупные часы терминала и статус сервиса
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: clockCol.implicitHeight + 22
                    radius: Theme.rLg
                    color: Theme.isDark ? Qt.alpha("#12100E", 0.72) : Theme.surfaceRaised
                    border.width: 1
                    border.color: Theme.borderSubtle

                    ColumnLayout {
                        id: clockCol
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 4

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                text: root.liveClockText
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: 34
                                font.weight: Font.Bold
                            }

                            Item { Layout.fillWidth: true }

                            Rectangle {
                                radius: 10
                                color: Theme.statusFreeBg
                                border.width: 1
                                border.color: Qt.alpha(Theme.statusFree, 0.45)
                                implicitWidth: srvStatusRow.implicitWidth + 14
                                implicitHeight: 22

                                Row {
                                    id: srvStatusRow
                                    anchors.centerIn: parent
                                    spacing: 5
                                    Rectangle {
                                        width: 6; height: 6; radius: 3
                                        color: Theme.statusFree
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                    Text {
                                        text: "СЕРВИС АКТИВЕН"
                                        color: Theme.statusFree
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 9
                                        font.weight: Font.Bold
                                        font.letterSpacing: 0.6
                                    }
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            Text {
                                text: "Свободно: " + (root.appController ? root.appController.kpiFreeTablesValue : "8 из 12")
                                color: Theme.statusFree
                                font.family: Theme.fontFamily
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                            }

                            Text { text: "•"; color: Theme.textMuted; font.pixelSize: 11 }

                            Text {
                                Layout.fillWidth: true
                                text: "В зале: " + (root.appController ? root.appController.kpiSeatedValue : "2 стола")
                                color: Theme.textSecondary
                                font.family: Theme.fontFamily
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                        }
                    }
                }

                Text {
                    text: "ВЫБЕРИТЕ СОТРУДНИКА ИЛИ ВВЕДИТЕ ЛИЧНЫЙ PIN:"
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: 10
                    font.weight: Font.Bold
                    font.letterSpacing: 0.6
                }

                // Список активных сотрудников смены с аватарами (клик фокусирует пин-пад без обхода защиты)
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 110
                    clip: true
                    spacing: 6
                    model: root.appController ? root.appController.staffModel : null

                    delegate: Rectangle {
                        readonly property bool activeMember: model.isActive
                        readonly property bool isChosen: root.selectedStaffHint === model.name
                        visible: activeMember
                        width: ListView.view.width
                        height: activeMember ? 48 : 0
                        radius: Theme.rMd
                        color: isChosen
                            ? Theme.accentSubtle
                            : (staffCardMouse.containsMouse ? Theme.surfaceHover : Theme.surfaceRaised)
                        border.width: 1
                        border.color: isChosen ? Theme.accent : Theme.borderSubtle

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            spacing: 10

                            Rectangle {
                                width: 32
                                height: 32
                                radius: 16
                                color: model.role === "manager" ? Theme.vipGoldBg : Theme.statusFreeBg
                                border.width: 1.5
                                border.color: model.role === "manager" ? Theme.vipGold : Theme.statusFree

                                Text {
                                    anchors.centerIn: parent
                                    text: root.initialsFor(model.name)
                                    color: model.role === "manager" ? Theme.vipGold : Theme.statusFree
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 11
                                    font.weight: Font.Bold
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0

                                Text {
                                    Layout.fillWidth: true
                                    text: model.name
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSm
                                    font.weight: Font.Bold
                                    elide: Text.ElideRight
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: model.roleLabel
                                    color: Theme.textMuted
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 10
                                    elide: Text.ElideRight
                                }
                            }

                            OIcon {
                                name: "chevron-right"
                                size: 14
                                iconColor: isChosen ? Theme.accent : Theme.textMuted
                            }
                        }

                        MouseArea {
                            id: staffCardMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                root.selectedStaffHint = model.name
                                root.enteredPin = ""
                                root.forceActiveFocus()
                            }
                        }
                    }
                }
            }

            // Вертикальный разделитель между крыльями терминала
            Rectangle {
                visible: root.wideTerminal
                Layout.fillHeight: true
                width: 1
                color: Theme.borderSubtle
            }

            // ================================================================
            // ПРАВОЕ КРЫЛО ТЕРМИНАЛА: Пин-пад авторизации сотрудника
            // ================================================================
            ColumnLayout {
                id: cardCol
                Layout.fillWidth: !root.wideTerminal
                Layout.preferredWidth: 320
                Layout.alignment: Qt.AlignVCenter
                spacing: Theme.s3

                // Компактный бренд-заголовок (только на узком экране)
                Rectangle {
                    visible: !root.wideTerminal
                    Layout.alignment: Qt.AlignHCenter
                    width: 48
                    height: 48
                    radius: 14
                    color: Theme.accentSubtle
                    border.width: 1.5
                    border.color: Theme.accent

                    OIcon {
                        anchors.centerIn: parent
                        name: "leaf"
                        size: 24
                        iconColor: Theme.accent
                    }
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: root.selectedStaffHint.length > 0
                        ? root.selectedStaffHint
                        : (root.wideTerminal ? "Авторизация смены" : (root.appController ? root.appController.restaurantName.toUpperCase() : "ОЛЬХА"))
                    color: Theme.textPrimary
                    font.family: Theme.fontFamily
                    font.pixelSize: root.wideTerminal ? 18 : 21
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: root.selectedStaffHint.length > 0
                        ? "Введите персональный PIN-код сотрудника"
                        : "Введите PIN-код доступа к терминалу (4–8 цифр)"
                    color: Theme.textSecondary
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontXs
                }

                // Индикаторы введённых цифр PIN-кода
                Rectangle {
                    Layout.fillWidth: true
                    height: 48
                    radius: Theme.rMd
                    color: Theme.surfaceInput
                    border.width: 1.2
                    border.color: root.enteredPin.length > 0 ? Theme.accent : Theme.border

                    Row {
                        anchors.centerIn: parent
                        spacing: 14

                        Repeater {
                            model: Math.max(4, root.enteredPin.length)
                            delegate: Rectangle {
                                width: 13
                                height: 13
                                radius: 6.5
                                color: index < root.enteredPin.length ? Theme.accent : "transparent"
                                border.width: 1.5
                                border.color: index < root.enteredPin.length ? Theme.accent : Theme.textMuted
                            }
                        }
                    }
                }

                // Цифровая клавиатура 3×4
                GridLayout {
                    Layout.fillWidth: true
                    columns: 3
                    columnSpacing: 8
                    rowSpacing: 8

                    Repeater {
                        model: ["1", "2", "3", "4", "5", "6", "7", "8", "9", "⌫", "0", "Войти"]
                        delegate: OButton {
                            Layout.fillWidth: true
                            implicitHeight: 44
                            variant: modelData === "Войти" ? "primary" : (modelData === "⌫" ? "ghost" : "secondary")
                            text: modelData
                            tooltipText: modelData === "⌫" ? "Удалить последнюю цифру" : ""
                            onClicked: {
                                if (modelData === "⌫") {
                                    root.backspacePin()
                                } else if (modelData === "Войти") {
                                    root.submitPin()
                                } else {
                                    root.appendDigit(modelData)
                                }
                                root.forceActiveFocus()
                            }
                        }
                    }
                }

                Text {
                    visible: root.enteredPin.length >= 4
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: "Допишите код (до 8 цифр) или нажмите «Войти»"
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: 11
                }

                // Ненавязчивая текстовая подсказка ТОЛЬКО пока в БД не сменены стартовые PIN-коды
                ColumnLayout {
                    visible: !!(root.appController && root.appController.hasDefaultDemoPins)
                    Layout.fillWidth: true
                    spacing: 6

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: Theme.borderSubtle
                    }

                    OButton {
                        Layout.alignment: Qt.AlignHCenter
                        compact: true
                        variant: "ghost"
                        iconName: "shield"
                        text: root.showFirstRunHint ? "Скрыть подсказку" : "Первый вход? Стартовые коды"
                        onClicked: {
                            root.showFirstRunHint = !root.showFirstRunHint
                            root.forceActiveFocus()
                        }
                    }

                    Rectangle {
                        visible: root.showFirstRunHint
                        Layout.fillWidth: true
                        implicitHeight: hintLbl.implicitHeight + 12
                        radius: Theme.rSm
                        color: Theme.surfaceRaised
                        border.width: 1
                        border.color: Theme.border

                        Text {
                            id: hintLbl
                            anchors.fill: parent
                            anchors.margins: 6
                            horizontalAlignment: Text.AlignHCenter
                            text: "Стартовые PIN: 0000 (Управляющий) • 1111 (Хостес)\nСмените их в «Настройки → Персонал»."
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }
        }
    }
}
