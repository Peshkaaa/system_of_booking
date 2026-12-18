#ifndef OLKHA_APP_CONTROLLER_HPP
#define OLKHA_APP_CONTROLLER_HPP

#include "Models.hpp"
#include "core/services/AnalyticsService.hpp"
#include "core/services/DaySchedule.hpp"
#include "core/services/RecommendationServices.hpp"
#include "core/services/ReservationService.hpp"
#include "data/Database.hpp"
#include "data/SqlRepositories.hpp"
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

class TestApp;
class TestQml;

namespace Olkha {

class AppController : public QObject {
    Q_OBJECT
    friend class ::TestApp;
    friend class ::TestQml;

    // Навигация и тема (страницы 0..6)
    Q_PROPERTY(int currentPage READ currentPage WRITE setCurrentPage NOTIFY currentPageChanged)
    Q_PROPERTY(bool isDarkTheme READ isDarkTheme WRITE setIsDarkTheme NOTIFY isDarkThemeChanged)
    Q_PROPERTY(bool sidebarCollapsed READ sidebarCollapsed WRITE setSidebarCollapsed NOTIFY sidebarCollapsedChanged)

    // Авторизация персонала и права доступа
    Q_PROPERTY(bool isLocked READ isLocked NOTIFY authChanged)
    Q_PROPERTY(int currentStaffId READ currentStaffId NOTIFY authChanged)
    Q_PROPERTY(QString currentStaffName READ currentStaffName NOTIFY authChanged)
    Q_PROPERTY(QString currentStaffRole READ currentStaffRole NOTIFY authChanged)
    Q_PROPERTY(QString currentStaffRoleLabel READ currentStaffRoleLabel NOTIFY authChanged)
    Q_PROPERTY(bool isManager READ isManager NOTIFY authChanged)
    Q_PROPERTY(bool hasDefaultDemoPins READ hasDefaultDemoPins NOTIFY authChanged)
    Q_PROPERTY(int pinLockoutSecondsRemaining READ pinLockoutSecondsRemaining NOTIFY pinLockoutChanged)
    Q_PROPERTY(int pinFailedAttempts READ pinFailedAttempts NOTIFY pinLockoutChanged)
    Q_PROPERTY(QString pinErrorMessage READ pinErrorMessage NOTIFY pinLockoutChanged)

    // Параметры ресторана и расписания (включая ночные смены до 06:00 +1)
    Q_PROPERTY(QString restaurantName READ restaurantName NOTIFY settingsChanged)
    Q_PROPERTY(QString restaurantSubtitle READ restaurantSubtitle NOTIFY settingsChanged)
    Q_PROPERTY(QString currencyCode READ currencyCode NOTIFY settingsChanged)
    Q_PROPERTY(int openMinutes READ openMinutes NOTIFY settingsChanged)
    Q_PROPERTY(int closeMinutes READ closeMinutes NOTIFY settingsChanged)
    Q_PROPERTY(int lastSlotMinutes READ lastSlotMinutes NOTIFY settingsChanged)
    Q_PROPERTY(QString openTimeText READ openTimeText NOTIFY settingsChanged)
    Q_PROPERTY(QString closeTimeText READ closeTimeText NOTIFY settingsChanged)
    Q_PROPERTY(int onlineDiscountPercent READ onlineDiscountPercent NOTIFY settingsChanged)
    Q_PROPERTY(double avgCheckMajor READ avgCheckMajor NOTIFY settingsChanged)
    Q_PROPERTY(QString dbFilePath READ dbFilePath CONSTANT)
    Q_PROPERTY(QString dbDisplayPath READ dbDisplayPath CONSTANT)
    Q_PROPERTY(int dbSchemaVersion READ dbSchemaVersion CONSTANT)
    Q_PROPERTY(QStringList backupFiles READ backupFiles NOTIFY backupsChanged)

    // Режимы экрана Зала (0 = 2D-план, 1 = Шахматка дня; Конструктор зала Drag&Drop; Тепловая карта; Живая лента; Развёрнутый режим)
    Q_PROPERTY(int floorViewMode READ floorViewMode WRITE setFloorViewMode NOTIFY floorViewModeChanged)
    Q_PROPERTY(bool floorEditMode READ floorEditMode WRITE setFloorEditMode NOTIFY floorEditModeChanged)
    Q_PROPERTY(bool floorHeatmapMode READ floorHeatmapMode WRITE setFloorHeatmapMode NOTIFY floorHeatmapModeChanged)
    Q_PROPERTY(bool floorLiveFeedOpen READ floorLiveFeedOpen WRITE setFloorLiveFeedOpen NOTIFY floorLiveFeedOpenChanged)
    Q_PROPERTY(bool floorExpandedMode READ floorExpandedMode WRITE setFloorExpandedMode NOTIFY floorExpandedModeChanged)

