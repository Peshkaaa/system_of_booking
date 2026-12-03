#ifndef OLKHA_CORE_DOMAIN_TIME_RANGE_HPP
#define OLKHA_CORE_DOMAIN_TIME_RANGE_HPP

#include <QDate>
#include <QDateTime>
#include <QString>
#include <QTime>
#include <algorithm>

namespace Olkha {

struct ScheduleConfig {
    static constexpr int OPEN_HOUR = 10;
    static constexpr int CLOSE_HOUR = 23;
    static constexpr int OPEN_MINUTES = OPEN_HOUR * 60;   // 600 (10:00 по умолчанию)
    static constexpr int CLOSE_MINUTES = CLOSE_HOUR * 60; // 1380 (23:00 по умолчанию)
    static constexpr int MAX_OVERNIGHT_CLOSE_MINUTES = 30 * 60; // 1800 = 06:00 следующего утра
    static constexpr int SLOT_MINUTES = 30;
    static constexpr int SLOTS_COUNT = (CLOSE_MINUTES - OPEN_MINUTES) / SLOT_MINUTES; // 26 по умолчанию
    static constexpr int MIN_DURATION_MINUTES = 30;
    static constexpr int MAX_DURATION_MINUTES = 300;

    [[nodiscard]] static int openMinutes() noexcept {
        return runtimeOpenMinutesRef();
    }

    [[nodiscard]] static int closeMinutes() noexcept {
        return runtimeCloseMinutesRef();
    }

    static void setRuntimeHours(int openMins, int closeMins) noexcept {
        const int snappedOpen = std::clamp((openMins / SLOT_MINUTES) * SLOT_MINUTES, 0, 23 * 60);
        const int snappedClose = std::clamp(
            (closeMins / SLOT_MINUTES) * SLOT_MINUTES,
            snappedOpen + 60,
            MAX_OVERNIGHT_CLOSE_MINUTES);
        runtimeOpenMinutesRef() = snappedOpen;
        runtimeCloseMinutesRef() = snappedClose;
    }

    static void resetRuntimeHours() noexcept {
        runtimeOpenMinutesRef() = OPEN_MINUTES;
        runtimeCloseMinutesRef() = CLOSE_MINUTES;
    }

    [[nodiscard]] static int slotsCount() noexcept {
        return std::max(1, (closeMinutes() - openMinutes()) / SLOT_MINUTES);
    }

    [[nodiscard]] static QString formatMinutes(int minutesFromMidnight, bool markNextDay = false) {
        const int clamped = std::clamp(minutesFromMidnight, 0, MAX_OVERNIGHT_CLOSE_MINUTES);
        const bool isNextDay = clamped >= 24 * 60;
        const int wrapped = clamped % (24 * 60);
        const int h = wrapped / 60;
        const int m = wrapped % 60;
        const QString base = QString("%1:%2")
                                 .arg(h, 2, 10, QChar('0'))
                                 .arg(m, 2, 10, QChar('0'));
        return (markNextDay && isNextDay) ? (base + QStringLiteral(" (+1)")) : base;
    }

    [[nodiscard]] static int parseTimeToMinutes(const QString& hhmm, int fallback = 19 * 60) {
        QString clean = hhmm.trimmed();
        bool nextDay = false;
        if (clean.contains(QStringLiteral("+1"))) {
            nextDay = true;
            clean.remove(QStringLiteral("(+1)")).remove(QStringLiteral("+1"));
            clean = clean.trimmed();
        }
        if (clean == QLatin1String("24:00")) {
            return 24 * 60;
        }
        QTime t = QTime::fromString(clean, "HH:mm");
        if (!t.isValid()) {
            t = QTime::fromString(clean, "H:mm");
            if (!t.isValid()) return fallback;
        }
        const int base = t.hour() * 60 + t.minute();
        return nextDay ? (base + 24 * 60) : base;
    }

