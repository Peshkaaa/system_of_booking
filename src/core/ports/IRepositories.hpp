#ifndef OLKHA_CORE_PORTS_IREPOSITORIES_HPP
#define OLKHA_CORE_PORTS_IREPOSITORIES_HPP

#include "../domain/Entities.hpp"
#include "../domain/Result.hpp"
#include <QDate>
#include <QMap>
#include <QString>
#include <vector>

namespace Olkha {

class ITableRepository {
public:
    virtual ~ITableRepository() = default;
    [[nodiscard]] virtual std::vector<TableInfo> getAllTables() const = 0;
    [[nodiscard]] virtual std::vector<TableInfo> getAllTablesIncludingInactive() const {
        return getAllTables();
    }
    [[nodiscard]] virtual TableInfo getTableById(int id) const = 0;
    [[nodiscard]] virtual Result<int> addTable(TableInfo& table) {
        Q_UNUSED(table);
        return Result<int>::err(QStringLiteral("Операция не поддерживается репозиторием."));
    }
    [[nodiscard]] virtual StatusResult updateTable(const TableInfo& table) {
        Q_UNUSED(table);
        return StatusResult::err(QStringLiteral("Операция не поддерживается репозиторием."));
    }
    [[nodiscard]] virtual StatusResult updateTablePosition(int tableId, double planX, double planY) {
        Q_UNUSED(tableId);
        Q_UNUSED(planX);
        Q_UNUSED(planY);
        return StatusResult::err(QStringLiteral("Операция не поддерживается репозиторием."));
    }
    [[nodiscard]] virtual StatusResult softDeleteTable(int tableId) {
        Q_UNUSED(tableId);
        return StatusResult::err(QStringLiteral("Операция не поддерживается репозиторием."));
    }
};

class IDishRepository {
public:
    virtual ~IDishRepository() = default;
    [[nodiscard]] virtual std::vector<DishInfo> getAllDishes(bool includeInactive = false) const = 0;
    [[nodiscard]] virtual DishInfo getDishById(int id) const = 0;
    [[nodiscard]] virtual Result<int> addDish(DishInfo& dish) = 0;
    [[nodiscard]] virtual StatusResult updateDish(const DishInfo& dish) = 0;
    [[nodiscard]] virtual StatusResult softDeleteDish(int dishId) = 0;
};

class IReservationRepository {
public:
    virtual ~IReservationRepository() = default;
    [[nodiscard]] virtual std::vector<ReservationInfo> getReservationsByDate(const QDate& date) const = 0;
    [[nodiscard]] virtual std::vector<ReservationInfo> getReservationsByDateRange(const QDate& fromDate,
                                                                                  const QDate& toDate) const {
        std::vector<ReservationInfo> out;
        for (const auto& r : getAllReservations()) {
            if (r.visitDate >= fromDate && r.visitDate <= toDate) {
                out.push_back(r);
            }
        }
        return out;
    }
    [[nodiscard]] virtual std::vector<ReservationInfo> getAllReservations() const = 0;
    [[nodiscard]] virtual std::vector<ReservationInfo> getReservationsByGuestId(int guestId) const {
        Q_UNUSED(guestId);
        return {};
    }
    [[nodiscard]] virtual ReservationInfo getReservationById(int id) const = 0;
    [[nodiscard]] virtual ReservationInfo getReservationByBookingCode(const QString& bookingCode) const {
        const QString target = bookingCode.trimmed();
        if (target.isEmpty()) return ReservationInfo{};
        for (const auto& r : getAllReservations()) {
            if (r.bookingCode.compare(target, Qt::CaseInsensitive) == 0) {
                return r;
            }
        }
        return ReservationInfo{};
    }
    [[nodiscard]] virtual Result<int> insertReservation(const ReservationInfo& res, QString& outBookingCode) = 0;
    [[nodiscard]] virtual StatusResult updateStatus(int reservationId, ReservationStatus newStatus) = 0;
    [[nodiscard]] virtual StatusResult updateComment(int reservationId, const QString& newComment) = 0;
    [[nodiscard]] virtual StatusResult updatePreorder(int reservationId, const std::vector<PreorderItem>& items) = 0;
    [[nodiscard]] virtual StatusResult updateSchedule(int reservationId,
                                                      int newTableId,
                                                      const QDate& newDate,
                                                      int newStartMinutes,
                                                      int newDurationMinutes) = 0;
    [[nodiscard]] virtual QString findGuestNameByPhone(const QString& phone) const = 0;
};

class IWaitlistRepository {
public:
    virtual ~IWaitlistRepository() = default;
    [[nodiscard]] virtual std::vector<WaitlistInfo> getAllWaitlist() const = 0;
    [[nodiscard]] virtual std::vector<WaitlistInfo> getWaitlistByDate(const QDate& date) const {
        std::vector<WaitlistInfo> out;
        for (const auto& w : getAllWaitlist()) {
            if (w.visitDate == date) out.push_back(w);
        }
        return out;
    }
    [[nodiscard]] virtual WaitlistInfo getWaitlistById(int id) const = 0;
    [[nodiscard]] virtual Result<int> addWaitlist(const WaitlistInfo& entry) = 0;
    [[nodiscard]] virtual StatusResult removeWaitlist(int waitlistId) = 0;
};

class IReviewRepository {
public:
    virtual ~IReviewRepository() = default;
    [[nodiscard]] virtual std::vector<ReviewInfo> getReviews(int filterTableId = 0, int filterDishId = 0) const = 0;
    [[nodiscard]] virtual Result<int> addReview(const ReviewInfo& review) = 0;
    [[nodiscard]] virtual StatusResult updateManagerReply(int reviewId, const QString& reply) = 0;
    [[nodiscard]] virtual StatusResult deleteReview(int reviewId) = 0;
    [[nodiscard]] virtual QMap<int, double> getAverageRatingsByTable() const = 0;
    [[nodiscard]] virtual QMap<int, double> getAverageRatingsByDish() const = 0;
    [[nodiscard]] virtual double getOverallAverageRating() const = 0;
    [[nodiscard]] virtual int getTotalReviewsCount() const = 0;
};

class IGuestRepository {
public:
    virtual ~IGuestRepository() = default;
    [[nodiscard]] virtual std::vector<GuestProfile> getAllGuests() const = 0;
    [[nodiscard]] virtual GuestProfile getGuestById(int id) const = 0;
    [[nodiscard]] virtual GuestProfile findGuestByPhone(const QString& phone) const = 0;
    [[nodiscard]] virtual Result<int> saveGuest(GuestProfile& guest) = 0;
    [[nodiscard]] virtual StatusResult incrementNoShow(int guestId) = 0;
};

class ISettingsRepository {
public:
    virtual ~ISettingsRepository() = default;
    [[nodiscard]] virtual RestaurantSettings loadSettings() const = 0;
    [[nodiscard]] virtual StatusResult saveSettings(const RestaurantSettings& settings) = 0;
};

class IStaffRepository {
public:
    virtual ~IStaffRepository() = default;
    [[nodiscard]] virtual std::vector<StaffUser> getAllStaff(bool includeInactive = false) const = 0;
    [[nodiscard]] virtual StaffUser authenticateByPin(const QString& plainPin) const = 0;
    [[nodiscard]] virtual StaffUser authenticateStaffByPin(int staffId, const QString& plainPin) const {
        if (staffId <= 0) return StaffUser{};
        const StaffUser u = authenticateByPin(plainPin);
        return (u.id == staffId) ? u : StaffUser{};
    }
    [[nodiscard]] virtual bool hasDefaultDemoPins() const { return false; }
    [[nodiscard]] virtual Result<int> addStaff(const QString& name, StaffRole role, const QString& plainPin) = 0;
    [[nodiscard]] virtual StatusResult updateStaffPin(int staffId, const QString& newPlainPin) = 0;
    [[nodiscard]] virtual StatusResult setStaffActive(int staffId, bool active) = 0;
};

class IAuditRepository {
public:
    virtual ~IAuditRepository() = default;
    virtual void appendLog(const QString& staffName,
                           StaffRole staffRole,
                           const QString& action,
                           const QString& entityType,
                           const QString& entityId,
                           const QString& details) = 0;
    [[nodiscard]] virtual std::vector<AuditEntry> getRecentLogs(int limit = 250) const = 0;
};

} // namespace Olkha

#endif // OLKHA_CORE_PORTS_IREPOSITORIES_HPP
