#ifndef OLKHA_CORE_DOMAIN_ENTITIES_HPP
#define OLKHA_CORE_DOMAIN_ENTITIES_HPP

#include "Enums.hpp"
#include "Money.hpp"
#include "TimeRange.hpp"
#include <QChar>
#include <QDate>
#include <QString>
#include <QStringList>
#include <cstdlib>
#include <vector>

namespace Olkha {

struct TextUtils {
    [[nodiscard]] static QString pluralRu(int count,
                                          const QString& one,
                                          const QString& few,
                                          const QString& many) {
        const int absN = std::abs(count);
        const int mod100 = absN % 100;
        const int mod10 = absN % 10;
        if (mod100 >= 11 && mod100 <= 14) {
            return many;
        }
        if (mod10 == 1) {
            return one;
        }
        if (mod10 >= 2 && mod10 <= 4) {
            return few;
        }
        return many;
    }

    [[nodiscard]] static QString formatCountRu(int count,
                                               const QString& one,
                                               const QString& few,
                                               const QString& many) {
        return QString("%1 %2").arg(count).arg(pluralRu(count, one, few, many));
    }
};

struct PhoneUtils {
    // Возвращает канонический ключ телефона (+375XXXXXXXXX или +цифры).
    // Если цифр < 7 (например "-", пустая строка или незаполненный префикс "+375 (29)"), возвращает пустую строку.
    [[nodiscard]] static QString normalizePhone(const QString& raw) {
        QString digits;
        digits.reserve(raw.size());
        for (const QChar ch : raw) {
            if (ch.isDigit()) {
                digits.append(ch);
            }
        }
        if (digits.size() < 7) {
            return QString{};
        }
        // Локальный белорусский формат 80XXXXXXXXX (11 цифр) -> +375XXXXXXXXX
        if (digits.size() == 11 && digits.startsWith(QLatin1String("80"))) {
            return QStringLiteral("+375") + digits.mid(2);
        }
        // Короткий белорусский формат XXYYYYYYY (9 цифр) -> +375XXYYYYYYY
        if (digits.size() == 9 &&
            (digits.startsWith(QLatin1String("25")) ||
             digits.startsWith(QLatin1String("29")) ||
             digits.startsWith(QLatin1String("33")) ||
             digits.startsWith(QLatin1String("44")))) {
            return QStringLiteral("+375") + digits;
        }
        return QStringLiteral("+") + digits;
    }

    // Человекочитаемое отображение телефона (+375 (29) 655-12-34 или "-" при отсутствии)
    [[nodiscard]] static QString formatDisplayPhone(const QString& raw) {
        const QString norm = normalizePhone(raw);
        if (norm.isEmpty()) {
            return QStringLiteral("-");
        }
        if (norm.size() == 13 && norm.startsWith(QLatin1String("+375"))) {
            const QString op = norm.mid(4, 2);
            const QString p1 = norm.mid(6, 3);
            const QString p2 = norm.mid(9, 2);
            const QString p3 = norm.mid(11, 2);
            return QString("+375 (%1) %2-%3-%4").arg(op, p1, p2, p3);
        }
        return norm;
    }

    [[nodiscard]] static bool isPlaceholderGuestName(const QString& name) {
        const QString n = name.trimmed().toLower();
        return n.isEmpty() ||
               n == QStringLiteral("гость") ||
               n == QStringLiteral("гость из очереди");
    }
};

struct ParsedQrPass {
    bool isQrPass = false;
    QString bookingCode;    // "BK-1002"
    QDate visitDate;        // валидная дата, если присутствует в QR
    QString startTimeText;  // "18:00"
    QString tableCode;      // "V1"
    QString amountText;     // "307.80 BYN"
};

struct QrPassUtils {
    // Распознаёт строку ISO QR-пропуска вида:
    // OLKHA|BK-1002|2026-10-29|18:00|V1|307.80 BYN (или сокращённую OLKHA|BK-1002|...)
    [[nodiscard]] static ParsedQrPass parseQrPass(const QString& raw) {
        ParsedQrPass out;
        const QString trimmed = raw.trimmed();
        if (!trimmed.startsWith(QLatin1String("OLKHA|"), Qt::CaseInsensitive)) {
            return out;
        }
        const QStringList parts = trimmed.split(QLatin1Char('|'));
        if (parts.size() < 2) {
            return out;
        }
        const QString code = parts[1].trimmed().toUpper();
        if (code.isEmpty()) {
            return out;
        }
        out.isQrPass = true;
        out.bookingCode = code;
        if (parts.size() >= 3) {
            out.visitDate = QDate::fromString(parts[2].trimmed(), QStringLiteral("yyyy-MM-dd"));
        }
        if (parts.size() >= 4) {
            out.startTimeText = parts[3].trimmed();
        }
        if (parts.size() >= 5) {
            out.tableCode = parts[4].trimmed().toUpper();
        }
        if (parts.size() >= 6) {
            out.amountText = parts[5].trimmed();
        }
        return out;
    }
};

struct RestaurantSettings {
    QString restaurantName = QStringLiteral("Ольха");
    QString restaurantSubtitle = QStringLiteral("Ресторан • Минск");
    QString currencyCode = QStringLiteral("BYN");
    int openMinutes = ScheduleConfig::OPEN_MINUTES;     // 600 = 10:00
    int closeMinutes = ScheduleConfig::CLOSE_MINUTES;   // 1380 = 23:00 (до 1800 = 06:00 след. утра)
    int slotMinutes = ScheduleConfig::SLOT_MINUTES;     // 30
    int onlineDiscountPercent = 5;                      // 0..50%
    qint64 avgCheckPerGuestMinor = 4500;                // 45.00
};

struct StaffUser {
    int id = 0;
    QString name;
    StaffRole role = StaffRole::Hostess;
    bool isActive = true;
};

struct AuditEntry {
    int id = 0;
    QString createdAt;
    QString staffName;
    StaffRole staffRole = StaffRole::Hostess;
    QString action;
    QString entityType;
    QString entityId;
    QString details;
};

struct GuestProfile {
    int id = 0;
    QString name;
    QString phone;          // форматированный телефон или канонический
    bool isVip = false;
    bool isBlacklisted = false;
    int noShowCount = 0;
    int visitsCount = 0;
    Money totalSpent;
    QString lastVisitDate;
    QString notes;

