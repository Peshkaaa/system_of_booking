#ifndef OLKHA_CORE_DOMAIN_ENUMS_HPP
#define OLKHA_CORE_DOMAIN_ENUMS_HPP

#include <QString>

namespace Olkha {

enum class ReservationStatus {
    Confirmed,
    Seated,
    Completed,
    Cancelled
};

enum class BookingChannel {
    Online,
    WalkIn
};

enum class ZoneKind {
    Window,
    Terrace,
    MainHall,
    Bar,
    Vip
};

enum class TableOccupancy {
    Free = 0,
    Booked = 1,
    Seated = 2
};

enum class Course {
    Starter,
    Soup,
    Main,
    Dessert,
    Drink
};

enum class StaffRole {
    Hostess,
    Manager
};

[[nodiscard]] inline QString statusToDbString(ReservationStatus st) {
    switch (st) {
        case ReservationStatus::Confirmed: return QStringLiteral("confirmed");
        case ReservationStatus::Seated:    return QStringLiteral("seated");
        case ReservationStatus::Completed: return QStringLiteral("completed");
        case ReservationStatus::Cancelled: return QStringLiteral("cancelled");
    }
    return QStringLiteral("confirmed");
}

[[nodiscard]] inline ReservationStatus statusFromDbString(const QString& s) {
    const QString low = s.trimmed().toLower();
    if (low == QLatin1String("seated"))    return ReservationStatus::Seated;
    if (low == QLatin1String("completed")) return ReservationStatus::Completed;
    if (low == QLatin1String("cancelled")) return ReservationStatus::Cancelled;
    return ReservationStatus::Confirmed;
}

[[nodiscard]] inline QString statusToRussianLabel(ReservationStatus st) {
    switch (st) {
        case ReservationStatus::Confirmed: return QStringLiteral("Подтверждена");
        case ReservationStatus::Seated:    return QStringLiteral("Гости за столом");
        case ReservationStatus::Completed: return QStringLiteral("Визит завершён");
        case ReservationStatus::Cancelled: return QStringLiteral("Отменена");
    }
    return QStringLiteral("Подтверждена");
}

[[nodiscard]] inline bool canTransitionStatus(ReservationStatus from, ReservationStatus to) noexcept {
    if (from == to) return true;
    switch (from) {
        case ReservationStatus::Confirmed:
            return to == ReservationStatus::Seated || to == ReservationStatus::Cancelled;
        case ReservationStatus::Seated:
            return to == ReservationStatus::Completed || to == ReservationStatus::Cancelled;
        case ReservationStatus::Cancelled:
            return to == ReservationStatus::Confirmed; // Базовый переход восстановления
        case ReservationStatus::Completed:
            return false; // Завершённый визит менять нельзя
    }
    return false;
}

[[nodiscard]] inline QString channelToDbString(BookingChannel ch) {
    return ch == BookingChannel::WalkIn ? QStringLiteral("walk_in") : QStringLiteral("online");
}

[[nodiscard]] inline BookingChannel channelFromDbString(const QString& s) {
    const QString low = s.trimmed().toLower();
    if (low == QLatin1String("walk_in") || low == QLatin1String("walkin")) {
        return BookingChannel::WalkIn;
    }
    return BookingChannel::Online;
}

[[nodiscard]] inline QString channelToRussianLabel(BookingChannel ch) {
    return ch == BookingChannel::WalkIn
        ? QStringLiteral("В ресторане (Walk-in)")
        : QStringLiteral("Онлайн-бронь");
}

[[nodiscard]] inline QString zoneKindToDbString(ZoneKind zk) {
    switch (zk) {
        case ZoneKind::Window:   return QStringLiteral("window");
        case ZoneKind::Terrace:  return QStringLiteral("terrace");
        case ZoneKind::MainHall: return QStringLiteral("main_hall");
        case ZoneKind::Bar:      return QStringLiteral("bar");
        case ZoneKind::Vip:      return QStringLiteral("vip");
    }
    return QStringLiteral("main_hall");
}

[[nodiscard]] inline ZoneKind zoneKindFromDbString(const QString& s) {
    const QString low = s.trimmed().toLower();
    if (low == QLatin1String("window"))  return ZoneKind::Window;
    if (low == QLatin1String("terrace")) return ZoneKind::Terrace;
    if (low == QLatin1String("bar"))     return ZoneKind::Bar;
    if (low == QLatin1String("vip"))     return ZoneKind::Vip;
    return ZoneKind::MainHall;
}

[[nodiscard]] inline Course courseFromCategoryName(const QString& category) {
    if (category.contains(QStringLiteral("Закуск"), Qt::CaseInsensitive)) return Course::Starter;
    if (category.contains(QStringLiteral("Суп"), Qt::CaseInsensitive))    return Course::Soup;
    if (category.contains(QStringLiteral("Десерт"), Qt::CaseInsensitive)) return Course::Dessert;
    if (category.contains(QStringLiteral("Напит"), Qt::CaseInsensitive))  return Course::Drink;
    return Course::Main;
}

[[nodiscard]] inline QString staffRoleToDbString(StaffRole role) {
    return role == StaffRole::Manager ? QStringLiteral("manager") : QStringLiteral("hostess");
}

[[nodiscard]] inline StaffRole staffRoleFromDbString(const QString& s) {
    return s.trimmed().toLower() == QLatin1String("manager")
        ? StaffRole::Manager
        : StaffRole::Hostess;
}

[[nodiscard]] inline QString staffRoleToRussianLabel(StaffRole role) {
    return role == StaffRole::Manager
        ? QStringLiteral("Управляющий")
        : QStringLiteral("Хостес");
}

} // namespace Olkha

#endif // OLKHA_CORE_DOMAIN_ENUMS_HPP
