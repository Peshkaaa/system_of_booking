#include "core/domain/Entities.hpp"
#include "core/services/AnalyticsService.hpp"
#include "core/services/DaySchedule.hpp"
#include "core/services/PricingService.hpp"
#include "core/services/RecommendationServices.hpp"
#include <QtTest>
#include <limits>

using namespace Olkha;

class TestCore : public QObject {
    Q_OBJECT

private slots:
    void testMoneyArithmeticSafetyAndCurrency() {
        Money::setDefaultCurrency(QStringLiteral("BYN"));
        const Money a = Money::fromMajor(34.00);
        const Money b = Money::fromMajor(19.00);
        QCOMPARE(a.minor(), 3400);
        QCOMPARE((a + b * 2).minor(), 7200);
        QCOMPARE(a.format(), QStringLiteral("34.00 BYN"));

        // 162.00 BYN со скидкой 5% = 153.90 BYN
        const Money raw = Money::fromMajor(162.00);
        const Money disc = raw.withDiscountPercent(5);
        QCOMPARE(disc.minor(), 15390);

        // Защита от NaN / Inf / переполнения
        QCOMPARE(Money::fromMajor(std::numeric_limits<double>::quiet_NaN()).minor(), 0);
        QCOMPARE(Money::fromMajor(std::numeric_limits<double>::infinity()).minor(), 0);
        QCOMPARE(Money::fromMajor(1e15).minor(), static_cast<qint64>(Money::MAX_SAFE_MAJOR * 100.0));
        QCOMPARE(Money::fromMajor(-1e15).minor(), -static_cast<qint64>(Money::MAX_SAFE_MAJOR * 100.0));

        // Динамическая валюта
        Money::setDefaultCurrency(QStringLiteral("USD"));
        QCOMPARE(a.format(), QStringLiteral("34.00 USD"));
        Money::setDefaultCurrency(QStringLiteral("BYN"));
    }

    void testPhoneNormalizationUtils() {
        QCOMPARE(PhoneUtils::normalizePhone(QStringLiteral("+375 (29) 655-12-34")),
                 QStringLiteral("+375296551234"));
        QCOMPARE(PhoneUtils::normalizePhone(QStringLiteral("8 (029) 655 12 34")),
                 QStringLiteral("+375296551234"));
        QCOMPARE(PhoneUtils::normalizePhone(QStringLiteral("375447778899")),
                 QStringLiteral("+375447778899"));
        QCOMPARE(PhoneUtils::formatDisplayPhone(QStringLiteral("80296551234")),
                 QStringLiteral("+375 (29) 655-12-34"));
        QVERIFY(PhoneUtils::normalizePhone(QStringLiteral("")).isEmpty());
    }

    void testTimeRangeAndOvernightHours() {
        ScheduleConfig::resetRuntimeHours();
        const QDate d(2026, 10, 29);
        // [19:00, 20:30) и [20:30, 22:00) соприкасаются, но НЕ пересекаются
        const TimeRange r1 = TimeRange::fromDateAndMinutes(d, 19 * 60, 90);
        const TimeRange r2 = TimeRange::fromDateAndMinutes(d, 20 * 60 + 30, 90);
        const TimeRange r3 = TimeRange::fromDateAndMinutes(d, 20 * 60, 60);

        QVERIFY(!r1.overlaps(r2));
        QVERIFY(r1.overlaps(r3));
        QCOMPARE(r1.formatInterval(), QStringLiteral("19:00–20:30"));

        // Ночная смена 12:00..02:00 (+1) = 720..1560 (28 слотов по 30 мин)
        ScheduleConfig::setRuntimeHours(12 * 60, 26 * 60);
        QCOMPARE(ScheduleConfig::openMinutes(), 720);
        QCOMPARE(ScheduleConfig::closeMinutes(), 1560);
        QCOMPARE(ScheduleConfig::slotsCount(), 28);
        QCOMPARE(ScheduleConfig::formatMinutes(1560, true), QStringLiteral("02:00 (+1)"));

        const TimeRange lateVisit = TimeRange::fromDateAndMinutes(d, 23 * 60 + 30, 120);
        QCOMPARE(lateVisit.formatInterval(), QStringLiteral("23:30–01:30 (+1)"));
        ScheduleConfig::resetRuntimeHours();
    }

