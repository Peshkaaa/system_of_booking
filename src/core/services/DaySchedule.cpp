#include "DaySchedule.hpp"
#include <algorithm>

namespace Olkha {

DaySchedule::DaySchedule(QDate date,
                         std::vector<TableInfo> tables,
                         std::vector<ReservationInfo> reservations,
                         int openMinutes,
                         int closeMinutes)
    : date_(date)
    , tables_(std::move(tables))
    , reservations_(std::move(reservations))
    , openMinutes_(openMinutes)
    , closeMinutes_(std::max(openMinutes + 60, closeMinutes)) {}

TableInfo DaySchedule::tableById(int tableId) const {
    for (const auto& t : tables_) {
        if (t.id == tableId) return t;
    }
    return TableInfo{};
}

TableOccupancy DaySchedule::occupancyStatus(int tableId,
                                            int startMinutes,
                                            int durationMinutes) const {
    const int clampedDur = std::max(
        ScheduleConfig::MIN_DURATION_MINUTES,
        std::min(durationMinutes, closeMinutes_ - startMinutes));
    const int reqEnd = startMinutes + clampedDur;

    TableOccupancy result = TableOccupancy::Free;
    for (const auto& r : reservations_) {
        if (r.tableId != tableId) continue;
        if (r.status != ReservationStatus::Confirmed && r.status != ReservationStatus::Seated) continue;

        if (startMinutes < r.endMinutes() && reqEnd > r.startMinutes) {
            if (r.status == ReservationStatus::Seated) {
                return TableOccupancy::Seated;
            }
            result = TableOccupancy::Booked;
        }
    }
    return result;
}

bool DaySchedule::isTableAvailable(int tableId,
                                   int startMinutes,
                                   int durationMinutes,
                                   int ignoreReservationId) const {
    if (durationMinutes < ScheduleConfig::MIN_DURATION_MINUTES) return false;
    if (startMinutes < openMinutes_) return false;
    if (startMinutes + durationMinutes > closeMinutes_) return false;

    const int reqEnd = startMinutes + durationMinutes;
    for (const auto& r : reservations_) {
        if (r.tableId != tableId) continue;
        if (r.id == ignoreReservationId) continue;
        if (r.status != ReservationStatus::Confirmed && r.status != ReservationStatus::Seated) continue;

        if (startMinutes < r.endMinutes() && reqEnd > r.startMinutes) {
            return false;
        }
    }
    return true;
}

int DaySchedule::freeMinutesFrom(int tableId,
                                 int startMinutes,
                                 int ignoreReservationId) const {
    if (startMinutes < openMinutes_ || startMinutes >= closeMinutes_) {
        return 0;
    }

    int earliestBusy = closeMinutes_;
    for (const auto& r : reservations_) {
        if (r.tableId != tableId) continue;
        if (r.id == ignoreReservationId) continue;
        if (r.status != ReservationStatus::Confirmed && r.status != ReservationStatus::Seated) continue;

        if (r.startMinutes <= startMinutes && r.endMinutes() > startMinutes) {
            return 0; // Уже занят в начальный момент
        }
        if (r.startMinutes > startMinutes && r.startMinutes < earliestBusy) {
            earliestBusy = r.startMinutes;
        }
    }
    return std::max(0, earliestBusy - startMinutes);
}

QString DaySchedule::activeGuestBadge(int tableId,
                                      int startMinutes,
                                      int durationMinutes) const {
    const auto r = activeReservationAt(tableId, startMinutes, durationMinutes);
    if (r.id == 0) return QString{};
    const QString shortName = r.guestName.section(QLatin1Char(' '), 0, 0);
    return QString("%1 %2").arg(r.startTimeString(), shortName);
}

ReservationInfo DaySchedule::activeReservationAt(int tableId,
                                                 int startMinutes,
                                                 int durationMinutes) const {
    const int clampedDur = std::max(
        ScheduleConfig::MIN_DURATION_MINUTES,
        std::min(durationMinutes, closeMinutes_ - startMinutes));
    const int reqEnd = startMinutes + clampedDur;

    ReservationInfo matched;
    for (const auto& r : reservations_) {
        if (r.tableId != tableId) continue;
        if (r.status != ReservationStatus::Confirmed && r.status != ReservationStatus::Seated) continue;

        if (startMinutes < r.endMinutes() && reqEnd > r.startMinutes) {
            if (r.status == ReservationStatus::Seated) {
                return r;
            }
            if (matched.id == 0) {
                matched = r;
            }
        }
    }
    return matched;
}

std::vector<ReservationInfo> DaySchedule::reservationsForTable(int tableId) const {
    std::vector<ReservationInfo> out;
    for (const auto& r : reservations_) {
        if (r.tableId != tableId) continue;
        if (r.status == ReservationStatus::Cancelled) continue;
        out.push_back(r);
    }
    return out;
}

std::vector<TimelineSlotInfo> DaySchedule::halfHourSlotsForTable(int tableId) const {
    std::vector<TimelineSlotInfo> slotsList;
    const int count = std::max(1, (closeMinutes_ - openMinutes_) / ScheduleConfig::SLOT_MINUTES);
    slotsList.reserve(static_cast<size_t>(count));

    for (int m = openMinutes_; m < closeMinutes_; m += ScheduleConfig::SLOT_MINUTES) {
        TimelineSlotInfo slot;
        slot.startMinutes = m;
        slot.durationMinutes = ScheduleConfig::SLOT_MINUTES;
        slot.status = occupancyStatus(tableId, m, ScheduleConfig::SLOT_MINUTES);
        const auto activeRes = activeReservationAt(tableId, m, ScheduleConfig::SLOT_MINUTES);
        if (activeRes.id != 0) {
            slot.reservationId = activeRes.id;
            slot.guestShortName = activeRes.guestName.section(QLatin1Char(' '), 0, 0);
            slot.bookingCode = activeRes.bookingCode;
        }
        slotsList.push_back(std::move(slot));
    }
    return slotsList;
}

std::vector<HourlyOccupancyPoint> DaySchedule::hourlyOccupiedTablesCount() const {
    std::vector<HourlyOccupancyPoint> points;
    const int totalTbls = static_cast<int>(tables_.size());
    const int startHour = openMinutes_ / 60;
    const int endHour = (closeMinutes_ + 59) / 60;

    for (int h = startHour; h < endHour; ++h) {
        int busy = 0;
        const int hourStart = std::max(openMinutes_, h * 60);
        const int hourEnd = std::min(closeMinutes_, (h + 1) * 60);
        for (const auto& t : tables_) {
            bool occupied = false;
            for (const auto& r : reservations_) {
                if (r.tableId != t.id) continue;
                if (r.status == ReservationStatus::Cancelled) continue;
                if (hourStart < r.endMinutes() && hourEnd > r.startMinutes) {
                    occupied = true;
                    break;
                }
            }
            if (occupied) {
                ++busy;
            }
        }
        points.push_back(HourlyOccupancyPoint{h, busy, totalTbls});
    }
    return points;
}

AvailabilityService::AvailabilityService(const ITableRepository& tableRepo,
                                         const IReservationRepository& reservationRepo)
    : tableRepo_(tableRepo)
    , reservationRepo_(reservationRepo) {}

DaySchedule AvailabilityService::loadDaySchedule(const QDate& date) const {
    return DaySchedule(date,
                       tableRepo_.getAllTables(),
                       reservationRepo_.getReservationsByDate(date),
                       ScheduleConfig::openMinutes(),
                       ScheduleConfig::closeMinutes());
}

bool AvailabilityService::isTableAvailable(int tableId,
                                           const QDate& date,
                                           int startMinutes,
                                           int durationMinutes,
                                           int ignoreReservationId) const {
    const auto schedule = loadDaySchedule(date);
    return schedule.isTableAvailable(tableId, startMinutes, durationMinutes, ignoreReservationId);
}

} // namespace Olkha
