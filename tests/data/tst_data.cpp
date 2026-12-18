#include "core/services/AnalyticsService.hpp"
#include "core/services/DaySchedule.hpp"
#include "core/services/PricingService.hpp"
#include "core/services/RecommendationServices.hpp"
#include "core/services/ReservationService.hpp"
#include "data/Database.hpp"
#include "data/SqlRepositories.hpp"
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

using namespace Olkha;

class TestData : public QObject {
    Q_OBJECT

private slots:
    void testMigrationsAndSeedDataParity() {
        Database db(QStringLiteral("test_data_conn"));
        const QDate refDate(2026, 10, 29);
        const auto openRes = db.open(QStringLiteral(":memory:"), true, refDate);
        QVERIFY2(openRes.isOk(), qPrintable(openRes.error()));
        QCOMPARE(db.schemaVersion(), Database::CURRENT_SCHEMA_VERSION);
        QCOMPARE(db.schemaVersion(), 3);

        SqlTableRepository tableRepo(db);
        SqlDishRepository dishRepo(db);
        SqlReservationRepository resRepo(db);
        SqlWaitlistRepository wlRepo(db);
        SqlReviewRepository revRepo(db);
        SqlGuestRepository guestRepo(db);
        SqlStaffRepository staffRepo(db);

        // 1. 12 столов с пропорциональными координатами и формами + депозит VIP-ложи V1 = 150 BYN
        const auto tables = tableRepo.getAllTables();
        QCOMPARE(static_cast<int>(tables.size()), 12);
        const TableInfo v1 = tableRepo.getTableById(9);
        QCOMPARE(v1.code, QStringLiteral("V1"));
        QCOMPARE(v1.minDeposit.minor(), 15000);
        QVERIFY(v1.planX > 0.0 && v1.planY > 0.0);

        // 2. 14 блюд, цена авторских драников (#7) = 34 BYN и сохранение image_path (v3)
        const auto dishes = dishRepo.getAllDishes();
        QCOMPARE(static_cast<int>(dishes.size()), 14);
        const DishInfo draniki = dishRepo.getDishById(7);
        QCOMPARE(draniki.price.minor(), 3400);
        QVERIFY(draniki.imagePath.isEmpty());

        DishInfo customDish;
        customDish.name = QStringLiteral("Тестовый судак");
        customDish.category = QStringLiteral("Горячее");
        customDish.price = Money::fromMajor(42.0);
        customDish.imagePath = QStringLiteral("preset:06");
        const auto addDishRes = dishRepo.addDish(customDish);
        QVERIFY(addDishRes.isOk());
        QCOMPARE(dishRepo.getDishById(addDishRes.value()).imagePath, QStringLiteral("preset:06"));
        customDish.imagePath = QStringLiteral("custom:dish_sample.jpg");
        QVERIFY(dishRepo.updateDish(customDish).isOk());
        QCOMPARE(dishRepo.getDishById(addDishRes.value()).imagePath, QStringLiteral("custom:dish_sample.jpg"));
        QVERIFY(dishRepo.softDeleteDish(addDishRes.value()).isOk());

        // 3. 4 демо-брони с белорусскими номерами +375 и сумма предзаказа #1001 = 162 BYN (без скидки)
        const auto reservations = resRepo.getReservationsByDate(refDate);
        QCOMPARE(static_cast<int>(reservations.size()), 4);
        for (const auto& r : reservations) {
            QVERIFY(r.guestPhone.startsWith(QStringLiteral("+375")));
        }

        PricingService::resetRuntimeParameters();
        const ReservationInfo r1001 = resRepo.getReservationById(1001);
        QCOMPARE(r1001.bookingCode, QStringLiteral("BK-1001"));
        const Money raw1001 = PricingService::calculateRawPreorderSubtotal(r1001.preorder);
        const Money disc1001 = PricingService::calculatePreorderTotal(r1001.preorder, r1001.channel);
        QCOMPARE(raw1001.minor(), 16200);
        QCOMPARE(disc1001.minor(), 15390);

        // 4. Мягкое удаление блюда не ломает исторический предзаказ брони #1001
        const auto delRes = dishRepo.softDeleteDish(1);
        QVERIFY(delRes.isOk());
        QCOMPARE(static_cast<int>(dishRepo.getAllDishes(false).size()), 13);
        const ReservationInfo r1001After = resRepo.getReservationById(1001);
        QCOMPARE(PricingService::calculateRawPreorderSubtotal(r1001After.preorder).minor(), 16200);

        // 5. PIN-авторизация персонала (PBKDF2-HMAC-SHA256 + совместимость со старыми SHA-256 + 6-значный PIN)
        const QString pbkdfHash = Database::hashPinWithSalt(QStringLiteral("482910"), QStringLiteral("test_salt"));
        QVERIFY(pbkdfHash.startsWith(QStringLiteral("pbkdf2$100000$")));
        QVERIFY(Database::verifyPinWithSalt(QStringLiteral("482910"), QStringLiteral("test_salt"), pbkdfHash));
        QVERIFY(!Database::verifyPinWithSalt(QStringLiteral("482911"), QStringLiteral("test_salt"), pbkdfHash));

        const StaffUser mgr = staffRepo.authenticateByPin(QStringLiteral("0000"));
        QVERIFY(mgr.id > 0);
        QCOMPARE(mgr.role, StaffRole::Manager);
        const StaffUser hst = staffRepo.authenticateByPin(QStringLiteral("1111"));
        QVERIFY(hst.id > 0);
        QCOMPARE(hst.role, StaffRole::Hostess);
        QVERIFY(staffRepo.hasDefaultDemoPins());
        QCOMPARE(staffRepo.authenticateByPin(QStringLiteral("9999")).id, 0);

        // Проверяем 6-значный PIN-код и исчезновение флага стартовых кодов после смены обоих PIN
        QVERIFY(staffRepo.updateStaffPin(mgr.id, QStringLiteral("654321")).isOk());
        QVERIFY(staffRepo.updateStaffPin(hst.id, QStringLiteral("246810")).isOk());
        QVERIFY(!staffRepo.hasDefaultDemoPins());
        QCOMPARE(staffRepo.authenticateByPin(QStringLiteral("654321")).id, mgr.id);
        QCOMPARE(staffRepo.authenticateByPin(QStringLiteral("246810")).id, hst.id);
        QCOMPARE(staffRepo.authenticateByPin(QStringLiteral("0000")).id, 0);

        // 6. Waitlist фильтруется строго по выбранной дате
        QCOMPARE(static_cast<int>(wlRepo.getWaitlistByDate(refDate).size()), 1);
        QCOMPARE(static_cast<int>(wlRepo.getWaitlistByDate(refDate.addDays(3)).size()), 0);
    }