    void testStatusTransitionsStrictMachine() {
        QVERIFY(canTransitionStatus(ReservationStatus::Confirmed, ReservationStatus::Seated));
        QVERIFY(canTransitionStatus(ReservationStatus::Confirmed, ReservationStatus::Cancelled));
        QVERIFY(canTransitionStatus(ReservationStatus::Seated,    ReservationStatus::Completed));
        QVERIFY(canTransitionStatus(ReservationStatus::Seated,    ReservationStatus::Cancelled));
        QVERIFY(canTransitionStatus(ReservationStatus::Cancelled, ReservationStatus::Confirmed));

        QVERIFY(!canTransitionStatus(ReservationStatus::Seated,    ReservationStatus::Confirmed));
        QVERIFY(!canTransitionStatus(ReservationStatus::Completed, ReservationStatus::Seated));
        QVERIFY(!canTransitionStatus(ReservationStatus::Completed, ReservationStatus::Confirmed));
        QVERIFY(!canTransitionStatus(ReservationStatus::Completed, ReservationStatus::Cancelled));
        QVERIFY(!canTransitionStatus(ReservationStatus::Cancelled, ReservationStatus::Seated));
    }

    void testDayScheduleInMemoryCalculations() {
        ScheduleConfig::resetRuntimeHours();
        const QDate d(2026, 10, 29);
        TableInfo t1;
        t1.id = 1;
        t1.code = QStringLiteral("W1");
        t1.capacity = 2;

        ReservationInfo res;
        res.id = 1001;
        res.bookingCode = QStringLiteral("BK-1001");
        res.guestName = QStringLiteral("Алексей Ковалёв");
        res.tableId = 1;
        res.visitDate = d;
        res.startMinutes = 19 * 60 + 30; // 19:30
        res.durationMinutes = 90;        // до 21:00
        res.status = ReservationStatus::Confirmed;

        DaySchedule sched(d, {t1}, {res});

        // Свободно с 17:00 до 19:30 = 150 минут (2.5 ч)
        QCOMPARE(sched.freeMinutesFrom(1, 17 * 60), 150);
        QVERIFY(sched.isTableAvailable(1, 18 * 60, 90));
        QVERIFY(!sched.isTableAvailable(1, 18 * 60, 120));
        QCOMPARE(sched.occupancyStatus(1, 19 * 60 + 30, 60), TableOccupancy::Booked);
        QCOMPARE(sched.activeGuestBadge(1, 19 * 60 + 30, 60), QStringLiteral("19:30 Алексей"));

        const auto slots26 = sched.halfHourSlotsForTable(1);
        QCOMPARE(static_cast<int>(slots26.size()), 26);
    }

    void testUnifiedRevenueFormula() {
        PricingService::resetRuntimeParameters();
        TableInfo vipTable;
        vipTable.id = 9;
        vipTable.minDeposit = Money::fromMajor(150.00);

        ReservationInfo rWithDepositOnly;
        rWithDepositOnly.id = 1;
        rWithDepositOnly.partySize = 4;
        rWithDepositOnly.channel = BookingChannel::Online;
        rWithDepositOnly.status = ReservationStatus::Confirmed;

        QCOMPARE(PricingService::calculateFactBookingRevenue(rWithDepositOnly, vipTable).minor(), 15000);
        QCOMPARE(PricingService::calculateForecastExtraRevenue(rWithDepositOnly, vipTable).minor(), 0);

        TableInfo regTable;
        regTable.id = 1;
        regTable.minDeposit = Money::fromMinor(0);

        ReservationInfo rWalkIn;
        rWalkIn.id = 2;
        rWalkIn.partySize = 3;
        rWalkIn.channel = BookingChannel::WalkIn;
        rWalkIn.status = ReservationStatus::Seated;

        QCOMPARE(PricingService::calculateFactBookingRevenue(rWalkIn, regTable).minor(), 0);
        QCOMPARE(PricingService::calculateForecastExtraRevenue(rWalkIn, regTable).minor(), 13500);
    }