    [[nodiscard]] static bool textHasAllergyKeyword(const QString& text) {
        if (text.trimmed().isEmpty()) {
            return false;
        }
        const QString low = text.toLower();
        return low.contains(QStringLiteral("аллерг")) ||
               low.contains(QStringLiteral("арахис")) ||
               low.contains(QStringLiteral("орех")) ||
               low.contains(QStringLiteral("лактоз")) ||
               low.contains(QStringLiteral("глютен")) ||
               low.contains(QStringLiteral("непереносим"));
    }

    [[nodiscard]] bool hasAllergyWarning() const {
        return textHasAllergyKeyword(notes);
    }
};

struct TableInfo {
    int id = 0;
    QString code;           // "W1", "T1", "M1", "V1", "B1"
    int zoneId = 0;
    QString zone;           // "Панорамные окна", "Летняя терраса", "Основной зал", "VIP-каминная", "Барная зона"
    ZoneKind zoneKind = ZoneKind::MainHall;
    int capacity = 2;
    int gridX = 0;          // 0..3
    int gridY = 0;          // 0..2
    double planX = 0.0;     // Нормализованный центр стола по X (0.0..1.0)
    double planY = 0.0;     // Нормализованный центр стола по Y (0.0..1.0)
    double widthRatio = 0.17;
    double heightRatio = 0.20;
    QString shape = QStringLiteral("rect"); // "rect", "round", "booth", "bar"
    bool hasOutlet = false;
    bool isQuiet = false;
    bool hasSofa = false;
    bool nearWindow = false;
    Money minDeposit;
    QString description;
    bool isActive = true;
};

struct DishInfo {
    int id = 0;
    int categoryId = 0;
    QString name;
    QString category;       // "Закуски", "Супы", "Горячее", "Десерты", "Напитки"
    Course course = Course::Main;
    Money price;
    int weightGrams = 250;
    int calories = 300;
    int prepTimeMin = 15;
    QStringList tags;       // "вегетарианское", "без глютена", "морепродукты", "хит шефа", "легкое", "острое"
    QString description;
    QString imagePath;      // "", "none", "preset:01..14", "custom:<file.jpg>"
    bool isActive = true;
};

struct PreorderItem {
    int dishId = 0;
    QString dishName;
    Money unitPrice;
    int quantity = 1;

    [[nodiscard]] Money lineTotal() const noexcept { return unitPrice * quantity; }
};

struct ReservationInfo {
    int id = 0;
    QString bookingCode;    // "BK-1001"
    int guestId = 0;        // 0 = анонимный Walk-in без привязки к CRM
    QString guestName;
    QString guestPhone;     // "+375 (29) ..." или "-"
    QDate visitDate;
    int startMinutes = 19 * 60;   // минуты от полуночи (поддерживает ночные смены > 1440)
    int durationMinutes = 120;    // длительность в минутах (30..300)
    int partySize = 2;
    int tableId = 1;
    QString tableCode;
    QString tableZone;
    BookingChannel channel = BookingChannel::Online;
    ReservationStatus status = ReservationStatus::Confirmed;
    QString occasion = QStringLiteral("Обычный визит");
    QString comment;
    std::vector<PreorderItem> preorder;

    [[nodiscard]] TimeRange timeRange() const {
        return TimeRange::fromDateAndMinutes(visitDate, startMinutes, durationMinutes);
    }

    [[nodiscard]] int endMinutes() const noexcept {
        return startMinutes + durationMinutes;
    }

    [[nodiscard]] QString startTimeString() const {
        return ScheduleConfig::formatMinutes(startMinutes, true);
    }

    [[nodiscard]] QString endTimeString() const {
        return ScheduleConfig::formatMinutes(endMinutes(), true);
    }