    void testCommentSafeSqlParserAndGuestIntegrity() {
        Database db(QStringLiteral("test_integrity_conn"));
        const QDate refDate(2026, 10, 29);
        QVERIFY(db.open(QStringLiteral(":memory:"), true, refDate).isOk());

        // Проверяем парсер SQL с точками с запятой в комментариях и строковых литералах
        const QString trickySql = QStringLiteral(
            "-- Комментарий с точкой с запятой; не должен рвать оператор!\n"
            "/* Блочный комментарий; тоже безопасен; */\n"
            "UPDATE settings SET value = 'Тест; подстрока' WHERE key = 'restaurant_subtitle';\n");
        const auto scriptRes = db.executeSqlScript(trickySql);
        QVERIFY2(scriptRes.isOk(), qPrintable(scriptRes.error()));

        SqlReservationRepository resRepo(db);
        SqlGuestRepository guestRepo(db);

        // Имя существующего гостя НЕ перезаписывается словом «Гость» при новом заказе с тем же номером разного форматирования
        const QString foundBefore = resRepo.findGuestNameByPhone(QStringLiteral("8 (029) 655-12-34"));
        QCOMPARE(foundBefore, QStringLiteral("Алексей Ковалёв"));

        ReservationInfo walkInSamePhone;
        walkInSamePhone.guestName = QStringLiteral("Гость");
        walkInSamePhone.guestPhone = QStringLiteral("80296551234");
        walkInSamePhone.visitDate = refDate;
        walkInSamePhone.startMinutes = 14 * 60;
        walkInSamePhone.durationMinutes = 60;
        walkInSamePhone.partySize = 2;
        walkInSamePhone.tableId = 2;
        walkInSamePhone.channel = BookingChannel::WalkIn;
        walkInSamePhone.status = ReservationStatus::Seated;

        QString outCode1;
        const auto addSameRes = resRepo.insertReservation(walkInSamePhone, outCode1);
        QVERIFY2(addSameRes.isOk(), qPrintable(addSameRes.error()));
        QCOMPARE(resRepo.findGuestNameByPhone(QStringLiteral("+375296551234")),
                 QStringLiteral("Алексей Ковалёв"));

        // Анонимный Walk-in без телефона получает guest_id = NULL и не плодит мусор в таблице guests
        const int guestsBefore = static_cast<int>(guestRepo.getAllGuests().size());
        ReservationInfo anonWalkIn;
        anonWalkIn.guestName = QStringLiteral("Гость у стойки");
        anonWalkIn.guestPhone = QString{};
        anonWalkIn.visitDate = refDate;
        anonWalkIn.startMinutes = 12 * 60;
        anonWalkIn.durationMinutes = 60;
        anonWalkIn.partySize = 2;
        anonWalkIn.tableId = 6;
        anonWalkIn.channel = BookingChannel::WalkIn;
        anonWalkIn.status = ReservationStatus::Seated;

        QString outCode2;
        const auto anonRes = resRepo.insertReservation(anonWalkIn, outCode2);
        QVERIFY2(anonRes.isOk(), qPrintable(anonRes.error()));
        const ReservationInfo loadedAnon = resRepo.getReservationById(anonRes.value());
        QCOMPARE(loadedAnon.guestId, 0);
        QCOMPARE(static_cast<int>(guestRepo.getAllGuests().size()), guestsBefore);
    }