    // Глобальный фильтр времени («Машина времени» с шагом 30 минут)
    Q_PROPERTY(QString selectedDate READ selectedDate WRITE setSelectedDate NOTIFY dateTimeFilterChanged)
    Q_PROPERTY(bool isSelectedDateToday READ isSelectedDateToday NOTIFY dateTimeFilterChanged)
    Q_PROPERTY(int currentClockMinutes READ currentClockMinutes NOTIFY clockTicked)
    Q_PROPERTY(int selectedMinutes READ selectedMinutes WRITE setSelectedMinutes NOTIFY dateTimeFilterChanged)
    Q_PROPERTY(QString selectedTimeText READ selectedTimeText NOTIFY dateTimeFilterChanged)
    Q_PROPERTY(int durationMinutes READ durationMinutes WRITE setDurationMinutes NOTIFY dateTimeFilterChanged)
    Q_PROPERTY(QString durationText READ durationText NOTIFY dateTimeFilterChanged)
    Q_PROPERTY(int maxDurationMinutes READ maxDurationMinutes NOTIFY dateTimeFilterChanged)
    Q_PROPERTY(int capacityFilter READ capacityFilter WRITE setCapacityFilter NOTIFY capacityFilterChanged)
    Q_PROPERTY(QString floorSearchQuery READ floorSearchQuery WRITE setFloorSearchQuery NOTIFY floorSearchQueryChanged)

    // Карточка выбранного столика на 2D-карте и контекстная активная бронь
    Q_PROPERTY(int selectedTableId READ selectedTableId WRITE setSelectedTableId NOTIFY selectedTableChanged)
    Q_PROPERTY(QString selectedTableCode READ selectedTableCode NOTIFY selectedTableChanged)
    Q_PROPERTY(QString selectedTableZone READ selectedTableZone NOTIFY selectedTableChanged)
    Q_PROPERTY(int selectedTableCapacity READ selectedTableCapacity NOTIFY selectedTableChanged)
    Q_PROPERTY(QString selectedTableDepositText READ selectedTableDepositText NOTIFY selectedTableChanged)
    Q_PROPERTY(double selectedTableRating READ selectedTableRating NOTIFY selectedTableChanged)
    Q_PROPERTY(QStringList selectedTableFeatures READ selectedTableFeatures NOTIFY selectedTableChanged)
    Q_PROPERTY(QString selectedTableDescription READ selectedTableDescription NOTIFY selectedTableChanged)
    Q_PROPERTY(int selectedTableOccupancy READ selectedTableOccupancy NOTIFY selectedTableChanged)
    Q_PROPERTY(QString selectedTableStatusText READ selectedTableStatusText NOTIFY selectedTableChanged)
    Q_PROPERTY(QString selectedTableFreeWindowText READ selectedTableFreeWindowText NOTIFY selectedTableChanged)
    Q_PROPERTY(QString selectedTableGuestBadge READ selectedTableGuestBadge NOTIFY selectedTableChanged)
    Q_PROPERTY(QVariantList selectedTableReviews READ selectedTableReviews NOTIFY selectedTableChanged)
    Q_PROPERTY(QVariantMap selectedTableActiveReservation READ selectedTableActiveReservation NOTIFY selectedTableChanged)
    Q_PROPERTY(QVariantList dayActiveReservations READ dayActiveReservations NOTIFY summaryChanged)
    Q_PROPERTY(int dayActiveReservationsCount READ dayActiveReservationsCount NOTIFY summaryChanged)

    // KPI-шапка (4 карточки) и сводка аналитики
    Q_PROPERTY(QString kpiFreeTablesValue READ kpiFreeTablesValue NOTIFY summaryChanged)
    Q_PROPERTY(QString kpiFreeTablesSub READ kpiFreeTablesSub NOTIFY summaryChanged)
    Q_PROPERTY(QString kpiSeatedValue READ kpiSeatedValue NOTIFY summaryChanged)
    Q_PROPERTY(QString kpiSeatedSub READ kpiSeatedSub NOTIFY summaryChanged)
    Q_PROPERTY(QString kpiWaitlistValue READ kpiWaitlistValue NOTIFY summaryChanged)
    Q_PROPERTY(QString kpiWaitlistSub READ kpiWaitlistSub NOTIFY summaryChanged)
    Q_PROPERTY(QString kpiRevenueValue READ kpiRevenueValue NOTIFY summaryChanged)
    Q_PROPERTY(QString kpiRevenueSub READ kpiRevenueSub NOTIFY summaryChanged)

