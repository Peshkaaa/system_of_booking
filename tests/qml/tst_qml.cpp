#include "app/AppController.hpp"
#include "app/DishImageProvider.hpp"
#include "data/Database.hpp"
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QTemporaryDir>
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

    void testNewFeaturesPreorderDialogQrCheckinAdaptiveButtonsAndBookingUx() {
        QStringList qmlWarnings;
        gCapturedQmlWarnings = &qmlWarnings;
        gPrevHandler = qInstallMessageHandler(qmlWarningCaptureHandler);
        struct Guard {
            ~Guard() {
                qInstallMessageHandler(gPrevHandler);
                gCapturedQmlWarnings = nullptr;
            }
        } handlerGuard;

        QTemporaryDir tempDbDir;
        QVERIFY(tempDbDir.isValid());
        const QString fileDbPath = tempDbDir.filePath(QStringLiteral("olkha_qml_boost.db"));

        Database db(QStringLiteral("test_qml_boost_conn"));
        QVERIFY(db.open(fileDbPath, true, QDate(2026, 10, 29), false).isOk());

        AppController controller(db);
        controller.setSelectedDate(QStringLiteral("2026-10-29"));
        controller.setSelectedMinutes(19 * 60);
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

        // 1. Адаптивные подписи 4 кнопок на 2D-карте (1460x900 и 1280x800 с открытым сайдбаром -> видны подписи; 1000x620 -> иконки)
        auto* liveFeedBtn = findQuickItemByName(window->contentItem(), QStringLiteral("floorLiveFeedBtn"));
        auto* heatmapBtn = findQuickItemByName(window->contentItem(), QStringLiteral("floorHeatmapBtn"));
        auto* editBtn = findQuickItemByName(window->contentItem(), QStringLiteral("floorEditModeBtn"));
        auto* expandBtn = findQuickItemByName(window->contentItem(), QStringLiteral("floorExpandBtn"));
        QVERIFY2(liveFeedBtn && heatmapBtn && editBtn && expandBtn, "Floor toolbar mode buttons not found");
        QVERIFY2(liveFeedBtn->property("text").toString().startsWith(QStringLiteral("Лента")),
                 qPrintable(liveFeedBtn->property("text").toString()));
        QCOMPARE(heatmapBtn->property("text").toString(), QStringLiteral("Теплокарта"));
        QCOMPARE(editBtn->property("text").toString(), QStringLiteral("Конструктор"));
        QCOMPARE(expandBtn->property("text").toString(), QStringLiteral("Развернуть"));

        // При компактной ширине 1000x620 подписи сворачиваются в иконки без QML-предупреждений
        window->resize(1000, 620);
        QTest::qWait(60);
        QCoreApplication::processEvents();
        QCOMPARE(heatmapBtn->property("text").toString(), QString{});
        QCOMPARE(editBtn->property("text").toString(), QString{});
        QCOMPARE(expandBtn->property("text").toString(), QString{});

        // При 1250x800 (ширина FloorPlan ~620px) и 1280x800 с РАЗВЁРНУТЫМ сайдбаром кнопки сохраняют подписи без обрезки и наложений
        controller.setSidebarCollapsed(false);
        const QList<QSize> expandedToolbarSizes = {QSize(1250, 800), QSize(1280, 800)};
        for (const QSize& sz : expandedToolbarSizes) {
            window->resize(sz);
            QTest::qWait(240);
            QCoreApplication::processEvents();
            QCOMPARE(heatmapBtn->property("text").toString(), QStringLiteral("Теплокарта"));
            QCOMPARE(editBtn->property("text").toString(), QStringLiteral("Конструктор"));
            QCOMPARE(expandBtn->property("text").toString(), QStringLiteral("Развернуть"));
            const QList<QQuickItem*> modeBtns = {liveFeedBtn, heatmapBtn, editBtn, expandBtn};
            for (int i = 0; i < modeBtns.size(); ++i) {
                const QPointF br = modeBtns[i]->mapToScene(QPointF(modeBtns[i]->width(), modeBtns[i]->height()));
                QVERIFY2(br.x() <= window->width(), "Toolbar button overflowed window");
                for (int j = i + 1; j < modeBtns.size(); ++j) {
                    const QRectF r1(modeBtns[i]->mapToScene(QPointF(0, 0)), QSizeF(modeBtns[i]->width(), modeBtns[i]->height()));
                    const QRectF r2(modeBtns[j]->mapToScene(QPointF(0, 0)), QSizeF(modeBtns[j]->width(), modeBtns[j]->height()));
                    QVERIFY2(!r1.intersects(r2), "Toolbar buttons overlapped");
                }
            }
        }

        // При 1280x800 со свёрнутым сайдбаром кнопки также показывают подписи
        controller.setSidebarCollapsed(true);
        QTest::qWait(240);
        QCoreApplication::processEvents();
        QCOMPARE(heatmapBtn->property("text").toString(), QStringLiteral("Теплокарта"));
        QCOMPARE(editBtn->property("text").toString(), QStringLiteral("Конструктор"));
        QCOMPARE(expandBtn->property("text").toString(), QStringLiteral("Развернуть"));

        controller.setSidebarCollapsed(false);
        window->resize(1460, 900);
        QTest::qWait(240);
        QCoreApplication::processEvents();

        // 2. CRM-бейджи VIP / Аллергия, автозаполнение имени по телефону и очистка формы при блокировке
        controller.setSelectedTableId(9); // V1 — VIP
        QTest::qWait(40);
        auto* vipBadge = findQuickItemByName(window->contentItem(), QStringLiteral("tableCardVipBadge"));
        QVERIFY2(vipBadge && vipBadge->isVisible(), "VIP badge should be visible on TableCard for V1");

        controller.setSelectedTableId(3); // T1 — Аллергия на арахис
        QTest::qWait(40);
        auto* allergyBadge = findQuickItemByName(window->contentItem(), QStringLiteral("tableCardAllergyBadge"));
        QVERIFY2(allergyBadge && allergyBadge->isVisible(), "Allergy badge should be visible on TableCard for T1");

        controller.setSelectedTableId(2); // W2 — свободный стол, вводим телефон Марии Савицкой
        QTest::qWait(40);
        auto* quickName = findQuickItemByName(window->contentItem(), QStringLiteral("quickNameField"));
        auto* quickPhone = findQuickItemByName(window->contentItem(), QStringLiteral("quickPhoneField"));
        auto* quickBanner = findQuickItemByName(window->contentItem(), QStringLiteral("quickGuestCrmBanner"));
        QVERIFY2(quickName && quickPhone && quickBanner, "Quick form fields or CRM banner not found");
        quickPhone->setProperty("text", QStringLiteral("+375259445566"));
        QMetaObject::invokeMethod(quickPhone, "textEdited");
        QTest::qWait(40);
        QVERIFY2(quickBanner->isVisible(), "CRM banner should appear under quickPhoneField");
        QCOMPARE(quickName->property("text").toString(), QStringLiteral("Мария Савицкая"));

        // При блокировке терминала форма быстрого оформления очищается (нет утечки ПДн)
        controller.lockTerminal();
        QTest::qWait(40);
        QCOMPARE(quickName->property("text").toString(), QString{});
        QCOMPARE(quickPhone->property("text").toString(), QString{});
        QVERIFY(controller.loginWithPin(QStringLiteral("0000")));
        QTest::qWait(40);

        // 3. Окно редактирования / дозаказа блюд (PreorderEditorDialog):
        //    а) Walk-in #1003 (0% скидка) — добавляем блюдо и сохраняем
        auto* floorObj = window->findChild<QObject*>(QStringLiteral("floorPageView"));
        QVERIFY(floorObj != nullptr);
        QMetaObject::invokeMethod(floorObj, "openPreorderEditor", Q_ARG(QVariant, 1003));
        QTest::qWait(80);
        auto* preorderDlg = window->findChild<QObject*>(QStringLiteral("floorPreorderDialog"));
        QVERIFY2(preorderDlg != nullptr, "floorPreorderDialog not found");
        QCOMPARE(preorderDlg->property("opened").toBool(), true);
        QCOMPARE(preorderDlg->property("effectiveDiscountPct").toInt(), 0);

        const int itemsBefore = controller.getReservationDetails(1003).value(QStringLiteral("items")).toList().size();
        QMetaObject::invokeMethod(preorderDlg, "changeDishQty", Q_ARG(QVariant, 1), Q_ARG(QVariant, 1));
        QMetaObject::invokeMethod(preorderDlg, "changeDishQty", Q_ARG(QVariant, 1), Q_ARG(QVariant, 1)); // +1 ещё раз (in-place update!)
        QTest::qWait(40);
        auto* savePreorderBtn = findQuickItemByName(window->contentItem(), QStringLiteral("preorderSaveBtn"));
        QVERIFY2(savePreorderBtn != nullptr && savePreorderBtn->isEnabled(), "preorderSaveBtn not found or disabled");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(savePreorderBtn));
        QTest::qWait(60);
        QCOMPARE(preorderDlg->property("opened").toBool(), false);
        const int itemsAfter = controller.getReservationDetails(1003).value(QStringLiteral("items")).toList().size();
        QVERIFY(itemsAfter > itemsBefore);

        //    б) VIP-стол #1002 (Online 5% + minDeposit 150.00 BYN): при уменьшении блюд ниже депозита включается депозит
        QMetaObject::invokeMethod(floorObj, "openPreorderEditor", Q_ARG(QVariant, 1002));
        QTest::qWait(60);
        QCOMPARE(preorderDlg->property("effectiveDiscountPct").toInt(), 5);
        QMetaObject::invokeMethod(preorderDlg, "clearSelection");
        QMetaObject::invokeMethod(preorderDlg, "changeDishQty", Q_ARG(QVariant, 1), Q_ARG(QVariant, 1));
        QTest::qWait(30);
        QCOMPARE(preorderDlg->property("depositApplied").toBool(), true);
        QCOMPARE(preorderDlg->property("finalTotalMinor").toDouble(), 15000.0);
        QMetaObject::invokeMethod(floorObj, "closePreorderEditor");
        QTest::qWait(40);

        //    в) Блюдо из стоп-листа в существующей брони (#1001 содержит блюдо #6):
        //       блокирует кнопку сохранения + показывает баннер -> удаляем кнопкой × -> сохраняем!
        QVERIFY(controller.deleteDish(6));
        QTest::qWait(40);
        QMetaObject::invokeMethod(floorObj, "openPreorderEditor", Q_ARG(QVariant, 1001));
        QTest::qWait(80);
        auto* stopBanner = findQuickItemByName(window->contentItem(), QStringLiteral("preorderStopListBanner"));
        QVERIFY2(stopBanner && stopBanner->isVisible(), "Stop-list warning banner must be visible inside dialog");
        QCOMPARE(savePreorderBtn->isEnabled(), false);

        auto* removeStopBtn = findQuickItemByName(window->contentItem(), QStringLiteral("preorderRemoveStopListed_6"));
        QVERIFY2(removeStopBtn && removeStopBtn->isVisible(), "Remove stop-listed dish button not found");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(removeStopBtn));
        QTest::qWait(50);
        QCOMPARE(savePreorderBtn->isEnabled(), true);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(savePreorderBtn));
        QTest::qWait(60);
        QCOMPARE(preorderDlg->property("opened").toBool(), false);

        // 4. Замкнутый цикл ISO QR-пропуска через Ctrl+K с другой даты:
        //    а) Confirmed (BK-1001) с активным фильтром 6+ -> Enter сбрасывает фильтр, переходит на дату/стол и делает Check-in!
        controller.setSelectedDate(QStringLiteral("2026-11-20"));
        controller.setCapacityFilter(6);
        QTest::qWait(40);
        auto* shellObj = window->findChild<QObject*>(QStringLiteral("appShellRoot"));
        QVERIFY(shellObj != nullptr);
        QMetaObject::invokeMethod(shellObj, "openCommandPalette");
        QTest::qWait(50);
        auto* cmdInput = findQuickItemByName(window->contentItem(), QStringLiteral("cmdSearchInput"));
        QVERIFY2(cmdInput != nullptr, "cmdSearchInput not found");
        cmdInput->setProperty("text", QStringLiteral("OLKHA|BK-1001|2026-10-29|19:00|W1|108.30 BYN"));
        QTest::qWait(50);
        QTest::keyClick(window, Qt::Key_Return);
        QTest::qWait(60);
        QCOMPARE(controller.selectedDate(), QStringLiteral("2026-10-29"));
        QCOMPARE(controller.selectedTableId(), 1);
        QCOMPARE(controller.capacityFilter(), 0);
        QCOMPARE(controller.getReservationDetails(1001).value(QStringLiteral("status")).toString(), QStringLiteral("seated"));

        //    б) Уже посаженная бронь (BK-1002) с другой даты -> навигация на дату, 18:00 и стол V1 без повторного Check-in
        controller.setSelectedDate(QStringLiteral("2026-11-22"));
        QTest::qWait(40);
        QMetaObject::invokeMethod(shellObj, "openCommandPalette");
        QTest::qWait(50);
        cmdInput->setProperty("text", QStringLiteral("OLKHA|BK-1002|2026-10-29|18:00|V1|307.80 BYN"));
        QTest::qWait(50);
        QTest::keyClick(window, Qt::Key_Return);
        QTest::qWait(60);
        QCOMPARE(controller.selectedDate(), QStringLiteral("2026-10-29"));
        QCOMPARE(controller.selectedMinutes(), 18 * 60);
        QCOMPARE(controller.selectedTableId(), 9);

        // 5. Экран «Запись и Хостес»:
        //    а) умный автовыбор свободного стола,
        //    б) 1-клик чипы «Хитов шефа» и заполненная корзина с несколькими блюдами,
        //    в) поиск по QR в журнале с другой даты при несовпадающем фильтре статуса!
        controller.setSelectedMinutes(19 * 60);
        controller.setDraftTableId(1); // Стол #1 [W1] занят в 19:00!
        controller.setCurrentPage(1);
        QTest::qWait(60);
        auto* tableCombo = findQuickItemByName(window->contentItem(), QStringLiteral("bookingTableCombo"));
        QVERIFY2(tableCombo != nullptr, "bookingTableCombo not found");
        QVERIFY2(tableCombo->property("currentValue").toInt() != 1,
                 "BookingPage should auto-select a free table instead of occupied table #1");

        // Проверка отсутствия утечки _skipNextDraftAutoPick при повторном выборе уже активного стола
        const int autoPickedTableId = tableCombo->property("currentValue").toInt();
        QVERIFY(autoPickedTableId != 1 && autoPickedTableId > 0);
        const int curComboIdx = tableCombo->property("currentIndex").toInt();
        QMetaObject::invokeMethod(tableCombo, "activated", Q_ARG(int, curComboIdx));
        QTest::qWait(20);
        // Теперь меняем размер компании до 6 чел. — если текущий стол на 2 персоны, автовыбор обязан сработать!
        controller.setDraftPartySize(6);
        QTest::qWait(40);
        const int pickedForSix = tableCombo->property("currentValue").toInt();
        QVERIFY2(pickedForSix > 0, "BookingPage failed to auto-pick a table for 6 guests");
        // Проверим, что выбранный стол реально вмещает 6 человек (т.е. tableCombo не залип на W2 на 2 чел.)
        QVERIFY2(pickedForSix != 2 && pickedForSix != 1,
                 qPrintable(QString("BookingPage stuck on undersized/occupied table #%1 after re-selecting same table").arg(pickedForSix)));
        controller.setDraftPartySize(2);
        QTest::qWait(30);

        QCOMPARE(controller.preorderCartModel()->rowCount(), 0);
        auto* chefChip = findQuickItemByName(window->contentItem(), QStringLiteral("chefHitQuickChip_1"));
        QVERIFY2(chefChip != nullptr && chefChip->isVisible(), "chefHitQuickChip_1 not visible when cart is empty");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(chefChip));
        QTest::qWait(50);
        QCOMPARE(controller.preorderCartModel()->rowCount(), 1);
        controller.addDishByIdToCart(5, 2); // 2 позиции в корзине с мини-фото ODishPhoto
        QTest::qWait(40);
        QCOMPARE(controller.preorderCartModel()->rowCount(), 2);

        // Поиск QR в журнале BookingPage с другой даты + активным фильтром "confirmed" находит seated BK-1002
        controller.setSelectedDate(QStringLiteral("2026-11-25"));
        QTest::qWait(40);
        auto* bookingObj = window->findChild<QObject*>(QStringLiteral("bookingPageView"));
        QVERIFY(bookingObj != nullptr);
        bookingObj->setProperty("activeStatusFilter", QStringLiteral("confirmed"));
        bookingObj->setProperty("activeChannelFilter", QStringLiteral("online"));
        auto* journalSearch = findQuickItemByName(window->contentItem(), QStringLiteral("journalSearchBox"));
        QVERIFY2(journalSearch != nullptr, "journalSearchBox not found");
        journalSearch->setProperty("text", QStringLiteral("OLKHA|BK-1002|2026-10-29|18:00|V1|307.80 BYN"));
        QMetaObject::invokeMethod(journalSearch, "textEdited");
        QTest::qWait(50);
        QCOMPARE(controller.selectedDate(), QStringLiteral("2026-10-29"));
        QCOMPARE(controller.reservationsModel()->rowCount(), 1);
        QCOMPARE(controller.reservationsModel()->reservationAtRow(0).bookingCode, QStringLiteral("BK-1002"));

        // Одновременно выставляем не-дефолтные фильтры и незавершённые формы на ВСЕХ страницах:
        // FloorPlan (императивная запись .text + textEdited!), FloorPage drawer, MenuPage, GuestsPage, ReviewsPage, SettingsPage
        auto* mapSearchBar = findQuickItemByName(window->contentItem(), QStringLiteral("mapSearchFieldBar"));
        auto* mapSearchInline = findQuickItemByName(window->contentItem(), QStringLiteral("mapSearchFieldInline"));
        QVERIFY2(mapSearchBar && mapSearchInline, "FloorPlan search fields not found");
        mapSearchBar->setProperty("text", QStringLiteral("V1"));
        QMetaObject::invokeMethod(mapSearchBar, "textEdited");
        QTest::qWait(20);
        QCOMPARE(controller.floorSearchQuery(), QStringLiteral("V1"));
        QCOMPARE(mapSearchInline->property("text").toString(), QStringLiteral("V1"));
        controller.setCapacityFilter(4);

        auto* drawerGuestName = findQuickItemByName(window->contentItem(), QStringLiteral("drawerGuestName"));
        auto* drawerDishSearch = findQuickItemByName(window->contentItem(), QStringLiteral("drawerDishSearch"));
        QVERIFY2(drawerGuestName && drawerDishSearch, "FloorPage drawer inputs not found");
        QMetaObject::invokeMethod(floorObj, "openBookingDrawerPrefilled",
                                  Q_ARG(QVariant, QStringLiteral("online")),
                                  Q_ARG(QVariant, QStringLiteral("Тест Черновик")),
                                  Q_ARG(QVariant, QStringLiteral("+375259445566")),
                                  Q_ARG(QVariant, 2));
        drawerDishSearch->setProperty("text", QStringLiteral("суп"));
        QTest::qWait(20);
        QCOMPARE(floorObj->property("bookingDrawerOpen").toBool(), true);

        auto* menuObj = window->findChild<QObject*>(QStringLiteral("menuPageView"));
        auto* menuSearch = findQuickItemByName(window->contentItem(), QStringLiteral("menuSearchField"));
        QVERIFY2(menuObj && menuSearch, "MenuPage or menuSearchField not found");
        menuObj->setProperty("selectedCategory", QStringLiteral("Десерты"));
        menuObj->setProperty("selectedTag", QStringLiteral("хит шефа"));
        menuObj->setProperty("maxPriceFilter", 50);
        menuSearch->setProperty("text", QStringLiteral("тирамису"));
        QMetaObject::invokeMethod(menuObj, "applyFilters");
        QTest::qWait(20);

        auto* guestsObj = window->findChild<QObject*>(QStringLiteral("guestsPageView"));
        auto* guestsSearch = findQuickItemByName(window->contentItem(), QStringLiteral("guestsSearchField"));
        QVERIFY2(guestsObj && guestsSearch, "GuestsPage or guestsSearchField not found");
        guestsObj->setProperty("activeFilterMode", QStringLiteral("vip"));
        guestsSearch->setProperty("text", QStringLiteral("Новикова"));
        QMetaObject::invokeMethod(guestsObj, "applyFilters");
        QTest::qWait(20);
        QCOMPARE(controller.guestModel()->rowCount(), 1);

        auto* reviewsObj = window->findChild<QObject*>(QStringLiteral("reviewsPageView"));
        auto* filterTableCombo = findQuickItemByName(window->contentItem(), QStringLiteral("filterTableCombo"));
        auto* filterDishCombo = findQuickItemByName(window->contentItem(), QStringLiteral("filterDishCombo"));
        QVERIFY2(reviewsObj && filterTableCombo && filterDishCombo, "ReviewsPage filter combos not found");
        filterTableCombo->setProperty("currentIndex", 9);
        filterDishCombo->setProperty("currentIndex", 5);
        controller.setReviewFilters(9, 5);
        QTest::qWait(20);
        QCOMPARE(controller.reviewModel()->rowCount(), 1);

        auto* auditSearch = findQuickItemByName(window->contentItem(), QStringLiteral("auditSearchField"));
        QVERIFY2(auditSearch != nullptr, "auditSearchField not found");
        auditSearch->setProperty("text", QStringLiteral("несуществующее_событие"));
        QTest::qWait(20);
        QCOMPARE(controller.auditModel()->rowCount(), 0);

        // 6. Реальный сквозной клик «Обновить демо-данные на сегодня» -> ConfirmDialog -> Подтвердить на файловой БД!
        controller.setCurrentPage(6);
        QTest::qWait(60);
        const int backupsBeforeReset = controller.backupFiles().size();
        auto* resetBtn = findQuickItemByName(window->contentItem(), QStringLiteral("resetDemoDataBtn"));
        QVERIFY2(resetBtn != nullptr && resetBtn->isVisible(), "resetDemoDataBtn not visible in SettingsPage");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(resetBtn));
        QTest::qWait(240);

        auto* confirmDlg = window->findChild<QObject*>(QStringLiteral("settingsConfirmDialog"));
        QVERIFY2(confirmDlg != nullptr && confirmDlg->property("opened").toBool(),
                 "ConfirmDialog did not open when clicking resetDemoDataBtn");
        auto* acceptBtn = findQuickItemByName(window->contentItem(), QStringLiteral("confirmDialogAcceptBtn"));
        QVERIFY2(acceptBtn != nullptr && acceptBtn->isVisible(), "confirmDialogAcceptBtn not found in ConfirmDialog");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(acceptBtn));
        QTest::qWait(220);

        QCOMPARE(confirmDlg->property("opened").toBool(), false);
        QVERIFY(!controller.isLocked());
        QVERIFY(controller.isManager());
        QCOMPARE(controller.selectedDate(), QDate::currentDate().toString("yyyy-MM-dd"));
        QCOMPARE(controller.reservationsModel()->rowCount(), 4);
        QCOMPARE(controller.dishModel()->rowCount(), 14); // Скрытое ранее блюдо #6 восстановлено!
        QCOMPARE(controller.guestModel()->rowCount(), 5);
        QCOMPARE(controller.reviewModel()->rowCount(), 4);
        QVERIFY(controller.auditModel()->rowCount() > 0);
        QVERIFY2(controller.backupFiles().size() >= backupsBeforeReset + 1,
                 "Safety backup must be created before resetting file-backed DB");

        // UI-фильтры ВСЕХ экранов синхронно сброшены после resetDemoDataToToday()
        QCOMPARE(journalSearch->property("text").toString(), QString{});
        QCOMPARE(bookingObj->property("activeStatusFilter").toString(), QStringLiteral("all"));
        QCOMPARE(bookingObj->property("activeChannelFilter").toString(), QStringLiteral("all"));
        QCOMPARE(menuObj->property("selectedCategory").toString(), QStringLiteral("Все категории"));
        QCOMPARE(menuObj->property("selectedTag").toString(), QStringLiteral("Все теги"));
        QCOMPARE(menuObj->property("maxPriceFilter").toInt(), 0);
        QCOMPARE(menuSearch->property("text").toString(), QString{});
        QCOMPARE(guestsObj->property("activeFilterMode").toString(), QStringLiteral("all"));
        QCOMPARE(guestsSearch->property("text").toString(), QString{});
        QCOMPARE(filterTableCombo->property("currentIndex").toInt(), 0);
        QCOMPARE(filterDishCombo->property("currentIndex").toInt(), 0);
        QCOMPARE(controller.floorSearchQuery(), QString{});
        QCOMPARE(mapSearchBar->property("text").toString(), QString{});
        QCOMPARE(mapSearchInline->property("text").toString(), QString{});
        QCOMPARE(floorObj->property("bookingDrawerOpen").toBool(), false);
        QCOMPARE(drawerGuestName->property("text").toString(), QString{});
        QCOMPARE(drawerDishSearch->property("text").toString(), QString{});
        QCOMPARE(auditSearch->property("text").toString(), QString{});

        // Переходим на ReviewsPage и GuestsPage — проверяем, что reloadCombos/onVisibleChanged не возвращают старые фильтры!
        controller.setCurrentPage(5);
        QTest::qWait(50);
        QCOMPARE(filterTableCombo->property("currentIndex").toInt(), 0);
        QCOMPARE(filterDishCombo->property("currentIndex").toInt(), 0);
        QCOMPARE(controller.reviewModel()->rowCount(), 4);

        controller.setCurrentPage(4);
        QTest::qWait(50);
        QCOMPARE(guestsObj->property("activeFilterMode").toString(), QStringLiteral("all"));
        QCOMPARE(controller.guestModel()->rowCount(), 5);

        // Проверяем также, что restoreBackup() сбрасывает активные фильтры в QML и C++
        guestsObj->setProperty("activeFilterMode", QStringLiteral("vip"));
        guestsSearch->setProperty("text", QStringLiteral("Ковалёв"));
        QMetaObject::invokeMethod(guestsObj, "applyFilters");
        mapSearchBar->setProperty("text", QStringLiteral("W1"));
        QMetaObject::invokeMethod(mapSearchBar, "textEdited");
        QTest::qWait(30);
        QVERIFY(controller.restoreBackup(controller.backupFiles().first()));
        QTest::qWait(80);
        QCOMPARE(guestsObj->property("activeFilterMode").toString(), QStringLiteral("all"));
        QCOMPARE(guestsSearch->property("text").toString(), QString{});
        QCOMPARE(mapSearchBar->property("text").toString(), QString{});
        QCOMPARE(controller.guestModel()->rowCount(), 5);
        // Вернём свежую дату для дальнейшей проверки BookingPage
        QVERIFY(controller.resetDemoDataToToday());
        QTest::qWait(60);

        // Возврат на BookingPage: чип «Все» активен, клик по «Бронь» фильтрует свежую смену без залипшего QR-поиска
        controller.setCurrentPage(1);
        QTest::qWait(60);
        auto* chipConfirmed = findQuickItemByName(window->contentItem(), QStringLiteral("journalStatusChip_confirmed"));
        auto* chipAll = findQuickItemByName(window->contentItem(), QStringLiteral("journalStatusChip_all"));
        QVERIFY2(chipConfirmed && chipAll, "Journal status filter chips not found");
        QCOMPARE(chipAll->property("selected").toBool(), true);
        QCOMPARE(chipConfirmed->property("selected").toBool(), false);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(chipConfirmed));
        QTest::qWait(40);
        QCOMPARE(bookingObj->property("activeStatusFilter").toString(), QStringLiteral("confirmed"));
        QVERIFY2(controller.reservationsModel()->rowCount() >= 1 && controller.reservationsModel()->rowCount() < 4,
                 "Confirmed filter after reset must match seeded confirmed reservations without stale search text");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(chipAll));
        QTest::qWait(40);
        QCOMPARE(controller.reservationsModel()->rowCount(), 4);

        // Проверка 1000x620 на BookingPage (включая заполненную корзину и видимость кнопки «Подтвердить бронь»!) и SettingsPage
        controller.addDishByIdToCart(1, 1);
        controller.addDishByIdToCart(5, 1);
        window->resize(1000, 620);
        controller.setCurrentPage(1);
        QTest::qWait(60);
        auto* bookingSubmit = findQuickItemByName(window->contentItem(), QStringLiteral("bookingSubmitBtn"));
        QVERIFY2(bookingSubmit != nullptr && bookingSubmit->isVisible(), "bookingSubmitBtn not visible at 1000x620");
        const QPointF submitBottom = bookingSubmit->mapToScene(QPointF(bookingSubmit->width() * 0.5, bookingSubmit->height()));
        QVERIFY2(submitBottom.y() <= window->height() + 1.0,
                 qPrintable(QString("bookingSubmitBtn clipped below 1000x620 window! bottom=%1, winH=%2")
                                .arg(submitBottom.y()).arg(window->height())));
        controller.setCurrentPage(6);
        QTest::qWait(60);

        QVERIFY2(qmlWarnings.isEmpty(),
                 qPrintable(QStringLiteral("Обнаружены QML-предупреждения в новых функциях:\n") + qmlWarnings.join(QStringLiteral("\n"))));
    }

    void testPolishFeaturesPinUiExpandedFloorIsotropicDragBookingInfoAndHeaders() {
        QStringList qmlWarnings;
        gCapturedQmlWarnings = &qmlWarnings;
        gPrevHandler = qInstallMessageHandler(qmlWarningCaptureHandler);
        struct Guard {
            ~Guard() {
                qInstallMessageHandler(gPrevHandler);
                gCapturedQmlWarnings = nullptr;
            }
        } handlerGuard;

        Database db(QStringLiteral("test_qml_polish_conn"));
        QVERIFY(db.open(QStringLiteral(":memory:"), true, QDate(2026, 10, 29)).isOk());

        AppController controller(db);
        controller.setSelectedDate(QStringLiteral("2026-10-29"));
        controller.setSelectedMinutes(19 * 60);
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

        // 1. PIN-экран: нет авто-разблокировки, строгая привязка к выбранному профилю и баннер блокировки
        controller.lockTerminal();
        QTest::qWait(60);
        auto* pinScreen = findQuickItemByName(window->contentItem(), QStringLiteral("pinLockScreen"));
        auto* submitBtn = findQuickItemByName(window->contentItem(), QStringLiteral("pinSubmitBtn"));
        auto* btn0 = findQuickItemByName(window->contentItem(), QStringLiteral("pinDigitBtn_0"));
        auto* btn1 = findQuickItemByName(window->contentItem(), QStringLiteral("pinDigitBtn_1"));
        auto* staffCard1 = findQuickItemByName(window->contentItem(), QStringLiteral("pinStaffCard_1"));
        auto* staffCard2 = findQuickItemByName(window->contentItem(), QStringLiteral("pinStaffCard_2"));
        auto* lockoutBanner = findQuickItemByName(window->contentItem(), QStringLiteral("pinLockoutBanner"));
        QVERIFY2(pinScreen && submitBtn && btn0 && btn1 && staffCard1 && staffCard2 && lockoutBanner,
                 "PinLockScreen controls not found");

        QCOMPARE(pinScreen->property("selectedStaffId").toInt(), 1);
        QCOMPARE(submitBtn->isEnabled(), false);

        // Ввод 4 цифр НЕ должен автоматически разблокировать терминал!
        for (int i = 0; i < 4; ++i) {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(btn0));
            QTest::qWait(20);
        }
        QVERIFY2(controller.isLocked(), "Terminal must NOT auto-unlock before pressing Войти or Enter");
        QCOMPARE(submitBtn->isEnabled(), true);

        // Переключение профиля слева на Анну (#2) сбрасывает набранные цифры
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(staffCard2));
        QTest::qWait(30);
        QCOMPARE(pinScreen->property("selectedStaffId").toInt(), 2);
        QCOMPARE(pinScreen->property("enteredPin").toString(), QString{});

        // Попытка ввести PIN Максима ("0000") в профиль Анны (#2) -> отказ (5 раз -> блокировка!)
        for (int attempt = 0; attempt < 5; ++attempt) {
            for (int i = 0; i < 4; ++i) {
                QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(btn0));
                QTest::qWait(15);
            }
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(submitBtn));
            QTest::qWait(30);
        }
        QVERIFY(controller.isLocked());
        QCOMPARE(controller.pinLockoutSecondsRemaining(), 30);
        QVERIFY2(lockoutBanner->isVisible(), "Lockout countdown banner must be visible after 5 wrong attempts");
        QCOMPARE(submitBtn->isEnabled(), false);
        QCOMPARE(btn1->isEnabled(), false);

        // Снимаем блокировку, вводим верный PIN Анны ("1111") + Enter -> успешный вход Хостес
        controller.advancePinLockoutForTest(30);
        QTest::qWait(30);
        QVERIFY(!lockoutBanner->isVisible());
        for (int i = 0; i < 4; ++i) {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(btn1));
            QTest::qWait(15);
        }
        QTest::keyClick(window, Qt::Key_Return);
        QTest::qWait(50);
        QVERIFY(!controller.isLocked());
        QCOMPARE(controller.currentStaffId(), 2);
        QVERIFY(!controller.isManager());

        // Заходим обратно под Управляющим (#1)
        controller.lockTerminal();
        QTest::qWait(40);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(staffCard1));
        QTest::qWait(25);
        for (int i = 0; i < 4; ++i) {
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(btn0));
            QTest::qWait(15);
        }
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(submitBtn));
        QTest::qWait(50);
        QVERIFY(!controller.isLocked());
        QVERIFY(controller.isManager());

        // 2. Изотропные пропорции круглых столов (w === h) и точность Drag & Drop при новом масштабе
        auto* tblW1 = findQuickItemByName(window->contentItem(), QStringLiteral("floorTable_1"));
        auto* tblW2 = findQuickItemByName(window->contentItem(), QStringLiteral("floorTable_2"));
        auto* tblM2 = findQuickItemByName(window->contentItem(), QStringLiteral("floorTable_6"));
        QVERIFY2(tblW1 && tblW2 && tblM2, "Round tables not found on FloorPlan");
        QCOMPARE(tblW1->width(), tblW1->height());
        QCOMPARE(tblW2->width(), tblW2->height());
        QCOMPARE(tblM2->width(), tblM2->height());

        controller.setFloorEditMode(true);
        QTest::qWait(60);
        const double origX = controller.getTableDetails(1).value(QStringLiteral("planX")).toDouble();
        const double origY = controller.getTableDetails(1).value(QStringLiteral("planY")).toDouble();
        auto* dragW1 = findQuickItemByName(window->contentItem(), QStringLiteral("floorDragArea_1"));
        QVERIFY(dragW1 != nullptr);
        const QPoint dFrom = itemCenterInWindow(dragW1);
        mouseDragBetween(window, dFrom, QPoint(dFrom.x() + 65, dFrom.y() + 35), 8);
        QTest::qWait(60);
        const QVariantMap movedW1 = controller.getTableDetails(1);
        QVERIFY2(movedW1.value(QStringLiteral("planX")).toDouble() > origX + 0.03,
                 "Isotropic Drag&Drop did not move table right accurately");
        QVERIFY2(movedW1.value(QStringLiteral("planY")).toDouble() > origY + 0.02,
                 "Isotropic Drag&Drop did not move table down accurately");
        controller.setFloorEditMode(false);
        QTest::qWait(40);

        // 3. Развёрнутый режим 2D-карты (скрывает 4 KPI и постоянную TableCard, открывает Drawer по клику на стол и закрывает по Esc)
        auto* kpiGrid = findQuickItemByName(window->contentItem(), QStringLiteral("kpiHeaderGrid"));
        auto* ctxHeader = findQuickItemByName(window->contentItem(), QStringLiteral("contextHeaderBar"));
        auto* timeBar = findQuickItemByName(window->contentItem(), QStringLiteral("timeMachineBar"));
        auto* expandBtn = findQuickItemByName(window->contentItem(), QStringLiteral("floorExpandBtn"));
        auto* drawerOverlay = findQuickItemByName(window->contentItem(), QStringLiteral("tableCardDrawerOverlay"));
        QVERIFY2(kpiGrid && ctxHeader && timeBar && expandBtn && drawerOverlay, "Header or floor expand items missing");

        QCOMPARE(kpiGrid->isVisible(), true);
        QCOMPARE(ctxHeader->isVisible(), false);
        QCOMPARE(timeBar->isVisible(), true);
        QCOMPARE(expandBtn->property("text").toString(), QStringLiteral("Развернуть"));

        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(expandBtn));
        QTest::qWait(60);
        QCOMPARE(controller.floorExpandedMode(), true);
        QCOMPARE(kpiGrid->isVisible(), false);
        QCOMPARE(timeBar->isVisible(), true);
        QCOMPARE(expandBtn->property("text").toString(), QStringLiteral("Свернуть"));
        QCOMPARE(tblW1->width(), tblW1->height()); // Круг остаётся кругом в развёрнутом режиме!

        // Клик по столу #9 [V1] открывает шторку TableCard справа
        auto* dragV1 = findQuickItemByName(window->contentItem(), QStringLiteral("floorDragArea_9"));
        QVERIFY(dragV1 != nullptr);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(dragV1));
        QTest::qWait(50);
        QCOMPARE(controller.selectedTableId(), 9);
        QCOMPARE(drawerOverlay->isVisible(), true);

        // Esc закрывает шторку
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::qWait(50);
        QCOMPARE(drawerOverlay->isVisible(), false);

        // Повторный клик и закрытие кнопкой ×
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(dragV1));
        QTest::qWait(50);
        QCOMPARE(drawerOverlay->isVisible(), true);
        auto* drawerCloseBtn = findQuickItemByName(drawerOverlay, QStringLiteral("cardCloseBtn"));
        QVERIFY2(drawerCloseBtn != nullptr && drawerCloseBtn->isVisible(), "Drawer close button not visible");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(drawerCloseBtn));
        QTest::qWait(50);
        QCOMPARE(drawerOverlay->isVisible(), false);

        // Выход из развёрнутого режима возвращает KPI
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(expandBtn));
        QTest::qWait(50);
        QCOMPARE(controller.floorExpandedMode(), false);
        QCOMPARE(kpiGrid->isVisible(), true);

        // 4. Оптимизация шапки + поповер «?» на экране «Запись и Хостес»
        controller.setCurrentPage(1);
        QTest::qWait(60);
        QCOMPARE(kpiGrid->isVisible(), false);
        QCOMPARE(ctxHeader->isVisible(), true);
        QCOMPARE(timeBar->isVisible(), true);

        auto* infoBtn1002 = findQuickItemByName(window->contentItem(), QStringLiteral("journalInfoBtn_1002"));
        QVERIFY2(infoBtn1002 != nullptr && infoBtn1002->isVisible(), "journalInfoBtn_1002 not found");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(infoBtn1002));
        QTest::qWait(60);
        auto* resInfoPopup = window->findChild<QObject*>(QStringLiteral("reservationInfoPopup"));
        QVERIFY2(resInfoPopup != nullptr, "reservationInfoPopup not found");
        QCOMPARE(resInfoPopup->property("opened").toBool(), true);
        const QVariantMap popDetails = resInfoPopup->property("details").toMap();
        QCOMPARE(popDetails.value(QStringLiteral("bookingCode")).toString(), QStringLiteral("BK-1002"));
        QCOMPARE(popDetails.value(QStringLiteral("guestIsVip")).toBool(), true);
        QVERIFY(!popDetails.value(QStringLiteral("items")).toList().isEmpty());

        QMetaObject::invokeMethod(resInfoPopup, "close");
        QTest::qWait(40);
        QCOMPARE(resInfoPopup->property("opened").toBool(), false);

        // Клик по самой карточке #1001 также открывает поповер «?»
        auto* cardClick1001 = findQuickItemByName(window->contentItem(), QStringLiteral("journalCardClick_1001"));
        QVERIFY2(cardClick1001 != nullptr && cardClick1001->isVisible(), "journalCardClick_1001 not found");
        const QPoint cardLeftPt = cardClick1001->mapToScene(QPointF(24, cardClick1001->height() * 0.5)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, cardLeftPt);
        QTest::qWait(60);
        QCOMPARE(resInfoPopup->property("opened").toBool(), true);
        QCOMPARE(resInfoPopup->property("details").toMap().value(QStringLiteral("bookingCode")).toString(), QStringLiteral("BK-1001"));
        QMetaObject::invokeMethod(resInfoPopup, "close");
        QTest::qWait(40);

        // 5. «Рекомендации»: без 4 KPI; на «Подборе столика» полоса времени видна, на «Сомелье» — скрыта!
        controller.setCurrentPage(2);
        QTest::qWait(60);
        QCOMPARE(kpiGrid->isVisible(), false);
        QCOMPARE(ctxHeader->isVisible(), true);
        QCOMPARE(timeBar->isVisible(), true);

        auto* tabSommelier = findQuickItemByName(window->contentItem(), QStringLiteral("recTabSommelier"));
        auto* tabTables = findQuickItemByName(window->contentItem(), QStringLiteral("recTabTables"));
        QVERIFY(tabSommelier && tabTables);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(tabSommelier));
        QTest::qWait(50);
        QCOMPARE(kpiGrid->isVisible(), false);
        QCOMPARE(ctxHeader->isVisible(), true);
        QCOMPARE(timeBar->isVisible(), false);

        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(tabTables));
        QTest::qWait(50);
        QCOMPARE(timeBar->isVisible(), true);

        // 6. Проверка 0 предупреждений на 1000x620, 1280x800 и 1460x900
        const QList<QSize> sizes = {QSize(1000, 620), QSize(1280, 800), QSize(1460, 900)};
        for (const QSize& sz : sizes) {
            window->resize(sz);
            QTest::qWait(40);
            for (int page = 0; page < 7; ++page) {
                controller.setCurrentPage(page);
                QCoreApplication::processEvents();
            }
            controller.setCurrentPage(0);
            controller.setFloorExpandedMode(true);
            QCoreApplication::processEvents();
            QCOMPARE(tblW1->width(), tblW1->height());
            controller.setFloorExpandedMode(false);
            QCoreApplication::processEvents();
        }

        QVERIFY2(qmlWarnings.isEmpty(),
                 qPrintable(QStringLiteral("Обнаружены QML-предупреждения в полировке:\n") + qmlWarnings.join(QStringLiteral("\n"))));
    }

    void testReviewRegressionsTooltipsStartupPinFocusExpandedGanttAndBadges() {
        QStringList qmlWarnings;
        gCapturedQmlWarnings = &qmlWarnings;
        gPrevHandler = qInstallMessageHandler(qmlWarningCaptureHandler);
        struct Guard {
            ~Guard() {
                qInstallMessageHandler(gPrevHandler);
                gCapturedQmlWarnings = nullptr;
            }
        } handlerGuard;

        Database db(QStringLiteral("test_qml_review_regressions_conn"));
        QVERIFY(db.open(QStringLiteral(":memory:"), true, QDate(2026, 10, 29)).isOk());

        AppController controller(db);
        controller.setSelectedDate(QStringLiteral("2026-10-29"));
        controller.setSelectedMinutes(19 * 60);
        // Блокируем ДО загрузки QML (имитируем реальный старт main.cpp!)
        controller.lockTerminal();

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

        // 1. Ввод PIN с физической клавиатуры сразу при запуске приложения (без предварительного клика!)
        QVERIFY(controller.isLocked());
        for (int i = 0; i < 4; ++i) {
            QTest::keyClick(window, Qt::Key_0);
            QTest::qWait(15);
        }
        QVERIFY2(controller.isLocked(), "Must not auto-unlock before Return/Enter");
        QTest::keyClick(window, Qt::Key_Return);
        QTest::qWait(60);
        QVERIFY2(!controller.isLocked(), "Startup keyboard PIN entry + Enter should unlock immediately");
        QCOMPARE(controller.currentStaffId(), 1);

        // 2. OToolTip на масштабированной 2D-сцене FloorPlan (через реальное наведение мыши):
        //    позиционируется по экранным координатам, в пределах окна и НЕ перекрывает саму столешницу W1
        auto* tblW1 = findQuickItemByName(window->contentItem(), QStringLiteral("floorTable_1"));
        QVERIFY2(tblW1 != nullptr, "W1 table not found");
        QObject* tipW1Obj = tblW1->findChild<QObject*>(QStringLiteral("floorTableTip_1"));
        if (!tipW1Obj) {
            for (QQuickItem* ch : tblW1->childItems()) {
                if ((tipW1Obj = ch->findChild<QObject*>(QStringLiteral("floorTableTip_1")))) break;
            }
        }
        QVERIFY2(tipW1Obj != nullptr, "W1 OToolTip not found");
        QTest::mouseMove(window, itemCenterInWindow(tblW1), 10);
        QTest::qWait(480);
        QCOMPARE(tipW1Obj->property("visible").toBool(), true);
        QVERIFY2(tipW1Obj->property("width").toDouble() > 40.0,
                 qPrintable(QString("W1 OToolTip width too small: %1").arg(tipW1Obj->property("width").toDouble())));
        QVERIFY2(tipW1Obj->property("height").toDouble() > 20.0,
                 qPrintable(QString("W1 OToolTip height too small: %1").arg(tipW1Obj->property("height").toDouble())));
        auto* w1TipBg = qobject_cast<QQuickItem*>(tipW1Obj->property("background").value<QObject*>());
        QVERIFY2(w1TipBg != nullptr && w1TipBg->isVisible(), "W1 OToolTip background must exist and be visible");
        QVERIFY2(w1TipBg->width() > 40.0 && w1TipBg->height() > 20.0,
                 qPrintable(QString("W1 OToolTip background collapsed: %1x%2").arg(w1TipBg->width()).arg(w1TipBg->height())));
        QCOMPARE(w1TipBg->property("color").value<QColor>().alpha(), 255);
        {
            const QPointF tipTopLeft = w1TipBg->mapToScene(QPointF(0, 0));
            const QPointF w1TopLeft = tblW1->mapToScene(QPointF(0, 0));
            const QPointF w1BottomRight = tblW1->mapToScene(QPointF(tblW1->width(), tblW1->height()));
            QVERIFY2(tipTopLeft.x() >= 0 && tipTopLeft.x() + w1TipBg->width() <= window->width(),
                     qPrintable(QString("W1 tooltip clipped horizontally: x=%1 w=%2 winW=%3")
                                    .arg(tipTopLeft.x()).arg(w1TipBg->width()).arg(window->width())));
            QVERIFY2(tipTopLeft.y() >= 0 && tipTopLeft.y() + w1TipBg->height() <= window->height(),
                     qPrintable(QString("W1 tooltip clipped vertically: y=%1 h=%2 winH=%3")
                                    .arg(tipTopLeft.y()).arg(w1TipBg->height()).arg(window->height())));
            // Должен располагаться либо чисто над, либо чисто под столешницей (не наезжать на центр стола)
            const bool cleanlyAbove = (tipTopLeft.y() + w1TipBg->height() <= w1TopLeft.y() + 26);
            const bool cleanlyBelow = (tipTopLeft.y() >= w1BottomRight.y() - 26);
            QVERIFY2(cleanlyAbove || cleanlyBelow,
                     qPrintable(QString("Scaled OToolTip overlapped W1: tipY=[%1..%2], w1Y=[%3..%4]")
                                    .arg(tipTopLeft.y()).arg(tipTopLeft.y() + w1TipBg->height())
                                    .arg(w1TopLeft.y()).arg(w1BottomRight.y())));
        }
        QTest::mouseMove(window, QPoint(5, 5), 10);
        QTest::qWait(60);

        // 3. Зум-пульт в TableTimeline + Drag&Drop при увеличенном масштабе (zoomFactor > 1.0)
        auto* zoomInBtn = findQuickItemByName(window->contentItem(), QStringLiteral("floorZoomInBtn"));
        auto* zoomOutBtn = findQuickItemByName(window->contentItem(), QStringLiteral("floorZoomOutBtn"));
        QVERIFY2(zoomInBtn && zoomOutBtn, "Zoom buttons in TableTimeline not found");
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(zoomInBtn));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(zoomInBtn));
        QTest::qWait(40);
        controller.setFloorEditMode(true);
        QTest::qWait(40);
        const double origX2 = controller.getTableDetails(2).value(QStringLiteral("planX")).toDouble();
        auto* dragW2 = findQuickItemByName(window->contentItem(), QStringLiteral("floorDragArea_2"));
        QVERIFY(dragW2 != nullptr);
        const QPoint w2From = itemCenterInWindow(dragW2);
        mouseDragBetween(window, w2From, QPoint(w2From.x() + 55, w2From.y()), 6);
        QTest::qWait(50);
        QVERIFY2(controller.getTableDetails(2).value(QStringLiteral("planX")).toDouble() > origX2 + 0.02,
                 "Zoomed isotropic Drag&Drop did not move W2 right");
        controller.setFloorEditMode(false);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(zoomOutBtn));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(zoomOutBtn));
        QTest::qWait(30);

        // 4. Развёрнутый режим не теряет кнопку «Свернуть» при переходе в Шахматку,
        //    а переключение на другую страницу закрывает открытую шторку стола
        controller.setFloorExpandedMode(true);
        QTest::qWait(40);
        controller.setFloorViewMode(1); // Шахматка
        QTest::qWait(40);
        auto* expandBtn = findQuickItemByName(window->contentItem(), QStringLiteral("floorExpandBtn"));
        QVERIFY2(expandBtn && expandBtn->isVisible(), "floorExpandBtn must stay visible in Gantt when expanded");
        controller.setFloorViewMode(0);
        QTest::qWait(40);

        auto* dragV1 = findQuickItemByName(window->contentItem(), QStringLiteral("floorDragArea_9"));
        auto* drawerOverlay = findQuickItemByName(window->contentItem(), QStringLiteral("tableCardDrawerOverlay"));
        QVERIFY(dragV1 && drawerOverlay);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, itemCenterInWindow(dragV1));
        QTest::qWait(50);
        QCOMPARE(drawerOverlay->isVisible(), true);
        // Переходим на BookingPage -> шторка FloorPage должна автоматически закрыться
        controller.setCurrentPage(1);
        QTest::qWait(50);
        QCOMPARE(drawerOverlay->isVisible(), false);

        // 5. OToolTip у верхнего края окна (кнопка Ctrl+K в contextHeaderBar) переворачивается ВНИЗ под кнопку!
        auto* ctxSearchBtn = findQuickItemByName(window->contentItem(), QStringLiteral("ctxHeaderSearchBtn"));
        QVERIFY2(ctxSearchBtn && ctxSearchBtn->isVisible(), "ctxHeaderSearchBtn not found");
        QObject* btnTipObj = nullptr;
        for (QObject* ch : ctxSearchBtn->children()) {
            if (ch->inherits("QQuickPopup")) {
                btnTipObj = ch;
                break;
            }
        }
        QVERIFY2(btnTipObj != nullptr, "OToolTip child on ctxHeaderSearchBtn not found");
        QTest::mouseMove(window, itemCenterInWindow(ctxSearchBtn), 10);
        QTest::qWait(560);
        QCOMPARE(btnTipObj->property("visible").toBool(), true);
        QVERIFY2(btnTipObj->property("width").toDouble() > 40.0,
                 qPrintable(QString("Button OToolTip width too small: %1").arg(btnTipObj->property("width").toDouble())));
        QVERIFY2(btnTipObj->property("height").toDouble() > 20.0,
                 qPrintable(QString("Button OToolTip height too small: %1").arg(btnTipObj->property("height").toDouble())));
        auto* btnTipBg = qobject_cast<QQuickItem*>(btnTipObj->property("background").value<QObject*>());
        QVERIFY2(btnTipBg != nullptr && btnTipBg->isVisible(), "Button OToolTip background must exist and be visible");
        QVERIFY2(btnTipBg->width() > 40.0 && btnTipBg->height() > 20.0,
                 qPrintable(QString("Button OToolTip background collapsed: %1x%2").arg(btnTipBg->width()).arg(btnTipBg->height())));
        QCOMPARE(btnTipBg->property("color").value<QColor>().alpha(), 255);
        {
            const QPointF btnBottom = ctxSearchBtn->mapToScene(QPointF(0, ctxSearchBtn->height()));
            const QPointF tipTop = btnTipBg->mapToScene(QPointF(0, 0));
            QVERIFY2(tipTop.y() >= btnBottom.y() - 2,
                     qPrintable(QString("Top-edge OToolTip did not flip below button: tipY=%1 btnBottom=%2")
                                    .arg(tipTop.y()).arg(btnBottom.y())));
            QVERIFY2(tipTop.x() >= 0 && tipTop.x() + btnTipBg->width() <= window->width(),
                     qPrintable(QString("Top-edge OToolTip clipped horizontally: x=%1 w=%2 winW=%3")
                                    .arg(tipTop.x()).arg(btnTipBg->width()).arg(window->width())));
            QVERIFY2(tipTop.y() + btnTipBg->height() <= window->height(),
                     qPrintable(QString("Top-edge OToolTip clipped vertically: y=%1 h=%2 winH=%3")
                                    .arg(tipTop.y()).arg(btnTipBg->height()).arg(window->height())));
        }
        QTest::mouseMove(window, QPoint(5, 5), 10);
        QTest::qWait(50);

        // 6. Поповер «?» брони на 1000×620 с одновременно активными VIP + Аллергия + Опаздывает не обрезает кнопку ×
        window->resize(1000, 620);
        QTest::qWait(50);
        QVERIFY(controller.updateReservationComment(1002, QStringLiteral("Аллергия на орехи, срочно!")));
        QTest::qWait(30);
        auto* bookingObj = window->findChild<QObject*>(QStringLiteral("bookingPageView"));
        QVERIFY(bookingObj != nullptr);
        QMetaObject::invokeMethod(bookingObj, "openReservationInfo", Q_ARG(QVariant, 1002));
        QTest::qWait(60);
        auto* resInfoPopup = window->findChild<QObject*>(QStringLiteral("reservationInfoPopup"));
        QVERIFY(resInfoPopup && resInfoPopup->property("opened").toBool());
        if (auto* popItem = qobject_cast<QQuickItem*>(resInfoPopup->property("popupItem").value<QObject*>())) {
            auto* closeBtn = findQuickItemByName(popItem, QStringLiteral("resInfoCloseBtn"));
            QVERIFY2(closeBtn && closeBtn->isVisible(), "resInfoCloseBtn not found");
            const QPointF popBR = popItem->mapToScene(QPointF(popItem->width(), popItem->height()));
            const QPointF closeBR = closeBtn->mapToScene(QPointF(closeBtn->width(), closeBtn->height()));
            QVERIFY2(closeBR.x() <= popBR.x() + 1,
                     qPrintable(QString("resInfoCloseBtn overflowed popup right edge: closeRight=%1 popRight=%2")
                                    .arg(closeBR.x()).arg(popBR.x())));
        }
        QMetaObject::invokeMethod(resInfoPopup, "close");
        QTest::qWait(30);

        controller.setFloorExpandedMode(false);
        QVERIFY2(qmlWarnings.isEmpty(),
                 qPrintable(QStringLiteral("Обнаружены QML-предупреждения в регрессионном тесте:\n") + qmlWarnings.join(QStringLiteral("\n"))));
    }
};

QTEST_MAIN(TestQml)
#include "tst_qml.moc"