    [[nodiscard]] QString intervalString() const {
        return QString("%1–%2").arg(startTimeString(), endTimeString());
    }

    [[nodiscard]] bool isOverdueAt(const QDate& currentDate, const QTime& currentTime) const noexcept {
        if (status != ReservationStatus::Confirmed || !visitDate.isValid() || !currentTime.isValid()) {
            return false;
        }
        const int rawNowMins = currentTime.hour() * 60 + currentTime.minute();
        if (ScheduleConfig::isInOvernightTail(currentTime) && visitDate == currentDate.addDays(-1)) {
            return (rawNowMins + 24 * 60) > startMinutes + 10;
        }
        if (visitDate != currentDate) {
            return false;
        }
        return rawNowMins > startMinutes + 10;
    }
};

struct WaitlistInfo {
    int id = 0;
    int guestId = 0;
    QString guestName;
    QString guestPhone;
    QDate visitDate;
    int preferredMinutes = 19 * 60;
    int partySize = 2;
    QString comment;

    [[nodiscard]] QString preferredTimeString() const {
        return ScheduleConfig::formatMinutes(preferredMinutes, true);
    }
};

struct ReviewInfo {
    int id = 0;
    QString authorName;
    QDate reviewDate;
    int rating = 5;         // 1..5
    int tableId = 0;        // 0 = не привязано
    QString tableCode;
    int dishId = 0;         // 0 = не привязано
    QString dishName;
    QString comment;
    QString managerReply;
};

struct TablePreference {
    int partySize = 2;
    QDate visitDate = QDate::currentDate();
    int startMinutes = 19 * 60;
    int durationMinutes = 120;
    QString occasion = QStringLiteral("Свидание");
    QString preferredZone = QStringLiteral("Любая зона");
    bool preferWindow = false;
    bool preferQuiet = false;
    bool needOutlet = false;
    bool preferSofa = false;
};

struct TableRecommendation {
    TableInfo table;
    int matchScore = 0;         // 0..99
    double avgRating = 0.0;
    int freeMinutesWindow = 0;  // сколько минут свободно подряд от startMinutes
    QStringList reasons;

    [[nodiscard]] double freeHoursWindow() const noexcept {
        return static_cast<double>(freeMinutesWindow) / 60.0;
    }
};

struct MenuPreference {
    Money maxBudget = Money::fromMajor(90.0);
    QString dietaryTag;         // "", "вегетарианское", "без глютена", "морепродукты", "легкое"
    bool avoidSpicy = false;
    int maxCalories = 0;
};

struct MenuSetRecommendation {
    QString title;
    std::vector<DishInfo> dishes;
    Money totalPrice;
    int totalCalories = 0;
    int maxPrepTimeMin = 0;
    QString explanation;
};

struct HourlyOccupancyPoint {
    int hour = 10;              // 10..29 (для ночных смен 24 -> 00:00, 25 -> 01:00)
    int occupiedTables = 0;
    int totalTables = 12;

    [[nodiscard]] double ratio() const noexcept {
        return totalTables > 0 ? static_cast<double>(occupiedTables) / totalTables : 0.0;
    }
};

struct ZoneRevenuePoint {
    QString zoneName;
    ZoneKind zoneKind = ZoneKind::MainHall;
    Money factRevenue;          // max(предзаказ со скидкой, депозит стола)
    Money forecastExtra;        // прогноз среднего чека для броней без предзаказа
    int bookingsCount = 0;
    int guestsCount = 0;

    [[nodiscard]] Money totalExpected() const noexcept {
        return factRevenue + forecastExtra;
    }
};

struct DailyAnalyticsSummary {
    QDate date;
    QDate periodEndDate;
    int periodDays = 1;
    int onlineBookings = 0;
    int walkInBookings = 0;
    int cancelledBookings = 0;
    int seatedNowTables = 0;
    int freeNowTables = 0;
    int totalTables = 12;
    int totalGuests = 0;
    int waitlistCount = 0;
    Money factRevenue;          // подтверждённая выручка (предзаказы и депозиты)
    Money forecastRevenue;      // прогноз с учётом среднего чека
    double overallRating = 0.0;
    int totalReviewsCount = 0;
    std::vector<HourlyOccupancyPoint> hourlyLoad;
    std::vector<ZoneRevenuePoint> zoneRevenues;

    [[nodiscard]] QString periodLabel() const {
        if (periodDays <= 1 || !periodEndDate.isValid() || periodEndDate == date) {
            return date.toString("yyyy-MM-dd");
        }
        return QString("%1 — %2 (%3)")
            .arg(date.toString("yyyy-MM-dd"),
                 periodEndDate.toString("yyyy-MM-dd"),
                 TextUtils::formatCountRu(periodDays,
                                          QStringLiteral("день"),
                                          QStringLiteral("дня"),
                                          QStringLiteral("дней")));
    }
};

} // namespace Olkha

#endif // OLKHA_CORE_DOMAIN_ENTITIES_HPP