    Q_PROPERTY(QString analyticsPeriod READ analyticsPeriod WRITE setAnalyticsPeriod NOTIFY analyticsChanged)
    Q_PROPERTY(QString analyticsPeriodLabel READ analyticsPeriodLabel NOTIFY analyticsChanged)
    Q_PROPERTY(int analyticsActiveCount READ analyticsActiveCount NOTIFY analyticsChanged)
    Q_PROPERTY(int analyticsOnlineCount READ analyticsOnlineCount NOTIFY analyticsChanged)
    Q_PROPERTY(int analyticsWalkInCount READ analyticsWalkInCount NOTIFY analyticsChanged)
    Q_PROPERTY(int analyticsCancelledCount READ analyticsCancelledCount NOTIFY analyticsChanged)
    Q_PROPERTY(int analyticsTotalGuests READ analyticsTotalGuests NOTIFY analyticsChanged)
    Q_PROPERTY(QString analyticsFactRevenueText READ analyticsFactRevenueText NOTIFY analyticsChanged)
    Q_PROPERTY(QString analyticsForecastRevenueText READ analyticsForecastRevenueText NOTIFY analyticsChanged)
    Q_PROPERTY(QString analyticsOverallRatingText READ analyticsOverallRatingText NOTIFY analyticsChanged)
    Q_PROPERTY(int analyticsTotalReviews READ analyticsTotalReviews NOTIFY analyticsChanged)

    // Сводка CRM гостей
    Q_PROPERTY(int guestsTotalCount READ guestsTotalCount NOTIFY guestsSummaryChanged)
    Q_PROPERTY(int guestsVipCount READ guestsVipCount NOTIFY guestsSummaryChanged)
    Q_PROPERTY(int guestsBlacklistedCount READ guestsBlacklistedCount NOTIFY guestsSummaryChanged)

    // Черновик формы бронирования (для предзаполнения с карты или из рекомендаций)
    Q_PROPERTY(QString draftChannel READ draftChannel WRITE setDraftChannel NOTIFY draftBookingChanged)
    Q_PROPERTY(int draftTableId READ draftTableId WRITE setDraftTableId NOTIFY draftBookingChanged)
    Q_PROPERTY(int draftPartySize READ draftPartySize WRITE setDraftPartySize NOTIFY draftBookingChanged)
    Q_PROPERTY(QString draftOccasion READ draftOccasion WRITE setDraftOccasion NOTIFY draftBookingChanged)

    // Toast-уведомления (с поддержкой кнопки «Вернуть»)
    Q_PROPERTY(bool toastVisible READ toastVisible NOTIFY toastChanged)
    Q_PROPERTY(QString toastMessage READ toastMessage NOTIFY toastChanged)
    Q_PROPERTY(QString toastKind READ toastKind NOTIFY toastChanged)
    Q_PROPERTY(QString toastActionLabel READ toastActionLabel NOTIFY toastChanged)

    // Модели для QML (14 моделей)
    Q_PROPERTY(FloorPlanModel* floorModel READ floorModel CONSTANT)
    Q_PROPERTY(TimelineSlotModel* timelineModel READ timelineModel CONSTANT)
    Q_PROPERTY(ReservationListModel* reservationsModel READ reservationsModel CONSTANT)
    Q_PROPERTY(WaitlistModel* waitlistModel READ waitlistModel CONSTANT)
    Q_PROPERTY(PreorderCartModel* preorderCartModel READ preorderCartModel CONSTANT)
    Q_PROPERTY(DishListModel* dishModel READ dishModel CONSTANT)
    Q_PROPERTY(ReviewListModel* reviewModel READ reviewModel CONSTANT)
    Q_PROPERTY(TableRecommendationModel* tableRecModel READ tableRecModel CONSTANT)
    Q_PROPERTY(MenuSetListModel* menuSetModel READ menuSetModel CONSTANT)
    Q_PROPERTY(HourlyLoadModel* hourlyLoadModel READ hourlyLoadModel CONSTANT)
    Q_PROPERTY(ZoneRevenueModel* zoneRevenueModel READ zoneRevenueModel CONSTANT)
    Q_PROPERTY(GuestListModel* guestModel READ guestModel CONSTANT)
    Q_PROPERTY(StaffListModel* staffModel READ staffModel CONSTANT)
    Q_PROPERTY(AuditLogModel* auditModel READ auditModel CONSTANT)

public:
    explicit AppController(Database& db, QObject* parent = nullptr);

    // Навигация и тема
    [[nodiscard]] int currentPage() const noexcept { return currentPage_; }
    void setCurrentPage(int index);

    [[nodiscard]] bool isDarkTheme() const noexcept { return isDarkTheme_; }
    void setIsDarkTheme(bool dark);

    [[nodiscard]] bool sidebarCollapsed() const noexcept { return sidebarCollapsed_; }
    void setSidebarCollapsed(bool collapsed);

    // Авторизация и права доступа
    [[nodiscard]] bool isLocked() const noexcept { return isLocked_; }
    [[nodiscard]] int currentStaffId() const noexcept { return currentStaff_.id; }
    [[nodiscard]] QString currentStaffName() const { return currentStaff_.name; }
    [[nodiscard]] QString currentStaffRole() const { return staffRoleToDbString(currentStaff_.role); }
    [[nodiscard]] QString currentStaffRoleLabel() const { return staffRoleToRussianLabel(currentStaff_.role); }
    [[nodiscard]] bool isManager() const noexcept { return !isLocked_ && currentStaff_.role == StaffRole::Manager; }
    [[nodiscard]] bool hasDefaultDemoPins() const noexcept { return hasDefaultDemoPins_; }
    [[nodiscard]] int pinLockoutSecondsRemaining() const noexcept { return pinLockoutSecondsRemaining_; }
    [[nodiscard]] int pinFailedAttempts() const noexcept { return failedPinAttempts_; }
    [[nodiscard]] QString pinErrorMessage() const { return pinErrorMessage_; }