    void testRussianPluralization() {
        QCOMPARE(TextUtils::formatCountRu(0, "группа", "группы", "групп"), QStringLiteral("0 групп"));
        QCOMPARE(TextUtils::formatCountRu(1, "группа", "группы", "групп"), QStringLiteral("1 группа"));
        QCOMPARE(TextUtils::formatCountRu(2, "группа", "группы", "групп"), QStringLiteral("2 группы"));
        QCOMPARE(TextUtils::formatCountRu(5, "группа", "группы", "групп"), QStringLiteral("5 групп"));
        QCOMPARE(TextUtils::formatCountRu(11, "группа", "группы", "групп"), QStringLiteral("11 групп"));
        QCOMPARE(TextUtils::formatCountRu(21, "группа", "группы", "групп"), QStringLiteral("21 группа"));
        QCOMPARE(TextUtils::formatCountRu(24, "стол", "стола", "столов"), QStringLiteral("24 стола"));
    }

    void testMoneyExactFormattingAndNegativeRounding() {
        Money::setDefaultCurrency(QStringLiteral("BYN"));
        QCOMPARE(Money::fromMinor(0).format(), QStringLiteral("0.00 BYN"));
        QCOMPARE(Money::fromMinor(-50).format(), QStringLiteral("-0.50 BYN"));
        QCOMPARE(Money::fromMinor(-5).format(), QStringLiteral("-0.05 BYN"));
        QCOMPARE(Money::fromMinor(123456789012345LL).format(), QStringLiteral("1234567890123.45 BYN"));
        QCOMPARE(Money::fromMinor(-123456789012345LL).format(), QStringLiteral("-1234567890123.45 BYN"));

        // Симметричное округление скидки для отрицательных сумм
        QCOMPARE(Money::fromMinor(-100).withDiscountPercent(5).minor(), -95);
        QCOMPARE(Money::fromMinor(-1).withDiscountPercent(50).minor(),
                 -Money::fromMinor(1).withDiscountPercent(50).minor());
    }

    void testOvernightPostMidnightTimeRangeAndHourlyLoad() {
        ScheduleConfig::resetRuntimeHours();
        QCOMPARE(ScheduleConfig::parseTimeToMinutes(QStringLiteral("24:00")), 1440);
        QCOMPARE(ScheduleConfig::parseTimeToMinutes(QStringLiteral("00:00")), 0);
        QCOMPARE(ScheduleConfig::parseTimeToMinutes(QStringLiteral("02:00 (+1)")), 1560);
        QCOMPARE(ScheduleConfig::parseTimeToMinutes(QStringLiteral("bad")), 1140);
        QCOMPARE(ScheduleConfig::parseTimeToMinutes(QStringLiteral("bad"), -1), -1);

        ScheduleConfig::setRuntimeHours(12 * 60, 26 * 60); // 12:00 .. 02:00 (+1)
        const QDate d(2026, 10, 29);
        const TimeRange postMidnight = TimeRange::fromDateAndMinutes(d, 24 * 60 + 30, 90);
        QCOMPARE(postMidnight.startMinutes(), 1470);
        QCOMPARE(postMidnight.endMinutes(), 1560);
        QCOMPARE(postMidnight.formatInterval(), QStringLiteral("00:30 (+1)–02:00 (+1)"));

        TableInfo t1;
        t1.id = 1;
        t1.code = QStringLiteral("V1");
        t1.capacity = 4;

        ReservationInfo completedDay;
        completedDay.id = 1;
        completedDay.tableId = 1;
        completedDay.visitDate = d;
        completedDay.startMinutes = 13 * 60;
        completedDay.durationMinutes = 60;
        completedDay.status = ReservationStatus::Completed;

        ReservationInfo nightVisit;
        nightVisit.id = 2;
        nightVisit.tableId = 1;
        nightVisit.visitDate = d;
        nightVisit.startMinutes = 24 * 60 + 30;
        nightVisit.durationMinutes = 90;
        nightVisit.status = ReservationStatus::Confirmed;

        ReservationInfo cancelledVisit;
        cancelledVisit.id = 3;
        cancelledVisit.tableId = 1;
        cancelledVisit.visitDate = d;
        cancelledVisit.startMinutes = 15 * 60;
        cancelledVisit.durationMinutes = 60;
        cancelledVisit.status = ReservationStatus::Cancelled;

        DaySchedule sched(d, {t1}, {completedDay, nightVisit, cancelledVisit});
        const auto hourly = sched.hourlyOccupiedTablesCount();
        auto occAt = [&](int h) {
            for (const auto& pt : hourly) {
                if (pt.hour == h) return pt.occupiedTables;
            }
            return -1;
        };
        QCOMPARE(occAt(13), 1); // Completed учитывается
        QCOMPARE(occAt(15), 0); // Cancelled не учитывается
        QCOMPARE(occAt(24), 1); // 00:00 (+1)
        QCOMPARE(occAt(25), 1); // 01:00 (+1)
        ScheduleConfig::resetRuntimeHours();
    }

