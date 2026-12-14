#include "app/AppController.hpp"
#include "app/DishImageProvider.hpp"
#include "data/Database.hpp"
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QtTest>

using namespace Olkha;

namespace {
QStringList* gCapturedQmlWarnings = nullptr;
QtMessageHandler gPrevHandler = nullptr;

void qmlWarningCaptureHandler(QtMsgType type, const QMessageLogContext& ctx, const QString& msg) {
    if (gCapturedQmlWarnings && (type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg)) {
        const bool isQmlRuntimeIssue =
            msg.contains(QStringLiteral("ReferenceError")) ||
            msg.contains(QStringLiteral("TypeError")) ||
            msg.contains(QStringLiteral("Binding loop")) ||
            msg.contains(QStringLiteral("Unable to assign")) ||
            msg.contains(QStringLiteral("Cannot assign")) ||
            msg.contains(QStringLiteral("qrc:/qt/qml/"));
        if (isQmlRuntimeIssue) {
            gCapturedQmlWarnings->append(msg);
        }
    }
    if (gPrevHandler) {
        gPrevHandler(type, ctx, msg);
    }
}

QQuickItem* findQuickItemByName(QQuickItem* root, const QString& name) {
    if (!root) return nullptr;
    if (root->objectName() == name) return root;
    const auto kids = root->childItems();
    for (QQuickItem* child : kids) {
        if (QQuickItem* found = findQuickItemByName(child, name)) {
            return found;
        }
    }
    return nullptr;
}

QPoint itemCenterInWindow(QQuickItem* item) {
    const QPointF scenePos = item->mapToScene(QPointF(item->width() * 0.5, item->height() * 0.5));
    return scenePos.toPoint();
}

void mouseDragBetween(QQuickWindow* window, const QPoint& from, const QPoint& to, int steps = 8) {
    QTest::mouseMove(window, from, 10);
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, from, 10);
    QCoreApplication::processEvents();
    for (int i = 1; i <= steps; ++i) {
        const QPoint pt(
            from.x() + (to.x() - from.x()) * i / steps,
            from.y() + (to.y() - from.y()) * i / steps);
        QTest::mouseMove(window, pt, 12);
        QCoreApplication::processEvents();
    }
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, to, 15);
    QCoreApplication::processEvents();
}
} // namespace

class TestQml : public QObject {
    Q_OBJECT

    bool hadSavedDarkTheme_ = false;
    QVariant savedDarkTheme_;

private slots:
    void initTestCase() {
        QQuickStyle::setStyle(QStringLiteral("Basic"));
        QSettings settings(QStringLiteral("OlkhaMinsk"), QStringLiteral("OlkhaBooking"));
        hadSavedDarkTheme_ = settings.contains(QStringLiteral("ui/darkTheme"));
        savedDarkTheme_ = settings.value(QStringLiteral("ui/darkTheme"));
    }

    void cleanupTestCase() {
        QSettings settings(QStringLiteral("OlkhaMinsk"), QStringLiteral("OlkhaBooking"));
        if (hadSavedDarkTheme_) {
            settings.setValue(QStringLiteral("ui/darkTheme"), savedDarkTheme_);
        } else {
            settings.remove(QStringLiteral("ui/darkTheme"));
        }
    }

    void testQmlShellAll7PagesAuthAndBreakpoints() {
        QStringList qmlWarnings;
        gCapturedQmlWarnings = &qmlWarnings;
        gPrevHandler = qInstallMessageHandler(qmlWarningCaptureHandler);
        struct Guard {
            ~Guard() {
                qInstallMessageHandler(gPrevHandler);
                gCapturedQmlWarnings = nullptr;
            }
        } handlerGuard;

        Database db(QStringLiteral("test_qml_conn"));
        QVERIFY(db.open(QStringLiteral(":memory:"), true, QDate(2026, 10, 29)).isOk());

        AppController controller(db);

        QQmlApplicationEngine engine;
        engine.addImageProvider(QStringLiteral("dishphoto"), new DishImageProvider());
        engine.rootContext()->setContextProperty(QStringLiteral("app"), &controller);
        engine.loadFromModule(QStringLiteral("Olkha.UI"), QStringLiteral("Main"));
        QVERIFY(!engine.rootObjects().isEmpty());

        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window != nullptr);

