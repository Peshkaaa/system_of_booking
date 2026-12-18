import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import Olkha.UI

Item {
    id: root
    property var appController: null
    property var tableFilterOptions: []
    property var dishFilterOptions: []
    property var newReviewTableOptions: []
    property var newReviewDishOptions: []
    property int pendingTableFilterId: -1

    readonly property bool isManager: !!(appController && appController.isManager)

    function openFilteredByTable(tblId) {
        pendingTableFilterId = tblId
        reloadCombos()
    }

    function reloadCombos() {
        if (!appController) return
        var prevFilterTbl = (pendingTableFilterId >= 0)
            ? pendingTableFilterId
            : (filterTableCombo.currentValue !== undefined ? filterTableCombo.currentValue : 0)
        var prevFilterDish = (pendingTableFilterId >= 0)
            ? 0
            : (filterDishCombo.currentValue !== undefined ? filterDishCombo.currentValue : 0)
        var forceApplyFilter = (pendingTableFilterId >= 0)
        pendingTableFilterId = -1

        var prevNewTbl = newRevTableCombo.currentValue !== undefined ? newRevTableCombo.currentValue : 0
        var prevNewDish = newRevDishCombo.currentValue !== undefined ? newRevDishCombo.currentValue : 0

        var allTbls = appController.allTableOptions()
        var allDishes = appController.allDishOptions()
        tableFilterOptions = [{ tableId: 0, label: "Все столы зала" }].concat(allTbls)
        dishFilterOptions = [{ dishId: 0, label: "Все блюда меню" }].concat(allDishes)
        newReviewTableOptions = [{ tableId: 0, label: "Без столика" }].concat(allTbls)
        newReviewDishOptions = [{ dishId: 0, label: "Без блюда" }].concat(allDishes)

        var idxFt = filterTableCombo.indexOfValue(prevFilterTbl)
        filterTableCombo.currentIndex = idxFt >= 0 ? idxFt : 0
        var idxFd = filterDishCombo.indexOfValue(prevFilterDish)
        filterDishCombo.currentIndex = idxFd >= 0 ? idxFd : 0
        if (forceApplyFilter || (prevFilterTbl > 0 && idxFt < 0) || (prevFilterDish > 0 && idxFd < 0)) {
            appController.setReviewFilters(idxFt >= 0 ? prevFilterTbl : 0, idxFd >= 0 ? prevFilterDish : 0)
        }
        var idxNt = newRevTableCombo.indexOfValue(prevNewTbl)
        newRevTableCombo.currentIndex = idxNt >= 0 ? idxNt : 0
        var idxNd = newRevDishCombo.indexOfValue(prevNewDish)
        newRevDishCombo.currentIndex = idxNd >= 0 ? idxNd : 0
    }

    Component.onCompleted: reloadCombos()
    onVisibleChanged: if (visible) reloadCombos()

    Connections {
        target: root.appController
        function onSummaryChanged() { root.reloadCombos() }
        function onAuthChanged() {
            if (root.appController && root.appController.isLocked) {
                replyDialog.close()
                analyticsReportDialog.close()
                deleteReviewConfirm.close()
            }
        }
        function onFiltersReset() {
            root.pendingTableFilterId = -1
            filterTableCombo.currentIndex = 0
            filterDishCombo.currentIndex = 0
            revAuthorField.text = ""
            revCommentField.text = ""
            revRatingSpin.value = 5
            newRevTableCombo.currentIndex = 0
            newRevDishCombo.currentIndex = 0
            replyDialog.close()
            analyticsReportDialog.close()
            deleteReviewConfirm.close()
        }
    }

    CommentDialog {
        id: replyDialog
        property int targetReviewId: 0
        onAccepted: function(replyText) {
            if (root.appController && targetReviewId > 0) {
                root.appController.replyToReview(targetReviewId, replyText)
            }
        }
    }

    ReceiptDialog {
        id: analyticsReportDialog
        appController: root.appController
    }

    ConfirmDialog {
        id: deleteReviewConfirm
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.s3

        // Переключатель периода аналитики (День / 7 дней / 30 дней)
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.s2

            Text {
                text: "Период аналитики:"
                color: Theme.textSecondary
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSm
                font.weight: Font.Medium
            }

            Repeater {
                model: [
                    { key: "day",   label: "1 день" },
                    { key: "week",  label: "7 дней" },
                    { key: "month", label: "30 дней" }
                ]
                delegate: OChip {
                    checkable: false
                    text: modelData.label
                    selected: root.appController && root.appController.analyticsPeriod === modelData.key
                    onClicked: {
                        if (root.appController) {
                            root.appController.analyticsPeriod = modelData.key
                        }
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                text: root.appController ? ("• " + root.appController.analyticsPeriodLabel) : ""
                color: Theme.textMuted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontXs
                elide: Text.ElideRight
            }

            OButton {
                compact: true
                variant: "secondary"
                iconName: "download"
                text: "Экспорт отчёта (TXT / CSV / HTML)..."
                onClicked: {
                    if (!root.appController) return
                    analyticsReportDialog.openForDailyReport(root.appController.analyticsPeriodLabel)
                }
            }
        }

        // ====================================================================
        // ВЕРХНЯЯ ПАНЕЛЬ: Визуальная аналитика загрузки и выручки по зонам
        // ====================================================================
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: root.height < 620 ? 215 : 252
            spacing: Theme.s4

            OCard {
                Layout.fillWidth: true
                Layout.fillHeight: true
                title: "Почасовая загрузка столов (" + (root.appController ? (root.appController.openTimeText + " – " + root.appController.closeTimeText) : "10:00 – 23:00") + ")"
                subtitle: "Период: " + (root.appController ? root.appController.analyticsPeriodLabel : "") + " • активных записей: " + (root.appController ? root.appController.analyticsActiveCount : 0)

                BarChart {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    model: root.appController ? root.appController.hourlyLoadModel : null
                }
            }

            OCard {
                Layout.fillWidth: true
                Layout.fillHeight: true
                title: "Выручка по зонам зала (" + (root.appController ? root.appController.currencyCode : "BYN") + ": факт и прогноз)"
                subtitle: "Факт: " + (root.appController ? root.appController.analyticsFactRevenueText : "") + " • С прогнозом ср. чека: " + (root.appController ? root.appController.analyticsForecastRevenueText : "")

                DonutChart {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    model: root.appController ? root.appController.zoneRevenueModel : null
                    centerValueText: root.appController ? root.appController.analyticsForecastRevenueText : ""
                    centerCaptionText: "ОЖИДАЕМАЯ"
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.s2

                    Text {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        text: "Гостей за период: " + (root.appController ? root.appController.analyticsTotalGuests : 0) + " чел. • Онлайн: " + (root.appController ? root.appController.analyticsOnlineCount : 0) + " • Walk-in: " + (root.appController ? root.appController.analyticsWalkInCount : 0) + " • Рейтинг: " + (root.appController ? root.appController.analyticsOverallRatingText : "5.0")
                        color: Theme.textSecondary
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontXs
                        elide: Text.ElideRight
                    }
                }
            }
        }

        // ====================================================================
        // НИЖНЯЯ ПАНЕЛЬ: Отзывы гостей и форма добавления нового отзыва
        // ====================================================================
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.s4

            // Лента отзывов
            OCard {
                Layout.fillWidth: true
                Layout.fillHeight: true
                title: "Отзывы гостей и ответы управляющего"
                subtitle: "Привязка к конкретному столику и блюду меню"

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.s3

                    OComboBox {
                        id: filterTableCombo
                        objectName: "filterTableCombo"
                        Layout.fillWidth: true
                        model: root.tableFilterOptions
                        textRole: "label"
                        valueRole: "tableId"
                        onActivated: {
                            if (root.appController) {
                                root.appController.setReviewFilters(
                                    filterTableCombo.currentValue || 0,
                                    filterDishCombo.currentValue || 0)
                            }
                        }
                    }

                    OComboBox {
                        id: filterDishCombo
                        objectName: "filterDishCombo"
                        Layout.fillWidth: true
                        model: root.dishFilterOptions
                        textRole: "label"
                        valueRole: "dishId"
                        onActivated: {
                            if (root.appController) {
                                root.appController.setReviewFilters(
                                    filterTableCombo.currentValue || 0,
                                    filterDishCombo.currentValue || 0)
                            }
                        }
                    }
                }

                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: Theme.s2
                    model: root.appController ? root.appController.reviewModel : null

                    delegate: Rectangle {
                        width: ListView.view.width
                        implicitHeight: revItemCol.implicitHeight + Theme.s4
                        radius: Theme.rMd
                        color: Theme.surfaceRaised
                        border.width: 1
                        border.color: Theme.border
                        clip: true

                        ColumnLayout {
                            id: revItemCol
                            anchors.fill: parent
                            anchors.margins: Theme.s3
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.s2

                                Row {
                                    spacing: 3
                                    OIcon {
                                        name: "star"
                                        size: 13
                                        iconColor: Theme.accent
                                        anchors.verticalCenter: parent.verticalCenter
                                    }
                                    Text {
                                        text: model.rating + "/5"
                                        color: Theme.accent
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontMd
                                        font.weight: Font.Bold
                                    }
                                }

                                Text {
                                    Layout.maximumWidth: 220
                                    text: model.authorName + " • " + model.reviewDate
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontSm
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                }

                                Text {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    text: "• " + model.targetBadge
                                    color: Theme.textSecondary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontXs
                                    elide: Text.ElideRight
                                }

                                OButton {
                                    visible: root.isManager
                                    compact: true
                                    variant: "secondary"
                                    iconName: "edit"
                                    text: model.hasReply ? "Ответ" : "Ответить"
                                    onClicked: {
                                        replyDialog.targetReviewId = model.reviewId
                                        replyDialog.openWithText(
                                            "Ответ управляющего «" + (root.appController ? root.appController.restaurantName : "Ольха") + "»",
                                            "Отзыв гостя " + model.authorName + ": «" + model.comment + "»",
                                            model.managerReply)
                                    }
                                }

                                OButton {
                                    visible: root.isManager
                                    compact: true
                                    variant: "danger"
                                    iconName: "trash"
                                    tooltipText: "Удалить отзыв"
                                    onClicked: {
                                        var rId = model.reviewId
                                        var rAuthor = model.authorName
                                        deleteReviewConfirm.openConfirm(
                                            "Удалить отзыв гостя?",
                                            "Отзыв от «" + rAuthor + "» будет удалён без возможности восстановления.",
                                            "Удалить отзыв",
                                            true,
                                            function() {
                                                root.appController.deleteReview(rId)
                                            })
                                    }
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                text: "«" + model.comment + "»"
                                color: Theme.textPrimary
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontSm
                                wrapMode: Text.WordWrap
                            }

                            Rectangle {
                                visible: model.hasReply
                                Layout.fillWidth: true
                                implicitHeight: replyTextItem.implicitHeight + Theme.s2 * 2
                                radius: Theme.rSm
                                color: Theme.accentSubtle
                                border.width: 1
                                border.color: Qt.alpha(Theme.accent, 0.4)

                                Text {
                                    id: replyTextItem
                                    anchors.fill: parent
                                    anchors.margins: Theme.s2
                                    text: "Ответ управляющего: " + model.managerReply
                                    color: Theme.textPrimary
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontXs
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }
                    }

                    OEmptyState {
                        anchors.fill: parent
                        visible: root.appController && root.appController.reviewModel.count === 0
                        iconName: "sparkles"
                        title: "Отзывов не найдено"
                        subtitle: "По выбранному фильтру столика или блюда пока нет комментариев"
                    }
                }
            }

            // Правая карточка: Добавить новый отзыв
            OCard {
                Layout.preferredWidth: 380
                Layout.fillHeight: true
                title: "Оставить отзыв гостя"
                subtitle: "Оценка автоматически обновит рейтинг стола и блюда"

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.s2

                    OTextField {
                        id: revAuthorField
                        Layout.fillWidth: true
                        label: "Имя гостя"
                        placeholderText: "Например: Елена К."
                    }

                    OSpinBox {
                        id: revRatingSpin
                        label: "Оценка (1..5)"
                        value: 5
                        from: 1
                        to: 5
                        suffix: " из 5"
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.s2

                    OComboBox {
                        id: newRevTableCombo
                        Layout.fillWidth: true
                        label: "Столик (необязательно)"
                        model: root.newReviewTableOptions
                        textRole: "label"
                        valueRole: "tableId"
                    }

                    OComboBox {
                        id: newRevDishCombo
                        Layout.fillWidth: true
                        label: "Блюдо меню (необязательно)"
                        model: root.newReviewDishOptions
                        textRole: "label"
                        valueRole: "dishId"
                    }
                }

                OTextField {
                    id: revCommentField
                    Layout.fillWidth: true
                    label: "Впечатления о кухне и атмосфере"
                    placeholderText: "Поделитесь впечатлениями о столике и блюдах..."
                }

                Item { Layout.fillHeight: true }

                OButton {
                    Layout.fillWidth: true
                    variant: "primary"
                    iconName: "plus"
                    text: "Опубликовать отзыв"
                    enabled: revCommentField.text.trim().length > 0
                    onClicked: {
                        if (!root.appController) return
                        if (root.appController.addReview(
                                revAuthorField.text,
                                revRatingSpin.value,
                                newRevTableCombo.currentValue || 0,
                                newRevDishCombo.currentValue || 0,
                                revCommentField.text)) {
                            revAuthorField.text = ""
                            revCommentField.text = ""
                        }
                    }
                }
            }
        }
    }
}