    [[nodiscard]] static QString formatDuration(int durationMinutes) {
        const int safe = std::max(0, durationMinutes);
        const int h = safe / 60;
        const int m = safe % 60;
        if (m == 0) return QString("%1 ч.").arg(h);
        if (h == 0) return QString("%1 мин.").arg(m);
        return QString("%1 ч. %2 мин.").arg(h).arg(m);
    }

    // Возвращает true, если в момент (currentDate, currentTime) ресторан ещё ведёт ночную смену предыдущего дня
    [[nodiscard]] static bool isInOvernightTail(const QTime& currentTime) noexcept {
        if (!currentTime.isValid()) return false;
        const int rawNowMins = currentTime.hour() * 60 + currentTime.minute();
        return closeMinutes() > 24 * 60 &&
               rawNowMins < openMinutes() &&
               (rawNowMins + 24 * 60) <= closeMinutes();
    }

    // Возвращает true, если shiftDate — текущая активная дата смены (сегодня, либо вчера в ночном хвосте после 00:00)
    [[nodiscard]] static bool isDateActiveShift(const QDate& shiftDate,
                                                const QDate& currentDate,
                                                const QTime& currentTime) noexcept {
        if (!shiftDate.isValid() || !currentDate.isValid()) return false;
        if (isInOvernightTail(currentTime)) {
            return shiftDate == currentDate.addDays(-1);
        }
        return shiftDate == currentDate;
    }

    // Возвращает текущее время в координатах смены shiftDate (для ночного хвоста вчерашней смены прибавляет 1440)
    [[nodiscard]] static int effectiveShiftClockMinutes(const QDate& shiftDate,
                                                        const QDate& currentDate,
                                                        const QTime& currentTime) noexcept {
        if (!currentTime.isValid()) return 0;
        const int rawNowMins = currentTime.hour() * 60 + currentTime.minute();
        if (isInOvernightTail(currentTime) && shiftDate == currentDate.addDays(-1)) {
            return rawNowMins + 24 * 60;
        }
        return rawNowMins;
    }

private:
    static int& runtimeOpenMinutesRef() noexcept {
        static int val = OPEN_MINUTES;
        return val;
    }

    static int& runtimeCloseMinutesRef() noexcept {
        static int val = CLOSE_MINUTES;
        return val;
    }
};

struct TimeRange {
    QDateTime start;
    QDateTime end;
    int shiftStartMinutes = -1; // > 0 для ночных слотов >= 1440 (сохраняет смещение от даты смены)

    [[nodiscard]] static TimeRange fromDateAndMinutes(const QDate& date, int startMinutes, int durationMinutes) {
        const QDateTime s = QDateTime(date, QTime(0, 0)).addSecs(static_cast<qint64>(startMinutes) * 60);
        const QDateTime e = s.addSecs(static_cast<qint64>(durationMinutes) * 60);
        return TimeRange{s, e, startMinutes};
    }

    [[nodiscard]] bool isValid() const noexcept {
        return start.isValid() && end.isValid() && start < end;
    }

    [[nodiscard]] bool overlaps(const TimeRange& other) const noexcept {
        return start < other.end && other.start < end;
    }

    [[nodiscard]] bool contains(const QDateTime& point) const noexcept {
        return start <= point && point < end;
    }

    [[nodiscard]] int startMinutes() const noexcept {
        if (shiftStartMinutes >= 0) {
            return shiftStartMinutes;
        }
        return start.time().hour() * 60 + start.time().minute();
    }

    [[nodiscard]] int durationMinutes() const noexcept {
        return static_cast<int>(start.secsTo(end) / 60);
    }

    [[nodiscard]] int endMinutes() const noexcept {
        return startMinutes() + durationMinutes();
    }

    [[nodiscard]] QString formatInterval() const {
        return QString("%1–%2")
            .arg(ScheduleConfig::formatMinutes(startMinutes(), true),
                 ScheduleConfig::formatMinutes(endMinutes(), true));
    }
};

} // namespace Olkha

#endif // OLKHA_CORE_DOMAIN_TIME_RANGE_HPP
