import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Effects
import Olkha.UI

Popup {
    id: root
    property var appController: null
    property string dialogTitle: "Пречек и квитанция бронирования"
    property string reportText: ""
    property string baseFileStem: "olkha_receipt"
    property string activeFormat: "visual" // "visual", "txt", "csv", "html"
    property string sourceMode: "static"   // "reservation", "daily", "static"
    property int targetReservationId: 0
    property var resDetails: ({})

    function openForReservation(resId, bookingCode) {
        sourceMode = "reservation"
        targetReservationId = resId
        var codeStr = bookingCode || ""
        if (appController && resId > 0) {
            resDetails = appController.getReservationDetails(resId)
            if (!codeStr && resDetails.bookingCode) codeStr = resDetails.bookingCode
        }
        dialogTitle = "Пречек гостя • " + codeStr
        baseFileStem = "receipt_" + codeStr
        activeFormat = "visual"
        rebuildContent()
        open()
        qrCanvas.requestPaint()
        sawTopCanvas.requestPaint()
        sawBotCanvas.requestPaint()
    }

    function openForDailyReport(periodLabel) {
        sourceMode = "daily"
        targetReservationId = 0
        resDetails = ({})
        dialogTitle = "Аналитический отчёт: " + periodLabel
        baseFileStem = "olkha_report_" + periodLabel.replace(/[^0-9A-Za-z_-]+/g, "_")
        activeFormat = "txt"
        rebuildContent()
        open()
    }

    function openWithContent(titleText, bodyText, suggestedFileName) {
        sourceMode = "static"
        targetReservationId = 0
        resDetails = ({})
        dialogTitle = titleText
        reportText = bodyText
        baseFileStem = (suggestedFileName || "olkha_report").replace(/\.(txt|csv|html)$/i, "")
        activeFormat = "txt"
        open()
    }

    function rebuildContent() {
        if (!appController) return
        var exportFmt = (activeFormat === "visual") ? "txt" : activeFormat
        if (sourceMode === "reservation" && targetReservationId > 0) {
            resDetails = appController.getReservationDetails(targetReservationId)
            reportText = appController.formatReceiptInFormat(targetReservationId, exportFmt)
        } else if (sourceMode === "daily") {
            reportText = appController.formatDailyReportInFormat(exportFmt)
        }
    }

    readonly property string effectiveExportExt: activeFormat === "visual" ? "html" : activeFormat

    anchors.centerIn: Overlay.overlay
    width: Math.min(sourceMode === "reservation" && activeFormat === "visual" ? 540 : 630,
                    Overlay.overlay ? Math.max(320, Overlay.overlay.width - 32) : 630)
    height: Math.min(sourceMode === "reservation" && activeFormat === "visual" ? 636 : 510,
                     Overlay.overlay ? Math.max(360, Overlay.overlay.height - 32) : 636)
    modal: true
    focus: true
    padding: Theme.s4
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    Overlay.modal: Rectangle {
        color: "#A60A0908"
    }

    background: Rectangle {
        radius: Theme.rXl
        color: Theme.surface
        border.width: 1.5
        border.color: Theme.borderStrong
    }

    FileDialog {
        id: saveFileDialog
        title: "Экспорт документа"
        fileMode: FileDialog.SaveFile
        nameFilters: {
            if (root.effectiveExportExt === "csv") return ["Таблицы CSV для Excel (*.csv)"]
            if (root.effectiveExportExt === "html") return ["Печатный документ HTML (*.html)"]
            return ["Текстовые файлы (*.txt)"]
        }
        onAccepted: {
            if (!root.appController) return
            var outPath = selectedFile.toString()
            var ext = "." + root.effectiveExportExt
            if (!outPath.toLowerCase().endsWith(ext)) {
                outPath += ext
            }
            var body = root.reportText
            if (root.activeFormat === "visual" && root.sourceMode === "reservation" && root.targetReservationId > 0) {
                body = root.appController.formatReceiptInFormat(root.targetReservationId, "html")
            }
            root.appController.saveTextFile(outPath, body)
        }
    }

    contentItem: ColumnLayout {
        spacing: Theme.s3

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            Text {
                Layout.fillWidth: true
                text: root.dialogTitle
                color: Theme.textPrimary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontLg
                font.weight: Font.Bold
                elide: Text.ElideRight
            }

            OChip {
                visible: root.sourceMode === "reservation"
                checkable: false
                iconName: "qr"
                text: "Пречек"
                selected: root.activeFormat === "visual"
                onClicked: {
                    root.activeFormat = "visual"
                    root.rebuildContent()
                }
            }

            Repeater {
                model: [
                    { fmt: "txt",  label: "TXT" },
                    { fmt: "csv",  label: "CSV" },
                    { fmt: "html", label: "HTML" }
                ]
                delegate: OChip {
                    visible: root.sourceMode !== "static"
                    checkable: false
                    text: modelData.label
                    selected: root.activeFormat === modelData.fmt
                    onClicked: {
                        root.activeFormat = modelData.fmt
                        root.rebuildContent()
                    }
                }
            }
        }

        // ====================================================================
        // РЕЖИМ 1: РЕАЛИСТИЧНЫЙ РЕСТОРАННЫЙ ПРЕЧЕК С ЗУБЧАТЫМ КРАЕМ И QR-КОДОМ
        // ====================================================================
        ScrollView {
            visible: root.sourceMode === "reservation" && root.activeFormat === "visual"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            Item {
                width: parent.width
                implicitHeight: paperTicket.implicitHeight + 20

                MultiEffect {
                    source: paperTicket
                    anchors.fill: paperTicket
                    shadowEnabled: true
                    shadowColor: "#88000000"
                    shadowBlur: 0.65
                    shadowVerticalOffset: 8
                }

                Rectangle {
                    id: paperTicket
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 6
                    width: Math.min(416, parent.width - 16)
                    implicitHeight: ticketCol.implicitHeight + 28
                    color: "#FAF6EE"
                    radius: 4

                    Connections {
                        target: Theme
                        function onIsDarkChanged() {
                            sawTopCanvas.requestPaint()
                            sawBotCanvas.requestPaint()
                        }
                    }

                    // Верхний зубчатый перфорированный край термоленты
                    Canvas {
                        id: sawTopCanvas
                        anchors.top: parent.top
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 7
                        renderStrategy: Canvas.Cooperative
                        onWidthChanged: requestPaint()
                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            ctx.fillStyle = Theme.surface.toString()
                            var tooth = 10
                            for (var x = 0; x < width; x += tooth) {
                                ctx.beginPath()
                                ctx.moveTo(x, 0)
                                ctx.lineTo(x + tooth * 0.5, 6)
                                ctx.lineTo(x + tooth, 0)
                                ctx.closePath()
                                ctx.fill()
                            }
                        }
                    }

                    // Нижний зубчатый край термоленты
                    Canvas {
                        id: sawBotCanvas
                        anchors.bottom: parent.bottom
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 7
                        renderStrategy: Canvas.Cooperative
                        onWidthChanged: requestPaint()
                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            ctx.fillStyle = Theme.surface.toString()
                            var tooth = 10
                            for (var x = 0; x < width; x += tooth) {
                                ctx.beginPath()
                                ctx.moveTo(x, 7)
                                ctx.lineTo(x + tooth * 0.5, 1)
                                ctx.lineTo(x + tooth, 7)
                                ctx.closePath()
                                ctx.fill()
                            }
                        }
                    }

                    ColumnLayout {
                        id: ticketCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.leftMargin: 22
                        anchors.rightMargin: 22
                        anchors.topMargin: 16
                        spacing: 8

                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: (root.resDetails.restaurantName || "ОЛЬХА").toUpperCase()
                            color: "#1E1B18"
                            font.family: Theme.fontFamily
                            font.pixelSize: 20
                            font.weight: Font.Bold
                            font.letterSpacing: 3.5
                        }

                        Text {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: (root.resDetails.restaurantSubtitle || "Ресторан авторской кухни • Минск") + "\nГОСТЕВОЙ ПРЕЧЕК И ЛИСТ БРОНИРОВАНИЯ"
                            color: "#6B6257"
                            font.family: Theme.fontFamily
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: "#DED5C7" }

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 2
                            rowSpacing: 4
                            columnSpacing: 8

                            Text { text: "КОД БРОНИ:"; color: "#7A7064"; font.family: "Consolas"; font.pixelSize: 11 }
                            Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignRight; text: root.resDetails.bookingCode || "—"; color: "#C06231"; font.family: "Consolas"; font.pixelSize: 12; font.weight: Font.Bold; elide: Text.ElideRight }

                            Text { text: "ДАТА И ВРЕМЯ:"; color: "#7A7064"; font.family: "Consolas"; font.pixelSize: 11 }
                            Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignRight; text: (root.resDetails.visitDate || "") + " • " + (root.resDetails.intervalText || ""); color: "#1E1B18"; font.family: "Consolas"; font.pixelSize: 11; font.weight: Font.Bold; elide: Text.ElideRight }

                            Text { text: "СТОЛ И ЗОНА:"; color: "#7A7064"; font.family: "Consolas"; font.pixelSize: 11 }
                            Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignRight; text: "[" + (root.resDetails.tableCode || "") + "] • " + (root.resDetails.tableZone || ""); color: "#1E1B18"; font.family: "Consolas"; font.pixelSize: 11; font.weight: Font.Bold; elide: Text.ElideRight }

                            Text { text: "ГОСТЬ:"; color: "#7A7064"; font.family: "Consolas"; font.pixelSize: 11 }
                            Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignRight; text: (root.resDetails.guestName || "") + " (" + (root.resDetails.partySize || 2) + " перс.)"; color: "#1E1B18"; font.family: "Consolas"; font.pixelSize: 11; font.weight: Font.Bold; elide: Text.ElideRight }

                            Text { text: "КАНАЛ / СТАТУС:"; color: "#7A7064"; font.family: "Consolas"; font.pixelSize: 11 }
                            Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignRight; text: (root.resDetails.channelLabel || "") + " • " + (root.resDetails.statusLabel || ""); color: "#497D45"; font.family: "Consolas"; font.pixelSize: 11; font.weight: Font.Bold; elide: Text.ElideRight }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: "#DED5C7" }

                        Text {
                            Layout.fillWidth: true
                            text: root.resDetails.hasPreorder ? "ПРЕДЗАКАЗ КУХНИ:" : "ДЕПОЗИТ И УСЛОВИЯ ПОСАДКИ:"
                            color: "#5C5349"
                            font.family: "Consolas"
                            font.pixelSize: 11
                            font.weight: Font.Bold
                        }

                        Repeater {
                            model: root.resDetails.items || []
                            delegate: RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.dishName + " ×" + modelData.quantity
                                    color: "#221F1B"
                                    font.family: "Consolas"
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                }

                                Text {
                                    text: modelData.lineTotalText
                                    color: "#221F1B"
                                    font.family: "Consolas"
                                    font.pixelSize: 11
                                    font.weight: Font.Bold
                                }
                            }
                        }

                        Text {
                            visible: !root.resDetails.hasPreorder
                            Layout.fillWidth: true
                            text: "Предзаказ блюд не оформлен • Заказ по основному меню в зале\nДепозит стола: " + (root.resDetails.depositText || "Без депозита")
                            color: "#6B6257"
                            font.family: "Consolas"
                            font.pixelSize: 11
                            wrapMode: Text.WordWrap
                        }

                        RowLayout {
                            visible: !!(root.resDetails.hasPreorder && root.resDetails.discountPercent > 0)
                            Layout.fillWidth: true
                            Text {
                                text: "Скидка онлайн-предзаказа (−" + (root.resDetails.discountPercent || 0) + "%):"
                                color: "#497D45"
                                font.family: "Consolas"
                                font.pixelSize: 11
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: "−" + (root.resDetails.discountAmountText || "")
                                color: "#497D45"
                                font.family: "Consolas"
                                font.pixelSize: 11
                                font.weight: Font.Bold
                            }
                        }

                        RowLayout {
                            visible: !!root.resDetails.depositApplied
                            Layout.fillWidth: true
                            Text {
                                text: "Применён мин. депозит стола:"
                                color: "#C06231"
                                font.family: "Consolas"
                                font.pixelSize: 11
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: root.resDetails.depositText || ""
                                color: "#C06231"
                                font.family: "Consolas"
                                font.pixelSize: 11
                                font.weight: Font.Bold
                            }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1.5; color: "#221F1B" }

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "ИТОГО (К ЗАЧЁТУ ВИЗИТА):"
                                color: "#1E1B18"
                                font.family: Theme.fontFamily
                                font.pixelSize: 13
                                font.weight: Font.Bold
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                text: root.resDetails.finalTotalText || ("0.00 " + (root.appController ? root.appController.currencyCode : "BYN"))
                                color: "#C06231"
                                font.family: Theme.fontFamily
                                font.pixelSize: 16
                                font.weight: Font.Bold
                            }
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: "#DED5C7" }

                        // Настоящий сканируемый QR-код ISO/IEC 18004 (Byte UTF-8, ECC Level M, quiet zone = 4)
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14

                            Rectangle {
                                Layout.preferredWidth: 126
                                Layout.preferredHeight: 126
                                color: "#FFFFFF"
                                border.width: 1
                                border.color: "#E4DCCF"
                                radius: 3

                                Canvas {
                                    id: qrCanvas
                                    anchors.fill: parent
                                    anchors.margins: 1
                                    renderStrategy: Canvas.Cooperative
                                    antialiasing: false

                                    readonly property int qrSize: root.resDetails.qrSize || 0
                                    readonly property var qrModules: root.resDetails.qrModules || []
                                    readonly property string payload: root.resDetails.qrPayload || "OLKHA|DEMO"
                                    onPayloadChanged: requestPaint()
                                    onQrSizeChanged: requestPaint()
                                    onQrModulesChanged: requestPaint()

                                    onPaint: {
                                        var ctx = getContext("2d")
                                        ctx.reset()
                                        ctx.fillStyle = "#FFFFFF"
                                        ctx.fillRect(0, 0, width, height)

                                        var n = qrSize
                                        var mods = qrModules
                                        if ((!n || !mods || mods.length !== n * n) && root.appController) {
                                            var encoded = root.appController.encodeQrCode(payload)
                                            if (encoded && encoded.valid) {
                                                n = encoded.size
                                                mods = encoded.modules
                                            }
                                        }
                                        if (!n || !mods || mods.length !== n * n) return

                                        var quiet = 4
                                        var totalModules = n + quiet * 2
                                        var minDim = Math.min(width, height)
                                        var intCell = Math.floor(minDim / totalModules)

                                        ctx.fillStyle = "#1B1815"
                                        if (intCell >= 2) {
                                            var drawSide = totalModules * intCell
                                            var ox = Math.floor((width - drawSide) * 0.5)
                                            var oy = Math.floor((height - drawSide) * 0.5)
                                            for (var r = 0; r < n; ++r) {
                                                var y = oy + (r + quiet) * intCell
                                                for (var c = 0; c < n; ++c) {
                                                    if (mods[r * n + c]) {
                                                        ctx.fillRect(ox + (c + quiet) * intCell, y, intCell, intCell)
                                                    }
                                                }
                                            }
                                        } else {
                                            var cell = minDim / totalModules
                                            var fx = (width - totalModules * cell) * 0.5
                                            var fy = (height - totalModules * cell) * 0.5
                                            for (var rr = 0; rr < n; ++rr) {
                                                var y0 = Math.floor(fy + (rr + quiet) * cell)
                                                var y1 = Math.ceil(fy + (rr + quiet + 1) * cell)
                                                for (var cc = 0; cc < n; ++cc) {
                                                    if (mods[rr * n + cc]) {
                                                        var x0 = Math.floor(fx + (cc + quiet) * cell)
                                                        var x1 = Math.ceil(fx + (cc + quiet + 1) * cell)
                                                        ctx.fillRect(x0, y0, Math.max(1, x1 - x0), Math.max(1, y1 - y0))
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 3

                                Text {
                                    Layout.fillWidth: true
                                    text: "Электронный пропуск гостя"
                                    color: "#1E1B18"
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 12
                                    font.weight: Font.Bold
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: "Покажите этот QR-код хостес при входе для мгновенной посадки за стол [" + (root.resDetails.tableCode || "") + "]."
                                    color: "#6B6257"
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 10
                                    wrapMode: Text.WordWrap
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: "Ждём вас в ресторане «" + (root.resDetails.restaurantName || (root.appController ? root.appController.restaurantName : "Ольха")) + "»!"
                                    color: "#C06231"
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 10
                                    font.weight: Font.Bold
                                }
                            }
                        }
                    }
                }
            }
        }

        // ====================================================================
        // РЕЖИМ 2: ТЕКСТОВЫЙ / CSV / HTML ПРОСМОТР ДЛЯ ЭКСПОРТА И АНАЛИТИКИ
        // ====================================================================
        Rectangle {
            visible: !(root.sourceMode === "reservation" && root.activeFormat === "visual")
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.rMd
            color: Theme.surfaceInput
            border.width: 1
            border.color: Theme.border

            ScrollView {
                anchors.fill: parent
                anchors.margins: Theme.s3
                clip: true

                TextArea {
                    readOnly: true
                    selectByMouse: true
                    text: root.reportText
                    color: Theme.textPrimary
                    font.family: "Consolas"
                    font.pixelSize: 12
                    wrapMode: root.activeFormat === "html" ? TextEdit.Wrap : TextEdit.NoWrap
                    background: null
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s3

            OButton {
                variant: "secondary"
                iconName: "download"
                text: "Сохранить как ." + root.effectiveExportExt.toUpperCase() + "..."
                onClicked: saveFileDialog.open()
            }

            Item { Layout.fillWidth: true }

            OButton {
                variant: "primary"
                text: "Закрыть"
                onClicked: root.close()
            }
        }
    }
}
