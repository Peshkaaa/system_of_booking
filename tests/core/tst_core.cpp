#include "core/domain/Entities.hpp"
#include "core/domain/QrCode.hpp"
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

    void testQrCodeIso18004Encoding() {
        // Независимая GF(256) арифметика по полиному 0x11D для проверки синдромов Рида–Соломона
        auto gfMul = [](uint8_t a, uint8_t b) -> uint8_t {
            uint8_t res = 0U;
            for (int i = 0; i < 8; ++i) {
                if ((b & 1U) != 0U) res ^= a;
                const bool hi = (a & 0x80U) != 0U;
                a = static_cast<uint8_t>(a << 1U);
                if (hi) a ^= 0x1DU;
                b = static_cast<uint8_t>(b >> 1U);
            }
            return res;
        };

        struct VerSpec {
            int totalCw;
            int ecPerBlock;
            int g1Blocks;
            int g1Data;
            int g2Blocks;
            int g2Data;
            int remBits;
        };
        const std::array<VerSpec, 10> specs = {{
            {  26, 10, 1, 16, 0,  0, 0 },
            {  44, 16, 1, 28, 0,  0, 7 },
            {  70, 26, 1, 44, 0,  0, 7 },
            { 100, 18, 2, 32, 0,  0, 7 },
            { 134, 24, 2, 43, 0,  0, 7 },
            { 172, 16, 4, 27, 0,  0, 7 },
            { 196, 18, 4, 31, 0,  0, 0 },
            { 242, 22, 2, 38, 2, 39, 0 },
            { 292, 22, 3, 36, 2, 37, 0 },
            { 346, 26, 4, 43, 1, 44, 0 }
        }};

        auto verifyAndDecode = [&](const QString& input, int expectedVersion) {
            const QrMatrix qr = QrCode::encodeText(input);
            QVERIFY2(qr.isValid(), qPrintable(QString("QR encode failed for len=%1").arg(input.toUtf8().size())));
            QCOMPARE(qr.version, expectedVersion);
            const int n = 17 + 4 * expectedVersion;
            QCOMPARE(qr.size, n);
            QCOMPARE(static_cast<int>(qr.modules.size()), n * n);

            // 1. Проверка 3 Finder Patterns (7×7) и белых сепараторов (1 модуль)
            const std::array<std::pair<int, int>, 3> finders = {{{0, 0}, {0, n - 7}, {n - 7, 0}}};
            for (const auto& [fr, fc] : finders) {
                for (int dr = -1; dr <= 7; ++dr) {
                    for (int dc = -1; dc <= 7; ++dc) {
                        const int r = fr + dr;
                        const int c = fc + dc;
                        if (r < 0 || r >= n || c < 0 || c >= n) continue;
                        const int dist = std::max(std::abs(dr - 3), std::abs(dc - 3));
                        const bool expectedDark = (dist != 2 && dist != 4);
                        QCOMPARE(qr.module(r, c), expectedDark);
                    }
                }
            }

            // 2. Проверка Timing Patterns (строка 6 и столбец 6 между сепараторами)
            for (int i = 8; i <= n - 9; ++i) {
                QCOMPARE(qr.module(6, i), (i % 2) == 0);
                QCOMPARE(qr.module(i, 6), (i % 2) == 0);
            }

            // 3. Проверка Dark Module (4*version + 9, 8)
            QCOMPARE(qr.module(4 * expectedVersion + 9, 8), true);

            // 4. Проверка Alignment Patterns для V2+
            const auto centers = QrCode::alignmentPatternCenters(expectedVersion);
            if (expectedVersion == 1) {
                QVERIFY(centers.empty());
            } else {
                QVERIFY(centers.size() >= 2U);
                for (size_t i = 0; i < centers.size(); ++i) {
                    for (size_t j = 0; j < centers.size(); ++j) {
                        const bool isCorner =
                            (i == 0U && j == 0U) ||
                            (i == 0U && j + 1U == centers.size()) ||
                            (i + 1U == centers.size() && j == 0U);
                        if (isCorner) continue;
                        for (int dr = -2; dr <= 2; ++dr) {
                            for (int dc = -2; dc <= 2; ++dc) {
                                const int dist = std::max(std::abs(dr), std::abs(dc));
                                QCOMPARE(qr.module(centers[i] + dr, centers[j] + dc), dist != 1);
                            }
                        }
                    }
                }
            }

            // 5. Проверка Version Information Golay(18,6) для V7..V10
            if (expectedVersion >= 7) {
                uint32_t verCopyBL = 0U;
                uint32_t verCopyTR = 0U;
                for (int i = 0; i < 18; ++i) {
                    const int a = n - 11 + (i % 3);
                    const int b = i / 3;
                    if (qr.module(a, b)) verCopyBL |= (1U << i);
                    if (qr.module(b, a)) verCopyTR |= (1U << i);
                }
                QCOMPARE(verCopyBL, verCopyTR);
                QCOMPARE(static_cast<int>(verCopyBL >> 12U), expectedVersion);
                uint32_t vRem = verCopyBL;
                for (int bit = 17; bit >= 12; --bit) {
                    if ((vRem & (1U << bit)) != 0U) vRem ^= (0x1F25U << (bit - 12));
                }
                QCOMPARE(vRem, 0U);
            }

            // 6. Чтение и верификация обеих копий Format Information (BCH(15,5), XOR 0x5412, ECC Level M)
            uint16_t fmt1 = 0U;
            for (int c = 0; c <= 5; ++c) {
                if (qr.module(8, c)) fmt1 |= static_cast<uint16_t>(1U << (14 - c));
            }
            if (qr.module(8, 7)) fmt1 |= static_cast<uint16_t>(1U << 8);
            if (qr.module(8, 8)) fmt1 |= static_cast<uint16_t>(1U << 7);
            if (qr.module(7, 8)) fmt1 |= static_cast<uint16_t>(1U << 6);
            for (int r = 0; r <= 5; ++r) {
                if (qr.module(r, 8)) fmt1 |= static_cast<uint16_t>(1U << r);
            }

            uint16_t fmt2 = 0U;
            for (int k = 0; k < 7; ++k) {
                if (qr.module(n - 1 - k, 8)) fmt2 |= static_cast<uint16_t>(1U << (14 - k));
            }
            for (int k = 0; k < 8; ++k) {
                if (qr.module(8, n - 8 + k)) fmt2 |= static_cast<uint16_t>(1U << (7 - k));
            }
            QCOMPARE(fmt1, fmt2);

            const uint16_t unmaskedFmt = static_cast<uint16_t>(fmt1 ^ 0x5412U);
            uint32_t fRem = unmaskedFmt;
            for (int bit = 14; bit >= 10; --bit) {
                if ((fRem & (1U << bit)) != 0U) fRem ^= (0x537U << (bit - 10));
            }
            QCOMPARE(fRem, 0U); // Валидный BCH(15,5) код

            const int ecLevelBits = (unmaskedFmt >> 13U) & 0x3;
            const int decodedMask = (unmaskedFmt >> 10U) & 0x7;
            QCOMPARE(ecLevelBits, 0); // ECC Level M = 00
            QCOMPARE(decodedMask, qr.maskPattern);

            // 7. Полное независимое декодирование матрицы: снятие маски, RS-синдромы == 0, UTF-8 payload
            std::vector<uint8_t> isFunc(static_cast<size_t>(n * n), 0U);
            auto markFunc = [&](int r, int c) {
                if (r >= 0 && r < n && c >= 0 && c < n) isFunc[static_cast<size_t>(r * n + c)] = 1U;
            };
            for (int i = 0; i < n; ++i) {
                markFunc(6, i);
                markFunc(i, 6);
            }
            for (const auto& [fr, fc] : finders) {
                for (int dr = -1; dr <= 7; ++dr) {
                    for (int dc = -1; dc <= 7; ++dc) {
                        markFunc(fr + dr, fc + dc);
                    }
                }
            }
            for (size_t i = 0; i < centers.size(); ++i) {
                for (size_t j = 0; j < centers.size(); ++j) {
                    const bool isCorner =
                        (i == 0U && j == 0U) ||
                        (i == 0U && j + 1U == centers.size()) ||
                        (i + 1U == centers.size() && j == 0U);
                    if (isCorner) continue;
                    for (int dr = -2; dr <= 2; ++dr) {
                        for (int dc = -2; dc <= 2; ++dc) {
                            markFunc(centers[i] + dr, centers[j] + dc);
                        }
                    }
                }
            }
            for (int i = 0; i <= 8; ++i) {
                markFunc(8, i);
                markFunc(i, 8);
            }
            for (int k = 0; k < 8; ++k) {
                markFunc(8, n - 8 + k);
                markFunc(n - 1 - k, 8);
            }
            if (expectedVersion >= 7) {
                for (int i = 0; i < 18; ++i) {
                    const int a = n - 11 + (i % 3);
                    const int b = i / 3;
                    markFunc(a, b);
                    markFunc(b, a);
                }
            }

            std::vector<uint8_t> rawBits;
            bool upward = true;
            for (int right = n - 1; right >= 1; right -= 2) {
                if (right == 6) right = 5;
                for (int step = 0; step < n; ++step) {
                    const int r = upward ? (n - 1 - step) : step;
                    for (int dx = 0; dx < 2; ++dx) {
                        const int c = right - dx;
                        if (isFunc[static_cast<size_t>(r * n + c)] != 0U) continue;
                        uint8_t bit = qr.module(r, c) ? 1U : 0U;
                        if (QrCode::applyMaskCondition(decodedMask, r, c)) {
                            bit ^= 1U;
                        }
                        rawBits.push_back(bit);
                    }
                }
                upward = !upward;
            }

            const VerSpec& sp = specs[static_cast<size_t>(expectedVersion - 1)];
            QCOMPARE(static_cast<int>(rawBits.size()), sp.totalCw * 8 + sp.remBits);
            for (int i = sp.totalCw * 8; i < static_cast<int>(rawBits.size()); ++i) {
                QCOMPARE(rawBits[static_cast<size_t>(i)], static_cast<uint8_t>(0U));
            }

            std::vector<uint8_t> codewords(static_cast<size_t>(sp.totalCw), 0U);
            for (int i = 0; i < sp.totalCw; ++i) {
                uint8_t b = 0U;
                for (int k = 0; k < 8; ++k) {
                    b = static_cast<uint8_t>((b << 1U) | rawBits[static_cast<size_t>(i * 8 + k)]);
                }
                codewords[static_cast<size_t>(i)] = b;
            }

            // Деинтерливинг блоков данных и EC-блоков
            const int numBlocks = sp.g1Blocks + sp.g2Blocks;
            std::vector<std::vector<uint8_t>> dBlocks(static_cast<size_t>(numBlocks));
            std::vector<std::vector<uint8_t>> eBlocks(static_cast<size_t>(numBlocks));
            for (int b = 0; b < numBlocks; ++b) {
                dBlocks[static_cast<size_t>(b)].resize(static_cast<size_t>(b < sp.g1Blocks ? sp.g1Data : sp.g2Data));
                eBlocks[static_cast<size_t>(b)].resize(static_cast<size_t>(sp.ecPerBlock));
            }

            size_t pos = 0U;
            const int maxD = (sp.g2Blocks > 0) ? sp.g2Data : sp.g1Data;
            for (int i = 0; i < maxD; ++i) {
                for (int b = 0; b < numBlocks; ++b) {
                    if (i < static_cast<int>(dBlocks[static_cast<size_t>(b)].size())) {
                        dBlocks[static_cast<size_t>(b)][static_cast<size_t>(i)] = codewords[pos++];
                    }
                }
            }
            for (int i = 0; i < sp.ecPerBlock; ++i) {
                for (int b = 0; b < numBlocks; ++b) {
                    eBlocks[static_cast<size_t>(b)][static_cast<size_t>(i)] = codewords[pos++];
                }
            }
            QCOMPARE(static_cast<int>(pos), sp.totalCw);

            // Проверка синдромов Рида–Соломона S_j = C(alpha^j) == 0 для каждого блока и каждого корня
            for (int b = 0; b < numBlocks; ++b) {
                std::vector<uint8_t> cwBlock = dBlocks[static_cast<size_t>(b)];
                cwBlock.insert(cwBlock.end(),
                               eBlocks[static_cast<size_t>(b)].begin(),
                               eBlocks[static_cast<size_t>(b)].end());
                uint8_t root = 1U;
                for (int j = 0; j < sp.ecPerBlock; ++j) {
                    uint8_t eval = 0U;
                    for (const uint8_t coeff : cwBlock) {
                        eval = static_cast<uint8_t>(gfMul(eval, root) ^ coeff);
                    }
                    QCOMPARE(eval, static_cast<uint8_t>(0U));
                    root = gfMul(root, 2U);
                }
            }

            // Восстановление полезного потока байт (mode 0100 + length + UTF-8 + pad bytes)
            std::vector<uint8_t> dataBits;
            for (const auto& db : dBlocks) {
                for (const uint8_t byte : db) {
                    for (int k = 7; k >= 0; --k) {
                        dataBits.push_back(static_cast<uint8_t>((byte >> k) & 1U));
                    }
                }
            }

            auto readBits = [&](size_t& bitPos, int count) -> uint32_t {
                uint32_t v = 0U;
                for (int i = 0; i < count; ++i) {
                    v = (v << 1U) | dataBits[bitPos++];
                }
                return v;
            };

            size_t bp = 0U;
            QCOMPARE(readBits(bp, 4), 0b0100U); // Byte mode
            const int lenBits = (expectedVersion <= 9) ? 8 : 16;
            const uint32_t decodedLen = readBits(bp, lenBits);
            QByteArray decodedBytes;
            decodedBytes.reserve(static_cast<qsizetype>(decodedLen));
            for (uint32_t i = 0; i < decodedLen; ++i) {
                decodedBytes.append(static_cast<char>(readBits(bp, 8)));
            }
            QCOMPARE(QString::fromUtf8(decodedBytes), input);
        };

        // Проверка эталонного формата ISO 18004 Annex C.1: Level M, Mask 5 -> 0x40CE (100000011001110)
        QCOMPARE(QrCode::encodeFormatBitsM(5), static_cast<uint16_t>(0x40CEU));
        QCOMPARE(QrCode::encodeVersionBits(7), static_cast<uint32_t>(0x07C94U));

        // Тест версий V1, V2, V3, V4, V6, V7 (кириллица UTF-8 + Golay version info), V8 (2 группы блоков), V10 (16-бит длина)
        verifyAndDecode(QStringLiteral("OLKHA"), 1);
        verifyAndDecode(QStringLiteral("OLKHA|BK-1001|2026-10-29"), 2);
        verifyAndDecode(QStringLiteral("OLKHA|BK-1002|2026-10-29|18:00|V1|5"), 3);
        verifyAndDecode(QStringLiteral("OLKHA|BK-1002|2026-10-29|18:00|V1|307.80 BYN"), 4);
        verifyAndDecode(QString(95, QLatin1Char('M')), 6);
        verifyAndDecode(QStringLiteral("Ольха • Минск | Бронь BK-1002 | Стол V1 | Гость: Екатерина Новикова"), 7);
        verifyAndDecode(QString(135, QLatin1Char('B')), 8);
        verifyAndDecode(QString(213, QLatin1Char('Z')), 10);

        // Защита от переполнения сверх ёмкости V10-M (213 байт)
        QVERIFY(!QrCode::encodeText(QString(214, QLatin1Char('X'))).isValid());
    }

    void testQrPassParserAndAllergyKeywords() {
        // Полный формат ISO QR-пропуска пречека
        const ParsedQrPass full = QrPassUtils::parseQrPass(
            QStringLiteral("OLKHA|BK-1002|2026-10-29|18:00|V1|307.80 BYN"));
        QVERIFY(full.isQrPass);
        QCOMPARE(full.bookingCode, QStringLiteral("BK-1002"));
        QCOMPARE(full.visitDate, QDate(2026, 10, 29));
        QCOMPARE(full.startTimeText, QStringLiteral("18:00"));
        QCOMPARE(full.tableCode, QStringLiteral("V1"));
        QCOMPARE(full.amountText, QStringLiteral("307.80 BYN"));

        // Нижний регистр, пробелы и перевод строки от USB-сканера
        const ParsedQrPass noisy = QrPassUtils::parseQrPass(
            QStringLiteral("  olkha|bk-1009|2026-11-05\r\n"));
        QVERIFY(noisy.isQrPass);
        QCOMPARE(noisy.bookingCode, QStringLiteral("BK-1009"));
        QCOMPARE(noisy.visitDate, QDate(2026, 11, 5));

        // Короткий пропуск без даты
        const ParsedQrPass shortPass = QrPassUtils::parseQrPass(QStringLiteral("OLKHA|BK-1001"));
        QVERIFY(shortPass.isQrPass);
        QCOMPARE(shortPass.bookingCode, QStringLiteral("BK-1001"));
        QVERIFY(!shortPass.visitDate.isValid());

        // Невалидные строки
        QVERIFY(!QrPassUtils::parseQrPass(QString{}).isQrPass);
        QVERIFY(!QrPassUtils::parseQrPass(QStringLiteral("BK-1002")).isQrPass);
        QVERIFY(!QrPassUtils::parseQrPass(QStringLiteral("OLKHA|")).isQrPass);
        QVERIFY(!QrPassUtils::parseQrPass(QStringLiteral("OLKHA|   |2026-10-29")).isQrPass);
        QVERIFY(!QrPassUtils::parseQrPass(QStringLiteral("OTHER|BK-1002|2026-10-29")).isQrPass);

        // Детектор ключевых слов аллергии в CRM-профиле гостя
        QVERIFY(GuestProfile::textHasAllergyKeyword(QStringLiteral("Аллергия на морепродукты")));
        QVERIFY(GuestProfile::textHasAllergyKeyword(QStringLiteral("Без АРАХИСА!")));
        QVERIFY(GuestProfile::textHasAllergyKeyword(QStringLiteral("Исключить грецкие орехи")));
        QVERIFY(GuestProfile::textHasAllergyKeyword(QStringLiteral("Лактозная диета")));
        QVERIFY(GuestProfile::textHasAllergyKeyword(QStringLiteral("Без глютена")));
        QVERIFY(GuestProfile::textHasAllergyKeyword(QStringLiteral("Непереносимость молока")));
        QVERIFY(!GuestProfile::textHasAllergyKeyword(QStringLiteral("Любит столик W1 у окна и белое вино")));
        QVERIFY(!GuestProfile::textHasAllergyKeyword(QString{}));

        GuestProfile gp;
        gp.notes = QStringLiteral("Внимание: у спутника аллергия на арахис");
        QVERIFY(gp.hasAllergyWarning());
    }
};

QTEST_MAIN(TestCore)
#include "tst_core.moc"