        // Проверяем блокировку и разблокировку терминала по PIN
        controller.lockTerminal();
        QCoreApplication::processEvents();
        QVERIFY(controller.isLocked());
        QVERIFY(controller.loginWithPin(QStringLiteral("0000")));
        QCoreApplication::processEvents();
        QVERIFY(!controller.isLocked());
        QVERIFY(controller.isManager());

        // Переключаем все 7 экранов (0..6) + режимы 2D-плана, Тепловой карты, Ленты смены и Шахматки дня
        controller.setFloorViewMode(1);
        QCoreApplication::processEvents();
        controller.setFloorViewMode(0);
        controller.setFloorHeatmapMode(true);
        controller.setFloorLiveFeedOpen(true);
        QCoreApplication::processEvents();
        QVERIFY(controller.floorHeatmapMode());
        QVERIFY(controller.floorLiveFeedOpen());
        controller.setFloorHeatmapMode(false);
        controller.setFloorLiveFeedOpen(false);
        controller.setFloorEditMode(true);
        QCoreApplication::processEvents();
        controller.setFloorEditMode(false);

        // Проверяем глобальный поиск Ctrl+K, QR-пречек и закрытие модалок при блокировке терминала
        controller.setSelectedDate(QStringLiteral("2026-10-29"));
        const QVariantList globalHits = controller.globalSearch(QStringLiteral("V1"));
        QVERIFY(!globalHits.isEmpty());
        QVERIFY(controller.reservationsModel()->rowCount() > 0);
        const QVariantMap resDetails = controller.getReservationDetails(1002);
        QCOMPARE(resDetails.value(QStringLiteral("bookingCode")).toString(), QStringLiteral("BK-1002"));
        QVERIFY(resDetails.value(QStringLiteral("qrPayload")).toString().startsWith(QStringLiteral("OLKHA|BK-1002|")));

        if (auto* floorObj = window->findChild<QObject*>(QStringLiteral("floorPageView"))) {
            controller.setCurrentPage(0);
            controller.setSelectedTableId(2);
            QCoreApplication::processEvents();
            QMetaObject::invokeMethod(floorObj, "openBookingDrawer", Q_ARG(QVariant, QStringLiteral("online")));
            QCoreApplication::processEvents();
            const QVariantList drawerDishes = floorObj->property("drawerDishOptions").toList();
            QVERIFY(!drawerDishes.isEmpty());
            QVERIFY(drawerDishes.first().toMap().value(QStringLiteral("dishId")).toInt() > 0);
            // Блокировка терминала закрывает и Slide-Over Drawer
            controller.lockTerminal();
            QCoreApplication::processEvents();
            QCOMPARE(floorObj->property("bookingDrawerOpen").toBool(), false);
            QVERIFY(controller.loginWithPin(QStringLiteral("0000")));
            QCoreApplication::processEvents();
        }

        if (auto* shellObj = window->findChild<QObject*>(QStringLiteral("appShellRoot"))) {
            QMetaObject::invokeMethod(shellObj, "openCommandPalette");
            QCoreApplication::processEvents();
            QMetaObject::invokeMethod(shellObj, "openReceiptPreview",
                                      Q_ARG(int, 1002), Q_ARG(QString, QStringLiteral("BK-1002")));
            QCoreApplication::processEvents();
            // Блокировка должна закрыть открытые модальные окна без ошибок QML
            controller.lockTerminal();
            QCoreApplication::processEvents();
            QVERIFY(controller.loginWithPin(QStringLiteral("0000")));
            QCoreApplication::processEvents();
        }

        // Проверяем переключение периодов аналитики (проверяем DonutChart/BarChart без QML предупреждений!)
        controller.setCurrentPage(5);
        QCoreApplication::processEvents();
        controller.setAnalyticsPeriod(QStringLiteral("week"));
        QCoreApplication::processEvents();
        controller.setAnalyticsPeriod(QStringLiteral("month"));
        QCoreApplication::processEvents();
        controller.setAnalyticsPeriod(QStringLiteral("day"));
        QCoreApplication::processEvents();

        for (int page = 0; page < 7; ++page) {
            controller.setCurrentPage(page);
            QCoreApplication::processEvents();
            QCOMPARE(controller.currentPage(), page);
        }

        // Переключаем светлую и тёмную темы
        controller.setIsDarkTheme(false);
        QCoreApplication::processEvents();
        QVERIFY(!controller.isDarkTheme());

