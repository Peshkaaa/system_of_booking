#ifndef OLKHA_APP_MODELS_HPP
#define OLKHA_APP_MODELS_HPP

#include "core/domain/Entities.hpp"
#include "core/services/DaySchedule.hpp"
#include "core/services/PricingService.hpp"
#include <QAbstractListModel>
#include <QMap>
#include <QVariantList>
#include <vector>

namespace Olkha {

namespace DishPhotoUtils {
[[nodiscard]] QString presetPhotoUrl(int presetIndex);
[[nodiscard]] QString resolvePhotoUrl(int dishId,
                                      const QString& imagePath,
                                      const QString& customPhotosDir);
} // namespace DishPhotoUtils

// ============================================================================
// 1. FloorPlanModel — Столы на 2D-карте зала и в Шахматке дня
// ============================================================================
class FloorPlanModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        TableIdRole = Qt::UserRole + 1,
        CodeRole,
        ZoneNameRole,
        ZoneKindRole,
        CapacityRole,
        GridXRole,
        GridYRole,
        PlanXRole,
        PlanYRole,
        WidthRatioRole,
        HeightRatioRole,
        ShapeRole,
        HasOutletRole,
        IsQuietRole,
        HasSofaRole,
        NearWindowRole,
        MinDepositMinorRole,
        MinDepositTextRole,
        DescriptionRole,
        OccupancyRole,
        RatingRole,
        GuestBadgeRole,
        FreeMinutesRole,
        FreeWindowTextRole,
        IsSelectedRole,
        MatchesFilterRole,
        IsSearchMatchRole,
        DayReservationsRole,
        DayRevenueMajorRole,
        DayRevenueTextRole,
        DayBookingsCountRole,
        HeatRatioRole,
        VisitProgressRatioRole,
        ActiveIntervalTextRole,
        ActivePartySizeRole,
        ActiveOccasionRole
    };

    explicit FloorPlanModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void updateFloor(const DaySchedule& schedule,
                     int activeMinutes,
                     int durationMinutes,
                     const QMap<int, double>& ratingsByTable,
                     int selectedTableId,
                     int capacityFilter);

    void setSelectedTableId(int tableId);
    void setCapacityFilter(int minCapacity);
    void setSearchQuery(const QString& query);
    Q_INVOKABLE int tableIdAtRow(int row) const;
    Q_INVOKABLE QString tableCodeAtRow(int row) const;

signals:
    void countChanged();

private:
    struct Item {
        TableInfo table;
        TableOccupancy occupancy = TableOccupancy::Free;
        double rating = 0.0;
        QString guestBadge;
        int freeMinutes = 0;
        QString searchHaystack;
        QVariantList dayReservations;
        Money dayRevenue;
        int dayBookingsCount = 0;
        double heatRatio = 0.0;
        double visitProgressRatio = 0.0;
        QString activeIntervalText;
        int activePartySize = 0;
        QString activeOccasion;
    };
    [[nodiscard]] bool itemMatchesSearch(const Item& it) const;
    std::vector<Item> items_;
    int selectedTableId_ = 1;
    int capacityFilter_ = 0;
    QString searchQuery_;
};

// ============================================================================
// 2. TimelineSlotModel — Получасовые слоты выбранного стола
// ============================================================================
class TimelineSlotModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        StartMinutesRole = Qt::UserRole + 1,
        TimeTextRole,
        IsFullHourRole,
        HourNumberRole,
        StatusRole,
        ReservationIdRole,
        GuestShortNameRole,
        BookingCodeRole,
        IsActiveSlotRole
    };

    explicit TimelineSlotModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setSlotsData(std::vector<TimelineSlotInfo> slotsData, int activeStartMinutes, int activeDurationMinutes);

signals:
    void countChanged();

private:
    std::vector<TimelineSlotInfo> slots_;
    int activeStart_ = 1140;
    int activeEnd_ = 1260;
};