    void testRecommenderUndoSeatedAndBackupRotation() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString dbPath = tempDir.filePath(QStringLiteral("olkha_test.sqlite3"));

        Database db(QStringLiteral("test_flow_conn"));
        const QDate refDate(2026, 10, 29);
        QVERIFY(db.open(dbPath, true, refDate).isOk());

        // Проверяем ротацию бэкапов (максимум 3 копии при тесте)
        for (int i = 0; i < 5; ++i) {
            const auto bRes = db.createBackup(3);
            QVERIFY2(bRes.isOk(), qPrintable(bRes.error()));
            QTest::qWait(5);
        }
        QVERIFY(db.listBackups().size() <= 3);

        SqlTableRepository tableRepo(db);
        SqlDishRepository dishRepo(db);
        SqlReservationRepository resRepo(db);
        SqlWaitlistRepository wlRepo(db);
        SqlReviewRepository revRepo(db);
        SqlGuestRepository guestRepo(db);

        AvailabilityService avail(tableRepo, resRepo);
        TableRecommender tblRec(avail, revRepo);
        MenuComposer menuComp(dishRepo, revRepo);
        ReservationService resSvc(tableRepo, dishRepo, resRepo, wlRepo, avail, tblRec, &guestRepo);

        // Чёрный список блокирует создание бронирования
        GuestProfile blGuest = guestRepo.findGuestByPhone(QStringLiteral("+375296551234"));
        QVERIFY(blGuest.id > 0);
        blGuest.isBlacklisted = true;
        QVERIFY(guestRepo.saveGuest(blGuest).isOk());

        ReservationInfo blockedDraft;
        blockedDraft.guestName = blGuest.name;
        blockedDraft.guestPhone = blGuest.phone;
        blockedDraft.visitDate = refDate;
        blockedDraft.startMinutes = 15 * 60;
        blockedDraft.durationMinutes = 90;
        blockedDraft.partySize = 2;
        blockedDraft.tableId = 2;
        blockedDraft.channel = BookingChannel::Online;
        QVERIFY(!resSvc.createReservation(blockedDraft).isOk());

        // Снимаем чёрный список и проверяем восстановление отменённой Seated-посадки
        blGuest.isBlacklisted = false;
        QVERIFY(guestRepo.saveGuest(blGuest).isOk());

        // Бронь #1002 в демо-базе имеет статус Seated
        QCOMPARE(resRepo.getReservationById(1002).status, ReservationStatus::Seated);
        QVERIFY(resSvc.changeStatus(1002, ReservationStatus::Cancelled).isOk());
        QVERIFY(resSvc.restoreCancelled(1002, ReservationStatus::Seated).isOk());
        QCOMPARE(resRepo.getReservationById(1002).status, ReservationStatus::Seated);