    void testAnalyticsSoftDeletedTableAndReportInjectionSafety() {
        PricingService::resetRuntimeParameters();
        ScheduleConfig::resetRuntimeHours();
        Money::setDefaultCurrency(QStringLiteral("BYN"));

        struct MockWaitlistRepo : IWaitlistRepository {
            std::vector<WaitlistInfo> getAllWaitlist() const override { return {}; }
            WaitlistInfo getWaitlistById(int) const override { return {}; }
            Result<int> addWaitlist(const WaitlistInfo&) override { return Result<int>::err("na"); }
            StatusResult removeWaitlist(int) override { return StatusResult::err("na"); }
        } wlRepo;

        struct MockRevRepo : IReviewRepository {
            std::vector<ReviewInfo> getReviews(int, int) const override { return {}; }
            Result<int> addReview(const ReviewInfo&) override { return Result<int>::err("na"); }
            StatusResult updateManagerReply(int, const QString&) override { return StatusResult::err("na"); }
            StatusResult deleteReview(int) override { return StatusResult::err("na"); }
            QMap<int, double> getAverageRatingsByTable() const override { return {}; }
            QMap<int, double> getAverageRatingsByDish() const override { return {}; }
            double getOverallAverageRating() const override { return 0.0; }
            int getTotalReviewsCount() const override { return 0; }
        } revRepo;

        TableInfo activeTbl;
        activeTbl.id = 1;
        activeTbl.code = QStringLiteral("W1");
        activeTbl.zone = QStringLiteral("Панорамные окна");
        activeTbl.capacity = 2;

        TableInfo deletedVip;
        deletedVip.id = 99;
        deletedVip.code = QStringLiteral("V9");
        deletedVip.zone = QStringLiteral("VIP-каминная");
        deletedVip.capacity = 6;
        deletedVip.minDeposit = Money::fromMajor(150.0);
        deletedVip.isActive = false;

        ReservationInfo r;
        r.id = 500;
        r.bookingCode = QStringLiteral("BK-500");
        r.guestName = QStringLiteral("Иван %1 %2 %17 <script>");
        r.guestPhone = QStringLiteral("+375 (29) 111-22-33");
        r.visitDate = QDate(2026, 10, 29);
        r.startMinutes = 19 * 60;
        r.durationMinutes = 120;
        r.partySize = 4;
        r.tableId = 99;
        r.tableCode = QStringLiteral("V9");
        r.tableZone = QStringLiteral("VIP-каминная");
        r.channel = BookingChannel::Online;
        r.status = ReservationStatus::Completed;
        r.preorder.push_back(PreorderItem{1, QStringLiteral("Тартар %1"), Money::fromMajor(40.0), 1});

        AnalyticsService analytics(wlRepo, revRepo);
        const DailyAnalyticsSummary summary = analytics.computePeriodSummary(
            {activeTbl},
            {r},
            QDate(2026, 10, 29),
            QDate(2026, 10, 29),
            {activeTbl, deletedVip});

        // Факт по депозиту (150 BYN > 38 BYN предзаказа со скидкой) должен сохраниться!
        QCOMPARE(summary.factRevenue.minor(), 15000);
        bool foundVipZone = false;
        for (const auto& z : summary.zoneRevenues) {
            if (z.zoneName == QStringLiteral("VIP-каминная")) {
                foundVipZone = true;
                QCOMPARE(z.factRevenue.minor(), 15000);
            }
        }
        QVERIFY(foundVipZone);

        // Проверка защиты от .arg()-инъекции и паритета TXT/CSV/HTML при депозите > предзаказа
        const QString txt = ReportFormatter::formatReservationReceipt(r, deletedVip);
        const QString csv = ReportFormatter::formatReservationReceiptCsv(r, deletedVip);
        const QString html = ReportFormatter::formatReservationReceiptHtml(r, deletedVip);
        QVERIFY(txt.contains(QStringLiteral("Иван %1 %2 %17 <script>")));
        QVERIFY(txt.contains(QStringLiteral("150.00 BYN")));
        QVERIFY(csv.contains(QStringLiteral("150.00 BYN")));
        QVERIFY(html.contains(QStringLiteral("150.00 BYN")));
        QVERIFY(!html.contains(QStringLiteral("<script>")));
        QVERIFY(html.contains(QStringLiteral("&lt;script&gt;")));

        // Проверка защиты от .arg()-инъекции в formatDailyAnalyticsReportCsv
        TableInfo pctZoneTbl = activeTbl;
        pctZoneTbl.id = 77;
        pctZoneTbl.zone = QStringLiteral("Зал %2 %3");
        ReservationInfo pctRes = r;
        pctRes.tableId = 77;
        pctRes.tableZone = pctZoneTbl.zone;
        pctRes.guestName = QStringLiteral("Пётр %2 %5 %9");
        const DailyAnalyticsSummary pctSummary = analytics.computePeriodSummary(
            {pctZoneTbl}, {pctRes}, QDate(2026, 10, 29), QDate(2026, 10, 29), {pctZoneTbl});
        const QString reportCsv = ReportFormatter::formatDailyAnalyticsReportCsv(pctSummary, {pctRes});
        QVERIFY2(reportCsv.contains(QStringLiteral("\"Зал %2 %3\"")), qPrintable(reportCsv));
        QVERIFY2(reportCsv.contains(QStringLiteral("\"Пётр %2 %5 %9\"")), qPrintable(reportCsv));
    }