// ============================================================================
// 3. ReservationListModel — Журнал бронирований с фильтрацией
// ============================================================================
class ReservationListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        ReservationIdRole = Qt::UserRole + 1,
        BookingCodeRole,
        GuestNameRole,
        GuestPhoneRole,
        VisitDateRole,
        StartMinutesRole,
        DurationMinutesRole,
        IntervalTextRole,
        PartySizeRole,
        TableIdRole,
        TableCodeRole,
        TableZoneRole,
        ChannelRole,
        ChannelLabelRole,
        StatusRole,
        StatusLabelRole,
        OccasionRole,
        CommentRole,
        PreorderSummaryRole,
        PreorderCountRole,
        TotalAmountTextRole,
        CanCheckInRole,
        CanCheckOutRole,
        CanCancelRole,
        CanRescheduleRole,
        CanMarkNoShowRole,
        CanEditPreorderRole,
        IsOverdueRole,
        GuestIsVipRole,
        GuestNotesRole,
        GuestHasAllergyRole
    };

    explicit ReservationListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setReservations(std::vector<ReservationInfo> allReservations,
                         const QMap<int, TableInfo>& tablesById,
                         const QMap<int, GuestProfile>& guestsById = {},
                         const QMap<QString, GuestProfile>& guestsByPhone = {});
    void setFilters(const QString& searchKeyword,
                    const QString& statusFilter,
                    const QString& channelFilter);

    [[nodiscard]] ReservationInfo reservationAtRow(int row) const;
    [[nodiscard]] ReservationInfo reservationById(int reservationId) const;
    [[nodiscard]] const std::vector<ReservationInfo>& allReservations() const noexcept { return all_; }

signals:
    void countChanged();

private:
    void rebuildFiltered();
    [[nodiscard]] GuestProfile guestForReservation(const ReservationInfo& r) const;

    std::vector<ReservationInfo> all_;
    std::vector<ReservationInfo> filtered_;
    QMap<int, TableInfo> tablesById_;
    QMap<int, GuestProfile> guestsById_;
    QMap<QString, GuestProfile> guestsByPhone_;
    QString searchKeyword_;
    QString statusFilter_;
    QString channelFilter_;
};

// ============================================================================
// 4. WaitlistModel — Лист ожидания
// ============================================================================
class WaitlistModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        WaitlistIdRole = Qt::UserRole + 1,
        GuestNameRole,
        GuestPhoneRole,
        VisitDateRole,
        PreferredMinutesRole,
        PreferredTimeTextRole,
        PartySizeRole,
        CommentRole
    };

    explicit WaitlistModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setEntries(std::vector<WaitlistInfo> entries);
    [[nodiscard]] WaitlistInfo entryById(int waitlistId) const;

signals:
    void countChanged();

private:
    std::vector<WaitlistInfo> entries_;
};

// ============================================================================
// 5. PreorderCartModel — Корзина предзаказа
// ============================================================================
class PreorderCartModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY cartChanged)
    Q_PROPERTY(int totalDishesCount READ totalDishesCount NOTIFY cartChanged)
    Q_PROPERTY(QString rawSubtotalText READ rawSubtotalText NOTIFY cartChanged)
    Q_PROPERTY(QString discountText READ discountText NOTIFY cartChanged)
    Q_PROPERTY(QString finalTotalText READ finalTotalText NOTIFY cartChanged)
    Q_PROPERTY(bool isOnline READ isOnline WRITE setIsOnline NOTIFY cartChanged)
public:
    enum Roles {
        DishIdRole = Qt::UserRole + 1,
        DishNameRole,
        UnitPriceTextRole,
        QuantityRole,
        LineTotalTextRole,
        CategoryRole,
        PhotoUrlRole
    };

    explicit PreorderCartModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] bool isOnline() const noexcept { return isOnline_; }
    void setIsOnline(bool online);
    void setLocked(bool locked) noexcept { locked_ = locked; }
    void setCustomPhotosDir(const QString& dirPath);
    void notifyPricingParametersChanged();

    [[nodiscard]] int totalDishesCount() const noexcept;
    [[nodiscard]] QString rawSubtotalText() const;
    [[nodiscard]] QString discountText() const;
    [[nodiscard]] QString finalTotalText() const;

    Q_INVOKABLE void addDish(int dishId,
                             const QString& dishName,
                             qint64 unitPriceMinor,
                             int quantity = 1,
                             const QString& category = QString{},
                             const QString& imagePath = QString{});
    Q_INVOKABLE void changeQuantityAt(int row, int delta);
    Q_INVOKABLE void removeAt(int row);
    Q_INVOKABLE void clear();

    void removeByDishId(int dishId);
    void updateDishInfo(int dishId,
                        const QString& dishName,
                        qint64 unitPriceMinor,
                        const QString& category = QString{},
                        const QString& imagePath = QStringLiteral("__KEEP__"));
    void forceClear();

    [[nodiscard]] const std::vector<PreorderItem>& items() const noexcept { return items_; }