    // Настройки ресторана и БД
    [[nodiscard]] QString restaurantName() const { return restaurantSettings_.restaurantName; }
    [[nodiscard]] QString restaurantSubtitle() const { return restaurantSettings_.restaurantSubtitle; }
    [[nodiscard]] QString currencyCode() const { return restaurantSettings_.currencyCode; }
    [[nodiscard]] int openMinutes() const noexcept { return ScheduleConfig::openMinutes(); }
    [[nodiscard]] int closeMinutes() const noexcept { return ScheduleConfig::closeMinutes(); }
    [[nodiscard]] int lastSlotMinutes() const noexcept { return ScheduleConfig::closeMinutes() - ScheduleConfig::SLOT_MINUTES; }
    [[nodiscard]] QString openTimeText() const { return ScheduleConfig::formatMinutes(ScheduleConfig::openMinutes()); }
    [[nodiscard]] QString closeTimeText() const { return ScheduleConfig::formatMinutes(ScheduleConfig::closeMinutes(), true); }
    [[nodiscard]] int onlineDiscountPercent() const noexcept { return PricingService::activeOnlineDiscountPercent(); }
    [[nodiscard]] double avgCheckMajor() const noexcept { return Money::fromMinor(PricingService::activeAvgCheckMinor()).toMajor(); }
    [[nodiscard]] QString dbFilePath() const { return db_.filePath(); }
    [[nodiscard]] QString dbDisplayPath() const;
    [[nodiscard]] int dbSchemaVersion() const { return db_.schemaVersion(); }
    [[nodiscard]] QStringList backupFiles() const { return db_.listBackups(); }

    // Режимы плана зала
    [[nodiscard]] int floorViewMode() const noexcept { return floorViewMode_; }
    void setFloorViewMode(int mode);

    [[nodiscard]] bool floorEditMode() const noexcept { return floorEditMode_; }
    void setFloorEditMode(bool edit);

    [[nodiscard]] bool floorHeatmapMode() const noexcept { return floorHeatmapMode_; }
    void setFloorHeatmapMode(bool enabled);

    [[nodiscard]] bool floorLiveFeedOpen() const noexcept { return floorLiveFeedOpen_; }
    void setFloorLiveFeedOpen(bool open);

    [[nodiscard]] bool floorExpandedMode() const noexcept { return floorExpandedMode_; }
    void setFloorExpandedMode(bool expanded);

    // Фильтр даты и времени
    [[nodiscard]] QString selectedDate() const { return selectedDate_.toString("yyyy-MM-dd"); }
    void setSelectedDate(const QString& isoDate);
    [[nodiscard]] bool isSelectedDateToday() const;
    [[nodiscard]] int currentClockMinutes() const;

    [[nodiscard]] int selectedMinutes() const noexcept { return selectedMinutes_; }
    void setSelectedMinutes(int minutesFromMidnight);

    [[nodiscard]] QString selectedTimeText() const { return ScheduleConfig::formatMinutes(selectedMinutes_, true); }

    [[nodiscard]] int durationMinutes() const noexcept { return durationMinutes_; }
    void setDurationMinutes(int mins);

    [[nodiscard]] QString durationText() const { return ScheduleConfig::formatDuration(durationMinutes_); }
    [[nodiscard]] int maxDurationMinutes() const noexcept;

    [[nodiscard]] int capacityFilter() const noexcept { return capacityFilter_; }
    void setCapacityFilter(int minCap);

    [[nodiscard]] QString floorSearchQuery() const { return floorSearchQuery_; }
    void setFloorSearchQuery(const QString& query);

    [[nodiscard]] int selectedTableId() const noexcept { return selectedTableId_; }
    void setSelectedTableId(int tableId);

    // Selected table card getters
    [[nodiscard]] QString selectedTableCode() const;
    [[nodiscard]] QString selectedTableZone() const;
    [[nodiscard]] int selectedTableCapacity() const;
    [[nodiscard]] QString selectedTableDepositText() const;
    [[nodiscard]] double selectedTableRating() const;
    [[nodiscard]] QStringList selectedTableFeatures() const;
    [[nodiscard]] QString selectedTableDescription() const;
    [[nodiscard]] int selectedTableOccupancy() const;
    [[nodiscard]] QString selectedTableStatusText() const;
    [[nodiscard]] QString selectedTableFreeWindowText() const;
    [[nodiscard]] QString selectedTableGuestBadge() const;
    [[nodiscard]] QVariantList selectedTableReviews() const;
    [[nodiscard]] QVariantMap selectedTableActiveReservation() const;
    [[nodiscard]] QVariantList dayActiveReservations() const;
    [[nodiscard]] int dayActiveReservationsCount() const;