        controller.setIsDarkTheme(true);
        QCoreApplication::processEvents();
        QVERIFY(controller.isDarkTheme());

        // Проверяем длинные пользовательские строки (название ресторана)
        QVERIFY(controller.saveRestaurantSettings(
            QStringLiteral("Авторский ресторан белорусской гастрономии «Ольха Премиум Гранд»"),
            QStringLiteral("Ресторан высокой кухни • Центральный проспект Минска"),
            QStringLiteral("BYN"), 600, 1500, 5, 55.0));
        QCoreApplication::processEvents();

        // Проверяем адаптивные режимы: 1000x620 (минимум), 1280x800 (150% DPI со свёрнутым меню) и 1460x900
        window->resize(1000, 620);
        controller.setSidebarCollapsed(true);
        for (int page = 0; page < 7; ++page) {
            controller.setCurrentPage(page);
            QCoreApplication::processEvents();
            QCOMPARE(controller.currentPage(), page);
        }
        QCOMPARE(window->width(), 1000);

        window->resize(1280, 800);
        controller.setSidebarCollapsed(true);
        for (int page = 0; page < 7; ++page) {
            controller.setCurrentPage(page);
            QCoreApplication::processEvents();
            QCOMPARE(controller.currentPage(), page);
        }
        QCOMPARE(window->width(), 1280);

        controller.setSidebarCollapsed(false);
        window->resize(1460, 900);
        QCoreApplication::processEvents();
        QCOMPARE(window->width(), 1460);

