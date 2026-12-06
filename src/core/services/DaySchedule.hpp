#ifndef OLKHA_CORE_SERVICES_DAY_SCHEDULE_HPP
#define OLKHA_CORE_SERVICES_DAY_SCHEDULE_HPP

#include "../domain/Entities.hpp"
#include "../ports/IRepositories.hpp"
#include <QDate>
#include <QMap>
#include <vector>

namespace Olkha {

struct TimelineSlotInfo {
    int startMinutes = 600;       // openMinutes .. closeMinutes - 30
    int durationMinutes = 30;
    TableOccupancy status = TableOccupancy::Free;
    int reservationId = 0;
    QString guestShortName;
    QString bookingCode;
};

class DaySchedule {
public:
    DaySchedule() = default;
    DaySchedule(QDate date,
                std::vector<TableInfo> tables,
                std::vector<ReservationInfo> reservations,
                int openMinutes = ScheduleConfig::openMinutes(),
                int closeMinutes = ScheduleConfig::closeMinutes());

    [[nodiscard]] const QDate& date() const noexcept { return date_; }
    [[nodiscard]] const std::vector<TableInfo>& tables() const noexcept { return tables_; }
    [[nodiscard]] const std::vector<ReservationInfo>& reservations() const noexcept { return reservations_; }
    [[nodiscard]] int openMinutes() const noexcept { return openMinutes_; }
    [[nodiscard]] int closeMinutes() const noexcept { return closeMinutes_; }

    [[nodiscard]] TableInfo tableById(int tableId) const;

    [[nodiscard]] TableOccupancy occupancyStatus(int tableId,
                                                 int startMinutes,
                                                 int durationMinutes) const;

    [[nodiscard]] bool isTableAvailable(int tableId,
                                        int startMinutes,
                                        int durationMinutes,
                                        int ignoreReservationId = 0) const;

    [[nodiscard]] int freeMinutesFrom(int tableId,
                                      int startMinutes,
                                      int ignoreReservationId = 0) const;

    [[nodiscard]] QString activeGuestBadge(int tableId,
                                           int startMinutes,
                                           int durationMinutes) const;

    [[nodiscard]] ReservationInfo activeReservationAt(int tableId,
                                                      int startMinutes,
                                                      int durationMinutes) const;

    [[nodiscard]] std::vector<ReservationInfo> reservationsForTable(int tableId) const;

    [[nodiscard]] std::vector<TimelineSlotInfo> halfHourSlotsForTable(int tableId) const;

    [[nodiscard]] std::vector<HourlyOccupancyPoint> hourlyOccupiedTablesCount() const;

private:
    QDate date_;
    std::vector<TableInfo> tables_;
    std::vector<ReservationInfo> reservations_;
    int openMinutes_ = ScheduleConfig::OPEN_MINUTES;
    int closeMinutes_ = ScheduleConfig::CLOSE_MINUTES;
};

class AvailabilityService {
public:
    AvailabilityService(const ITableRepository& tableRepo,
                        const IReservationRepository& reservationRepo);

    [[nodiscard]] DaySchedule loadDaySchedule(const QDate& date) const;

    [[nodiscard]] bool isTableAvailable(int tableId,
                                        const QDate& date,
                                        int startMinutes,
                                        int durationMinutes,
                                        int ignoreReservationId = 0) const;

private:
    const ITableRepository& tableRepo_;
    const IReservationRepository& reservationRepo_;
};

} // namespace Olkha

#endif // OLKHA_CORE_SERVICES_DAY_SCHEDULE_HPP