    // KPI & Analytics getters
    [[nodiscard]] QString kpiFreeTablesValue() const;
    [[nodiscard]] QString kpiFreeTablesSub() const;
    [[nodiscard]] QString kpiSeatedValue() const;
    [[nodiscard]] QString kpiSeatedSub() const;
    [[nodiscard]] QString kpiWaitlistValue() const;
    [[nodiscard]] QString kpiWaitlistSub() const;
    [[nodiscard]] QString kpiRevenueValue() const;
    [[nodiscard]] QString kpiRevenueSub() const;

    [[nodiscard]] QString analyticsPeriod() const { return analyticsPeriod_; }
    void setAnalyticsPeriod(const QString& period);
    [[nodiscard]] QString analyticsPeriodLabel() const { return analyticsSummary_.periodLabel(); }
    [[nodiscard]] int analyticsActiveCount() const noexcept {
        return analyticsSummary_.onlineBookings + analyticsSummary_.walkInBookings;
    }
    [[nodiscard]] int analyticsOnlineCount() const noexcept { return analyticsSummary_.onlineBookings; }
    [[nodiscard]] int analyticsWalkInCount() const noexcept { return analyticsSummary_.walkInBookings; }
    [[nodiscard]] int analyticsCancelledCount() const noexcept { return analyticsSummary_.cancelledBookings; }
    [[nodiscard]] int analyticsTotalGuests() const noexcept { return analyticsSummary_.totalGuests; }
    [[nodiscard]] QString analyticsFactRevenueText() const { return analyticsSummary_.factRevenue.format(); }
    [[nodiscard]] QString analyticsForecastRevenueText() const { return analyticsSummary_.forecastRevenue.format(); }
    [[nodiscard]] QString analyticsOverallRatingText() const {
        return QString("%1 / 5.0").arg(analyticsSummary_.overallRating, 0, 'f', 2);
    }
    [[nodiscard]] int analyticsTotalReviews() const noexcept { return analyticsSummary_.totalReviewsCount; }

    // Guests CRM summary getters
    [[nodiscard]] int guestsTotalCount() const noexcept { return guestModel_.totalCount(); }
    [[nodiscard]] int guestsVipCount() const noexcept { return guestModel_.vipCount(); }
    [[nodiscard]] int guestsBlacklistedCount() const noexcept { return guestModel_.blacklistedCount(); }

    // Draft booking getters/setters
    [[nodiscard]] QString draftChannel() const { return draftChannel_; }
    void setDraftChannel(const QString& ch);
    [[nodiscard]] int draftTableId() const noexcept { return draftTableId_; }
    void setDraftTableId(int id);
    [[nodiscard]] int draftPartySize() const noexcept { return draftPartySize_; }
    void setDraftPartySize(int sz);
    [[nodiscard]] QString draftOccasion() const { return draftOccasion_; }
    void setDraftOccasion(const QString& occ);

    // Toast getters
    [[nodiscard]] bool toastVisible() const noexcept { return toastVisible_; }
    [[nodiscard]] QString toastMessage() const { return toastMessage_; }
    [[nodiscard]] QString toastKind() const { return toastKind_; }
    [[nodiscard]] QString toastActionLabel() const { return toastActionLabel_; }

    // Model pointers
    [[nodiscard]] FloorPlanModel* floorModel() noexcept { return &floorModel_; }
    [[nodiscard]] TimelineSlotModel* timelineModel() noexcept { return &timelineModel_; }
    [[nodiscard]] ReservationListModel* reservationsModel() noexcept { return &reservationsModel_; }
    [[nodiscard]] WaitlistModel* waitlistModel() noexcept { return &waitlistModel_; }
    [[nodiscard]] PreorderCartModel* preorderCartModel() noexcept { return &preorderCartModel_; }
    [[nodiscard]] DishListModel* dishModel() noexcept { return &dishModel_; }
    [[nodiscard]] ReviewListModel* reviewModel() noexcept { return &reviewModel_; }
    [[nodiscard]] TableRecommendationModel* tableRecModel() noexcept { return &tableRecModel_; }
    [[nodiscard]] MenuSetListModel* menuSetModel() noexcept { return &menuSetModel_; }
    [[nodiscard]] HourlyLoadModel* hourlyLoadModel() noexcept { return &hourlyLoadModel_; }
    [[nodiscard]] ZoneRevenueModel* zoneRevenueModel() noexcept { return &zoneRevenueModel_; }
    [[nodiscard]] GuestListModel* guestModel() noexcept { return &guestModel_; }
    [[nodiscard]] StaffListModel* staffModel() noexcept { return &staffModel_; }
    [[nodiscard]] AuditLogModel* auditModel() noexcept { return &auditModel_; }