signals:
    void cartChanged();

private:
    struct DishVisualMeta {
        QString category;
        QString imagePath;
    };
    std::vector<PreorderItem> items_;
    QMap<int, DishVisualMeta> dishMeta_;
    QString customPhotosDir_;
    bool isOnline_ = true;
    bool locked_ = false;
};

// ============================================================================
// 6. DishListModel — Меню ресторана с фильтрацией
// ============================================================================
class DishListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        DishIdRole = Qt::UserRole + 1,
        NameRole,
        CategoryRole,
        PriceMinorRole,
        PriceMajorRole,
        PriceTextRole,
        WeightGramsRole,
        CaloriesRole,
        PrepTimeMinRole,
        TagsListRole,
        TagsTextRole,
        DescriptionRole,
        RatingRole,
        IsChefHitRole,
        ImagePathRole,
        PhotoUrlRole
    };

    explicit DishListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setCustomPhotosDir(const QString& dirPath);
    void setDishes(std::vector<DishInfo> dishes, const QMap<int, double>& ratingsByDish);
    void setFilters(const QString& category,
                    const QString& tag,
                    const QString& keyword,
                    double maxPriceMajor);

    [[nodiscard]] DishInfo dishById(int dishId) const;
    [[nodiscard]] double ratingForDish(int dishId) const { return ratings_.value(dishId, 0.0); }
    [[nodiscard]] const std::vector<DishInfo>& allDishes() const noexcept { return all_; }

signals:
    void countChanged();

private:
    void rebuildFiltered();

    std::vector<DishInfo> all_;
    std::vector<DishInfo> filtered_;
    QMap<int, double> ratings_;
    QString customPhotosDir_;
    QString categoryFilter_;
    QString tagFilter_;
    QString keywordFilter_;
    double maxPriceMajor_ = 0.0;
};

// ============================================================================
// 7. ReviewListModel — Лента отзывов
// ============================================================================
class ReviewListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        ReviewIdRole = Qt::UserRole + 1,
        AuthorNameRole,
        ReviewDateRole,
        RatingRole,
        TableIdRole,
        TableCodeRole,
        DishIdRole,
        DishNameRole,
        TargetBadgeRole,
        CommentRole,
        ManagerReplyRole,
        HasReplyRole
    };

    explicit ReviewListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setReviews(std::vector<ReviewInfo> reviews);
    [[nodiscard]] ReviewInfo reviewById(int reviewId) const;

signals:
    void countChanged();

private:
    std::vector<ReviewInfo> reviews_;
};

// ============================================================================
// 8. TableRecommendationModel — Результаты подбора столов
// ============================================================================
class TableRecommendationModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        TableIdRole = Qt::UserRole + 1,
        CodeRole,
        ZoneRole,
        CapacityRole,
        MatchScoreRole,
        AvgRatingRole,
        FreeMinutesRole,
        FreeWindowTextRole,
        MinDepositTextRole,
        ReasonsListRole,
        ReasonsTextRole
    };

    explicit TableRecommendationModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setRecommendations(std::vector<TableRecommendation> recs);
    [[nodiscard]] TableRecommendation recommendationAt(int row) const;

signals:
    void countChanged();

private:
    std::vector<TableRecommendation> recs_;
};

// ============================================================================
// 9. MenuSetListModel — Рекомендованные гастрономические сеты
// ============================================================================
class MenuSetListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        SetIndexRole = Qt::UserRole + 1,
        TitleRole,
        ExplanationRole,
        TotalPriceTextRole,
        TotalCaloriesRole,
        MaxPrepTimeMinRole,
        DishesListRole,
        DishesSummaryRole
    };

    explicit MenuSetListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setCustomPhotosDir(const QString& dirPath);
    void setMenuSets(std::vector<MenuSetRecommendation> sets);
    void updateDishPresentation(int dishId, const QString& name, const QString& category, const QString& imagePath);
    [[nodiscard]] MenuSetRecommendation menuSetAt(int row) const;