        // Проверка восстановления базы данных из резервной копии
        const auto snapBefore = db.createBackup(5);
        QVERIFY2(snapBefore.isOk(), qPrintable(snapBefore.error()));
        const QString snapName = QFileInfo(snapBefore.value()).fileName();
        QVERIFY(dishRepo.softDeleteDish(2).isOk());
        QCOMPARE(static_cast<int>(dishRepo.getAllDishes(false).size()), 13);
        const auto restRes = db.restoreFromBackup(snapName);
        QVERIFY2(restRes.isOk(), qPrintable(restRes.error()));
        QCOMPARE(static_cast<int>(dishRepo.getAllDishes(false).size()), 14);
    }

    void testEmptyDatabaseFullWorkflow() {
        Database db(QStringLiteral("test_empty_db_conn"));
        const QDate refDate(2026, 10, 29);
        const auto openRes = db.open(QStringLiteral(":memory:"), /*seedDemoIfEmpty=*/false, refDate);
        QVERIFY2(openRes.isOk(), qPrintable(openRes.error()));

        SqlTableRepository tableRepo(db);
        SqlDishRepository dishRepo(db);
        SqlReservationRepository resRepo(db);
        SqlWaitlistRepository wlRepo(db);
        SqlReviewRepository revRepo(db);
        SqlGuestRepository guestRepo(db);
        SqlStaffRepository staffRepo(db);

        QCOMPARE(static_cast<int>(tableRepo.getAllTables().size()), 0);
        QCOMPARE(static_cast<int>(dishRepo.getAllDishes().size()), 0);
        QCOMPARE(static_cast<int>(resRepo.getReservationsByDate(refDate).size()), 0);
        QCOMPARE(static_cast<int>(wlRepo.getWaitlistByDate(refDate).size()), 0);
        QCOMPARE(static_cast<int>(revRepo.getReviews().size()), 0);
        QCOMPARE(static_cast<int>(guestRepo.getAllGuests().size()), 0);
        QVERIFY(staffRepo.getAllStaff().size() >= 2); // Default manager & hostess always created

        // Аналитика и расписание на абсолютно пустой БД не падают
        AnalyticsService analytics(wlRepo, revRepo);
        const auto summary = analytics.computePeriodSummary({}, {}, refDate, refDate, {});
        QCOMPARE(summary.onlineBookings + summary.walkInBookings, 0);
        QCOMPARE(summary.factRevenue.minor(), 0);

        // Добавление первого стола на пустой БД (где нет даже записей в zones) должно авто-создавать зону без ошибки FK
        TableInfo t;
        t.code = QStringLiteral("A1");
        t.zone = QStringLiteral("Основной зал");
        t.capacity = 4;
        t.shape = QStringLiteral("rect");
        t.planX = 0.5;
        t.planY = 0.5;
        const auto addTblRes = tableRepo.addTable(t);
        QVERIFY2(addTblRes.isOk(), qPrintable(addTblRes.error()));
        QCOMPARE(static_cast<int>(tableRepo.getAllTables().size()), 1);

        // Редактирование зоны стола на чистой БД (где новой зоны ещё нет) должно реально менять зону!
        TableInfo edited = tableRepo.getTableById(addTblRes.value());
        edited.zone = QStringLiteral("VIP-каминная");
        const auto updRes = tableRepo.updateTable(edited);
        QVERIFY2(updRes.isOk(), qPrintable(updRes.error()));
        QCOMPARE(tableRepo.getTableById(addTblRes.value()).zone, QStringLiteral("VIP-каминная"));
    }

    void testReservationEdgeCasesNoShowAndGuestLtvParity() {
        Database db(QStringLiteral("test_edges_conn"));
        const QDate refDate(2026, 10, 29);
        QVERIFY(db.open(QStringLiteral(":memory:"), true, refDate).isOk());

        PricingService::resetRuntimeParameters();
        ScheduleConfig::resetRuntimeHours();

        SqlTableRepository tableRepo(db);
        SqlDishRepository dishRepo(db);
        SqlReservationRepository resRepo(db);
        SqlWaitlistRepository wlRepo(db);
        SqlReviewRepository revRepo(db);
        SqlGuestRepository guestRepo(db);
        AvailabilityService avail(tableRepo, resRepo);
        TableRecommender tblRec(avail, revRepo);
        ReservationService resSvc(tableRepo, dishRepo, resRepo, wlRepo, avail, tblRec, &guestRepo);

        // 1. Проверка LTV гостя: бронь #1001 Алексея Ковалёва (162 BYN онлайн -5% = 153.90 BYN)
        const GuestProfile alex = guestRepo.findGuestByPhone(QStringLiteral("+375296551234"));
        QVERIFY(alex.id > 0);
        const GuestProfile alexById = guestRepo.getGuestById(alex.id);
        QCOMPARE(alex.totalSpent.minor(), 15390);
        QCOMPARE(alexById.totalSpent.minor(), 15390);

        // 2. Проверка LTV при минимальном депозите VIP-стола V1 (150 BYN) без предзаказа
        ReservationInfo vipOnly;
        vipOnly.guestName = QStringLiteral("Сергей Тестов");
        vipOnly.guestPhone = QStringLiteral("+375 (29) 777-00-11");
        vipOnly.visitDate = refDate;
        vipOnly.startMinutes = 12 * 60;
        vipOnly.durationMinutes = 90;
        vipOnly.partySize = 4;
        vipOnly.tableId = 9; // V1, minDeposit = 150 BYN
        vipOnly.channel = BookingChannel::Online;
        const auto vipRes = resSvc.createReservation(vipOnly);
        QVERIFY2(vipRes.isOk(), qPrintable(vipRes.error()));
        const GuestProfile sergey = guestRepo.findGuestByPhone(QStringLiteral("+375297770011"));
        QCOMPARE(sergey.totalSpent.minor(), 15000);

        // 3. Длительность > 300 мин отклоняется чистой ошибкой валидации
        ReservationInfo tooLong = vipOnly;
        tooLong.tableId = 2;
        tooLong.startMinutes = 13 * 60;
        tooLong.durationMinutes = 360;
        const auto longRes = resSvc.createReservation(tooLong);
        QVERIFY(!longRes.isOk());
        QVERIFY(!resSvc.reschedule(vipRes.value().id, 9, refDate, 12 * 60, 360).isOk());

        // 4. Стоп-листованное блюдо в предзаказе отклоняется
        QVERIFY(dishRepo.softDeleteDish(3).isOk());
        ReservationInfo stopDishDraft = vipOnly;
        stopDishDraft.tableId = 2;
        stopDishDraft.startMinutes = 13 * 60;
        stopDishDraft.durationMinutes = 90;
        stopDishDraft.preorder = {PreorderItem{3, QStringLiteral("Снятое"), Money::fromMajor(20.0), 1}};
        QVERIFY(!resSvc.createReservation(stopDishDraft).isOk());

        // 5. Неявка (No-show) отменяет бронь и увеличивает счётчик noShowCount у гостя
        const int noShowBefore = guestRepo.getGuestById(sergey.id).noShowCount;
        const auto nsRes = resSvc.markNoShow(vipRes.value().id);
        QVERIFY2(nsRes.isOk(), qPrintable(nsRes.error()));
        QCOMPARE(resRepo.getReservationById(vipRes.value().id).status, ReservationStatus::Cancelled);
        QCOMPARE(guestRepo.getGuestById(sergey.id).noShowCount, noShowBefore + 1);

        // 6. Стол с активной бронью #1002 (V1) нельзя удалить; после снятия активных броней стол удаляется,
        //    а восстановление отменённой брони или перенос на скрытый стол отклоняются
        QVERIFY(!tableRepo.softDeleteTable(9).isOk());
        QVERIFY(resSvc.changeStatus(1002, ReservationStatus::Cancelled).isOk());
        QVERIFY2(tableRepo.softDeleteTable(9).isOk(), "Table 9 should soft-delete after active visits are cancelled");
        QVERIFY(!resSvc.restoreCancelled(vipRes.value().id, ReservationStatus::Confirmed).isOk());
        const auto badResched = resSvc.reschedule(1001, 9, refDate, 19 * 60, 120);
        QVERIFY(!badResched.isOk());
        QVERIFY2(badResched.error().contains(QStringLiteral("выведен из зала")),
                 qPrintable(badResched.error()));
        QVERIFY(!badResched.error().contains(QStringLiteral("вмещает")));

        // 7. Лист ожидания, добавленный на поздний час ночной смены, отклоняется при сужении часов работы
        ScheduleConfig::setRuntimeHours(10 * 60, 25 * 60);
        WaitlistInfo lateWl;
        lateWl.guestName = QStringLiteral("Ночной Гость");
        lateWl.guestPhone = QStringLiteral("+375291230000");
        lateWl.visitDate = refDate;
        lateWl.preferredMinutes = 23 * 60 + 30; // 23:30 валидно для 10:00..01:00 (+1)
        lateWl.partySize = 2;
        const auto wlId = wlRepo.addWaitlist(lateWl);
        QVERIFY(wlId.isOk());
        ScheduleConfig::resetRuntimeHours(); // сужаем смену до 10:00..23:00
        QVERIFY(!resSvc.seatFromWaitlist(wlId.value(), 0).isOk());

        // 8. mapDish корректно читает поле course из БД
        const DishInfo soup = dishRepo.getDishById(4);
        QCOMPARE(soup.course, Course::Soup);

        // 9. ReservationService всегда фиксирует авторитетную цену блюда из БД (игнорируя поддельный unitPrice=1)
        const DishInfo steak = dishRepo.getDishById(5);
        QVERIFY(steak.id == 5 && steak.isActive && steak.price.minor() > 100);
        ReservationInfo tamperedDraft;
        tamperedDraft.guestName = QStringLiteral("Тест Цены");
        tamperedDraft.guestPhone = QStringLiteral("+375291002030");
        tamperedDraft.visitDate = refDate;
        tamperedDraft.startMinutes = 14 * 60;
        tamperedDraft.durationMinutes = 90;
        tamperedDraft.partySize = 2;
        tamperedDraft.tableId = 2;
        tamperedDraft.channel = BookingChannel::WalkIn;
        tamperedDraft.preorder = {PreorderItem{5, QStringLiteral("Фейк"), Money::fromMinor(1), 2}};
        const auto authPriceRes = resSvc.createReservation(tamperedDraft);
        QVERIFY2(authPriceRes.isOk(), qPrintable(authPriceRes.error()));
        const ReservationInfo storedAuth = resRepo.getReservationById(authPriceRes.value().id);
        QCOMPARE(storedAuth.preorder.size(), size_t(1));
        QCOMPARE(storedAuth.preorder.front().unitPrice.minor(), steak.price.minor());
        QCOMPARE(storedAuth.preorder.front().dishName, steak.name);
    }

    void testInactiveStaffPinCollisionAndCorruptBackupRollback() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString dbPath = tempDir.filePath(QStringLiteral("olkha_sec.sqlite3"));

        Database db(QStringLiteral("test_sec_conn"));
        QVERIFY(db.open(dbPath, true, QDate(2026, 10, 29)).isOk());

        SqlStaffRepository staffRepo(db);
        const StaffUser hst = staffRepo.authenticateByPin(QStringLiteral("1111"));
        QVERIFY(hst.id > 0);
        QVERIFY(staffRepo.setStaffActive(hst.id, false).isOk());

        // Нельзя создать нового сотрудника или поменять PIN на PIN неактивного сотрудника ("1111")
        // и нельзя создать 6-значный PIN, начинающийся с существующего 4-значного PIN ("111199" / "000099")
        QVERIFY(!staffRepo.addStaff(QStringLiteral("Дубликат"), StaffRole::Hostess, QStringLiteral("1111")).isOk());
        QVERIFY(!staffRepo.updateStaffPin(1, QStringLiteral("1111")).isOk());
        QVERIFY(!staffRepo.addStaff(QStringLiteral("Префикс1"), StaffRole::Hostess, QStringLiteral("111199")).isOk());
        QVERIFY(!staffRepo.addStaff(QStringLiteral("Префикс2"), StaffRole::Hostess, QStringLiteral("000099")).isOk());
        QVERIFY(!staffRepo.updateStaffPin(hst.id, QStringLiteral("000088")).isOk());

        // Деактивация уже неактивного второго менеджера не должна ложно жаловаться на последнего менеджера
        const auto mgr2Res = staffRepo.addStaff(QStringLiteral("Второй Менеджер"), StaffRole::Manager, QStringLiteral("5678"));
        QVERIFY2(mgr2Res.isOk(), qPrintable(mgr2Res.error()));
        QVERIFY(staffRepo.setStaffActive(mgr2Res.value(), false).isOk());
        QVERIFY(staffRepo.setStaffActive(mgr2Res.value(), false).isOk());
        QVERIFY(!staffRepo.setStaffActive(1, false).isOk()); // последний активный менеджер защищён

        // Подкладываем повреждённый (не-SQLite) файл с ВАЛИДНЫМ именем бэкапа (чтобы реально сработал PRAGMA integrity_check!)
        const QDir bDir(QFileInfo(dbPath).absolutePath() + QStringLiteral("/backups"));
        QVERIFY(bDir.mkpath(QStringLiteral(".")));
        const QString corruptName = QStringLiteral("olkha_backup_20261029_000001_000.db");
        const QString corruptFile = bDir.filePath(corruptName);
        {
            QFile f(corruptFile);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("NOT A VALID SQLITE DATABASE AT ALL!");
        }
        const auto badRestore = db.restoreFromBackup(corruptName);
        QVERIFY(!badRestore.isOk());
        QVERIFY2(badRestore.error().contains(QStringLiteral("повреждён")), qPrintable(badRestore.error()));

        // Живая БД должна остаться полностью рабочей и неповреждённой
        QVERIFY(db.isOpen());
        SqlTableRepository tableRepo(db);
        QCOMPARE(static_cast<int>(tableRepo.getAllTables().size()), 12);

        // Подкладываем валидный SQLite-файл с валидным именем бэкапа, но без таблиц Ольхи
        const QString wrongSchemaName = QStringLiteral("olkha_backup_20261029_000002_000.db");
        const QString wrongSchemaFile = bDir.filePath(wrongSchemaName);
        {
            QSqlDatabase tmp = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("wrong_schema_maker"));
            tmp.setDatabaseName(wrongSchemaFile);
            QVERIFY(tmp.open());
            QSqlQuery q(tmp);
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE unrelated (id INTEGER PRIMARY KEY);")));
            tmp.close();
        }
        QSqlDatabase::removeDatabase(QStringLiteral("wrong_schema_maker"));

        const auto wrongRestore = db.restoreFromBackup(wrongSchemaName);
        QVERIFY(!wrongRestore.isOk());
        QVERIFY2(wrongRestore.error().contains(QStringLiteral("повреждён")), qPrintable(wrongRestore.error()));
        QCOMPARE(static_cast<int>(tableRepo.getAllTables().size()), 12);

        // Проверка восстановления САМОЙ СТАРОЙ (10-й) копии, когда в backups/ уже >= 10 файлов
        QFile::remove(corruptFile);
        QFile::remove(wrongSchemaFile);
        const auto oldestSnap = db.createBackup(20);
        QVERIFY2(oldestSnap.isOk(), qPrintable(oldestSnap.error()));
        const QString oldestName = QFileInfo(oldestSnap.value()).fileName();

        SqlDishRepository dishRepo(db);
        QVERIFY(dishRepo.softDeleteDish(2).isOk());
        QCOMPARE(static_cast<int>(dishRepo.getAllDishes(false).size()), 13);

        for (int i = 0; i < 10; ++i) {
            QTest::qWait(5);
            QVERIFY(db.createBackup(20).isOk());
        }
        const auto restoreOldest = db.restoreFromBackup(oldestName);
        QVERIFY2(restoreOldest.isOk(), qPrintable(restoreOldest.error()));
        QCOMPARE(static_cast<int>(dishRepo.getAllDishes(false).size()), 14);
    }

    void testUpdatePreorderAndResetDemoDataForDate() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString dbPath = tempDir.filePath(QStringLiteral("olkha_boost.db"));

        Database db(QStringLiteral("test_boost_data_conn"));
        const QDate initialDate(2026, 10, 29);
        QVERIFY(db.open(dbPath, true, initialDate, false).isOk());

        SqlTableRepository tableRepo(db);
        SqlDishRepository dishRepo(db);
        SqlReservationRepository resRepo(db);
        SqlWaitlistRepository wlRepo(db);
        SqlReviewRepository revRepo(db);
        SqlGuestRepository guestRepo(db);
        SqlStaffRepository staffRepo(db);
        SqlAuditRepository auditRepo(db);

        AvailabilityService avail(tableRepo, resRepo);
        TableRecommender tblRec(avail, revRepo);
        ReservationService resSvc(tableRepo, dishRepo, resRepo, wlRepo, avail, tblRec, &guestRepo);

        // 1. Поиск брони по booking_code (регистронезависимо)
        const ReservationInfo byCode = resRepo.getReservationByBookingCode(QStringLiteral("bk-1002"));
        QCOMPARE(byCode.id, 1002);
        QCOMPARE(byCode.tableCode, QStringLiteral("V1"));
        QCOMPARE(resRepo.getReservationByBookingCode(QStringLiteral("BK-9999")).id, 0);

        // 2. Прямое обновление предзаказа в репозитории с объединением дубликатов dishId
        const auto directUpd = resRepo.updatePreorder(1003, {
            PreorderItem{1, QStringLiteral("Тартар"), Money::fromMinor(3200), 2},
            PreorderItem{1, QStringLiteral("Тартар"), Money::fromMinor(3200), 3},
            PreorderItem{7, QStringLiteral("Драники"), Money::fromMinor(3400), 1}
        });
        QVERIFY2(directUpd.isOk(), qPrintable(directUpd.error()));
        const ReservationInfo r1003After = resRepo.getReservationById(1003);
        QCOMPARE(static_cast<int>(r1003After.preorder.size()), 2);
        QCOMPARE(r1003After.preorder[0].dishId, 1);
        QCOMPARE(r1003After.preorder[0].quantity, 5);
        QCOMPARE(r1003After.preorder[1].dishId, 7);
        QCOMPARE(r1003After.preorder[1].quantity, 1);

        // 3. ReservationService::updatePreorder фиксирует актуальную цену из БД, объединяет дубликаты и режет стоп-лист
        const DishInfo steak = dishRepo.getDishById(5);
        QVERIFY(steak.id == 5 && steak.price.minor() == 7800);
        const auto svcUpd = resSvc.updatePreorder(1001, {
            PreorderItem{5, QStringLiteral("Поддельное"), Money::fromMinor(1), 1},
            PreorderItem{5, QStringLiteral("Поддельное"), Money::fromMinor(2), 2}
        });
        QVERIFY2(svcUpd.isOk(), qPrintable(svcUpd.error()));
        const ReservationInfo r1001After = resRepo.getReservationById(1001);
        QCOMPARE(static_cast<int>(r1001After.preorder.size()), 1);
        QCOMPARE(r1001After.preorder.front().quantity, 3);
        QCOMPARE(r1001After.preorder.front().unitPrice.minor(), 7800);
        QCOMPARE(r1001After.preorder.front().dishName, steak.name);

        // Очистка предзаказа разрешена
        QVERIFY(resSvc.updatePreorder(1001, {}).isOk());
        QVERIFY(resRepo.getReservationById(1001).preorder.empty());

        // Стоп-лист отклоняется
        QVERIFY(dishRepo.softDeleteDish(3).isOk());
        QVERIFY(!resSvc.updatePreorder(1001, {PreorderItem{3, QStringLiteral("Суп"), Money::fromMinor(2100), 1}}).isOk());

        // Завершённые и отменённые брони нельзя редактировать
        QVERIFY(resSvc.changeStatus(1002, ReservationStatus::Completed).isOk());
        QVERIFY(!resSvc.updatePreorder(1002, {PreorderItem{1, QStringLiteral("Тартар"), Money::fromMinor(3200), 1}}).isOk());
        QVERIFY(!resRepo.updatePreorder(1002, {PreorderItem{1, QStringLiteral("Тартар"), Money::fromMinor(3200), 1}}).isOk());

        QVERIFY(resSvc.changeStatus(1004, ReservationStatus::Cancelled).isOk());
        QVERIFY(!resSvc.updatePreorder(1004, {PreorderItem{1, QStringLiteral("Тартар"), Money::fromMinor(3200), 1}}).isOk());
        QVERIFY(!resSvc.updatePreorder(99999, {}).isOk());

        // 4. Database::resetDemoDataForDate создаёт страховочный бэкап, переносит демо-смену на новую дату,
        //    восстанавливает меню и сохраняет staff_users и audit_log!
        QVERIFY(staffRepo.addStaff(QStringLiteral("Дарья С."), StaffRole::Hostess, QStringLiteral("2580")).isOk());
        QVERIFY(staffRepo.updateStaffPin(1, QStringLiteral("918273")).isOk());
        auditRepo.appendLog(QStringLiteral("Максим В."), StaffRole::Manager,
                            QStringLiteral("Тестовое событие"), QStringLiteral("system"),
                            QStringLiteral("1"), QStringLiteral("До сброса"));
        const int backupsBefore = db.listBackups().size();

        const QDate freshDate(2026, 12, 20);
        const auto resetRes = db.resetDemoDataForDate(freshDate);
        QVERIFY2(resetRes.isOk(), qPrintable(resetRes.error()));

        // Создан страховочный бэкап
        QVERIFY(db.listBackups().size() >= backupsBefore + 1);
        // Демо-данные на новой дате, старая дата очищена, все 14 блюд активны
        QCOMPARE(static_cast<int>(resRepo.getReservationsByDate(initialDate).size()), 0);
        QCOMPARE(static_cast<int>(resRepo.getReservationsByDate(freshDate).size()), 4);
        QCOMPARE(static_cast<int>(wlRepo.getWaitlistByDate(freshDate).size()), 1);
        QCOMPARE(static_cast<int>(dishRepo.getAllDishes(false).size()), 14);
        QCOMPARE(static_cast<int>(tableRepo.getAllTables().size()), 12);
        // Нормализация телефонов гостей выполнена
        QCOMPARE(guestRepo.findGuestByPhone(QStringLiteral("80296551234")).name, QStringLiteral("Алексей Ковалёв"));
        // Сотрудники, кастомный PIN управляющего и журнал аудита сохранены!
        QCOMPARE(staffRepo.authenticateByPin(QStringLiteral("918273")).id, 1);
        QVERIFY(staffRepo.authenticateByPin(QStringLiteral("2580")).id > 0);
        QVERIFY(!auditRepo.getRecentLogs(10).empty());

        // Целостность внешних ключей после сброса
        QSqlQuery fkCheck(db.connection());
        QVERIFY(fkCheck.exec(QStringLiteral("PRAGMA foreign_key_check;")));
        QVERIFY(!fkCheck.next());
    }

    void testLegacyV3FloorLayoutAutoUpgradePreservesCustomLayout() {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString dbPath = tempDir.filePath(QStringLiteral("legacy_v3.sqlite3"));

        {
            Database db(QStringLiteral("test_legacy_v3_seed"));
            QVERIFY(db.open(dbPath, true, QDate(2026, 10, 29), false).isOk());
            QCOMPARE(db.schemaVersion(), 3);

            // Имитируем старые координаты v2/v3 до архитектурной полировки
            QVERIFY(db.executeSqlScript(QStringLiteral(
                "UPDATE dining_tables SET plan_x = 0.14, plan_y = 0.52, width_ratio = 0.19, height_ratio = 0.20 WHERE id = 5;"
                "UPDATE dining_tables SET plan_x = 0.14, plan_y = 0.84, width_ratio = 0.20, height_ratio = 0.21 WHERE id = 9;"
                "UPDATE dining_tables SET plan_x = 0.62, plan_y = 0.84, width_ratio = 0.19, height_ratio = 0.20 WHERE id = 11;"
                "UPDATE dining_tables SET plan_x = 0.87, plan_y = 0.84, width_ratio = 0.16, height_ratio = 0.19 WHERE id = 12;")).isOk());
            db.close();
        }

        // Повторное открытие должно неразрушающе перенести 12 базовых столов в новую планировку, сохранив схему v3
        {
            Database db(QStringLiteral("test_legacy_v3_reopen"));
            QVERIFY(db.open(dbPath, true, QDate(2026, 10, 29), false).isOk());
            QCOMPARE(db.schemaVersion(), 3);
            SqlTableRepository tableRepo(db);
            const TableInfo m1 = tableRepo.getTableById(5);
            const TableInfo v1 = tableRepo.getTableById(9);
            const TableInfo m4 = tableRepo.getTableById(11);
            const TableInfo b2 = tableRepo.getTableById(12);
            QVERIFY(qAbs(m1.planX - 0.365) < 0.002);
            QVERIFY(qAbs(v1.planX - 0.138) < 0.002);
            QVERIFY(qAbs(m4.planX - 0.112) < 0.002 && qAbs(m4.planY - 0.506) < 0.002);
            QVERIFY(qAbs(b2.planX - 0.854) < 0.002 && qAbs(b2.planY - 0.703) < 0.002);

            // Пользовательская расстановка (после перемещения в Конструкторе) НЕ перезаписывается!
            QVERIFY(tableRepo.updateTablePosition(5, 0.48, 0.47).isOk());
            db.close();
        }

        {
            Database db(QStringLiteral("test_legacy_v3_custom"));
            QVERIFY(db.open(dbPath, true, QDate(2026, 10, 29), false).isOk());
            SqlTableRepository tableRepo(db);
            const TableInfo m1 = tableRepo.getTableById(5);
            QVERIFY(qAbs(m1.planX - 0.48) < 0.002 && qAbs(m1.planY - 0.47) < 0.002);
        }
    }
};

QTEST_MAIN(TestData)
#include "tst_data.moc"