    // ========================================================================
    // Интерактивные действия QML
    // ========================================================================

    // Авторизация по PIN-коду
    Q_INVOKABLE bool loginStaffWithPin(int staffId, const QString& pin);
    Q_INVOKABLE bool loginWithPin(const QString& pin);
    Q_INVOKABLE bool trySilentPinLogin(const QString& pin, const QString& preferredStaffName = QString{});
    Q_INVOKABLE void clearPinError();
    Q_INVOKABLE void lockTerminal();

    // Обновление и навигация по времени / календарю
    Q_INVOKABLE void refreshAll();
    Q_INVOKABLE void stepTimeSlots(int deltaSlots);
    Q_INVOKABLE void stepDays(int deltaDays);
    Q_INVOKABLE void jumpToTodayAndEvening();
    Q_INVOKABLE void setSelectedMinutesDebounced(int minutesFromMidnight);
    Q_INVOKABLE QVariantList calendarDaysForMonth(int year, int month) const;

    // Быстрые переходы и мгновенная посадка с 2D-карты зала + Конструктор столов
    Q_INVOKABLE void quickBookSelectedTable();
    Q_INVOKABLE void quickWalkInSelectedTable();
    Q_INVOKABLE bool quickSubmitOnSelectedTable(const QString& channelStr,
                                                const QString& guestName,
                                                const QString& guestPhone,
                                                int partySize,
                                                const QString& occasion,
                                                const QString& comment);
    Q_INVOKABLE void bookTableAtSlot(int tableId, int slotStartMinutes);
    Q_INVOKABLE bool moveTable(int tableId, double planX, double planY);
    Q_INVOKABLE QVariantMap getTableDetails(int tableId) const;
    Q_INVOKABLE bool saveTable(int tableId,
                               const QString& code,
                               const QString& zone,
                               int capacity,
                               const QString& shape,
                               double minDepositMajor,
                               bool hasOutlet,
                               bool isQuiet,
                               bool hasSofa,
                               bool nearWindow,
                               const QString& description);
    Q_INVOKABLE bool deleteTable(int tableId);

    // Справочники для выпадающих списков
    Q_INVOKABLE QVariantList tableOptionsForSlot(int partySize,
                                                 const QString& isoDate,
                                                 int startMinutes,
                                                 int durationMinutes,
                                                 int ignoreReservationId = 0) const;
    Q_INVOKABLE QVariantList allTableOptions() const;
    Q_INVOKABLE QVariantList allDishOptions() const;
    Q_INVOKABLE QVariantList timeSlotOptions() const;
    Q_INVOKABLE QVariantList openingTimeOptions() const;
    Q_INVOKABLE QVariantList closingTimeOptions(int openMinutesVal) const;
    Q_INVOKABLE QString formatMinutesLabel(int minutesFromMidnight) const;

    // Экран Бронирований и Хостес
    Q_INVOKABLE QString lookupGuestByPhone(const QString& phone) const;
    Q_INVOKABLE QVariantMap lookupGuestProfileByPhone(const QString& phone) const;
    Q_INVOKABLE void addDishByIdToCart(int dishId, int quantity = 1);
    Q_INVOKABLE bool submitReservation(const QString& channelStr,
                                       const QString& guestName,
                                       const QString& guestPhone,
                                       int partySize,
                                       int tableId,
                                       const QString& occasion,
                                       const QString& comment);
    Q_INVOKABLE void setReservationFilters(const QString& searchKeyword,
                                           const QString& statusFilter,
                                           const QString& channelFilter);
    Q_INVOKABLE bool checkInReservation(int reservationId);
    Q_INVOKABLE bool checkOutReservation(int reservationId);
    Q_INVOKABLE bool cancelReservation(int reservationId);
    Q_INVOKABLE bool markReservationNoShow(int reservationId);
    Q_INVOKABLE bool rescheduleReservation(int reservationId,
                                           int newTableId,
                                           const QString& newIsoDate,
                                           int newStartMinutes,
                                           int newDurationMinutes);
    Q_INVOKABLE bool updateReservationComment(int reservationId, const QString& newComment);
    Q_INVOKABLE bool updateReservationPreorder(int reservationId, const QVariantList& items);
    Q_INVOKABLE QVariantMap getReservationDetails(int reservationId) const;
    Q_INVOKABLE QVariantMap encodeQrCode(const QString& text) const;
    Q_INVOKABLE QString formatReceiptText(int reservationId) const;
    Q_INVOKABLE QString formatReceiptInFormat(int reservationId, const QString& format) const;
    Q_INVOKABLE bool saveTextFile(const QString& filePathOrUrl, const QString& content);

    // Лист ожидания
    Q_INVOKABLE bool addWaitlist(const QString& guestName,
                                 const QString& guestPhone,
                                 int partySize,
                                 const QString& comment);
    Q_INVOKABLE bool seatFromWaitlist(int waitlistId, int preferredTableId = 0);
    Q_INVOKABLE bool removeFromWaitlist(int waitlistId);

