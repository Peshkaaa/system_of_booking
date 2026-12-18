#ifndef OLKHA_DATA_SQL_REPOSITORIES_HPP
#define OLKHA_DATA_SQL_REPOSITORIES_HPP

#include "Database.hpp"
#include "core/ports/IRepositories.hpp"

namespace Olkha {

class SqlTableRepository final : public ITableRepository {
public:
    explicit SqlTableRepository(Database& db);
    [[nodiscard]] std::vector<TableInfo> getAllTables() const override;
    [[nodiscard]] std::vector<TableInfo> getAllTablesIncludingInactive() const override;
    [[nodiscard]] TableInfo getTableById(int id) const override;
    [[nodiscard]] Result<int> addTable(TableInfo& table) override;
    [[nodiscard]] StatusResult updateTable(const TableInfo& table) override;
    [[nodiscard]] StatusResult updateTablePosition(int tableId, double planX, double planY) override;
    [[nodiscard]] StatusResult softDeleteTable(int tableId) override;

private:
    Database& db_;
    [[nodiscard]] int ensureZoneId(const QString& zoneName, int fallbackZoneId = 3);
    static void applyProportionalSize(TableInfo& table);
};

class SqlDishRepository final : public IDishRepository {
public:
    explicit SqlDishRepository(Database& db);
    [[nodiscard]] std::vector<DishInfo> getAllDishes(bool includeInactive = false) const override;
    [[nodiscard]] DishInfo getDishById(int id) const override;
    [[nodiscard]] Result<int> addDish(DishInfo& dish) override;
    [[nodiscard]] StatusResult updateDish(const DishInfo& dish) override;
    [[nodiscard]] StatusResult softDeleteDish(int dishId) override;

private:
    Database& db_;
    [[nodiscard]] int ensureCategoryId(const QString& categoryName);
    [[nodiscard]] StatusResult replaceDishTags(int dishId, const QStringList& tags);
    [[nodiscard]] QMap<int, QStringList> loadTagsByDishId() const;
};

class SqlReservationRepository final : public IReservationRepository {
public:
    explicit SqlReservationRepository(Database& db);
    [[nodiscard]] std::vector<ReservationInfo> getReservationsByDate(const QDate& date) const override;
    [[nodiscard]] std::vector<ReservationInfo> getReservationsByDateRange(const QDate& fromDate,
                                                                          const QDate& toDate) const override;
    [[nodiscard]] std::vector<ReservationInfo> getAllReservations() const override;
    [[nodiscard]] std::vector<ReservationInfo> getReservationsByGuestId(int guestId) const override;
    [[nodiscard]] ReservationInfo getReservationById(int id) const override;
    [[nodiscard]] ReservationInfo getReservationByBookingCode(const QString& bookingCode) const override;
    [[nodiscard]] Result<int> insertReservation(const ReservationInfo& res, QString& outBookingCode) override;
    [[nodiscard]] StatusResult updateStatus(int reservationId, ReservationStatus newStatus) override;
    [[nodiscard]] StatusResult updateComment(int reservationId, const QString& newComment) override;
    [[nodiscard]] StatusResult updatePreorder(int reservationId, const std::vector<PreorderItem>& items) override;
    [[nodiscard]] StatusResult updateSchedule(int reservationId,
                                              int newTableId,
                                              const QDate& newDate,
                                              int newStartMinutes,
                                              int newDurationMinutes) override;
    [[nodiscard]] QString findGuestNameByPhone(const QString& phone) const override;

private:
    Database& db_;
    void attachPreordersBatch(std::vector<ReservationInfo>& reservations) const;
    [[nodiscard]] int ensureGuest(const QString& guestName, const QString& guestPhone);
    [[nodiscard]] bool hasOverlappingActiveReservation(int tableId,
                                                       const QDate& date,
                                                       int startMinutes,
                                                       int durationMinutes,
                                                       int ignoreReservationId = 0) const;
};

class SqlWaitlistRepository final : public IWaitlistRepository {
public:
    explicit SqlWaitlistRepository(Database& db);
    [[nodiscard]] std::vector<WaitlistInfo> getAllWaitlist() const override;
    [[nodiscard]] std::vector<WaitlistInfo> getWaitlistByDate(const QDate& date) const override;
    [[nodiscard]] WaitlistInfo getWaitlistById(int id) const override;
    [[nodiscard]] Result<int> addWaitlist(const WaitlistInfo& entry) override;
    [[nodiscard]] StatusResult removeWaitlist(int waitlistId) override;

private:
    Database& db_;
};

class SqlReviewRepository final : public IReviewRepository {
public:
    explicit SqlReviewRepository(Database& db);
    [[nodiscard]] std::vector<ReviewInfo> getReviews(int filterTableId = 0, int filterDishId = 0) const override;
    [[nodiscard]] Result<int> addReview(const ReviewInfo& review) override;
    [[nodiscard]] StatusResult updateManagerReply(int reviewId, const QString& reply) override;
    [[nodiscard]] StatusResult deleteReview(int reviewId) override;
    [[nodiscard]] QMap<int, double> getAverageRatingsByTable() const override;
    [[nodiscard]] QMap<int, double> getAverageRatingsByDish() const override;
    [[nodiscard]] double getOverallAverageRating() const override;
    [[nodiscard]] int getTotalReviewsCount() const override;

private:
    Database& db_;
};

class SqlGuestRepository final : public IGuestRepository {
public:
    explicit SqlGuestRepository(Database& db);
    [[nodiscard]] std::vector<GuestProfile> getAllGuests() const override;
    [[nodiscard]] GuestProfile getGuestById(int id) const override;
    [[nodiscard]] GuestProfile findGuestByPhone(const QString& phone) const override;
    [[nodiscard]] Result<int> saveGuest(GuestProfile& guest) override;
    [[nodiscard]] StatusResult incrementNoShow(int guestId) override;

private:
    Database& db_;
    [[nodiscard]] GuestProfile mapGuestWithStats(const QSqlQuery& q) const;
    [[nodiscard]] QMap<int, Money> loadActualSpentByGuestId() const;
    [[nodiscard]] Money loadActualSpentForGuest(int guestId) const;
};

class SqlSettingsRepository final : public ISettingsRepository {
public:
    explicit SqlSettingsRepository(Database& db);
    [[nodiscard]] RestaurantSettings loadSettings() const override;
    [[nodiscard]] StatusResult saveSettings(const RestaurantSettings& settings) override;

private:
    Database& db_;
};

class SqlStaffRepository final : public IStaffRepository {
public:
    explicit SqlStaffRepository(Database& db);
    [[nodiscard]] std::vector<StaffUser> getAllStaff(bool includeInactive = false) const override;
    [[nodiscard]] StaffUser authenticateByPin(const QString& plainPin) const override;
    [[nodiscard]] StaffUser authenticateStaffByPin(int staffId, const QString& plainPin) const override;
    [[nodiscard]] bool hasDefaultDemoPins() const override;
    [[nodiscard]] Result<int> addStaff(const QString& name, StaffRole role, const QString& plainPin) override;
    [[nodiscard]] StatusResult updateStaffPin(int staffId, const QString& newPlainPin) override;
    [[nodiscard]] StatusResult setStaffActive(int staffId, bool active) override;

private:
    Database& db_;
    [[nodiscard]] int findStaffIdByPin(const QString& cleanPin, bool includeInactive) const;
};

class SqlAuditRepository final : public IAuditRepository {
public:
    explicit SqlAuditRepository(Database& db);
    void appendLog(const QString& staffName,
                   StaffRole staffRole,
                   const QString& action,
                   const QString& entityType,
                   const QString& entityId,
                   const QString& details) override;
    [[nodiscard]] std::vector<AuditEntry> getRecentLogs(int limit = 250) const override;

private:
    Database& db_;
};

} // namespace Olkha

#endif // OLKHA_DATA_SQL_REPOSITORIES_HPP