    void testOvernightOverdueAndActiveShiftClockLogic() {
        ScheduleConfig::setRuntimeHours(10 * 60, 26 * 60); // 10:00 .. 02:00 (+1)
        const QDate mon(2026, 10, 26);
        const QDate tue(2026, 10, 27);

        // В 01:00 ночи вторника ещё идёт ночной хвост понедельничной смены (10:00..02:00 +1)
        const QTime oneAm(1, 0);
        QVERIFY(ScheduleConfig::isInOvernightTail(oneAm));
        QVERIFY(ScheduleConfig::isDateActiveShift(mon, tue, oneAm));
        QVERIFY(!ScheduleConfig::isDateActiveShift(tue, tue, oneAm));
        QCOMPARE(ScheduleConfig::effectiveShiftClockMinutes(mon, tue, oneAm), 25 * 60);
        QCOMPARE(ScheduleConfig::effectiveShiftClockMinutes(tue, tue, oneAm), 60);

        // В 03:00 ночи вторника смена понедельника (до 02:00) уже завершилась
        const QTime threeAm(3, 0);
        QVERIFY(!ScheduleConfig::isInOvernightTail(threeAm));
        QVERIFY(!ScheduleConfig::isDateActiveShift(mon, tue, threeAm));
        QVERIFY(ScheduleConfig::isDateActiveShift(tue, tue, threeAm));

        // Бронь на вечер вторника (19:00) НЕ должна считаться просроченной в 01:00 утра вторника!
        ReservationInfo tueEvening;
        tueEvening.visitDate = tue;
        tueEvening.startMinutes = 19 * 60;
        tueEvening.status = ReservationStatus::Confirmed;
        QVERIFY(!tueEvening.isOverdueAt(tue, oneAm));

        // Бронь понедельника на 00:30 (+1) в 01:00 утра вторника просрочена на 30 мин (> 10 мин)
        ReservationInfo monPostMidnightLate;
        monPostMidnightLate.visitDate = mon;
        monPostMidnightLate.startMinutes = 24 * 60 + 30;
        monPostMidnightLate.status = ReservationStatus::Confirmed;
        QVERIFY(monPostMidnightLate.isOverdueAt(tue, oneAm));

        // Бронь понедельника на 01:00 (+1) в 01:00 утра вторника ещё НЕ просрочена
        ReservationInfo monPostMidnightOnTime = monPostMidnightLate;
        monPostMidnightOnTime.startMinutes = 25 * 60;
        QVERIFY(!monPostMidnightOnTime.isOverdueAt(tue, oneAm));

        ScheduleConfig::resetRuntimeHours();
    }