        QVERIFY2(qmlWarnings.isEmpty(),
                 qPrintable(QStringLiteral("Обнаружены предупреждения QML:\n") + qmlWarnings.join(QStringLiteral("\n"))));
    }

    void testQmlEmptyDatabaseZeroWarnings() {
        QStringList qmlWarnings;
        gCapturedQmlWarnings = &qmlWarnings;
        gPrevHandler = qInstallMessageHandler(qmlWarningCaptureHandler);
        struct Guard {
            ~Guard() {
                qInstallMessageHandler(gPrevHandler);
                gCapturedQmlWarnings = nullptr;
            }
        } handlerGuard;

        Database dbEmpty(QStringLiteral("test_qml_empty_conn"));
        QVERIFY(dbEmpty.open(QStringLiteral(":memory:"), /*seedDemoIfEmpty=*/false, QDate(2026, 10, 29)).isOk());

        AppController controller(dbEmpty);

        QQmlApplicationEngine engine;
        engine.addImageProvider(QStringLiteral("dishphoto"), new DishImageProvider());
        engine.rootContext()->setContextProperty(QStringLiteral("app"), &controller);
        engine.loadFromModule(QStringLiteral("Olkha.UI"), QStringLiteral("Main"));
        QVERIFY(!engine.rootObjects().isEmpty());

        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window != nullptr);
        window->resize(1280, 800);

        for (int page = 0; page < 7; ++page) {
            controller.setCurrentPage(page);
            QCoreApplication::processEvents();
        }
        controller.setCurrentPage(0);
        controller.setFloorViewMode(1); // Пустая Шахматка дня
        QCoreApplication::processEvents();
        controller.setFloorViewMode(0);
        controller.setFloorHeatmapMode(true);
        controller.setFloorLiveFeedOpen(true);
        QCoreApplication::processEvents();

        QVERIFY2(qmlWarnings.isEmpty(),
                 qPrintable(QStringLiteral("QML-предупреждения на пустой БД:\n") + qmlWarnings.join(QStringLiteral("\n"))));
    }

    void testInteractiveGanttDragResizeAndOvernight() {
        QStringList qmlWarnings;
        gCapturedQmlWarnings = &qmlWarnings;
        gPrevHandler = qInstallMessageHandler(qmlWarningCaptureHandler);
        struct Guard {
            ~Guard() {
                qInstallMessageHandler(gPrevHandler);
                gCapturedQmlWarnings = nullptr;
            }
        } handlerGuard;

        Database db(QStringLiteral("test_qml_gantt_conn"));
        QVERIFY(db.open(QStringLiteral(":memory:"), true, QDate(2026, 10, 29)).isOk());

        AppController controller(db);
        controller.setSelectedDate(QStringLiteral("2026-10-29"));
        controller.setFloorViewMode(1); // Шахматка дня

        QQmlApplicationEngine engine;
        engine.addImageProvider(QStringLiteral("dishphoto"), new DishImageProvider());
        engine.rootContext()->setContextProperty(QStringLiteral("app"), &controller);
        engine.loadFromModule(QStringLiteral("Olkha.UI"), QStringLiteral("Main"));
        QVERIFY(!engine.rootObjects().isEmpty());

        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window != nullptr);
        // 1280x640 гарантирует, что ganttListView скроллится (contentHeight > height) — проверяем preventStealing!
        window->resize(1280, 640);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(80);
        QCoreApplication::processEvents();

        auto* ganttList = findQuickItemByName(window->contentItem(), QStringLiteral("ganttListView"));
        QVERIFY(ganttList != nullptr);
        QVERIFY2(ganttList->property("contentHeight").toDouble() > ganttList->height(),
                 qPrintable(QString("Expected scrollable ganttList, contentHeight=%1 height=%2")
                                .arg(ganttList->property("contentHeight").toDouble())
                                .arg(ganttList->height())));

        // 1. Горизонтальный + вертикальный перенос брони #1001 (со стола #1 [W1] 19:00 на стол #2 [W2] раньше)
        // Проверяем, что ListView НЕ перехватывает вертикальный драг (preventStealing)
        auto* moveArea1001 = findQuickItemByName(window->contentItem(), QStringLiteral("ganttMoveArea_1001"));
        QVERIFY2(moveArea1001 != nullptr, "ganttMoveArea_1001 not found in DayGanttView");
        const QPoint dragFrom = itemCenterInWindow(moveArea1001);
        const QPoint dragTo(dragFrom.x() - 180, dragFrom.y() + 44); // -180px влево по времени, +44px вниз на строку стола #2
        mouseDragBetween(window, dragFrom, dragTo, 10);
        QTest::qWait(50);

        const QVariantMap moved1001 = controller.getReservationDetails(1001);
        QCOMPARE(moved1001.value(QStringLiteral("tableId")).toInt(), 2);
        QVERIFY2(moved1001.value(QStringLiteral("startMinutes")).toInt() < 19 * 60,
                 qPrintable(QString("Expected startMinutes < 1140, got %1")
                                .arg(moved1001.value(QStringLiteral("startMinutes")).toInt())));

        // 2. Растягивание правого края брони #1001 (увеличение длительности > 120 мин)
        auto* resizeArea1001 = findQuickItemByName(window->contentItem(), QStringLiteral("ganttResizeArea_1001"));
        QVERIFY2(resizeArea1001 != nullptr, "ganttResizeArea_1001 not found after move");
        const int durBefore = moved1001.value(QStringLiteral("durationMinutes")).toInt();
        const QPoint resFrom = itemCenterInWindow(resizeArea1001);
        const QPoint resTo(resFrom.x() + 90, resFrom.y());
        mouseDragBetween(window, resFrom, resTo, 8);
        QTest::qWait(50);

        const QVariantMap resized1001 = controller.getReservationDetails(1001);
        QVERIFY2(resized1001.value(QStringLiteral("durationMinutes")).toInt() > durBefore,
                 qPrintable(QString("Expected duration > %1, got %2")
                                .arg(durBefore)
                                .arg(resized1001.value(QStringLiteral("durationMinutes")).toInt())));

        // 3. Ночная смена 12:00..02:00 (+1): растягивание поздней брони через полночь
        QVERIFY(controller.saveRestaurantSettings(
            QStringLiteral("Ольха Ночь"), QStringLiteral("Минск"), QStringLiteral("BYN"),
            12 * 60, 26 * 60, 5, 55.0));
        controller.setSelectedMinutes(23 * 60 + 30); // 23:30
        controller.setDurationMinutes(60);           // 23:30–00:30 (+1)
        QVERIFY(controller.submitReservation(
            QStringLiteral("online"), QStringLiteral("Ночной Визит"), QStringLiteral("+375291234500"),
            2, 1, QStringLiteral("Свидание"), QString{}));
        QTest::qWait(80);

        int nightResId = 0;
        for (const auto& r : controller.reservationsModel()->allReservations()) {
            if (r.guestName == QStringLiteral("Ночной Визит")) {
                nightResId = r.id;
                break;
            }
        }
        QVERIFY(nightResId > 0);
        auto* nightResize = findQuickItemByName(window->contentItem(), QString("ganttResizeArea_%1").arg(nightResId));
        QVERIFY2(nightResize != nullptr, "Night reservation resize handle not found");
        const QPoint nFrom = itemCenterInWindow(nightResize);
        mouseDragBetween(window, nFrom, QPoint(nFrom.x() + 65, nFrom.y()), 8);
        QTest::qWait(50);

        const QVariantMap nightAfter = controller.getReservationDetails(nightResId);
        QVERIFY2(nightAfter.value(QStringLiteral("durationMinutes")).toInt() > 60,
                 qPrintable(QString("Overnight resize failed, dur=%1")
                                .arg(nightAfter.value(QStringLiteral("durationMinutes")).toInt())));
        QVERIFY(nightAfter.value(QStringLiteral("intervalText")).toString().contains(QStringLiteral("(+1)")));

        QVERIFY2(qmlWarnings.isEmpty(),
                 qPrintable(QStringLiteral("QML-предупреждения в Gantt drag/resize:\n") + qmlWarnings.join(QStringLiteral("\n"))));
    }

    void testInteractiveFloorDragDrawerChipsAndSpinBox() {
        QStringList qmlWarnings;
        gCapturedQmlWarnings = &qmlWarnings;
        gPrevHandler = qInstallMessageHandler(qmlWarningCaptureHandler);
        struct Guard {
            ~Guard() {
                qInstallMessageHandler(gPrevHandler);
                gCapturedQmlWarnings = nullptr;
            }
        } handlerGuard;

        Database db(QStringLiteral("test_qml_interact_conn"));
        QVERIFY(db.open(QStringLiteral(":memory:"), true, QDate(2026, 10, 29)).isOk());

        AppController controller(db);
        controller.setSelectedDate(QStringLiteral("2026-10-29"));
        controller.setCurrentPage(0);
        controller.setFloorViewMode(0);

        QQmlApplicationEngine engine;
        engine.addImageProvider(QStringLiteral("dishphoto"), new DishImageProvider());
        engine.rootContext()->setContextProperty(QStringLiteral("app"), &controller);
        engine.loadFromModule(QStringLiteral("Olkha.UI"), QStringLiteral("Main"));
        QVERIFY(!engine.rootObjects().isEmpty());

        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window != nullptr);
        window->resize(1460, 900);
        window->show();
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QTest::qWait(80);
        QCoreApplication::processEvents();

        // 1. FloorPlan Drag-and-Drop стола #1 в режиме «Конструктор»
        controller.setFloorEditMode(true);
        QTest::qWait(60);
        const double origX = controller.getTableDetails(1).value(QStringLiteral("planX")).toDouble();
        const double origY = controller.getTableDetails(1).value(QStringLiteral("planY")).toDouble();
        auto* tblDragArea = findQuickItemByName(window->contentItem(), QStringLiteral("floorDragArea_1"));
        QVERIFY2(tblDragArea != nullptr, "floorDragArea_1 not found");
        const QPoint tFrom = itemCenterInWindow(tblDragArea);
        mouseDragBetween(window, tFrom, QPoint(tFrom.x() + 70, tFrom.y() + 45), 8);
        QTest::qWait(60);
        const QVariantMap movedTbl = controller.getTableDetails(1);
        QVERIFY(std::abs(movedTbl.value(QStringLiteral("planX")).toDouble() - origX) > 0.02);
        QVERIFY(std::abs(movedTbl.value(QStringLiteral("planY")).toDouble() - origY) > 0.02);
        controller.setFloorEditMode(false);
        QTest::qWait(40);

        // 2. Slide-Over Booking Drawer на свободном столе #2: клик "+" на блюде -> ввод гостя -> клик "Подтвердить бронь"
        auto* floorObj = findQuickItemByName(window->contentItem(), QStringLiteral("floorPageView"));
        QVERIFY(floorObj != nullptr);
        controller.setSelectedTableId(2);
        QCoreApplication::processEvents();
        QMetaObject::invokeMethod(floorObj, "openBookingDrawer", Q_ARG(QVariant, QStringLiteral("online")));
        QTest::qWait(80);
        QCOMPARE(floorObj->property("bookingDrawerOpen").toBool(), true);

        auto* addDishBtn = findQuickItemByName(window->contentItem(), QStringLiteral("drawerAddDishBtn_1"));
        QVERIFY2(addDishBtn != nullptr, "drawerAddDishBtn_1 not found in Slide-Over Drawer");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(addDishBtn));
        QTest::qWait(40);
        QCOMPARE(controller.preorderCartModel()->rowCount(), 1);

        auto* drawerName = findQuickItemByName(window->contentItem(), QStringLiteral("drawerGuestName"));
        auto* drawerPhone = findQuickItemByName(window->contentItem(), QStringLiteral("drawerGuestPhone"));
        auto* submitBtn = findQuickItemByName(window->contentItem(), QStringLiteral("drawerSubmitBtn"));
        QVERIFY(drawerName != nullptr && drawerPhone != nullptr && submitBtn != nullptr);
        drawerName->setProperty("text", QStringLiteral("Игорь Дровер"));
        drawerPhone->setProperty("text", QStringLiteral("+375 (29) 888-77-66"));
        QCoreApplication::processEvents();

        const int resCountBefore = controller.dayActiveReservationsCount();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(submitBtn));
        QTest::qWait(60);
        QCOMPARE(controller.dayActiveReservationsCount(), resCountBefore + 1);
        QCOMPARE(controller.preorderCartModel()->rowCount(), 0);
        QCOMPARE(floorObj->property("bookingDrawerOpen").toBool(), false);

        // 3. OSpinBox (controlled: true) в AppShell: повторные клики +/- и внешнее обновление не рвут binding
        auto* durSpin = findQuickItemByName(window->contentItem(), QStringLiteral("durationSpinBox"));
        QVERIFY(durSpin != nullptr);
        auto* plusBtn = findQuickItemByName(durSpin, QStringLiteral("spinPlusBtn"));
        auto* minusBtn = findQuickItemByName(durSpin, QStringLiteral("spinMinusBtn"));
        QVERIFY(plusBtn != nullptr && minusBtn != nullptr);

        const int startDur = controller.durationMinutes();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(plusBtn));
        QTest::qWait(30);
        QCOMPARE(controller.durationMinutes(), startDur + 30);
        QCOMPARE(durSpin->property("value").toInt(), startDur + 30);

        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(minusBtn));
        QTest::qWait(30);
        QCOMPARE(controller.durationMinutes(), startDur);

        controller.setDurationMinutes(90);
        QCoreApplication::processEvents();
        QCOMPARE(durSpin->property("value").toInt(), 90); // Binding всё ещё жив!

        // 4. OChip (checkable: false) в GuestsPage: многократные клики сохраняют radio-binding selected
        controller.setCurrentPage(4);
        QTest::qWait(60);
        auto* vipChip = findQuickItemByName(window->contentItem(), QStringLiteral("guestFilterChip_vip"));
        auto* allChip = findQuickItemByName(window->contentItem(), QStringLiteral("guestFilterChip_all"));
        QVERIFY(vipChip != nullptr && allChip != nullptr);
        QCOMPARE(allChip->property("selected").toBool(), true);
        QCOMPARE(vipChip->property("selected").toBool(), false);

        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(vipChip));
        QTest::qWait(30);
        QCOMPARE(vipChip->property("selected").toBool(), true);
        QCOMPARE(allChip->property("selected").toBool(), false);
        QCOMPARE(controller.guestModel()->rowCount(), controller.guestsVipCount());

        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(allChip));
        QTest::qWait(30);
        QCOMPARE(allChip->property("selected").toBool(), true);
        QCOMPARE(vipChip->property("selected").toBool(), false);
        QCOMPARE(controller.guestModel()->rowCount(), controller.guestsTotalCount());

        // 5. Клик по рейтингу столика ☆ 5.00 на 2D-карте переходит в «Отзывы и Аналитика» с фильтром этого столика
        controller.setCurrentPage(0);
        controller.setFloorViewMode(0);
        controller.setSelectedTableId(2);
        QTest::qWait(50);
        auto* ratingBtn = findQuickItemByName(window->contentItem(), QStringLiteral("tableRatingReviewsBtn"));
        QVERIFY2(ratingBtn != nullptr && ratingBtn->isVisible(), "tableRatingReviewsBtn not visible on TableCard");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(ratingBtn));
        QTest::qWait(60);
        QCOMPARE(controller.currentPage(), 5);
        auto* tblFilterCombo = findQuickItemByName(window->contentItem(), QStringLiteral("filterTableCombo"));
        QVERIFY2(tblFilterCombo != nullptr, "filterTableCombo not found in ReviewsPage");
        QCOMPARE(tblFilterCombo->property("currentValue").toInt(), 2);
        QVERIFY(controller.reviewModel()->rowCount() >= 1);

        // 6. Переключение вкладок в Рекомендациях (Подбор столика / Гастрономический сомелье)
        controller.setCurrentPage(2);
        QTest::qWait(50);
        auto* tabSommelier = findQuickItemByName(window->contentItem(), QStringLiteral("recTabSommelier"));
        auto* tabTables = findQuickItemByName(window->contentItem(), QStringLiteral("recTabTables"));
        QVERIFY(tabSommelier != nullptr && tabTables != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(tabSommelier));
        QTest::qWait(40);
        QCOMPARE(tabSommelier->property("selected").toBool(), true);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(tabTables));
        QTest::qWait(40);
        QCOMPARE(tabTables->property("selected").toBool(), true);

        // 7. Кнопка «?» и клик по фото-миниатюре на карточке блюда открывают попап с фото и рейтингом + редактор фото + векторный фолбэк (id > 14)
        controller.setCurrentPage(3);
        QTest::qWait(60);
        auto* dishInfoBtn = findQuickItemByName(window->contentItem(), QStringLiteral("dishInfoBtn_1"));
        QVERIFY2(dishInfoBtn != nullptr, "dishInfoBtn_1 not found in MenuPage");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(dishInfoBtn));
        QTest::qWait(50);
        auto* dishInfoPopup = window->findChild<QObject*>(QStringLiteral("dishInfoPopup"));
        QVERIFY2(dishInfoPopup != nullptr, "dishInfoPopup not found in MenuPage");
        QCOMPARE(dishInfoPopup->property("opened").toBool(), true);
        QVERIFY(dishInfoPopup->property("infoRating").toDouble() >= 4.9);
        QVERIFY(!dishInfoPopup->property("infoPhotoUrl").toString().isEmpty());
        QMetaObject::invokeMethod(dishInfoPopup, "close");
        QTest::qWait(40);
        QCOMPARE(dishInfoPopup->property("opened").toBool(), false);

        // Клик по самой миниатюре блюда также открывает dishInfoPopup
        auto* dishThumbBtn = findQuickItemByName(window->contentItem(), QStringLiteral("dishThumbBtn_1"));
        QVERIFY2(dishThumbBtn != nullptr, "dishThumbBtn_1 not found in MenuPage");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(dishThumbBtn));
        QTest::qWait(50);
        QCOMPARE(dishInfoPopup->property("opened").toBool(), true);

        // Редактор блюда с выбором фото и добавлением нового блюда без фото (векторный фолбэк id > 14)
        if (auto* menuPage = window->findChild<QObject*>(QStringLiteral("menuPageView"))) {
            QMetaObject::invokeMethod(dishInfoPopup, "close");
            QTest::qWait(30);
            QMetaObject::invokeMethod(menuPage, "openDishEditorById", Q_ARG(QVariant, 5));
            QTest::qWait(50);
            auto* dishEditor = window->findChild<QObject*>(QStringLiteral("dishEditorDialog"));
            QVERIFY2(dishEditor != nullptr, "dishEditorDialog not found in MenuPage");
            QCOMPARE(dishEditor->property("opened").toBool(), true);
            dishEditor->setProperty("galleryExpanded", true);
            QTest::qWait(50);
        }

        // Создаём новое блюдо без фото (id > 14) для проверки векторного фолбэка без QML-предупреждений
        QVERIFY(controller.saveDish(
            0, QStringLiteral("Сезонный пирог"), QStringLiteral("Десерты"),
            17.50, 180, 320, 10, {QStringLiteral("вегетарианское")}, QStringLiteral("Без фото — векторный фолбэк"), QString{}));
        QTest::qWait(50);

        controller.lockTerminal();
        QTest::qWait(40);
        QCOMPARE(dishInfoPopup->property("opened").toBool(), false);
        if (auto* dishEditor = window->findChild<QObject*>(QStringLiteral("dishEditorDialog"))) {
            QCOMPARE(dishEditor->property("opened").toBool(), false);
        }
        QVERIFY(controller.loginWithPin(QStringLiteral("0000")));
        QCoreApplication::processEvents();

        QVERIFY2(qmlWarnings.isEmpty(),
                 qPrintable(QStringLiteral("QML-предупреждения при интерактивных кликах/драгах:\n") + qmlWarnings.join(QStringLiteral("\n"))));
    }
};

QTEST_MAIN(TestQml)
#include "tst_qml.moc"