    // Экран Умных рекомендаций
    Q_INVOKABLE void runTableRecommendations(int partySize,
                                             const QString& occasion,
                                             const QString& preferredZone,
                                             bool preferWindow,
                                             bool preferQuiet,
                                             bool needOutlet,
                                             bool preferSofa);
    Q_INVOKABLE void applyRecommendedTable(int row);
    Q_INVOKABLE void runMenuRecommendations(double maxBudgetMajor,
                                            const QString& dietaryTag,
                                            bool avoidSpicy,
                                            int maxCalories);
    Q_INVOKABLE void applyRecommendedMenuSet(int row);

    // Экран Меню
    Q_INVOKABLE void setMenuFilters(const QString& category,
                                    const QString& tag,
                                    const QString& keyword,
                                    double maxPriceMajor);
    Q_INVOKABLE QVariantMap getDishDetails(int dishId) const;
    Q_INVOKABLE QString resolveDishPhotoUrl(int dishId, const QString& imagePath) const;
    Q_INVOKABLE QString importDishPhoto(const QString& sourceFileOrUrl);
    Q_INVOKABLE QVariantList builtInDishPhotoPresets() const;
    Q_INVOKABLE bool saveDish(int dishId,
                              const QString& name,
                              const QString& category,
                              double priceMajor,
                              int weightGrams,
                              int calories,
                              int prepTimeMin,
                              const QStringList& tags,
                              const QString& description,
                              const QString& imagePath = QStringLiteral("__KEEP__"));
    Q_INVOKABLE bool deleteDish(int dishId);

    // Экран Гостей (CRM)
    Q_INVOKABLE void setGuestFilters(const QString& searchKeyword, const QString& filterMode);
    Q_INVOKABLE QVariantMap getGuestDetails(int guestId) const;
    Q_INVOKABLE QVariantList getGuestReservations(int guestId) const;
    Q_INVOKABLE bool saveGuestProfile(int guestId,
                                      const QString& name,
                                      const QString& phone,
                                      bool isVip,
                                      bool isBlacklisted,
                                      int noShowCount,
                                      const QString& notes);

    // Экран Отзывов и Аналитики
    Q_INVOKABLE void setReviewFilters(int tableId, int dishId);
    Q_INVOKABLE bool addReview(const QString& authorName,
                               int rating,
                               int tableId,
                               int dishId,
                               const QString& comment);
    Q_INVOKABLE bool replyToReview(int reviewId, const QString& replyText);
    Q_INVOKABLE bool deleteReview(int reviewId);
    Q_INVOKABLE QString formatDailyReportText() const;
    Q_INVOKABLE QString formatDailyReportInFormat(const QString& format) const;

    // Экран Настроек, Персонала, Бэкапов и Аудита (только Управляющий)
    Q_INVOKABLE bool saveRestaurantSettings(const QString& name,
                                            const QString& subtitle,
                                            const QString& currency,
                                            int openMins,
                                            int closeMins,
                                            int onlineDiscountPct,
                                            double avgCheckMajorVal);
    Q_INVOKABLE bool addStaffMember(const QString& name, const QString& roleStr, const QString& pin);
    Q_INVOKABLE bool changeStaffPin(int staffId, const QString& newPin);
    Q_INVOKABLE bool toggleStaffActive(int staffId, bool active);
    Q_INVOKABLE bool createManualBackup();
    Q_INVOKABLE bool restoreBackup(const QString& backupEntry);
    Q_INVOKABLE bool resetDemoDataToToday();
    Q_INVOKABLE void setAuditSearch(const QString& keyword);

    // Глобальный командный поиск (Ctrl+K)
    Q_INVOKABLE QVariantList globalSearch(const QString& query) const;

    // Управление Toast-уведомлениями
    Q_INVOKABLE void showToast(const QString& message,
                               const QString& kind = QStringLiteral("info"),
                               const QString& actionLabel = QString{});
    Q_INVOKABLE void triggerToastAction();
    Q_INVOKABLE void dismissToast();

signals:
    void currentPageChanged();
    void isDarkThemeChanged();
    void sidebarCollapsedChanged();
    void authChanged();
    void pinLockoutChanged();
    void settingsChanged();
    void backupsChanged();
    void floorViewModeChanged();
    void floorEditModeChanged();
    void floorHeatmapModeChanged();
    void floorLiveFeedOpenChanged();
    void floorExpandedModeChanged();
    void dateTimeFilterChanged();
    void clockTicked();
    void capacityFilterChanged();
    void floorSearchQueryChanged();
    void selectedTableChanged();
    void summaryChanged();
    void analyticsChanged();
    void guestsSummaryChanged();
    void draftBookingChanged();
    void filtersReset();
    void toastChanged();

private:
    void applyRestaurantSettings(const RestaurantSettings& s);
    [[nodiscard]] bool checkUnlocked();
    [[nodiscard]] bool requireManager(const QString& actionTitle);
    [[nodiscard]] bool submitReservationInternal(const QString& channelStr,
                                                 const QString& guestName,
                                                 const QString& guestPhone,
                                                 int partySize,
                                                 int tableId,
                                                 const QString& occasion,
                                                 const QString& comment,
                                                 bool includePreorderCart);
    void logAudit(const QString& action,
                  const QString& entityType,
                  const QString& entityId,
                  const QString& details);

