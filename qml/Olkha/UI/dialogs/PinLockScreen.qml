import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.Effects
import Olkha.UI

Rectangle {
    id: root
    objectName: "pinLockScreen"
    property var appController: null
    property string enteredPin: ""
    property bool showFirstRunHint: false
    property int selectedStaffId: 0
    property string selectedStaffName: ""
    property string selectedStaffRole: ""
    property string selectedStaffRoleLabel: ""
    property string liveClockText: Qt.formatTime(new Date(), "hh:mm")
    property string liveDateText: Qt.formatDate(new Date(), "dd.MM.yyyy")

    readonly property bool wideTerminal: width >= 860
    readonly property int lockoutSecs: appController ? appController.pinLockoutSecondsRemaining : 0
    readonly property bool isPinLockedOut: lockoutSecs > 0
    readonly property string pinErrMsg: appController ? appController.pinErrorMessage : ""
    readonly property bool canSubmit: !isPinLockedOut && selectedStaffId > 0 && enteredPin.length >= 4 && enteredPin.length <= 8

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

    function ensureSelectedStaff(preferCurrentStaff) {
        if (!appController || !appController.staffModel) return
        var prefId = preferCurrentStaff ? appController.currentStaffId : selectedStaffId
        if (prefId <= 0) prefId = appController.currentStaffId
        var info = appController.staffModel.preferredActiveStaff(prefId)
        if (info && info.found) {
            selectedStaffId = info.staffId
            selectedStaffName = info.name
            selectedStaffRole = info.role
            selectedStaffRoleLabel = info.roleLabel
        } else {
            selectedStaffId = 0
            selectedStaffName = ""
            selectedStaffRole = ""
            selectedStaffRoleLabel = ""
        }
    }

    function selectStaffProfile(sId, sName, sRole, sRoleLabel) {
        selectedStaffId = sId
        selectedStaffName = sName
        selectedStaffRole = sRole
        selectedStaffRoleLabel = sRoleLabel
        enteredPin = ""
        if (appController) {
            appController.clearPinError()
        }
        forceActiveFocus()
    }

    function formatCountdown(totalSecs) {
        var s = Math.max(0, Math.floor(totalSecs))
        var mm = Math.floor(s / 60)
        var ss = s % 60
        return String(mm).padStart(2, "0") + ":" + String(ss).padStart(2, "0")
    }

    Component.onCompleted: {
        ensureSelectedStaff(true)
        if (visible) {
            Qt.callLater(function() {
                if (root.visible) root.forceActiveFocus()
            })
        }
    }

    onVisibleChanged: {
        if (visible) {
            enteredPin = ""
            showFirstRunHint = false
            ensureSelectedStaff(true)
            forceActiveFocus()
        }
    }

    Connections {
        target: root.appController ? root.appController.staffModel : null
        function onCountChanged() { root.ensureSelectedStaff(false) }
        function onModelReset() { root.ensureSelectedStaff(false) }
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
        if (isPinLockedOut || enteredPin.length >= 8) return
        if (appController) {
            appController.clearPinError()
        }
        enteredPin += d
    }

    function backspacePin() {
        if (isPinLockedOut) return
        if (enteredPin.length > 0) {
            enteredPin = enteredPin.slice(0, enteredPin.length - 1)
        }
    }

    function submitPin() {
        if (isPinLockedOut) {
            shakeAnim.restart()
            return
        }
        if (!appController || selectedStaffId <= 0 || enteredPin.length < 4 || enteredPin.length > 8) {
            shakeAnim.restart()
            return
        }
        var ok = appController.loginStaffWithPin(selectedStaffId, enteredPin)
        if (!ok) {
            enteredPin = ""
            shakeAnim.restart()
        } else {
            enteredPin = ""
            showFirstRunHint = false
        }
    }

    Keys.onPressed: function(event) {
        if (event.modifiers & (Qt.AltModifier | Qt.ControlModifier | Qt.MetaModifier)) {
            return
        }
        var isDigit = (event.key >= Qt.Key_0 && event.key <= Qt.Key_9)
        var isSubmit = (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
        var isClear = (event.key === Qt.Key_Backspace || event.key === Qt.Key_Delete || event.key === Qt.Key_Escape)

        if (root.isPinLockedOut) {
            if (isDigit || isSubmit || isClear) {
                if (isDigit || isSubmit) {
                    shakeAnim.restart()
                }
                event.accepted = true
            }
            return
        }
        if (isDigit) {
            appendDigit(String.fromCharCode(event.key))
            event.accepted = true
        } else if (event.key === Qt.Key_Backspace) {
            backspacePin()
            event.accepted = true
        } else if (event.key === Qt.Key_Escape || event.key === Qt.Key_Delete) {
            enteredPin = ""
            event.accepted = true
        } else if (isSubmit) {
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
        width: root.wideTerminal ? Math.min(780, root.width - 48) : Math.min(410, root.width - 32)
        implicitHeight: Math.min(
            Math.max(420, root.height - 20),
            Math.max(root.wideTerminal ? 476 : 0, mainRow.implicitHeight + Theme.s6 * 2))
        anchors.centerIn: parent
        radius: 22
        color: Theme.isDark ? Qt.alpha("#1B1815", 0.95) : Qt.alpha("#FFFFFF", 0.96)
        border.width: 1
        border.color: root.isPinLockedOut
            ? Theme.statusSeated
            : (Theme.isDark ? Qt.alpha(Theme.accent, 0.42) : Theme.borderStrong)
        clip: true

        // Мягкое тёплое атмосферное свечение внутри терминала (строго внутри скруглённых границ)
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
                Layout.preferredWidth: 324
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
                    text: "ПРОФИЛЬ СОТРУДНИКА ДЛЯ ВХОДА:"
                    color: Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: 10
                    font.weight: Font.Bold
                    font.letterSpacing: 0.6
                }

                // Список активных сотрудников (строгий выбор профиля для проверки PIN; неактивные не оставляют зазоров)
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 112
                    clip: true
                    spacing: 0
                    model: root.appController ? root.appController.staffModel : null

                    delegate: Item {
                        readonly property bool activeMember: model.isActive
                        readonly property bool isChosen: root.selectedStaffId === model.staffId
                        visible: activeMember
                        width: ListView.view.width
                        height: activeMember ? 56 : 0

                        Rectangle {
                            objectName: "pinStaffCard_" + model.staffId
                            anchors.fill: parent
                            anchors.bottomMargin: 6
                            radius: Theme.rMd
                            color: parent.isChosen
                                ? Theme.accentSubtle
                                : (staffCardMouse.containsMouse ? Theme.surfaceHover : Theme.surfaceRaised)
                            border.width: parent.isChosen ? 1.5 : 1
                            border.color: parent.isChosen ? Theme.accent : Theme.borderSubtle

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                spacing: 10

                                Rectangle {
                                    width: 34
                                    height: 34
                                    radius: 17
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
                                        color: isChosen ? Theme.accent : Theme.textMuted
                                        font.family: Theme.fontFamily
                                        font.pixelSize: 10
                                        font.weight: isChosen ? Font.DemiBold : Font.Normal
                                        elide: Text.ElideRight
                                    }
                                }

                                OIcon {
                                    name: isChosen ? "check" : "chevron-right"
                                    size: 14
                                    iconColor: isChosen ? Theme.accent : Theme.textMuted
                                }
                            }

                            MouseArea {
                                id: staffCardMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                enabled: !root.isPinLockedOut
                                cursorShape: enabled ? Qt.PointingHandCursor : Qt.ForbiddenCursor
                                onClicked: root.selectStaffProfile(model.staffId, model.name, model.role, model.roleLabel)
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
            // ПРАВОЕ КРЫЛО ТЕРМИНАЛА: Пин-пад авторизации выбранного сотрудника
            // ================================================================
            ColumnLayout {
                id: cardCol
                Layout.fillWidth: !root.wideTerminal
                Layout.preferredWidth: 332
                Layout.alignment: Qt.AlignVCenter
                spacing: Theme.s3

                // Компактный выбор профиля (только на узком экране)
                Flow {
                    visible: !root.wideTerminal
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: root.appController ? root.appController.staffModel : null
                        delegate: OChip {
                            visible: model.isActive
                            checkable: false
                            interactive: !root.isPinLockedOut
                            selected: root.selectedStaffId === model.staffId
                            text: model.name
                            onClicked: root.selectStaffProfile(model.staffId, model.name, model.role, model.roleLabel)
                        }
                    }
                }

                // Шапка выбранного профиля
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Rectangle {
                        width: 40
                        height: 40
                        radius: 20
                        color: root.selectedStaffRole === "manager" ? Theme.vipGoldBg : Theme.statusFreeBg
                        border.width: 1.5
                        border.color: root.selectedStaffRole === "manager" ? Theme.vipGold : Theme.statusFree

                        Text {
                            anchors.centerIn: parent
                            text: root.initialsFor(root.selectedStaffName)
                            color: root.selectedStaffRole === "manager" ? Theme.vipGold : Theme.statusFree
                            font.family: Theme.fontFamily
                            font.pixelSize: 13
                            font.weight: Font.Bold
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 1

                        Text {
                            Layout.fillWidth: true
                            text: root.selectedStaffName.length > 0 ? root.selectedStaffName : "Выберите сотрудника"
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: 17
                            font.weight: Font.Bold
                            elide: Text.ElideRight
                        }

                        Text {
                            Layout.fillWidth: true
                            text: root.selectedStaffRoleLabel.length > 0
                                ? (root.selectedStaffRoleLabel + " • персональный PIN (4–8 цифр)")
                                : "Введите персональный PIN-код (4–8 цифр)"
                            color: Theme.textSecondary
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                            elide: Text.ElideRight
                        }
                    }
                }

                // Красный/янтарный баннер временной блокировки с живым таймером
                Rectangle {
                    id: lockoutBanner
                    objectName: "pinLockoutBanner"
                    visible: root.isPinLockedOut
                    Layout.fillWidth: true
                    implicitHeight: lockBannerRow.implicitHeight + 16
                    radius: Theme.rMd
                    color: Theme.statusSeatedBg
                    border.width: 1.2
                    border.color: Theme.statusSeated

                    RowLayout {
                        id: lockBannerRow
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 8
                        spacing: 8

                        OIcon {
                            name: "lock"
                            size: 16
                            iconColor: Theme.statusSeated
                            Layout.alignment: Qt.AlignVCenter
                        }

                        Text {
                            Layout.fillWidth: true
                            text: "Слишком много неверных попыток • повторите через " + root.formatCountdown(root.lockoutSecs)
                            color: Theme.statusSeated
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontXs
                            font.weight: Font.Bold
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                // Инлайн-подсказка ошибки неверного PIN (до блокировки)
                Rectangle {
                    id: errorBanner
                    objectName: "pinErrorBanner"
                    visible: !root.isPinLockedOut && root.pinErrMsg.length > 0
                    Layout.fillWidth: true
                    implicitHeight: errBannerRow.implicitHeight + 12
                    radius: Theme.rSm
                    color: Theme.statusBookedBg
                    border.width: 1
                    border.color: Theme.statusBooked

                    RowLayout {
                        id: errBannerRow
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 6
                        spacing: 6

                        OIcon {
                            name: "alert"
                            size: 14
                            iconColor: Theme.statusBooked
                            Layout.alignment: Qt.AlignVCenter
                        }

                        Text {
                            Layout.fillWidth: true
                            text: root.pinErrMsg
                            color: Theme.textPrimary
                            font.family: Theme.fontFamily
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                // Индикаторы введённых цифр PIN-кода
                Rectangle {
                    Layout.fillWidth: true
                    height: 46
                    radius: Theme.rMd
                    color: Theme.surfaceInput
                    opacity: root.isPinLockedOut ? 0.52 : 1.0
                    border.width: 1.2
                    border.color: root.isPinLockedOut
                        ? Theme.statusSeated
                        : (root.enteredPin.length > 0 ? Theme.accent : Theme.border)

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

                // Цифровая клавиатура 3×4 (вход строго по «Войти» или Enter)
                GridLayout {
                    Layout.fillWidth: true
                    columns: 3
                    columnSpacing: 8
                    rowSpacing: 8

                    Repeater {
                        model: ["1", "2", "3", "4", "5", "6", "7", "8", "9", "⌫", "0", "Войти"]
                        delegate: OButton {
                            objectName: modelData === "Войти"
                                ? "pinSubmitBtn"
                                : (modelData === "⌫" ? "pinBackspaceBtn" : ("pinDigitBtn_" + modelData))
                            Layout.fillWidth: true
                            implicitHeight: 44
                            variant: modelData === "Войти" ? "primary" : (modelData === "⌫" ? "ghost" : "secondary")
                            text: modelData
                            enabled: modelData === "Войти"
                                ? root.canSubmit
                                : (modelData === "⌫"
                                    ? (!root.isPinLockedOut && root.enteredPin.length > 0)
                                    : (!root.isPinLockedOut && root.enteredPin.length < 8))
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
                    visible: !root.isPinLockedOut
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: root.enteredPin.length >= 4
                        ? "Нажмите «Войти» или клавишу Enter для входа"
                        : "Введите 4–8 цифр PIN выбранного сотрудника"
                    color: root.enteredPin.length >= 4 ? Theme.accent : Theme.textMuted
                    font.family: Theme.fontFamily
                    font.pixelSize: 11
                    font.weight: root.enteredPin.length >= 4 ? Font.DemiBold : Font.Normal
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