    void testMenuComposerStrictDietaryAndCaseInsensitiveTags() {
        struct MockDishRepo : IDishRepository {
            std::vector<DishInfo> list;
            std::vector<DishInfo> getAllDishes(bool) const override { return list; }
            DishInfo getDishById(int id) const override {
                for (const auto& d : list) if (d.id == id) return d;
                return {};
            }
            Result<int> addDish(DishInfo&) override { return Result<int>::err("na"); }
            StatusResult updateDish(const DishInfo&) override { return StatusResult::err("na"); }
            StatusResult softDeleteDish(int) override { return StatusResult::err("na"); }
        } dishRepo;

        struct MockReviewRepo : IReviewRepository {
            std::vector<ReviewInfo> getReviews(int, int) const override { return {}; }
            Result<int> addReview(const ReviewInfo&) override { return Result<int>::err("na"); }
            StatusResult updateManagerReply(int, const QString&) override { return StatusResult::err("na"); }
            StatusResult deleteReview(int) override { return StatusResult::err("na"); }
            QMap<int, double> getAverageRatingsByTable() const override { return {}; }
            QMap<int, double> getAverageRatingsByDish() const override { return {}; }
            double getOverallAverageRating() const override { return 0.0; }
            int getTotalReviewsCount() const override { return 0; }
        } revRepo;

        auto mkDish = [](int id, const QString& name, const QString& cat, Course course, double price, const QStringList& tags) {
            DishInfo d;
            d.id = id;
            d.name = name;
            d.category = cat;
            d.course = course;
            d.price = Money::fromMajor(price);
            d.calories = 250;
            d.prepTimeMin = 15;
            d.tags = tags;
            d.isActive = true;
            return d;
        };

        dishRepo.list = {
            mkDish(1, QStringLiteral("Салат Без Глютена"), QStringLiteral("Закуски"), Course::Starter, 20.0, {QStringLiteral("Без Глютена")}),
            mkDish(2, QStringLiteral("Судак на пару"), QStringLiteral("Горячее"), Course::Main, 35.0, {QStringLiteral("БЕЗ ГЛЮТЕНА")}),
            mkDish(3, QStringLiteral("Торт пшеничный"), QStringLiteral("Десерты"), Course::Dessert, 15.0, {QStringLiteral("хит шефа")}),
            mkDish(4, QStringLiteral("Острый имбирный шот"), QStringLiteral("Напитки"), Course::Drink, 10.0, {QStringLiteral("без глютена"), QStringLiteral("Острое")})
        };

        MenuComposer composer(dishRepo, revRepo);
        MenuPreference pref;
        pref.maxBudget = Money::fromMajor(100.0);
        pref.dietaryTag = QStringLiteral("без глютена");
        pref.avoidSpicy = true;

        const auto sets = composer.recommendMenuSets(pref);
        QVERIFY(!sets.empty());
        for (const auto& s : sets) {
            for (const auto& d : s.dishes) {
                QVERIFY2(d.id != 3, "Non-gluten-free dessert leaked into gluten-free set!");
                QVERIFY2(d.id != 4, "Spicy drink leaked when avoidSpicy=true!");
            }
        }
    }
};

QTEST_MAIN(TestCore)
#include "tst_core.moc"
