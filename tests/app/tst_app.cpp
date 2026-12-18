#include "app/AppController.hpp"
#include "data/Database.hpp"
#include <QAbstractItemModelTester>
#include <QFile>
#include <QImage>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>
#include <limits>

using namespace Olkha;

class TestApp : public QObject {
    Q_OBJECT

private slots:
    void testAll14ModelsUndoSeatedRbacAndExports() {
        Database db(QStringLiteral("test_app_conn"));
        const QDate refDate(2026, 10, 29);
        QVERIFY(db.open(QStringLiteral(":memory:"), true, refDate).isOk());

        AppController ctrl(db);
        ctrl.setSelectedDate(refDate.toString("yyyy-MM-dd"));

        // Проверяем все 14 QAbstractListModel стандартным тестером Qt
        QAbstractItemModelTester t1(ctrl.floorModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester t2(ctrl.timelineModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester t3(ctrl.reservationsModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester t4(ctrl.waitlistModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester t5(ctrl.preorderCartModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester t6(ctrl.dishModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester t7(ctrl.reviewModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester t8(ctrl.tableRecModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester t9(ctrl.menuSetModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester t10(ctrl.hourlyLoadModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester t11(ctrl.zoneRevenueModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester t12(ctrl.guestModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester t13(ctrl.staffModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester t14(ctrl.auditModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);

        QCOMPARE(ctrl.floorModel()->rowCount(), 12);
        QCOMPARE(ctrl.timelineModel()->rowCount(), 26);
        QCOMPARE(ctrl.reservationsModel()->rowCount(), 4);
        QCOMPARE(ctrl.dishModel()->rowCount(), 14);
        QVERIFY(ctrl.guestModel()->rowCount() >= 4);
        QVERIFY(ctrl.staffModel()->rowCount() >= 2);

        // 1. Точный Undo: отменяем бронь #1002 (она в статусе Seated!) и возвращаем её обратно в Seated
        QCOMPARE(ctrl.getReservationDetails(1002).value(QStringLiteral("status")).toString(),
                 QStringLiteral("seated"));
        QVERIFY(ctrl.cancelReservation(1002));
        QVERIFY(ctrl.toastVisible());
        QCOMPARE(ctrl.toastActionLabel(), QStringLiteral("Вернуть"));
        ctrl.triggerToastAction();
        QCOMPARE(ctrl.getReservationDetails(1002).value(QStringLiteral("status")).toString(),
                 QStringLiteral("seated"));

        // 2. Посадка из Листа ожидания (на дату 2026-10-29), склонение KPI и фильтрация по другой дате
        QCOMPARE(ctrl.waitlistModel()->rowCount(), 1);
        QCOMPARE(ctrl.kpiWaitlistValue(), QStringLiteral("1 группа"));
        ctrl.setSelectedDate(QStringLiteral("2026-10-30"));
        QCOMPARE(ctrl.waitlistModel()->rowCount(), 0);
        QCOMPARE(ctrl.kpiWaitlistValue(), QStringLiteral("0 групп"));
        ctrl.setSelectedDate(refDate.toString("yyyy-MM-dd"));
        QCOMPARE(ctrl.waitlistModel()->rowCount(), 1);
        QVERIFY(ctrl.seatFromWaitlist(1, 0));
        QCOMPARE(ctrl.waitlistModel()->rowCount(), 0);
        QCOMPARE(ctrl.reservationsModel()->rowCount(), 5);

        // 3. Проверка сохранения категории блюда (фикс бага DishEditorDialog)
        QVERIFY(ctrl.saveDish(0,
                              QStringLiteral("Медовик лесной"),
                              QStringLiteral("Десерты"),
                              16.50,
                              150,
                              390,
                              10,
                              {QStringLiteral("#хит шефа")},
                              QStringLiteral("Авторский десерт")));
        QCOMPARE(ctrl.dishModel()->rowCount(), 15);
        ctrl.setMenuFilters(QStringLiteral("Десерты"), QStringLiteral("Все теги"), QStringLiteral("Медовик"), 0.0);
        QCOMPARE(ctrl.dishModel()->rowCount(), 1);
        ctrl.setMenuFilters(QStringLiteral("Все категории"), QStringLiteral("Все теги"), QString{}, 0.0);

        // 4. Проверка перемещения стола в Конструкторе зала и живого поиска по 2D-карте
        QVERIFY(ctrl.moveTable(1, 0.22, 0.33));
        QCOMPARE(ctrl.floorModel()->tableIdAtRow(0), 1);
        QCOMPARE(ctrl.floorModel()->tableCodeAtRow(0), QStringLiteral("W1"));
        ctrl.setFloorSearchQuery(QStringLiteral("Ковалёв"));
        QVERIFY(ctrl.floorModel()->data(ctrl.floorModel()->index(0), FloorPlanModel::IsSearchMatchRole).toBool());
        QVERIFY(!ctrl.floorModel()->data(ctrl.floorModel()->index(1), FloorPlanModel::IsSearchMatchRole).toBool());
        ctrl.setFloorSearchQuery(QString{});
        QVERIFY(!ctrl.zoneRevenueModel()->segments().isEmpty());
        QVERIFY(ctrl.hourlyLoadModel()->peakOccupied() > 0);

        // 5. RBAC: блокировка терминала и вход под Хостес (PIN 1111) запрещают менеджерские операции
        ctrl.lockTerminal();
        QVERIFY(ctrl.isLocked());
        QVERIFY(!ctrl.loginWithPin(QStringLiteral("9876")));
        QVERIFY(ctrl.isLocked());
        QVERIFY(ctrl.loginWithPin(QStringLiteral("1111")));
        QVERIFY(!ctrl.isLocked());
        QVERIFY(!ctrl.isManager());

        // Хостес не может удалять блюда, менять схему зала или открывать страницу настроек (6)
        QVERIFY(!ctrl.deleteDish(2));
        QVERIFY(!ctrl.moveTable(1, 0.40, 0.40));
        ctrl.setCurrentPage(6);
        QVERIFY(ctrl.currentPage() != 6);

        // Вход обратно под Управляющим (PIN 0000), смена на 6-значный PIN и тихий вход
        ctrl.lockTerminal();
        QVERIFY(ctrl.loginWithPin(QStringLiteral("0000")));
        QVERIFY(ctrl.isManager());
        QVERIFY(ctrl.changeStaffPin(1, QStringLiteral("135790")));
        ctrl.lockTerminal();
        QVERIFY(!ctrl.trySilentPinLogin(QStringLiteral("1357")));
        QVERIFY(ctrl.isLocked());
        QVERIFY(ctrl.trySilentPinLogin(QStringLiteral("135790")));
        QVERIFY(!ctrl.isLocked());
        QVERIFY(ctrl.isManager());
        ctrl.setCurrentPage(6);
        QCOMPARE(ctrl.currentPage(), 6);

        // 5б. Аналитика за период (1 день / 7 дней / 30 дней)
        ctrl.setAnalyticsPeriod(QStringLiteral("week"));
        QCOMPARE(ctrl.analyticsPeriod(), QStringLiteral("week"));
        QVERIFY(ctrl.analyticsPeriodLabel().contains(QStringLiteral("7 дней")));
        QVERIFY(ctrl.analyticsActiveCount() >= 4);
        ctrl.setAnalyticsPeriod(QStringLiteral("month"));
        QCOMPARE(ctrl.analyticsPeriod(), QStringLiteral("month"));
        QVERIFY(ctrl.analyticsPeriodLabel().contains(QStringLiteral("30 дней")));
        ctrl.setAnalyticsPeriod(QStringLiteral("day"));
        QCOMPARE(ctrl.analyticsPeriod(), QStringLiteral("day"));

        // 6. Безопасный экспорт: .csv / .html разрешены, опасные расширения (.exe / .bat) отклоняются
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString csvContent = ctrl.formatDailyReportInFormat(QStringLiteral("csv"));
        const QString htmlContent = ctrl.formatReceiptInFormat(1001, QStringLiteral("html"));
        QVERIFY(csvContent.contains(QStringLiteral(";")));
        QVERIFY(htmlContent.contains(QStringLiteral("<!DOCTYPE html>")));

        const QString csvPath = tempDir.filePath(QStringLiteral("report.csv"));
        const QString badPath = tempDir.filePath(QStringLiteral("payload.exe"));
        QVERIFY(ctrl.saveTextFile(csvPath, csvContent));
        QVERIFY(QFile::exists(csvPath));
        QVERIFY(!ctrl.saveTextFile(badPath, QStringLiteral("test")));
        QVERIFY(!QFile::exists(badPath));
    }

    void testLockScreenBlocksAllMutationsAndSearch() {
        Database db(QStringLiteral("test_app_lock_conn"));
        const QDate refDate(2026, 10, 29);
        QVERIFY(db.open(QStringLiteral(":memory:"), true, refDate).isOk());

        AppController ctrl(db);
        ctrl.setSelectedDate(refDate.toString("yyyy-MM-dd"));
        ctrl.addDishByIdToCart(1, 1);
        QCOMPARE(ctrl.preorderCartModel()->rowCount(), 1);

        const int origPage = ctrl.currentPage();
        const QString origDate = ctrl.selectedDate();
        const int origMins = ctrl.selectedMinutes();
        const int origDur = ctrl.durationMinutes();
        const int origTable = ctrl.selectedTableId();

        // Блокируем терминал — НИ ОДНА мутация и поиск не должны сработать
        ctrl.lockTerminal();
        QVERIFY(ctrl.isLocked());
        QVERIFY(ctrl.globalSearch(QStringLiteral("V1")).isEmpty());

        ctrl.setCurrentPage(3);
        QCOMPARE(ctrl.currentPage(), origPage);
        ctrl.setSelectedDate(QStringLiteral("2026-10-30"));
        QCOMPARE(ctrl.selectedDate(), origDate);
        ctrl.setSelectedMinutes(15 * 60);
        QCOMPARE(ctrl.selectedMinutes(), origMins);
        ctrl.setDurationMinutes(180);
        QCOMPARE(ctrl.durationMinutes(), origDur);
        ctrl.setSelectedTableId(5);
        QCOMPARE(ctrl.selectedTableId(), origTable);
        ctrl.setFloorViewMode(1);
        QCOMPARE(ctrl.floorViewMode(), 0);
        ctrl.setFloorHeatmapMode(true);
        QVERIFY(!ctrl.floorHeatmapMode());
        ctrl.setFloorLiveFeedOpen(true);
        QVERIFY(!ctrl.floorLiveFeedOpen());
        ctrl.setFloorExpandedMode(true);
        QVERIFY(!ctrl.floorExpandedMode());
        ctrl.setFloorEditMode(true);
        QVERIFY(!ctrl.floorEditMode());
        ctrl.stepDays(1);
        QCOMPARE(ctrl.selectedDate(), origDate);
        ctrl.stepTimeSlots(1);
        QCOMPARE(ctrl.selectedMinutes(), origMins);

        QVERIFY(!ctrl.submitReservation(QStringLiteral("online"), QStringLiteral("X"), QStringLiteral("+375291112233"), 2, 2, QStringLiteral("Свидание"), QString{}));
        QVERIFY(!ctrl.quickSubmitOnSelectedTable(QStringLiteral("walk_in"), QStringLiteral("X"), QString{}, 2, QString{}, QString{}));
        QVERIFY(!ctrl.checkInReservation(1001));
        QVERIFY(!ctrl.checkOutReservation(1002));
        QVERIFY(!ctrl.cancelReservation(1001));
        QVERIFY(!ctrl.markReservationNoShow(1001));
        QVERIFY(!ctrl.rescheduleReservation(1001, 2, origDate, 14 * 60, 90));
        QVERIFY(!ctrl.updateReservationComment(1001, QStringLiteral("hack")));
        QVERIFY(!ctrl.updateReservationPreorder(1001, QVariantList{}));
        QVERIFY(!ctrl.addWaitlist(QStringLiteral("W"), QStringLiteral("+375291112233"), 2, QString{}));
        QVERIFY(!ctrl.seatFromWaitlist(1, 0));
        QVERIFY(!ctrl.removeFromWaitlist(1));
        QVERIFY(!ctrl.saveTable(0, QStringLiteral("Z1"), QStringLiteral("Основной зал"), 2, QStringLiteral("rect"), 0, false, false, false, false, QString{}));
        QVERIFY(!ctrl.deleteTable(2));
        QVERIFY(!ctrl.moveTable(1, 0.3, 0.3));
        QVERIFY(!ctrl.saveDish(0, QStringLiteral("Блюдо"), QStringLiteral("Горячее"), 10.0, 100, 100, 10, {}, QString{}));
        QVERIFY(!ctrl.deleteDish(2));
        QVERIFY(!ctrl.saveGuestProfile(0, QStringLiteral("G"), QStringLiteral("+375291234567"), false, false, 0, QString{}));
        QVERIFY(!ctrl.addReview(QStringLiteral("R"), 5, 0, 0, QStringLiteral("Good")));
        QVERIFY(!ctrl.replyToReview(1, QStringLiteral("Thanks")));
        QVERIFY(!ctrl.deleteReview(1));
        QVERIFY(!ctrl.saveRestaurantSettings(QStringLiteral("Hack"), QStringLiteral("X"), QStringLiteral("USD"), 600, 1380, 0, 50));
        QVERIFY(!ctrl.addStaffMember(QStringLiteral("Evil"), QStringLiteral("manager"), QStringLiteral("5555")));
        QVERIFY(!ctrl.changeStaffPin(1, QStringLiteral("5555")));
        QVERIFY(!ctrl.toggleStaffActive(2, false));
        QVERIFY(!ctrl.createManualBackup());
        QVERIFY(!ctrl.restoreBackup(QStringLiteral("any.sqlite3")));
        QVERIFY(!ctrl.resetDemoDataToToday());

        // Корзина предзаказа, сайдбар и чтение ПДн/отчётов также защищены при заблокированном терминале
        ctrl.addDishByIdToCart(2, 1);
        ctrl.preorderCartModel()->clear();
        ctrl.preorderCartModel()->setIsOnline(false);
        QVERIFY(ctrl.preorderCartModel()->isOnline());
        QCOMPARE(ctrl.preorderCartModel()->rowCount(), 1);

        const bool origCollapsed = ctrl.sidebarCollapsed();
        ctrl.setSidebarCollapsed(!origCollapsed);
        QCOMPARE(ctrl.sidebarCollapsed(), origCollapsed);

        QVERIFY(ctrl.lookupGuestByPhone(QStringLiteral("+375296551234")).isEmpty());
        QCOMPARE(ctrl.lookupGuestProfileByPhone(QStringLiteral("+375296551234")).value(QStringLiteral("found")).toBool(), false);
        QVERIFY(ctrl.getGuestDetails(1).isEmpty());
        QVERIFY(ctrl.getGuestReservations(1).isEmpty());
        QCOMPARE(ctrl.getReservationDetails(1001).value(QStringLiteral("found")).toBool(), false);
        QVERIFY(ctrl.formatReceiptInFormat(1001, QStringLiteral("txt")).isEmpty());
        QVERIFY(ctrl.formatDailyReportInFormat(QStringLiteral("txt")).isEmpty());

        // Тихий PIN-вход с выбранным конкретным сотрудником не перехватывается другим сотрудником
        QVERIFY(!ctrl.trySilentPinLogin(QStringLiteral("1111"), QStringLiteral("Максим В.")));
        QVERIFY(ctrl.isLocked());
        QVERIFY(ctrl.trySilentPinLogin(QStringLiteral("1111"), QStringLiteral("Анна К.")));
        QVERIFY(!ctrl.isLocked());
    }

    void testHostessRbacExhaustiveMatrix() {
        Database db(QStringLiteral("test_app_rbac_conn"));
        const QDate refDate(2026, 10, 29);
        QVERIFY(db.open(QStringLiteral(":memory:"), true, refDate).isOk());

        AppController ctrl(db);
        ctrl.setSelectedDate(refDate.toString("yyyy-MM-dd"));
        ctrl.lockTerminal();
        QVERIFY(ctrl.loginWithPin(QStringLiteral("1111"))); // Хостес
        QVERIFY(!ctrl.isManager());

        // Запрещённые для Хостес действия Управляющего
        ctrl.setFloorEditMode(true);
        QVERIFY(!ctrl.floorEditMode());
        ctrl.setCurrentPage(6);
        QVERIFY(ctrl.currentPage() != 6);
        QVERIFY(!ctrl.saveTable(0, QStringLiteral("H1"), QStringLiteral("Основной зал"), 2, QStringLiteral("rect"), 0, false, false, false, false, QString{}));
        QVERIFY(!ctrl.deleteTable(2));
        QVERIFY(!ctrl.moveTable(1, 0.3, 0.3));
        QVERIFY(!ctrl.saveDish(0, QStringLiteral("H"), QStringLiteral("Горячее"), 15.0, 200, 200, 10, {}, QString{}));
        QVERIFY(!ctrl.deleteDish(2));
        QVERIFY(!ctrl.replyToReview(1, QStringLiteral("Reply")));
        QVERIFY(!ctrl.deleteReview(1));
        QVERIFY(!ctrl.saveRestaurantSettings(QStringLiteral("X"), QStringLiteral("Y"), QStringLiteral("BYN"), 600, 1380, 5, 55));
        QVERIFY(!ctrl.addStaffMember(QStringLiteral("New"), QStringLiteral("hostess"), QStringLiteral("2222")));
        QVERIFY(!ctrl.changeStaffPin(1, QStringLiteral("2222")));
        QVERIFY(!ctrl.toggleStaffActive(1, false));
        QVERIFY(!ctrl.createManualBackup());
        QVERIFY(!ctrl.restoreBackup(QStringLiteral("none.sqlite3")));
        QVERIFY(!ctrl.resetDemoDataToToday());
        QVERIFY(!ctrl.saveGuestProfile(0, QStringLiteral("Bad"), QStringLiteral("+375291234567"), false, /*isBlacklisted=*/true, 0, QString{}));

        // Разрешённые для Хостес операционные действия
        QVERIFY(ctrl.checkInReservation(1001));
        QVERIFY(ctrl.checkOutReservation(1001));
        QVERIFY(ctrl.saveGuestProfile(0, QStringLiteral("Новый VIP"), QStringLiteral("+375291234567"), true, false, 0, QStringLiteral("Окно")));
    }

    void testCartIsolationSyncStaleUndoAndUnfilteredFeeds() {
        Database db(QStringLiteral("test_app_flows_conn"));
        const QDate refDate(2026, 10, 29);
        QVERIFY(db.open(QStringLiteral(":memory:"), true, refDate).isOk());

        AppController ctrl(db);
        ctrl.setSelectedDate(refDate.toString("yyyy-MM-dd"));
        ctrl.setSelectedMinutes(13 * 60);
        ctrl.setSelectedTableId(2);

        // 1. quickSubmitOnSelectedTable (форма карточки стола) НЕ должен воровать корзину предзаказа
        ctrl.addDishByIdToCart(1, 2);
        QCOMPARE(ctrl.preorderCartModel()->rowCount(), 1);
        QVERIFY(ctrl.quickSubmitOnSelectedTable(QStringLiteral("walk_in"), QStringLiteral("Быстрый Гость"), QString{}, 2, QStringLiteral("Обычный визит"), QString{}));
        QCOMPARE(ctrl.preorderCartModel()->rowCount(), 1);

        // 2. Изменение цены и удаление блюда в меню синхронизируют корзину предзаказа
        QVERIFY(ctrl.saveDish(1, QStringLiteral("Тартар обновлённый"), QStringLiteral("Закуски"), 50.00, 180, 240, 12, {QStringLiteral("хит шефа")}, QStringLiteral("Обновлён")));
        QCOMPARE(ctrl.preorderCartModel()->items().at(0).lineTotal().minor(), 10000); // 2 * 50.00
        QCOMPARE(ctrl.preorderCartModel()->rawSubtotalText(), QStringLiteral("100.00 BYN"));
        QVERIFY(ctrl.deleteDish(1));
        QCOMPARE(ctrl.preorderCartModel()->rowCount(), 0);

        // 3. Stale Undo: после обычного toast ИЛИ после dismissToast кнопка Undo больше не должна срабатывать
        QVERIFY(ctrl.cancelReservation(1001));
        ctrl.showToast(QStringLiteral("Просто инфо"), QStringLiteral("info"));
        ctrl.triggerToastAction();
        QCOMPARE(ctrl.getReservationDetails(1001).value(QStringLiteral("status")).toString(), QStringLiteral("cancelled"));

        QVERIFY(ctrl.cancelReservation(1002));
        ctrl.dismissToast();
        ctrl.triggerToastAction();
        QCOMPARE(ctrl.getReservationDetails(1002).value(QStringLiteral("status")).toString(), QStringLiteral("cancelled"));

        // 3б. Смена валюты обновляет строки корзины предзаказа (dataChanged)
        ctrl.addDishByIdToCart(2, 1);
        QSignalSpy cartDataSpy(ctrl.preorderCartModel(), &QAbstractItemModel::dataChanged);
        QVERIFY(ctrl.saveRestaurantSettings(
            QStringLiteral("Ольха"), QStringLiteral("Минск"), QStringLiteral("RUB"), 600, 1380, 5, 1500.0));
        QVERIFY(cartDataSpy.count() >= 1);
        const QString rowLine = ctrl.preorderCartModel()->data(
            ctrl.preorderCartModel()->index(0), PreorderCartModel::LineTotalTextRole).toString();
        QVERIFY2(rowLine.endsWith(QStringLiteral("RUB")), qPrintable(rowLine));
        QVERIFY(ctrl.saveRestaurantSettings(
            QStringLiteral("Ольха"), QStringLiteral("Минск"), QStringLiteral("BYN"), 600, 1380, 5, 45.0));
        ctrl.preorderCartModel()->clear();

        // 3в. Защита от невалидных цен/депозитов и устаревших рекомендаций (стоп-лист / удалённый стол / draftTableId)
        QVERIFY(!ctrl.saveDish(0, QStringLiteral("Нулевое"), QStringLiteral("Горячее"), 0.0, 200, 200, 10, {}, QString{}));
        QVERIFY(!ctrl.saveDish(0, QStringLiteral("NaN"), QStringLiteral("Горячее"), std::numeric_limits<double>::quiet_NaN(), 200, 200, 10, {}, QString{}));
        QVERIFY(!ctrl.saveTable(0, QStringLiteral("N1"), QStringLiteral("Основной зал"), 2, QStringLiteral("rect"), -50.0, false, false, false, false, QString{}));

        ctrl.runMenuRecommendations(120.0, QStringLiteral("Все теги"), false, 0);
        QVERIFY(ctrl.menuSetModel()->rowCount() > 0);
        const auto firstSet = ctrl.menuSetModel()->menuSetAt(0);
        QVERIFY(!firstSet.dishes.empty());
        const int removedDishId = firstSet.dishes.front().id;
        QVERIFY(ctrl.deleteDish(removedDishId));
        ctrl.applyRecommendedMenuSet(0);
        for (const auto& item : ctrl.preorderCartModel()->items()) {
            QVERIFY2(item.dishId != removedDishId, "Stop-listed dish leaked from stale MenuSetRecommendation!");
        }
        ctrl.preorderCartModel()->clear();

        // Удаление стола, на который указывал draftTableId (пока selectedTableId на другом столе)
        ctrl.setSelectedTableId(1);
        ctrl.setDraftTableId(4);
        ctrl.runTableRecommendations(2, QStringLiteral("Свидание"), QStringLiteral("Любая зона"), false, false, false, false);
        QVERIFY(ctrl.deleteTable(4));
        QVERIFY(ctrl.draftTableId() != 4);
        QCOMPARE(ctrl.draftTableId(), ctrl.selectedTableId());

        // 4. Поиск гостей по нормализованному телефону и независимость globalSearch / dayActiveReservations от фильтров
        ctrl.setGuestFilters(QStringLiteral("80296551234"), QStringLiteral("all"));
        QCOMPARE(ctrl.guestModel()->rowCount(), 1);
        ctrl.setGuestFilters(QStringLiteral("NON_EXISTENT_999"), QStringLiteral("vip"));
        QCOMPARE(ctrl.guestModel()->rowCount(), 0);
        // globalSearch всё равно находит гостя и брони!
        QVERIFY(!ctrl.globalSearch(QStringLiteral("Ковалёв")).isEmpty());

        ctrl.setReservationFilters(QStringLiteral("ZZZZZ"), QStringLiteral("completed"), QStringLiteral("online"));
        QCOMPARE(ctrl.reservationsModel()->rowCount(), 0);
        QVERIFY(ctrl.dayActiveReservationsCount() >= 3); // Лента смены не пострадала от фильтра Журнала
    }

    void testOvernightSettingsAndEmptyDbAppModels() {
        // 1. Ночная смена 12:00..02:00 (+1)
        Database dbNight(QStringLiteral("test_app_night_conn"));
        const QDate refDate(2026, 10, 29);
        QVERIFY(dbNight.open(QStringLiteral(":memory:"), true, refDate).isOk());

        AppController ctrlNight(dbNight);
        QVERIFY(ctrlNight.saveRestaurantSettings(
            QStringLiteral("Ольха Ночь"), QStringLiteral("Минск"), QStringLiteral("BYN"),
            12 * 60, 26 * 60, 5, 55.0));
        ctrlNight.setSelectedDate(refDate.toString("yyyy-MM-dd"));
        ctrlNight.setSelectedMinutes(24 * 60 + 30); // 00:30 (+1)
        ctrlNight.setDurationMinutes(90);
        QCOMPARE(ctrlNight.selectedTimeText(), QStringLiteral("00:30 (+1)"));
        QVERIFY(ctrlNight.submitReservation(
            QStringLiteral("online"), QStringLiteral("Ночной Гость"), QStringLiteral("+375297778899"),
            2, 2, QStringLiteral("Свидание"), QStringLiteral("После полуночи")));

        // 2. Полностью пустая БД через AppController + QAbstractItemModelTester на все 14 моделей
        Database dbEmpty(QStringLiteral("test_app_empty_conn"));
        QVERIFY(dbEmpty.open(QStringLiteral(":memory:"), false, refDate).isOk());

        AppController ctrlEmpty(dbEmpty);
        QAbstractItemModelTester m1(ctrlEmpty.floorModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester m2(ctrlEmpty.timelineModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester m3(ctrlEmpty.reservationsModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester m4(ctrlEmpty.waitlistModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester m5(ctrlEmpty.preorderCartModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester m6(ctrlEmpty.dishModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester m7(ctrlEmpty.reviewModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester m8(ctrlEmpty.tableRecModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester m9(ctrlEmpty.menuSetModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester m10(ctrlEmpty.hourlyLoadModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester m11(ctrlEmpty.zoneRevenueModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester m12(ctrlEmpty.guestModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester m13(ctrlEmpty.staffModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);
        QAbstractItemModelTester m14(ctrlEmpty.auditModel(), QAbstractItemModelTester::FailureReportingMode::QtTest);

        QCOMPARE(ctrlEmpty.selectedTableId(), 0);
        QCOMPARE(ctrlEmpty.floorModel()->rowCount(), 0);
        QCOMPARE(ctrlEmpty.dishModel()->rowCount(), 0);
        QCOMPARE(ctrlEmpty.guestModel()->rowCount(), 0);
        QCOMPARE(ctrlEmpty.reviewModel()->rowCount(), 0);
        ctrlEmpty.runTableRecommendations(2, QStringLiteral("Свидание"), QStringLiteral("Любая зона"), false, false, false, false);
        ctrlEmpty.runMenuRecommendations(100.0, QStringLiteral("Все теги"), false, 0);
        QVERIFY(ctrlEmpty.tableRecModel()->rowCount() == 0);
        QVERIFY(ctrlEmpty.menuSetModel()->rowCount() == 0);

        // Добавление первого стола на пустой БД автоматически делает его выбранным
        QVERIFY(ctrlEmpty.saveTable(0, QStringLiteral("W1"), QStringLiteral("Панорамные окна"), 2, QStringLiteral("round"), 0, true, false, false, true, QStringLiteral("Первый стол")));
        QVERIFY(ctrlEmpty.selectedTableId() > 0);
        QCOMPARE(ctrlEmpty.floorModel()->rowCount(), 1);
    }

    void testDishPhotoManagementAndImport() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString dbPath = tempDir.filePath(QStringLiteral("olkha_photos.db"));

        Database db(QStringLiteral("test_app_photos_conn"));
        const QDate refDate(2026, 10, 29);
        QVERIFY(db.open(dbPath, true, refDate, false).isOk());

        AppController ctrl(db);

        // 1. Детали блюда #1 содержат рейтинг из отзывов и встроенное фото
        const QVariantMap d1 = ctrl.getDishDetails(1);
        QVERIFY(d1.value(QStringLiteral("rating")).toDouble() >= 4.9);
        QVERIFY(d1.value(QStringLiteral("photoUrl")).toString().endsWith(QStringLiteral("dish_01.jpg")));
        QCOMPARE(ctrl.builtInDishPhotoPresets().size(), 14);

        // 2. Импорт пользовательского PNG (800x600 с альфа-каналом) -> квадрат 480x480 JPEG в dish_photos/
        QImage srcImg(800, 600, QImage::Format_ARGB32);
        srcImg.fill(QColor(217, 126, 74, 180));
        const QString srcPngPath = tempDir.filePath(QStringLiteral("upload_sample.png"));
        QVERIFY(srcImg.save(srcPngPath, "PNG"));

        const QString token = ctrl.importDishPhoto(QUrl::fromLocalFile(srcPngPath).toString());
        QVERIFY2(token.startsWith(QStringLiteral("custom:")), qPrintable(token));

        const QString resolvedUrl = ctrl.resolveDishPhotoUrl(1, token);
        QVERIFY(resolvedUrl.startsWith(QStringLiteral("file:///")));
        const QImage savedImg(QUrl(resolvedUrl).toLocalFile());
        QVERIFY(!savedImg.isNull());
        QCOMPARE(savedImg.width(), 480);
        QCOMPARE(savedImg.height(), 480);

        // Защита от path traversal
        QVERIFY(ctrl.resolveDishPhotoUrl(1, QStringLiteral("custom:../olkha_photos.db")).isEmpty());

        // 3. Сохранение кастомного фото, сохранение при 9-аргументном saveDish и скрытие ("none")
        QVERIFY(ctrl.saveDish(1, QStringLiteral("Тартар с новым фото"), QStringLiteral("Закуски"),
                              35.0, 190, 310, 12, {QStringLiteral("хит шефа")}, QStringLiteral("Описание"), token));
        QCOMPARE(ctrl.getDishDetails(1).value(QStringLiteral("imagePath")).toString(), token);
        QCOMPARE(ctrl.getDishDetails(1).value(QStringLiteral("photoUrl")).toString(), resolvedUrl);

        // Повторный 9-аргументный вызов (без imagePath) не должен затереть кастомное фото
        QVERIFY(ctrl.saveDish(1, QStringLiteral("Тартар обновлён"), QStringLiteral("Закуски"),
                              36.0, 190, 310, 12, {QStringLiteral("хит шефа")}, QStringLiteral("Описание")));
        QCOMPARE(ctrl.getDishDetails(1).value(QStringLiteral("imagePath")).toString(), token);

        // Явное отключение фото ("none") -> пустой photoUrl (векторный фолбэк)
        QVERIFY(ctrl.saveDish(1, QStringLiteral("Тартар без фото"), QStringLiteral("Закуски"),
                              36.0, 190, 310, 12, {QStringLiteral("хит шефа")}, QStringLiteral("Описание"), QStringLiteral("none")));
        QVERIFY(ctrl.getDishDetails(1).value(QStringLiteral("photoUrl")).toString().isEmpty());

        // 4. Новое блюдо с фото из встроенной коллекции (preset:08)
        QVERIFY(ctrl.saveDish(0, QStringLiteral("Утка от шефа"), QStringLiteral("Горячее"),
                              49.0, 280, 560, 22, {QStringLiteral("хит шефа")}, QStringLiteral("Новинка"), QStringLiteral("preset:08")));
        int createdId = 0;
        for (const auto& d : ctrl.dishModel()->allDishes()) {
            if (d.name == QStringLiteral("Утка от шефа")) {
                createdId = d.id;
                break;
            }
        }
        QVERIFY(createdId > 14);
        QVERIFY(ctrl.getDishDetails(createdId).value(QStringLiteral("photoUrl")).toString().endsWith(QStringLiteral("dish_08.jpg")));

        // 5. RBAC: Хостес не может импортировать фото блюд
        QVERIFY(ctrl.loginWithPin(QStringLiteral("1111")));
        QVERIFY(ctrl.importDishPhoto(srcPngPath).isEmpty());
    }

    void testPreorderEditingQrLoopCrmBadgesAndDemoReset() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString dbPath = tempDir.filePath(QStringLiteral("olkha_boost_app.db"));

        Database db(QStringLiteral("test_app_boost_conn"));
        const QDate refDate(2026, 10, 29);
        QVERIFY(db.open(dbPath, true, refDate, false).isOk());

        AppController ctrl(db);
        ctrl.setSelectedDate(refDate.toString("yyyy-MM-dd"));
        ctrl.setSelectedMinutes(19 * 60);

        // 1. CRM-флаги на 2D-карте (VIP и Аллергия) + lookupGuestProfileByPhone
        const QVariantMap allergyProf = ctrl.lookupGuestProfileByPhone(QStringLiteral("+375 (25) 944-55-66"));
        QVERIFY(allergyProf.value(QStringLiteral("found")).toBool());
        QVERIFY(allergyProf.value(QStringLiteral("hasAllergy")).toBool());
        QVERIFY(!allergyProf.value(QStringLiteral("isVip")).toBool());

        const QVariantMap vipProf = ctrl.lookupGuestProfileByPhone(QStringLiteral("+375447778899"));
        QVERIFY(vipProf.value(QStringLiteral("found")).toBool());
        QVERIFY(vipProf.value(QStringLiteral("isVip")).toBool());
        QVERIFY(!vipProf.value(QStringLiteral("hasAllergy")).toBool());

        // Стол #9 [V1] — Екатерина Новикова (VIP)
        ctrl.setSelectedTableId(9);
        const QVariantMap activeVip = ctrl.selectedTableActiveReservation();
        QVERIFY(activeVip.value(QStringLiteral("hasActive")).toBool());
        QVERIFY(activeVip.value(QStringLiteral("guestIsVip")).toBool());
        QVERIFY(!activeVip.value(QStringLiteral("guestHasAllergy")).toBool());
        QVERIFY(activeVip.value(QStringLiteral("canEditPreorder")).toBool());

        // Стол #3 [T1] — Мария Савицкая (Аллергия на арахис, 20:00–22:00 пересекается с 19:00..21:00)
        ctrl.setSelectedTableId(3);
        const QVariantMap activeAllergy = ctrl.selectedTableActiveReservation();
        QVERIFY(activeAllergy.value(QStringLiteral("hasActive")).toBool());
        QVERIFY(activeAllergy.value(QStringLiteral("guestHasAllergy")).toBool());
        QVERIFY(!activeAllergy.value(QStringLiteral("guestIsVip")).toBool());

        // Проверяем роли фото в корзине предзаказа
        ctrl.addDishByIdToCart(5, 1);
        QCOMPARE(ctrl.preorderCartModel()->rowCount(), 1);
        QVERIFY(ctrl.preorderCartModel()->data(ctrl.preorderCartModel()->index(0), PreorderCartModel::PhotoUrlRole)
                    .toString().endsWith(QStringLiteral("dish_05.jpg")));
        QCOMPARE(ctrl.preorderCartModel()->data(ctrl.preorderCartModel()->index(0), PreorderCartModel::CategoryRole).toString(),
                 QStringLiteral("Горячее"));
        ctrl.preorderCartModel()->clear();

        // 2. Редактирование / дозаказ блюд для Online (со скидкой 5%) и Walk-in (без скидки)
        const QVariantList walkInItems = {
            QVariantMap{{QStringLiteral("dishId"), 1}, {QStringLiteral("quantity"), 2}}, // 2 * 32.00 = 64.00
            QVariantMap{{QStringLiteral("dishId"), 5}, {QStringLiteral("quantity"), 1}}  // 1 * 78.00 = 78.00 => 142.00 BYN (без скидки!)
        };
        QVERIFY(ctrl.updateReservationPreorder(1003, walkInItems));
        const QVariantMap det1003 = ctrl.getReservationDetails(1003);
        QCOMPARE(det1003.value(QStringLiteral("finalTotalText")).toString(), QStringLiteral("142.00 BYN"));
        QVERIFY(det1003.value(QStringLiteral("qrPayload")).toString().endsWith(QStringLiteral("142.00 BYN")));

        const QVariantList onlineItems = {
            QVariantMap{{QStringLiteral("dishId"), 5}, {QStringLiteral("quantity"), 2}} // 156.00 - 5% = 148.20 BYN
        };
        QVERIFY(ctrl.updateReservationPreorder(1001, onlineItems));
        const QVariantMap det1001 = ctrl.getReservationDetails(1001);
        QCOMPARE(det1001.value(QStringLiteral("finalTotalText")).toString(), QStringLiteral("148.20 BYN"));
        QVERIFY(det1001.value(QStringLiteral("qrPayload")).toString().endsWith(QStringLiteral("148.20 BYN")));
        QVERIFY(ctrl.toastMessage().contains(QStringLiteral("148.20 BYN")));

        // VIP-стол #9 [V1] (minDeposit 150.00 BYN): если сумма блюд ниже депозита, применяется депозит!
        const QVariantList smallVipItems = {
            QVariantMap{{QStringLiteral("dishId"), 1}, {QStringLiteral("quantity"), 1}} // 32.00 - 5% = 30.40 < 150.00
        };
        QVERIFY(ctrl.updateReservationPreorder(1002, smallVipItems));
        const QVariantMap det1002Small = ctrl.getReservationDetails(1002);
        QCOMPARE(det1002Small.value(QStringLiteral("preorderTotalText")).toString(), QStringLiteral("30.40 BYN"));
        QCOMPARE(det1002Small.value(QStringLiteral("finalTotalText")).toString(), QStringLiteral("150.00 BYN"));
        QCOMPARE(det1002Small.value(QStringLiteral("depositApplied")).toBool(), true);

        // 3. Замкнутый цикл ISO QR-пропуска с другой даты смены
        ctrl.setSelectedDate(QStringLiteral("2026-11-15"));
        QCOMPARE(ctrl.reservationsModel()->rowCount(), 0);

        // Подтверждённая бронь BK-1001 -> первым результатом идёт быстрое действие Check-in по QR!
        const QVariantList qrHitsConfirmed = ctrl.globalSearch(det1001.value(QStringLiteral("qrPayload")).toString());
        QVERIFY(qrHitsConfirmed.size() >= 2);
        const QVariantMap firstHit = qrHitsConfirmed.first().toMap();
        QCOMPARE(firstHit.value(QStringLiteral("kind")).toString(), QStringLiteral("action"));
        QCOMPARE(firstHit.value(QStringLiteral("actionKey")).toString(), QStringLiteral("qr_checkin"));
        QCOMPARE(firstHit.value(QStringLiteral("targetId")).toInt(), 1001);
        QCOMPARE(firstHit.value(QStringLiteral("tableId")).toInt(), 1);
        QCOMPARE(firstHit.value(QStringLiteral("visitDate")).toString(), QStringLiteral("2026-10-29"));

        const QVariantMap secondHit = qrHitsConfirmed.at(1).toMap();
        QCOMPARE(secondHit.value(QStringLiteral("kind")).toString(), QStringLiteral("reservation"));
        QCOMPARE(secondHit.value(QStringLiteral("visitDate")).toString(), QStringLiteral("2026-10-29"));
        QCOMPARE(secondHit.value(QStringLiteral("targetId")).toInt(), 1);

        // Уже посаженная бронь BK-1002 -> первым результатом сразу идёт бронь (без лишнего Check-in)
        const QVariantList qrHitsSeated = ctrl.globalSearch(QStringLiteral("OLKHA|BK-1002|2026-10-29|18:00|V1|307.80 BYN"));
        QVERIFY(!qrHitsSeated.isEmpty());
        QCOMPARE(qrHitsSeated.first().toMap().value(QStringLiteral("kind")).toString(), QStringLiteral("reservation"));
        QCOMPARE(qrHitsSeated.first().toMap().value(QStringLiteral("visitDate")).toString(), QStringLiteral("2026-10-29"));
        QCOMPARE(qrHitsSeated.first().toMap().value(QStringLiteral("targetId")).toInt(), 9);

        // Сканирование QR в фильтр Журнала с другой даты и ПРИ НЕСОВПАДАЮЩЕМ фильтре статуса ("confirmed" при брони "seated")!
        ctrl.setReservationFilters(QStringLiteral("OLKHA|BK-1002|2026-10-29|18:00|V1|150.00 BYN"),
                                   QStringLiteral("confirmed"), QStringLiteral("walk_in"));
        QCOMPARE(ctrl.selectedDate(), QStringLiteral("2026-10-29"));
        QCOMPARE(ctrl.reservationsModel()->rowCount(), 1);
        QCOMPARE(ctrl.reservationsModel()->reservationAtRow(0).bookingCode, QStringLiteral("BK-1002"));

        // 4. Сброс демо-данных на сегодня через AppController сбрасывает устаревшие фильтры, сохраняет сессию и делает бэкап
        ctrl.setCapacityFilter(6);
        ctrl.setFloorSearchQuery(QStringLiteral("несуществующий_гость"));
        ctrl.setFloorEditMode(true);
        ctrl.setReviewFilters(9, 0);
        ctrl.setAuditSearch(QStringLiteral("несуществующая_запись_аудита"));
        QCOMPARE(ctrl.auditModel()->rowCount(), 0);
        const int backupsBefore = ctrl.backupFiles().size();
        QSignalSpy filtersResetSpy(&ctrl, &AppController::filtersReset);
        QVERIFY(ctrl.resetDemoDataToToday());
        QCOMPARE(filtersResetSpy.count(), 1);
        QCOMPARE(ctrl.selectedDate(), QDate::currentDate().toString("yyyy-MM-dd"));
        QCOMPARE(ctrl.capacityFilter(), 0);
        QCOMPARE(ctrl.floorSearchQuery(), QString{});
        QCOMPARE(ctrl.floorEditMode(), false);
        QCOMPARE(ctrl.reservationsModel()->rowCount(), 4);
        QCOMPARE(ctrl.reviewModel()->rowCount(), 4);
        QVERIFY(ctrl.backupFiles().size() >= backupsBefore + 1);
        QVERIFY(!ctrl.isLocked());
        QVERIFY(ctrl.isManager());
        // В журнале аудита зафиксирован сброс (и фильтр аудита сброшен)
        QVERIFY(ctrl.auditModel()->rowCount() > 0);
        QCOMPARE(ctrl.auditModel()->data(ctrl.auditModel()->index(0), AuditLogModel::ActionRole).toString(),
                 QStringLiteral("Сброс демо-данных на сегодня"));

        // 5. Восстановление из страховочного бэкапа также сбрасывает все активные фильтры и испускает filtersReset()
        const QString safetyBackupEntry = ctrl.backupFiles().first();
        ctrl.setCapacityFilter(4);
        ctrl.setFloorSearchQuery(QStringLiteral("V1"));
        ctrl.setFloorEditMode(true);
        ctrl.setGuestFilters(QStringLiteral("Новикова"), QStringLiteral("vip"));
        ctrl.setMenuFilters(QStringLiteral("Десерты"), QStringLiteral("хит шефа"), QStringLiteral("тирамису"), 50.0);
        ctrl.setReviewFilters(9, 5);
        ctrl.setAuditSearch(QStringLiteral("несуществующая_запись"));
        QVERIFY(ctrl.restoreBackup(safetyBackupEntry));
        QCOMPARE(filtersResetSpy.count(), 2);
        QCOMPARE(ctrl.capacityFilter(), 0);
        QCOMPARE(ctrl.floorSearchQuery(), QString{});
        QCOMPARE(ctrl.floorEditMode(), false);
        QCOMPARE(ctrl.guestModel()->rowCount(), 5);
        QCOMPARE(ctrl.dishModel()->rowCount(), 14);
        QCOMPARE(ctrl.reviewModel()->rowCount(), 4);
        QVERIFY(ctrl.auditModel()->rowCount() > 0);

        // 6. Хостес может редактировать предзаказ активной брони, но по-прежнему не может сбрасывать демо-данные
        ctrl.setSelectedDate(refDate.toString("yyyy-MM-dd"));
        QVERIFY(ctrl.loginWithPin(QStringLiteral("1111")));
        QVERIFY(!ctrl.isManager());
        QVERIFY(ctrl.updateReservationPreorder(1003, {
            QVariantMap{{QStringLiteral("dishId"), 1}, {QStringLiteral("quantity"), 1}}
        }));
        QCOMPARE(ctrl.getReservationDetails(1003).value(QStringLiteral("finalTotalText")).toString(),
                 QStringLiteral("32.00 BYN"));
        QVERIFY(!ctrl.resetDemoDataToToday());
    }

    void testStaffBoundPinLoginBruteForceLockoutAndExpandedMode() {
        Database db(QStringLiteral("test_app_pin_lockout_conn"));
        const QDate refDate(2026, 10, 29);
        QVERIFY(db.open(QStringLiteral(":memory:"), true, refDate).isOk());

        AppController ctrl(db);
        ctrl.setSelectedDate(refDate.toString("yyyy-MM-dd"));

        // Проверка дополнительных полей getReservationDetails для поповера «?»
        const QVariantMap det1002 = ctrl.getReservationDetails(1002);
        QCOMPARE(det1002.value(QStringLiteral("bookingCode")).toString(), QStringLiteral("BK-1002"));
        QCOMPARE(det1002.value(QStringLiteral("canCheckOut")).toBool(), true);
        QCOMPARE(det1002.value(QStringLiteral("canReschedule")).toBool(), true);
        QCOMPARE(det1002.value(QStringLiteral("hasDiscount")).toBool(), true);
        QVERIFY(det1002.value(QStringLiteral("totalPortions")).toInt() > 0);

        // Проверка floorExpandedMode
        QVERIFY(!ctrl.floorExpandedMode());
        ctrl.setFloorExpandedMode(true);
        QVERIFY(ctrl.floorExpandedMode());
        ctrl.setFloorExpandedMode(false);
        QVERIFY(!ctrl.floorExpandedMode());

        // 1. Строгая привязка PIN к выбранному сотруднику (чужой PIN отклоняется)
        ctrl.lockTerminal();
        QVERIFY(ctrl.isLocked());
        QCOMPARE(ctrl.pinFailedAttempts(), 0);
        QCOMPARE(ctrl.pinLockoutSecondsRemaining(), 0);

        // Выбираем Максима (#1, PIN 0000), но вводим PIN Анны ("1111") -> отказ!
        QVERIFY(!ctrl.loginStaffWithPin(1, QStringLiteral("1111")));
        QVERIFY(ctrl.isLocked());
        QCOMPARE(ctrl.pinFailedAttempts(), 1);

        // Выбираем Анну (#2, PIN 1111), но вводим PIN Максима ("0000") -> отказ!
        QVERIFY(!ctrl.loginStaffWithPin(2, QStringLiteral("0000")));
        QVERIFY(ctrl.isLocked());
        QCOMPARE(ctrl.pinFailedAttempts(), 2);

        // Свой PIN для Анны (#2) пускает и сбрасывает счётчик неудачных попыток в 0
        QVERIFY(ctrl.loginStaffWithPin(2, QStringLiteral("1111")));
        QVERIFY(!ctrl.isLocked());
        QVERIFY(!ctrl.isManager());
        QCOMPARE(ctrl.currentStaffId(), 2);
        QCOMPARE(ctrl.pinFailedAttempts(), 0);
        QCOMPARE(ctrl.pinLockoutSecondsRemaining(), 0);

        // 2. Временная блокировка после 5 подряд неверных попыток (30s -> 60s -> 120s) + аудит
        ctrl.lockTerminal();
        for (int attempt = 1; attempt <= 4; ++attempt) {
            QVERIFY(!ctrl.loginStaffWithPin(1, QStringLiteral("9999")));
            QCOMPARE(ctrl.pinFailedAttempts(), attempt);
            QCOMPARE(ctrl.pinLockoutSecondsRemaining(), 0);
        }

        // 5-я неверная попытка включает блокировку на 30 секунд и пишет событие в audit_log
        QVERIFY(!ctrl.loginStaffWithPin(1, QStringLiteral("9999")));
        QCOMPARE(ctrl.pinFailedAttempts(), 5);
        QCOMPARE(ctrl.pinLockoutSecondsRemaining(), 30);

        // Даже верный PIN во время блокировки должен быть отклонён!
        QVERIFY(!ctrl.loginStaffWithPin(1, QStringLiteral("0000")));
        QVERIFY(!ctrl.loginWithPin(QStringLiteral("0000")));
        QVERIFY(!ctrl.trySilentPinLogin(QStringLiteral("0000")));
        QVERIFY(ctrl.isLocked());

        // Запись «Временная блокировка PIN» присутствует в журнале аудита
        bool foundAuditLock = false;
        for (int row = 0; row < ctrl.auditModel()->rowCount(); ++row) {
            const QString act = ctrl.auditModel()->data(
                ctrl.auditModel()->index(row), AuditLogModel::ActionRole).toString();
            if (act == QStringLiteral("Временная блокировка PIN")) {
                foundAuditLock = true;
                break;
            }
        }
        QVERIFY2(foundAuditLock, "Expected 'Временная блокировка PIN' record in audit_log");

        // Реальный 1-секундный тик QTimer уменьшает счётчик обратного отсчёта
        QTest::qWait(1150);
        QVERIFY2(ctrl.pinLockoutSecondsRemaining() <= 29 && ctrl.pinLockoutSecondsRemaining() > 0,
                 qPrintable(QString("Expected countdown <= 29, got %1").arg(ctrl.pinLockoutSecondsRemaining())));

        // Завершаем первую блокировку -> ещё 5 ошибок дают 60 секунд -> ещё 5 ошибок дают 120 секунд
        ctrl.advancePinLockoutForTest(30);
        QCOMPARE(ctrl.pinLockoutSecondsRemaining(), 0);
        for (int i = 0; i < 5; ++i) {
            QVERIFY(!ctrl.loginStaffWithPin(1, QStringLiteral("8888")));
        }
        QCOMPARE(ctrl.pinFailedAttempts(), 10);
        QCOMPARE(ctrl.pinLockoutSecondsRemaining(), 60);

        ctrl.advancePinLockoutForTest(60);
        QCOMPARE(ctrl.pinLockoutSecondsRemaining(), 0);
        for (int i = 0; i < 5; ++i) {
            QVERIFY(!ctrl.loginStaffWithPin(1, QStringLiteral("7777")));
        }
        QCOMPARE(ctrl.pinFailedAttempts(), 15);
        QCOMPARE(ctrl.pinLockoutSecondsRemaining(), 120);

        // После снятия блокировки успешный вход сбрасывает счётчик неудач в 0
        ctrl.advancePinLockoutForTest(120);
        QVERIFY(ctrl.loginStaffWithPin(1, QStringLiteral("0000")));
        QVERIFY(!ctrl.isLocked());
        QVERIFY(ctrl.isManager());
        QCOMPARE(ctrl.pinFailedAttempts(), 0);
        QCOMPARE(ctrl.pinLockoutSecondsRemaining(), 0);
    }
};

QTEST_MAIN(TestApp)
#include "tst_app.moc"