signals:
    void countChanged();

private:
    std::vector<MenuSetRecommendation> sets_;
    QString customPhotosDir_;
};

// ============================================================================
// 10. HourlyLoadModel и 11. ZoneRevenueModel — Модели для графиков аналитики
// ============================================================================
class HourlyLoadModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(int peakOccupied READ peakOccupied NOTIFY peakChanged)
public:
    enum Roles {
        HourRole = Qt::UserRole + 1,
        HourTextRole,
        OccupiedCountRole,
        TotalTablesRole,
        LoadRatioRole,
        LoadPercentRole
    };

    explicit HourlyLoadModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int peakOccupied() const noexcept { return peakOccupied_; }
    void setPoints(std::vector<HourlyOccupancyPoint> points);

signals:
    void countChanged();
    void peakChanged();

private:
    std::vector<HourlyOccupancyPoint> points_;
    int peakOccupied_ = 0;
};

class ZoneRevenueModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(QVariantList segments READ segments NOTIFY segmentsChanged)
public:
    enum Roles {
        ZoneNameRole = Qt::UserRole + 1,
        ZoneKindRole,
        FactRevenueMajorRole,
        FactRevenueTextRole,
        TotalExpectedMajorRole,
        TotalExpectedTextRole,
        ShareRatioRole,
        BookingsCountRole,
        GuestsCountRole
    };

    explicit ZoneRevenueModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] QVariantList segments() const;
    void setPoints(std::vector<ZoneRevenuePoint> points);

signals:
    void countChanged();
    void segmentsChanged();

private:
    std::vector<ZoneRevenuePoint> points_;
    qint64 totalExpectedSumMinor_ = 0;
};

// ============================================================================
// 12. GuestListModel — CRM-база гостей ресторана
// ============================================================================
class GuestListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        GuestIdRole = Qt::UserRole + 1,
        NameRole,
        PhoneRole,
        IsVipRole,
        IsBlacklistedRole,
        NoShowCountRole,
        VisitsCountRole,
        TotalSpentTextRole,
        LastVisitDateRole,
        NotesRole
    };

    explicit GuestListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setGuests(std::vector<GuestProfile> guests);
    void setFilters(const QString& searchKeyword, const QString& filterMode);

    [[nodiscard]] GuestProfile guestById(int guestId) const;
    [[nodiscard]] const std::vector<GuestProfile>& allGuests() const noexcept { return all_; }
    [[nodiscard]] int totalCount() const noexcept { return static_cast<int>(all_.size()); }
    [[nodiscard]] int vipCount() const noexcept;
    [[nodiscard]] int blacklistedCount() const noexcept;

signals:
    void countChanged();

private:
    void rebuildFiltered();

    std::vector<GuestProfile> all_;
    std::vector<GuestProfile> filtered_;
    QString searchKeyword_;
    QString filterMode_ = QStringLiteral("all"); // "all", "vip", "regular", "blacklist"
};

// ============================================================================
// 13. StaffListModel — Сотрудники и роли доступа (RBAC)
// ============================================================================
class StaffListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        StaffIdRole = Qt::UserRole + 1,
        NameRole,
        RoleRole,
        RoleLabelRole,
        IsActiveRole
    };

    explicit StaffListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setStaff(std::vector<StaffUser> staff);
    Q_INVOKABLE QVariantMap preferredActiveStaff(int preferredId = 0) const;

signals:
    void countChanged();

private:
    std::vector<StaffUser> staff_;
};

// ============================================================================
// 14. AuditLogModel — Журнал аудита действий сотрудников
// ============================================================================
class AuditLogModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        AuditIdRole = Qt::UserRole + 1,
        CreatedAtRole,
        StaffNameRole,
        StaffRoleRole,
        StaffRoleLabelRole,
        ActionRole,
        EntityTypeRole,
        EntityIdRole,
        DetailsRole
    };

    explicit AuditLogModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setEntries(std::vector<AuditEntry> entries);
    void setSearchKeyword(const QString& keyword);

signals:
    void countChanged();

private:
    void rebuildFiltered();

    std::vector<AuditEntry> all_;
    std::vector<AuditEntry> filtered_;
    QString searchKeyword_;
};

} // namespace Olkha

#endif // OLKHA_APP_MODELS_HPP