    void reloadScheduleAndDependentViews();
    void reloadAnalyticsView();
    void refreshDefaultPinsFlag();
    bool completePinLogin(const StaffUser& user);
    void recordFailedPinAttempt(int targetStaffId, const QString& targetStaffName, StaffRole targetRole);
    void resetPinFailureState();
    void advancePinLockoutForTest(int seconds);
    void reloadDishesView();
    void reloadReviewsView();
    void reloadWaitlistView();
    void reloadGuestsView();
    void reloadStaffView();
    void reloadAuditView();
    void resetAllFilters();

    Database& db_;
    SqlTableRepository tableRepo_;
    SqlDishRepository dishRepo_;
    SqlReservationRepository reservationRepo_;
    SqlWaitlistRepository waitlistRepo_;
    SqlReviewRepository reviewRepo_;
    SqlGuestRepository guestRepo_;
    SqlSettingsRepository settingsRepo_;
    SqlStaffRepository staffRepo_;
    SqlAuditRepository auditRepo_;

    AvailabilityService availabilityService_;
    TableRecommender tableRecommender_;
    MenuComposer menuComposer_;
    ReservationService reservationService_;
    AnalyticsService analyticsService_;

    // Настройки и авторизация
    [[nodiscard]] QString dishPhotosDir() const;
    [[nodiscard]] GuestProfile resolveGuestProfileForReservation(const ReservationInfo& r) const;

    RestaurantSettings restaurantSettings_;
    StaffUser currentStaff_;
    bool isLocked_ = false;
    bool hasDefaultDemoPins_ = false;
    int failedPinAttempts_ = 0;
    int pinLockoutSecondsRemaining_ = 0;
    QString pinErrorMessage_;
    QTimer pinLockoutTimer_;

    // Состояние сессии
    int currentPage_ = 0;
    bool isDarkTheme_ = true;
    bool sidebarCollapsed_ = false;
    int floorViewMode_ = 0;
    bool floorEditMode_ = false;
    bool floorHeatmapMode_ = false;
    bool floorLiveFeedOpen_ = false;
    bool floorExpandedMode_ = false;
    QDate selectedDate_;
    int selectedMinutes_ = 19 * 60; // 19:00
    int durationMinutes_ = 120;     // 2 ч.
    int capacityFilter_ = 0;
    QString floorSearchQuery_;
    int selectedTableId_ = 1;

    // Кэш расписания активного дня и аналитики (день / 7 дней / 30 дней)
    DaySchedule currentSchedule_;
    DailyAnalyticsSummary lastSummary_;
    DailyAnalyticsSummary analyticsSummary_;
    QString analyticsPeriod_ = QStringLiteral("day");
    std::vector<ReservationInfo> analyticsPeriodReservations_;
    QMap<int, double> tableRatings_;

    // Черновик формы брони
    QString draftChannel_ = QStringLiteral("online");
    int draftTableId_ = 1;
    int draftPartySize_ = 2;
    QString draftOccasion_ = QStringLiteral("Свидание");

    // Фильтры отзывов
    int reviewFilterTableId_ = 0;
    int reviewFilterDishId_ = 0;

    // Toast и Undo отмены (с сохранением точного предыдущего статуса)
    bool toastVisible_ = false;
    QString toastMessage_;
    QString toastKind_ = QStringLiteral("info");
    QString toastActionLabel_;
    int lastCancelledReservationId_ = 0;
    ReservationStatus lastCancelledPrevStatus_ = ReservationStatus::Confirmed;
    QTimer toastTimer_;
    QTimer sliderDebounceTimer_;
    QTimer clockTimer_;
    int pendingDebounceMinutes_ = 19 * 60;

    // Модели (14 шт.)
    FloorPlanModel floorModel_;
    TimelineSlotModel timelineModel_;
    ReservationListModel reservationsModel_;
    WaitlistModel waitlistModel_;
    PreorderCartModel preorderCartModel_;
    DishListModel dishModel_;
    ReviewListModel reviewModel_;
    TableRecommendationModel tableRecModel_;
    MenuSetListModel menuSetModel_;
    HourlyLoadModel hourlyLoadModel_;
    ZoneRevenueModel zoneRevenueModel_;
    GuestListModel guestModel_;
    StaffListModel staffModel_;
    AuditLogModel auditModel_;
};

} // namespace Olkha

#endif // OLKHA_APP_CONTROLLER_HPP
