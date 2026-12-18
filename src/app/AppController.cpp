#include "AppController.hpp"
#include "core/domain/QrCode.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QPainter>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>
#include <QTime>
#include <QUrl>
#include <QUuid>
#include <algorithm>
#include <cmath>

namespace Olkha {

AppController::AppController(Database& db, QObject* parent)
    : QObject(parent)
    , db_(db)
    , tableRepo_(db_)
    , dishRepo_(db_)
    , reservationRepo_(db_)
    , waitlistRepo_(db_)
    , reviewRepo_(db_)
    , guestRepo_(db_)
    , settingsRepo_(db_)
    , staffRepo_(db_)
    , auditRepo_(db_)
    , availabilityService_(tableRepo_, reservationRepo_)
    , tableRecommender_(availabilityService_, reviewRepo_)
    , menuComposer_(dishRepo_, reviewRepo_)
    , reservationService_(tableRepo_, dishRepo_, reservationRepo_, waitlistRepo_, availabilityService_, tableRecommender_, &guestRepo_)
    , analyticsService_(waitlistRepo_, reviewRepo_)
    , selectedDate_(QDate::currentDate()) {

    QSettings settings(QStringLiteral("OlkhaMinsk"), QStringLiteral("OlkhaBooking"));
    isDarkTheme_ = settings.value(QStringLiteral("ui/darkTheme"), true).toBool();

    // Инициализация настроек ресторана и глобальных синглтонов расписания / валюты
    applyRestaurantSettings(settingsRepo_.loadSettings());
    dishModel_.setCustomPhotosDir(dishPhotosDir());
    menuSetModel_.setCustomPhotosDir(dishPhotosDir());
    preorderCartModel_.setCustomPhotosDir(dishPhotosDir());

    // Инициализация сессии сотрудника по умолчанию (для unit-тестов; main.cpp вызывает lockTerminal())
    currentStaff_.id = 1;
    currentStaff_.name = QStringLiteral("Максим В.");
    currentStaff_.role = StaffRole::Manager;
    currentStaff_.isActive = true;
    const auto activeStaff = staffRepo_.getAllStaff(false);
    for (const auto& s : activeStaff) {
        if (s.role == StaffRole::Manager) {
            currentStaff_ = s;
            break;
        }
    }
    refreshDefaultPinsFlag();

    toastTimer_.setSingleShot(true);
    toastTimer_.setInterval(5500);
    connect(&toastTimer_, &QTimer::timeout, this, &AppController::dismissToast);

    sliderDebounceTimer_.setSingleShot(true);
    sliderDebounceTimer_.setInterval(60);
    connect(&sliderDebounceTimer_, &QTimer::timeout, this, [this]() {
        setSelectedMinutes(pendingDebounceMinutes_);
    });

    clockTimer_.setInterval(60000);
    connect(&clockTimer_, &QTimer::timeout, this, [this]() {
        emit clockTicked();
        if (isSelectedDateToday()) {
            reloadScheduleAndDependentViews();
        }
    });
    clockTimer_.start();

    pinLockoutTimer_.setInterval(1000);
    connect(&pinLockoutTimer_, &QTimer::timeout, this, [this]() {
        if (pinLockoutSecondsRemaining_ > 0) {
            --pinLockoutSecondsRemaining_;
            if (pinLockoutSecondsRemaining_ <= 0) {
                pinLockoutSecondsRemaining_ = 0;
                pinLockoutTimer_.stop();
                pinErrorMessage_.clear();
            }
            emit pinLockoutChanged();
        } else {
            pinLockoutTimer_.stop();
        }
    });

    refreshAll();
    runTableRecommendations(2, QStringLiteral("Свидание"), QStringLiteral("Любая зона"), false, false, false, false);
    runMenuRecommendations(90.0, QStringLiteral("Все теги"), false, 0);
}

void AppController::applyRestaurantSettings(const RestaurantSettings& s) {
    restaurantSettings_ = s;
    Money::setDefaultCurrency(restaurantSettings_.currencyCode);
    ScheduleConfig::setRuntimeHours(restaurantSettings_.openMinutes, restaurantSettings_.closeMinutes);
    PricingService::setRuntimeParameters(
        restaurantSettings_.onlineDiscountPercent,
        restaurantSettings_.avgCheckPerGuestMinor);

    sliderDebounceTimer_.stop();
    selectedMinutes_ = std::clamp(
        (selectedMinutes_ / ScheduleConfig::SLOT_MINUTES) * ScheduleConfig::SLOT_MINUTES,
        ScheduleConfig::openMinutes(),
        ScheduleConfig::closeMinutes() - ScheduleConfig::SLOT_MINUTES);
    pendingDebounceMinutes_ = selectedMinutes_;
    if (durationMinutes_ > maxDurationMinutes()) {
        durationMinutes_ = maxDurationMinutes();
    }
    preorderCartModel_.notifyPricingParametersChanged();
}

bool AppController::checkUnlocked() {
    if (!isLocked_) return true;
    showToast(QStringLiteral("Терминал заблокирован. Введите PIN-код сотрудника."), QStringLiteral("error"));
    return false;
}

bool AppController::requireManager(const QString& actionTitle) {
    if (!checkUnlocked()) return false;
    if (currentStaff_.role == StaffRole::Manager) return true;
    showToast(
        QString("Доступ ограничен: операция «%1» доступна только управляющему.").arg(actionTitle),
        QStringLiteral("error"));
    return false;
}

void AppController::logAudit(const QString& action,
                             const QString& entityType,
                             const QString& entityId,
                             const QString& details) {
    auditRepo_.appendLog(currentStaff_.name, currentStaff_.role, action, entityType, entityId, details);
    auditModel_.setEntries(auditRepo_.getRecentLogs(250));
}

QString AppController::dbDisplayPath() const {
    const QString rawPath = db_.filePath().trimmed();
    if (rawPath.isEmpty() || rawPath == QStringLiteral(":memory:")) {
        return QStringLiteral(":memory: (временная БД в ОЗУ)");
    }

    const QString normDb = QDir::cleanPath(QDir::fromNativeSeparators(rawPath));
    const QString portableAppDb = QDir::cleanPath(
        QDir::fromNativeSeparators(QCoreApplication::applicationDirPath() + QStringLiteral("/data/olkha.db")));

    if (normDb.compare(portableAppDb, Qt::CaseInsensitive) == 0 ||
        normDb.endsWith(QStringLiteral("/OlkhaBooking/data/olkha.db"), Qt::CaseInsensitive)) {
        return QStringLiteral("data/olkha.db (портативный режим)");
    }

    return QDir::toNativeSeparators(normDb);
}

// ============================================================================
// Авторизация по PIN-коду и права доступа
// ============================================================================

void AppController::refreshDefaultPinsFlag() {
    hasDefaultDemoPins_ = staffRepo_.hasDefaultDemoPins();
}

void AppController::resetPinFailureState() {
    const bool hadState = (failedPinAttempts_ != 0) ||
                          (pinLockoutSecondsRemaining_ != 0) ||
                          !pinErrorMessage_.isEmpty();
    failedPinAttempts_ = 0;
    pinLockoutSecondsRemaining_ = 0;
    pinLockoutTimer_.stop();
    pinErrorMessage_.clear();
    if (hadState) {
        emit pinLockoutChanged();
    }
}

void AppController::advancePinLockoutForTest(int seconds) {
    if (seconds <= 0 || pinLockoutSecondsRemaining_ <= 0) return;
    pinLockoutSecondsRemaining_ = std::max(0, pinLockoutSecondsRemaining_ - seconds);
    if (pinLockoutSecondsRemaining_ == 0) {
        pinLockoutTimer_.stop();
        pinErrorMessage_.clear();
    }
    emit pinLockoutChanged();
}

void AppController::recordFailedPinAttempt(int targetStaffId, const QString& targetStaffName, StaffRole targetRole) {
    ++failedPinAttempts_;
    const int remInCycle = failedPinAttempts_ % 5;
    if (remInCycle == 0) {
        const int strike = failedPinAttempts_ / 5;
        const int lockSecs = (strike == 1) ? 30 : (strike == 2 ? 60 : 120);
        pinLockoutSecondsRemaining_ = lockSecs;
        pinLockoutTimer_.start();
        pinErrorMessage_ = QString("Слишком много неверных попыток • вход заблокирован на %1 сек.").arg(lockSecs);

        const QString actorName = targetStaffName.trimmed().isEmpty()
            ? QStringLiteral("Терминал PIN")
            : targetStaffName.trimmed();
        auditRepo_.appendLog(
            actorName,
            targetRole,
            QStringLiteral("Временная блокировка PIN"),
            QStringLiteral("staff"),
            targetStaffId > 0 ? QString::number(targetStaffId) : QStringLiteral("terminal"),
            QString("После %1 неверных попыток вход заблокирован на %2 сек.")
                .arg(failedPinAttempts_)
                .arg(lockSecs));
        auditModel_.setEntries(auditRepo_.getRecentLogs(250));
        emit pinLockoutChanged();
        showToast(pinErrorMessage_, QStringLiteral("error"));
        return;
    }

    const int left = 5 - remInCycle;
    pinErrorMessage_ = targetStaffName.trimmed().isEmpty()
        ? QString("Неверный PIN-код. Осталось попыток: %1.").arg(left)
        : QString("Неверный PIN-код для сотрудника «%1». Осталось попыток: %2.").arg(targetStaffName.trimmed()).arg(left);
    emit pinLockoutChanged();
    showToast(pinErrorMessage_, QStringLiteral("error"));
}

bool AppController::completePinLogin(const StaffUser& user) {
    resetPinFailureState();
    currentStaff_ = user;
    isLocked_ = false;
    preorderCartModel_.setLocked(false);
    if (currentStaff_.role != StaffRole::Manager) {
        if (floorEditMode_) {
            floorEditMode_ = false;
            emit floorEditModeChanged();
        }
        if (currentPage_ == 6) {
            currentPage_ = 0;
            emit currentPageChanged();
        }
    }

    logAudit(QStringLiteral("Вход в смену"),
             QStringLiteral("staff"),
             QString::number(user.id),
             QString("Сотрудник «%1» (%2) открыл терминал")
                 .arg(user.name, staffRoleToRussianLabel(user.role)));

    emit authChanged();
    showToast(QString("Добро пожаловать, %1!").arg(user.name), QStringLiteral("success"));
    return true;
}

bool AppController::loginStaffWithPin(int staffId, const QString& pin) {
    if (pinLockoutSecondsRemaining_ > 0) {
        const QString msg = QString("Вход временно заблокирован. Повторите через %1 сек.")
            .arg(pinLockoutSecondsRemaining_);
        pinErrorMessage_ = msg;
        emit pinLockoutChanged();
        showToast(msg, QStringLiteral("error"));
        return false;
    }

    if (staffId <= 0) {
        pinErrorMessage_ = QStringLiteral("Выберите профиль сотрудника слева.");
        emit pinLockoutChanged();
        showToast(pinErrorMessage_, QStringLiteral("error"));
        return false;
    }

    QString targetName;
    StaffRole targetRole = StaffRole::Hostess;
    bool targetActive = false;
    for (const auto& s : staffRepo_.getAllStaff(true)) {
        if (s.id == staffId) {
            targetName = s.name;
            targetRole = s.role;
            targetActive = s.isActive;
            break;
        }
    }

    if (!targetActive) {
        recordFailedPinAttempt(staffId, targetName, targetRole);
        return false;
    }

    const StaffUser user = staffRepo_.authenticateStaffByPin(staffId, pin);
    if (user.id <= 0) {
        recordFailedPinAttempt(staffId, targetName, targetRole);
        return false;
    }
    return completePinLogin(user);
}

bool AppController::loginWithPin(const QString& pin) {
    if (pinLockoutSecondsRemaining_ > 0) {
        const QString msg = QString("Вход временно заблокирован. Повторите через %1 сек.")
            .arg(pinLockoutSecondsRemaining_);
        pinErrorMessage_ = msg;
        emit pinLockoutChanged();
        showToast(msg, QStringLiteral("error"));
        return false;
    }

    const StaffUser user = staffRepo_.authenticateByPin(pin);
    if (user.id <= 0) {
        recordFailedPinAttempt(0, QString{}, StaffRole::Hostess);
        return false;
    }
    return completePinLogin(user);
}

bool AppController::trySilentPinLogin(const QString& pin, const QString& preferredStaffName) {
    if (pinLockoutSecondsRemaining_ > 0) {
        return false;
    }
    const StaffUser user = staffRepo_.authenticateByPin(pin);
    if (user.id <= 0) {
        return false;
    }
    const QString pref = preferredStaffName.trimmed();
    if (!pref.isEmpty() && user.name.compare(pref, Qt::CaseInsensitive) != 0) {
        return false;
    }
    return completePinLogin(user);
}

void AppController::clearPinError() {
    if (pinLockoutSecondsRemaining_ > 0 || pinErrorMessage_.isEmpty()) return;
    pinErrorMessage_.clear();
    emit pinLockoutChanged();
}

void AppController::lockTerminal() {
    if (isLocked_) return;
    isLocked_ = true;
    preorderCartModel_.setLocked(true);
    sliderDebounceTimer_.stop();
    lastCancelledReservationId_ = 0;
    if (pinLockoutSecondsRemaining_ <= 0 && !pinErrorMessage_.isEmpty()) {
        pinErrorMessage_.clear();
        emit pinLockoutChanged();
    }
    dismissToast();
    if (floorEditMode_) {
        floorEditMode_ = false;
        emit floorEditModeChanged();
    }
    emit authChanged();
}

// ============================================================================
// Навигация, тема и режимы экрана зала
// ============================================================================

void AppController::setCurrentPage(int index) {
    if (!checkUnlocked()) return;
    const int clamped = std::clamp(index, 0, 6);
    if (clamped == 6 && !isManager()) {
        showToast(QStringLiteral("Раздел «Настройки и Аудит» доступен только управляющему."), QStringLiteral("error"));
        return;
    }
    if (currentPage_ == clamped) return;
    currentPage_ = clamped;
    emit currentPageChanged();
}

void AppController::setIsDarkTheme(bool dark) {
    if (isDarkTheme_ == dark) return;
    isDarkTheme_ = dark;
    QSettings settings(QStringLiteral("OlkhaMinsk"), QStringLiteral("OlkhaBooking"));
    settings.setValue(QStringLiteral("ui/darkTheme"), isDarkTheme_);
    emit isDarkThemeChanged();
}

void AppController::setSidebarCollapsed(bool collapsed) {
    if (isLocked_) return;
    if (sidebarCollapsed_ == collapsed) return;
    sidebarCollapsed_ = collapsed;
    emit sidebarCollapsedChanged();
}

void AppController::setFloorViewMode(int mode) {
    if (!checkUnlocked()) return;
    const int clamped = std::clamp(mode, 0, 1);
    if (floorViewMode_ == clamped) return;
    floorViewMode_ = clamped;
    if (floorViewMode_ != 0 && floorEditMode_) {
        floorEditMode_ = false;
        emit floorEditModeChanged();
    }
    emit floorViewModeChanged();
}

void AppController::setFloorEditMode(bool edit) {
    if (edit && !requireManager(QStringLiteral("Конструктор зала"))) {
        return;
    }
    if (!edit && isLocked_) {
        if (!floorEditMode_) return;
        floorEditMode_ = false;
        emit floorEditModeChanged();
        return;
    }
    if (floorEditMode_ == edit) return;
    floorEditMode_ = edit;
    if (floorEditMode_ && floorViewMode_ != 0) {
        floorViewMode_ = 0;
        emit floorViewModeChanged();
    }
    emit floorEditModeChanged();
}

void AppController::setFloorHeatmapMode(bool enabled) {
    if (!checkUnlocked()) return;
    if (floorHeatmapMode_ == enabled) return;
    floorHeatmapMode_ = enabled;
    if (floorHeatmapMode_ && floorViewMode_ != 0) {
        floorViewMode_ = 0;
        emit floorViewModeChanged();
    }
    emit floorHeatmapModeChanged();
}

void AppController::setFloorLiveFeedOpen(bool open) {
    if (!checkUnlocked()) return;
    if (floorLiveFeedOpen_ == open) return;
    floorLiveFeedOpen_ = open;
    emit floorLiveFeedOpenChanged();
}

void AppController::setFloorExpandedMode(bool expanded) {
    if (!checkUnlocked()) return;
    if (floorExpandedMode_ == expanded) return;
    floorExpandedMode_ = expanded;
    emit floorExpandedModeChanged();
}

// ============================================================================
// Фильтр даты, времени и календарная сетка
// ============================================================================

void AppController::setSelectedDate(const QString& isoDate) {
    if (!checkUnlocked()) return;
    const QDate parsed = QDate::fromString(isoDate.trimmed(), "yyyy-MM-dd");
    if (!parsed.isValid() || parsed == selectedDate_) return;
    selectedDate_ = parsed;
    reloadScheduleAndDependentViews();
    emit dateTimeFilterChanged();
}

bool AppController::isSelectedDateToday() const {
    return ScheduleConfig::isDateActiveShift(selectedDate_, QDate::currentDate(), QTime::currentTime());
}

int AppController::currentClockMinutes() const {
    return ScheduleConfig::effectiveShiftClockMinutes(selectedDate_, QDate::currentDate(), QTime::currentTime());
}

int AppController::maxDurationMinutes() const noexcept {
    return std::clamp(ScheduleConfig::closeMinutes() - selectedMinutes_,
                      ScheduleConfig::MIN_DURATION_MINUTES,
                      ScheduleConfig::MAX_DURATION_MINUTES);
}

void AppController::setSelectedMinutes(int minutesFromMidnight) {
    if (!checkUnlocked()) return;
    const int snapped = (minutesFromMidnight / ScheduleConfig::SLOT_MINUTES) * ScheduleConfig::SLOT_MINUTES;
    const int clamped = std::clamp(snapped,
                                   ScheduleConfig::openMinutes(),
                                   ScheduleConfig::closeMinutes() - ScheduleConfig::SLOT_MINUTES);
    if (selectedMinutes_ == clamped) return;
    selectedMinutes_ = clamped;
    if (durationMinutes_ > maxDurationMinutes()) {
        durationMinutes_ = maxDurationMinutes();
    }
    reloadScheduleAndDependentViews();
    emit dateTimeFilterChanged();
}

void AppController::setSelectedMinutesDebounced(int minutesFromMidnight) {
    if (isLocked_) return;
    pendingDebounceMinutes_ = minutesFromMidnight;
    sliderDebounceTimer_.start();
}

void AppController::setDurationMinutes(int mins) {
    if (!checkUnlocked()) return;
    const int snapped = (mins / ScheduleConfig::SLOT_MINUTES) * ScheduleConfig::SLOT_MINUTES;
    const int clamped = std::clamp(snapped, ScheduleConfig::MIN_DURATION_MINUTES, maxDurationMinutes());
    if (durationMinutes_ == clamped) return;
    durationMinutes_ = clamped;
    reloadScheduleAndDependentViews();
    emit dateTimeFilterChanged();
}

QVariantList AppController::calendarDaysForMonth(int year, int month) const {
    QVariantList cells;
    const QDate firstOfMonth(year, month, 1);
    if (!firstOfMonth.isValid()) return cells;

    // Неделя с понедельника (Qt::Monday = 1 .. Qt::Sunday = 7)
    const int startOffset = firstOfMonth.dayOfWeek() - 1;
    const QDate gridStart = firstOfMonth.addDays(-startOffset);
    const QDate today = QDate::currentDate();

    cells.reserve(42);
    for (int i = 0; i < 42; ++i) {
        const QDate d = gridStart.addDays(i);
        QVariantMap cell;
        cell[QStringLiteral("isoDate")] = d.toString("yyyy-MM-dd");
        cell[QStringLiteral("dayNumber")] = d.day();
        cell[QStringLiteral("inCurrentMonth")] = (d.month() == month && d.year() == year);
        cell[QStringLiteral("isToday")] = (d == today);
        cell[QStringLiteral("isSelected")] = (d == selectedDate_);
        cells.push_back(cell);
    }
    return cells;
}

void AppController::setCapacityFilter(int minCap) {
    if (isLocked_) return;
    if (capacityFilter_ == minCap) return;
    capacityFilter_ = minCap;
    floorModel_.setCapacityFilter(capacityFilter_);
    emit capacityFilterChanged();
}

void AppController::setFloorSearchQuery(const QString& query) {
    if (isLocked_) return;
    if (floorSearchQuery_ == query) return;
    floorSearchQuery_ = query;
    floorModel_.setSearchQuery(floorSearchQuery_);
    emit floorSearchQueryChanged();
}

void AppController::setSelectedTableId(int tableId) {
    if (isLocked_) return;
    if (tableId <= 0 || selectedTableId_ == tableId) return;
    if (currentSchedule_.tableById(tableId).id <= 0) return;
    selectedTableId_ = tableId;
    draftTableId_ = tableId;
    floorModel_.setSelectedTableId(selectedTableId_);
    timelineModel_.setSlotsData(
        currentSchedule_.halfHourSlotsForTable(selectedTableId_),
        selectedMinutes_,
        durationMinutes_);
    emit selectedTableChanged();
    emit draftBookingChanged();
}

// ============================================================================
// Selected Table Card Getters & Contextual Active Booking
// ============================================================================

QString AppController::selectedTableCode() const {
    return currentSchedule_.tableById(selectedTableId_).code;
}

QString AppController::selectedTableZone() const {
    return currentSchedule_.tableById(selectedTableId_).zone;
}

int AppController::selectedTableCapacity() const {
    const auto t = currentSchedule_.tableById(selectedTableId_);
    return t.id > 0 ? t.capacity : 0;
}

QString AppController::selectedTableDepositText() const {
    const auto t = currentSchedule_.tableById(selectedTableId_);
    if (t.id <= 0) return QStringLiteral("—");
    return t.minDeposit.isPositive() ? t.minDeposit.format() : QStringLiteral("Без обязательного депозита");
}

double AppController::selectedTableRating() const {
    return selectedTableId_ > 0 ? tableRatings_.value(selectedTableId_, 0.0) : 0.0;
}

QStringList AppController::selectedTableFeatures() const {
    const auto t = currentSchedule_.tableById(selectedTableId_);
    if (t.id <= 0) return {};
    QStringList feats;
    if (t.nearWindow) feats << QStringLiteral("Панорамное окно");
    if (t.isQuiet)    feats << QStringLiteral("Тихая зона");
    if (t.hasSofa)    feats << QStringLiteral("Мягкие диваны");
    if (t.hasOutlet)  feats << QStringLiteral("Розетка 220В / USB");
    if (feats.isEmpty()) feats << QStringLiteral("Классическая посадка");
    return feats;
}

QString AppController::selectedTableDescription() const {
    return currentSchedule_.tableById(selectedTableId_).description;
}

int AppController::selectedTableOccupancy() const {
    if (selectedTableId_ <= 0) return 0;
    return static_cast<int>(currentSchedule_.occupancyStatus(selectedTableId_, selectedMinutes_, durationMinutes_));
}

QString AppController::selectedTableStatusText() const {
    if (selectedTableId_ <= 0 || currentSchedule_.tableById(selectedTableId_).id <= 0) {
        return QStringLiteral("Нет доступных столиков");
    }
    const auto occ = currentSchedule_.occupancyStatus(selectedTableId_, selectedMinutes_, durationMinutes_);
    switch (occ) {
        case TableOccupancy::Free:
            return QStringLiteral("Свободен");
        case TableOccupancy::Booked: {
            const auto r = currentSchedule_.activeReservationAt(selectedTableId_, selectedMinutes_, durationMinutes_);
            if (r.id > 0 && r.channel == BookingChannel::WalkIn) {
                return QStringLiteral("Забронирован (В зале)");
            }
            return QStringLiteral("Забронирован (Онлайн)");
        }
        case TableOccupancy::Seated:
            return QStringLiteral("Занят (Гости за столом)");
    }
    return QStringLiteral("Свободен");
}

QString AppController::selectedTableFreeWindowText() const {
    if (selectedTableId_ <= 0 || currentSchedule_.tableById(selectedTableId_).id <= 0) {
        return QStringLiteral("Добавьте столик в режиме «Конструктор»");
    }
    const int freeMins = currentSchedule_.freeMinutesFrom(selectedTableId_, selectedMinutes_);
    if (freeMins <= 0) {
        return QString("Занят в %1").arg(selectedTimeText());
    }
    const int untilMins = selectedMinutes_ + freeMins;
    return QString("Свободно %1 (до %2)")
        .arg(ScheduleConfig::formatDuration(freeMins),
             ScheduleConfig::formatMinutes(untilMins, true));
}

QString AppController::selectedTableGuestBadge() const {
    return currentSchedule_.activeGuestBadge(selectedTableId_, selectedMinutes_, durationMinutes_);
}

QVariantList AppController::selectedTableReviews() const {
    QVariantList list;
    const auto revs = reviewRepo_.getReviews(selectedTableId_, 0);
    for (const auto& r : revs) {
        QVariantMap m;
        m[QStringLiteral("authorName")] = r.authorName;
        m[QStringLiteral("reviewDate")] = r.reviewDate.toString("yyyy-MM-dd");
        m[QStringLiteral("rating")] = r.rating;
        m[QStringLiteral("comment")] = r.comment;
        m[QStringLiteral("managerReply")] = r.managerReply;
        list.push_back(m);
    }
    return list;
}

GuestProfile AppController::resolveGuestProfileForReservation(const ReservationInfo& r) const {
    if (r.guestId > 0) {
        const GuestProfile cached = guestModel_.guestById(r.guestId);
        if (cached.id > 0) return cached;
        const GuestProfile direct = guestRepo_.getGuestById(r.guestId);
        if (direct.id > 0) return direct;
    }
    const QString norm = PhoneUtils::normalizePhone(r.guestPhone);
    if (!norm.isEmpty()) {
        for (const auto& g : guestModel_.allGuests()) {
            if (PhoneUtils::normalizePhone(g.phone) == norm) {
                return g;
            }
        }
        return guestRepo_.findGuestByPhone(r.guestPhone);
    }
    return GuestProfile{};
}

QVariantMap AppController::selectedTableActiveReservation() const {
    QVariantMap m;
    const ReservationInfo r = currentSchedule_.activeReservationAt(selectedTableId_, selectedMinutes_, durationMinutes_);
    m[QStringLiteral("hasActive")] = (r.id > 0);
    if (r.id <= 0) {
        return m;
    }

    const TableInfo tbl = currentSchedule_.tableById(selectedTableId_);
    const GuestProfile gp = resolveGuestProfileForReservation(r);
    m[QStringLiteral("reservationId")] = r.id;
    m[QStringLiteral("bookingCode")] = r.bookingCode;
    m[QStringLiteral("guestName")] = r.guestName;
    m[QStringLiteral("guestPhone")] = r.guestPhone;
    m[QStringLiteral("guestIsVip")] = (gp.id > 0 && gp.isVip);
    m[QStringLiteral("guestIsBlacklisted")] = (gp.id > 0 && gp.isBlacklisted);
    m[QStringLiteral("guestNotes")] = gp.id > 0 ? gp.notes : QString{};
    m[QStringLiteral("guestHasAllergy")] = (gp.id > 0 && gp.hasAllergyWarning()) ||
                                           GuestProfile::textHasAllergyKeyword(r.comment);
    m[QStringLiteral("partySize")] = r.partySize;
    m[QStringLiteral("intervalText")] = r.intervalString();
    m[QStringLiteral("occasion")] = r.occasion;
    m[QStringLiteral("comment")] = r.comment;
    m[QStringLiteral("status")] = statusToDbString(r.status);
    m[QStringLiteral("statusLabel")] = statusToRussianLabel(r.status);
    m[QStringLiteral("channelLabel")] = channelToRussianLabel(r.channel);

    if (r.preorder.empty()) {
        m[QStringLiteral("preorderSummary")] = QStringLiteral("Без предзаказа");
    } else {
        QStringList parts;
        for (const auto& item : r.preorder) {
            parts << QString("%1 ×%2").arg(item.dishName).arg(item.quantity);
        }
        const Money total = PricingService::calculatePreorderTotal(r.preorder, r.channel);
        m[QStringLiteral("preorderSummary")] = QString("%1 (%2)").arg(parts.join(QStringLiteral(", ")), total.format());
    }
    const Money fact = PricingService::calculateFactBookingRevenue(r, tbl);
    m[QStringLiteral("totalAmountText")] = fact.isPositive() ? fact.format() : QStringLiteral("По меню");

    m[QStringLiteral("canCheckIn")] = canTransitionStatus(r.status, ReservationStatus::Seated) && r.status != ReservationStatus::Seated;
    m[QStringLiteral("canCheckOut")] = canTransitionStatus(r.status, ReservationStatus::Completed) && r.status != ReservationStatus::Completed;
    m[QStringLiteral("canCancel")] = canTransitionStatus(r.status, ReservationStatus::Cancelled) && r.status != ReservationStatus::Cancelled;
    m[QStringLiteral("canReschedule")] = (r.status == ReservationStatus::Confirmed || r.status == ReservationStatus::Seated);
    m[QStringLiteral("canEditPreorder")] = (r.status == ReservationStatus::Confirmed || r.status == ReservationStatus::Seated);
    m[QStringLiteral("canMarkNoShow")] = (r.status == ReservationStatus::Confirmed);
    return m;
}

QVariantList AppController::dayActiveReservations() const {
    QVariantList out;
    const QDate today = QDate::currentDate();
    const QTime now = QTime::currentTime();

    for (const auto& r : currentSchedule_.reservations()) {
        if (r.status == ReservationStatus::Cancelled) continue;
        const bool overdue = r.isOverdueAt(today, now);
        QVariantMap m;
        m[QStringLiteral("reservationId")] = r.id;
        m[QStringLiteral("bookingCode")] = r.bookingCode;
        m[QStringLiteral("guestName")] = r.guestName;
        m[QStringLiteral("partySize")] = r.partySize;
        m[QStringLiteral("tableId")] = r.tableId;
        m[QStringLiteral("tableCode")] = r.tableCode;
        m[QStringLiteral("startMinutes")] = r.startMinutes;
        m[QStringLiteral("intervalText")] = r.intervalString();
        m[QStringLiteral("status")] = statusToDbString(r.status);
        m[QStringLiteral("statusLabel")] = statusToRussianLabel(r.status);
        m[QStringLiteral("isOverdue")] = overdue;
        m[QStringLiteral("canCheckIn")] = canTransitionStatus(r.status, ReservationStatus::Seated) && r.status != ReservationStatus::Seated;
        m[QStringLiteral("canCheckOut")] = canTransitionStatus(r.status, ReservationStatus::Completed) && r.status != ReservationStatus::Completed;
        out.push_back(m);
    }
    return out;
}

int AppController::dayActiveReservationsCount() const {
    int count = 0;
    for (const auto& r : currentSchedule_.reservations()) {
        if (r.status != ReservationStatus::Cancelled) {
            ++count;
        }
    }
    return count;
}

// ============================================================================
// KPI Card Getters
// ============================================================================

QString AppController::kpiFreeTablesValue() const {
    return QString("%1 из %2").arg(lastSummary_.freeNowTables).arg(lastSummary_.totalTables);
}

QString AppController::kpiFreeTablesSub() const {
    return QString("Свободно на %1 (%2)").arg(selectedTimeText(), durationText());
}

QString AppController::kpiSeatedValue() const {
    return QString("%1 • %2")
        .arg(TextUtils::formatCountRu(lastSummary_.seatedNowTables,
                                      QStringLiteral("стол"),
                                      QStringLiteral("стола"),
                                      QStringLiteral("столов")),
             TextUtils::formatCountRu(lastSummary_.totalGuests,
                                      QStringLiteral("гость"),
                                      QStringLiteral("гостя"),
                                      QStringLiteral("гостей")));
}

QString AppController::kpiSeatedSub() const {
    const int activeDay = lastSummary_.onlineBookings + lastSummary_.walkInBookings;
    return QString("Активных записей за день: %1").arg(activeDay);
}

QString AppController::kpiWaitlistValue() const {
    return TextUtils::formatCountRu(lastSummary_.waitlistCount,
                                    QStringLiteral("группа"),
                                    QStringLiteral("группы"),
                                    QStringLiteral("групп"));
}

QString AppController::kpiWaitlistSub() const {
    return lastSummary_.waitlistCount > 0
        ? QStringLiteral("Ожидают свободного столика")
        : QStringLiteral("Очередь пуста");
}

QString AppController::kpiRevenueValue() const {
    return lastSummary_.factRevenue.format();
}

QString AppController::kpiRevenueSub() const {
    return QString("Прогноз: %1 • Рейтинг %2")
        .arg(lastSummary_.forecastRevenue.format())
        .arg(lastSummary_.overallRating, 0, 'f', 2);
}

// ============================================================================
// Draft Booking Setters
// ============================================================================

void AppController::setDraftChannel(const QString& ch) {
    if (isLocked_) return;
    if (draftChannel_ == ch) return;
    draftChannel_ = ch;
    preorderCartModel_.setIsOnline(draftChannel_ == QStringLiteral("online"));
    emit draftBookingChanged();
}

void AppController::setDraftTableId(int id) {
    if (isLocked_) return;
    if (draftTableId_ == id) return;
    draftTableId_ = id;
    emit draftBookingChanged();
}

void AppController::setDraftPartySize(int sz) {
    if (isLocked_) return;
    const int clamped = std::clamp(sz, 1, 20);
    if (draftPartySize_ == clamped) return;
    draftPartySize_ = clamped;
    emit draftBookingChanged();
}

void AppController::setDraftOccasion(const QString& occ) {
    if (isLocked_) return;
    if (draftOccasion_ == occ) return;
    draftOccasion_ = occ;
    emit draftBookingChanged();
}

// ============================================================================
// Refresh & Navigation Actions
// ============================================================================

void AppController::refreshAll() {
    reloadDishesView();
    reloadReviewsView();
    reloadGuestsView();
    reloadStaffView();
    reloadAuditView();
    reloadScheduleAndDependentViews();
}

void AppController::reloadScheduleAndDependentViews() {
    currentSchedule_ = availabilityService_.loadDaySchedule(selectedDate_);

    bool selectionChanged = false;
    if (currentSchedule_.tables().empty()) {
        if (selectedTableId_ != 0 || draftTableId_ != 0) {
            selectedTableId_ = 0;
            draftTableId_ = 0;
            selectionChanged = true;
        }
    } else {
        if (currentSchedule_.tableById(selectedTableId_).id <= 0) {
            selectedTableId_ = currentSchedule_.tables().front().id;
            selectionChanged = true;
        }
        if (currentSchedule_.tableById(draftTableId_).id <= 0) {
            draftTableId_ = selectedTableId_;
            selectionChanged = true;
        }
    }

    tableRatings_ = reviewRepo_.getAverageRatingsByTable();
    reloadWaitlistView();

    floorModel_.updateFloor(
        currentSchedule_,
        selectedMinutes_,
        durationMinutes_,
        tableRatings_,
        selectedTableId_,
        capacityFilter_);

    timelineModel_.setSlotsData(
        selectedTableId_ > 0 ? currentSchedule_.halfHourSlotsForTable(selectedTableId_) : std::vector<TimelineSlotInfo>{},
        selectedMinutes_,
        durationMinutes_);

    const auto allTablesInclInactive = tableRepo_.getAllTablesIncludingInactive();
    QMap<int, TableInfo> tablesById;
    for (const auto& t : allTablesInclInactive) {
        tablesById[t.id] = t;
    }
    for (const auto& t : currentSchedule_.tables()) {
        tablesById[t.id] = t;
    }
    QMap<int, GuestProfile> guestsById;
    QMap<QString, GuestProfile> guestsByPhone;
    for (const auto& g : guestModel_.allGuests()) {
        guestsById[g.id] = g;
        const QString norm = PhoneUtils::normalizePhone(g.phone);
        if (!norm.isEmpty()) {
            guestsByPhone[norm] = g;
        }
    }
    reservationsModel_.setReservations(currentSchedule_.reservations(), tablesById, guestsById, guestsByPhone);

    lastSummary_ = analyticsService_.computeDailySummary(
        currentSchedule_,
        selectedMinutes_,
        durationMinutes_,
        allTablesInclInactive);
    reloadAnalyticsView();

    if (selectionChanged) {
        emit draftBookingChanged();
    }
    emit selectedTableChanged();
    emit summaryChanged();
}

void AppController::setAnalyticsPeriod(const QString& period) {
    if (isLocked_) return;
    const QString norm = period.trimmed().toLower();
    QString canonical = QStringLiteral("day");
    if (norm == QLatin1String("week") || norm == QLatin1String("7d")) {
        canonical = QStringLiteral("week");
    } else if (norm == QLatin1String("month") || norm == QLatin1String("30d")) {
        canonical = QStringLiteral("month");
    }
    if (analyticsPeriod_ == canonical) return;
    analyticsPeriod_ = canonical;
    reloadAnalyticsView();
}

void AppController::reloadAnalyticsView() {
    if (analyticsPeriod_ == QLatin1String("week") || analyticsPeriod_ == QLatin1String("month")) {
        const int spanDays = (analyticsPeriod_ == QLatin1String("month")) ? 30 : 7;
        const QDate fromDate = selectedDate_.addDays(-(spanDays - 1));
        analyticsPeriodReservations_ = reservationRepo_.getReservationsByDateRange(fromDate, selectedDate_);
        const auto allTablesInclInactive = tableRepo_.getAllTablesIncludingInactive();
        analyticsSummary_ = analyticsService_.computePeriodSummary(
            currentSchedule_.tables(),
            analyticsPeriodReservations_,
            fromDate,
            selectedDate_,
            allTablesInclInactive);
    } else {
        analyticsPeriodReservations_ = currentSchedule_.reservations();
        analyticsSummary_ = lastSummary_;
    }
    hourlyLoadModel_.setPoints(analyticsSummary_.hourlyLoad);
    zoneRevenueModel_.setPoints(analyticsSummary_.zoneRevenues);
    emit analyticsChanged();
}

void AppController::reloadDishesView() {
    const auto dishes = dishRepo_.getAllDishes(false);
    const auto ratings = reviewRepo_.getAverageRatingsByDish();
    dishModel_.setDishes(dishes, ratings);
}

void AppController::reloadWaitlistView() {
    waitlistModel_.setEntries(waitlistRepo_.getWaitlistByDate(selectedDate_));
}

void AppController::reloadReviewsView() {
    reviewModel_.setReviews(reviewRepo_.getReviews(reviewFilterTableId_, reviewFilterDishId_));
    tableRatings_ = reviewRepo_.getAverageRatingsByTable();
}

void AppController::reloadGuestsView() {
    guestModel_.setGuests(guestRepo_.getAllGuests());
    emit guestsSummaryChanged();
}

void AppController::reloadStaffView() {
    staffModel_.setStaff(staffRepo_.getAllStaff(true));
}

void AppController::reloadAuditView() {
    auditModel_.setEntries(auditRepo_.getRecentLogs(250));
}

void AppController::stepTimeSlots(int deltaSlots) {
    if (!checkUnlocked()) return;
    setSelectedMinutes(selectedMinutes_ + deltaSlots * ScheduleConfig::SLOT_MINUTES);
}

void AppController::stepDays(int deltaDays) {
    if (!checkUnlocked()) return;
    setSelectedDate(selectedDate_.addDays(deltaDays).toString("yyyy-MM-dd"));
}

void AppController::jumpToTodayAndEvening() {
    if (!checkUnlocked()) return;
    selectedDate_ = QDate::currentDate();
    selectedMinutes_ = std::clamp(
        19 * 60,
        ScheduleConfig::openMinutes(),
        ScheduleConfig::closeMinutes() - ScheduleConfig::SLOT_MINUTES);
    durationMinutes_ = std::clamp(120, ScheduleConfig::MIN_DURATION_MINUTES, maxDurationMinutes());
    reloadScheduleAndDependentViews();
    emit dateTimeFilterChanged();
}

void AppController::quickBookSelectedTable() {
    if (!checkUnlocked()) return;
    const auto tbl = currentSchedule_.tableById(selectedTableId_);
    setDraftChannel(QStringLiteral("online"));
    setDraftTableId(selectedTableId_);
    if (tbl.id > 0 && draftPartySize_ > tbl.capacity) {
        setDraftPartySize(tbl.capacity);
    }
    setCurrentPage(1);
}

void AppController::quickWalkInSelectedTable() {
    if (!checkUnlocked()) return;
    const auto tbl = currentSchedule_.tableById(selectedTableId_);
    setDraftChannel(QStringLiteral("walk_in"));
    setDraftTableId(selectedTableId_);
    if (tbl.id > 0 && draftPartySize_ > tbl.capacity) {
        setDraftPartySize(tbl.capacity);
    }
    setCurrentPage(1);
}

bool AppController::quickSubmitOnSelectedTable(const QString& channelStr,
                                               const QString& guestName,
                                               const QString& guestPhone,
                                               int partySize,
                                               const QString& occasion,
                                               const QString& comment) {
    // Быстрое оформление с карточки стола НЕ подмешивает и не очищает отложенную корзину предзаказа
    return submitReservationInternal(channelStr, guestName, guestPhone, partySize, selectedTableId_, occasion, comment, false);
}

void AppController::bookTableAtSlot(int tableId, int slotStartMinutes) {
    if (!checkUnlocked()) return;
    if (tableId > 0) {
        setSelectedTableId(tableId);
    }
    setSelectedMinutes(slotStartMinutes);
}

// ============================================================================
// Конструктор зала (Drag-and-Drop и CRUD столов — только Управляющий)
// ============================================================================

bool AppController::moveTable(int tableId, double planX, double planY) {
    if (!requireManager(QStringLiteral("Перемещение стола на схеме"))) {
        return false;
    }
    const auto tbl = currentSchedule_.tableById(tableId);
    auto res = tableRepo_.updateTablePosition(tableId, planX, planY);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadScheduleAndDependentViews();
    logAudit(QStringLiteral("Перемещение стола"),
             QStringLiteral("table"),
             tbl.code.isEmpty() ? QString::number(tableId) : tbl.code,
             QString("Новые координаты центра: X=%1, Y=%2")
                 .arg(planX, 0, 'f', 3)
                 .arg(planY, 0, 'f', 3));
    return true;
}

QVariantMap AppController::getTableDetails(int tableId) const {
    const TableInfo t = tableRepo_.getTableById(tableId);
    QVariantMap m;
    m[QStringLiteral("id")] = t.id;
    m[QStringLiteral("code")] = t.code;
    m[QStringLiteral("zone")] = t.zone;
    m[QStringLiteral("capacity")] = t.capacity;
    m[QStringLiteral("planX")] = t.planX;
    m[QStringLiteral("planY")] = t.planY;
    m[QStringLiteral("shape")] = t.shape;
    m[QStringLiteral("minDepositMajor")] = t.minDeposit.toMajor();
    m[QStringLiteral("hasOutlet")] = t.hasOutlet;
    m[QStringLiteral("isQuiet")] = t.isQuiet;
    m[QStringLiteral("hasSofa")] = t.hasSofa;
    m[QStringLiteral("nearWindow")] = t.nearWindow;
    m[QStringLiteral("description")] = t.description;
    return m;
}

bool AppController::saveTable(int tableId,
                              const QString& code,
                              const QString& zone,
                              int capacity,
                              const QString& shape,
                              double minDepositMajor,
                              bool hasOutlet,
                              bool isQuiet,
                              bool hasSofa,
                              bool nearWindow,
                              const QString& description) {
    if (!requireManager(QStringLiteral("Редактирование плана зала"))) {
        return false;
    }

    if (!std::isfinite(minDepositMajor) || minDepositMajor < 0.0) {
        showToast(QStringLiteral("Минимальный депозит столика не может быть отрицательным."), QStringLiteral("error"));
        return false;
    }

    TableInfo t = (tableId > 0) ? tableRepo_.getTableById(tableId) : TableInfo{};
    t.id = tableId;
    t.code = code.trimmed().toUpper();
    t.zone = zone.trimmed().isEmpty() ? QStringLiteral("Основной зал") : zone.trimmed();
    t.capacity = std::clamp(capacity, 1, 20);
    t.shape = shape.trimmed().isEmpty() ? QStringLiteral("rect") : shape.trimmed();
    t.minDeposit = Money::fromMajor(minDepositMajor);
    t.hasOutlet = hasOutlet;
    t.isQuiet = isQuiet;
    t.hasSofa = hasSofa;
    t.nearWindow = nearWindow;
    t.description = description.trimmed();
    if (tableId <= 0) {
        t.planX = 0.50;
        t.planY = 0.50;
    }

    if (tableId <= 0) {
        auto res = tableRepo_.addTable(t);
        if (!res.isOk()) {
            showToast(res.error(), QStringLiteral("error"));
            return false;
        }
        reloadScheduleAndDependentViews();
        setSelectedTableId(res.value());
        logAudit(QStringLiteral("Добавлен стол"),
                 QStringLiteral("table"),
                 t.code,
                 QString("Стол [%1] в зоне «%2» на %3 чел.").arg(t.code, t.zone, QString::number(t.capacity)));
        showToast(QString("Стол [%1] добавлен на карту зала.").arg(t.code), QStringLiteral("success"));
        return true;
    }

    auto res = tableRepo_.updateTable(t);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadScheduleAndDependentViews();
    logAudit(QStringLiteral("Обновлён стол"),
             QStringLiteral("table"),
             t.code,
             QString("Параметры стола [%1] (%2, до %3 чел.) обновлены").arg(t.code, t.zone, QString::number(t.capacity)));
    showToast(QString("Параметры стола [%1] сохранены.").arg(t.code), QStringLiteral("success"));
    return true;
}

bool AppController::deleteTable(int tableId) {
    if (!requireManager(QStringLiteral("Удаление стола со схемы"))) {
        return false;
    }
    const TableInfo t = tableRepo_.getTableById(tableId);
    auto res = tableRepo_.softDeleteTable(tableId);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadScheduleAndDependentViews();
    logAudit(QStringLiteral("Удалён стол"),
             QStringLiteral("table"),
             t.code,
             QString("Стол [%1] выведен из активной схемы зала").arg(t.code));
    showToast(QString("Стол [%1] скрыт со схемы зала.").arg(t.code), QStringLiteral("info"));
    return true;
}

// ============================================================================
// Combo / Lookup Helpers
// ============================================================================

QVariantList AppController::tableOptionsForSlot(int partySize,
                                                const QString& isoDate,
                                                int startMinutes,
                                                int durationMinutes,
                                                int ignoreReservationId) const {
    const QDate dt = QDate::fromString(isoDate, "yyyy-MM-dd");
    const DaySchedule sched = (dt.isValid() && dt == selectedDate_)
        ? currentSchedule_
        : availabilityService_.loadDaySchedule(dt.isValid() ? dt : selectedDate_);

    QVariantList list;
    for (const auto& t : sched.tables()) {
        const bool avail = sched.isTableAvailable(t.id, startMinutes, durationMinutes, ignoreReservationId);
        const bool fits = t.capacity >= partySize;
        const int freeMins = sched.freeMinutesFrom(t.id, startMinutes, ignoreReservationId);

        QString stateNote;
        if (!fits) {
            stateNote = QString("макс. %1 чел.").arg(t.capacity);
        } else if (!avail) {
            stateNote = QStringLiteral("занят в этот слот");
        } else {
            stateNote = QString("свободен (%1)").arg(ScheduleConfig::formatDuration(freeMins));
        }

        QVariantMap m;
        m[QStringLiteral("tableId")] = t.id;
        m[QStringLiteral("code")] = t.code;
        m[QStringLiteral("zone")] = t.zone;
        m[QStringLiteral("capacity")] = t.capacity;
        m[QStringLiteral("available")] = avail && fits;
        m[QStringLiteral("label")] = QString("Стол #%1 [%2] • %3 (до %4 чел.) — %5")
                                         .arg(QString::number(t.id),
                                              t.code,
                                              t.zone,
                                              QString::number(t.capacity),
                                              stateNote);
        list.push_back(m);
    }
    return list;
}

QVariantList AppController::allTableOptions() const {
    QVariantList list;
    for (const auto& t : currentSchedule_.tables()) {
        QVariantMap m;
        m[QStringLiteral("tableId")] = t.id;
        m[QStringLiteral("code")] = t.code;
        m[QStringLiteral("label")] = QString("Стол #%1 [%2] (%3)").arg(t.id).arg(t.code, t.zone);
        list.push_back(m);
    }
    return list;
}

QVariantList AppController::allDishOptions() const {
    QVariantList list;
    for (const auto& d : dishModel_.allDishes()) {
        QVariantMap m;
        m[QStringLiteral("dishId")] = d.id;
        m[QStringLiteral("name")] = d.name;
        m[QStringLiteral("category")] = d.category;
        m[QStringLiteral("priceMinor")] = d.price.minor();
        m[QStringLiteral("priceText")] = d.price.format();
        m[QStringLiteral("weightGrams")] = d.weightGrams;
        m[QStringLiteral("calories")] = d.calories;
        m[QStringLiteral("prepTimeMin")] = d.prepTimeMin;
        m[QStringLiteral("tags")] = d.tags;
        m[QStringLiteral("isChefHit")] = d.tags.contains(QStringLiteral("хит шефа"), Qt::CaseInsensitive);
        m[QStringLiteral("photoUrl")] = resolveDishPhotoUrl(d.id, d.imagePath);
        m[QStringLiteral("label")] = QString("%1 (%2)").arg(d.name, d.price.format());
        list.push_back(m);
    }
    return list;
}

QVariantList AppController::timeSlotOptions() const {
    QVariantList list;
    for (int m = ScheduleConfig::openMinutes();
         m < ScheduleConfig::closeMinutes();
         m += ScheduleConfig::SLOT_MINUTES) {
        QVariantMap item;
        item[QStringLiteral("minutes")] = m;
        item[QStringLiteral("label")] = ScheduleConfig::formatMinutes(m, true);
        list.push_back(item);
    }
    return list;
}

QVariantList AppController::openingTimeOptions() const {
    QVariantList list;
    for (int m = 6 * 60; m <= 20 * 60; m += 60) {
        QVariantMap item;
        item[QStringLiteral("minutes")] = m;
        item[QStringLiteral("label")] = ScheduleConfig::formatMinutes(m);
        list.push_back(item);
    }
    return list;
}

QVariantList AppController::closingTimeOptions(int openMinutesVal) const {
    QVariantList list;
    const int minClose = std::max(openMinutesVal + 120, 18 * 60);
    for (int m = minClose; m <= ScheduleConfig::MAX_OVERNIGHT_CLOSE_MINUTES; m += 60) {
        QVariantMap item;
        item[QStringLiteral("minutes")] = m;
        item[QStringLiteral("label")] = ScheduleConfig::formatMinutes(m, true);
        list.push_back(item);
    }
    return list;
}

QString AppController::formatMinutesLabel(int minutesFromMidnight) const {
    return ScheduleConfig::formatMinutes(minutesFromMidnight, true);
}

QString AppController::lookupGuestByPhone(const QString& phone) const {
    if (isLocked_) return QString{};
    return reservationRepo_.findGuestNameByPhone(phone);
}

QVariantMap AppController::lookupGuestProfileByPhone(const QString& phone) const {
    QVariantMap m;
    if (isLocked_) {
        m[QStringLiteral("found")] = false;
        return m;
    }
    const GuestProfile g = guestRepo_.findGuestByPhone(phone);
    m[QStringLiteral("found")] = (g.id > 0);
    if (g.id > 0) {
        m[QStringLiteral("guestId")] = g.id;
        m[QStringLiteral("name")] = g.name;
        m[QStringLiteral("phone")] = PhoneUtils::formatDisplayPhone(g.phone);
        m[QStringLiteral("isVip")] = g.isVip;
        m[QStringLiteral("isBlacklisted")] = g.isBlacklisted;
        m[QStringLiteral("noShowCount")] = g.noShowCount;
        m[QStringLiteral("visitsCount")] = g.visitsCount;
        m[QStringLiteral("notes")] = g.notes;
        m[QStringLiteral("hasAllergy")] = g.hasAllergyWarning();
    }
    return m;
}

void AppController::addDishByIdToCart(int dishId, int quantity) {
    if (!checkUnlocked()) return;
    const DishInfo d = dishModel_.dishById(dishId);
    if (d.id <= 0) return;
    preorderCartModel_.addDish(d.id, d.name, d.price.minor(), std::max(1, quantity), d.category, d.imagePath);
    showToast(QString("Добавлено в предзаказ: «%1» ×%2").arg(d.name).arg(std::max(1, quantity)),
              QStringLiteral("success"));
}

// ============================================================================
// Reservations & Waitlist Actions
// ============================================================================

bool AppController::submitReservation(const QString& channelStr,
                                      const QString& guestName,
                                      const QString& guestPhone,
                                      int partySize,
                                      int tableId,
                                      const QString& occasion,
                                      const QString& comment) {
    return submitReservationInternal(channelStr, guestName, guestPhone, partySize, tableId, occasion, comment, true);
}

bool AppController::submitReservationInternal(const QString& channelStr,
                                              const QString& guestName,
                                              const QString& guestPhone,
                                              int partySize,
                                              int tableId,
                                              const QString& occasion,
                                              const QString& comment,
                                              bool includePreorderCart) {
    if (!checkUnlocked()) return false;

    ReservationInfo draft;
    draft.channel = channelFromDbString(channelStr);
    draft.guestName = guestName;
    draft.guestPhone = guestPhone;
    draft.partySize = partySize;
    draft.tableId = tableId;
    draft.visitDate = selectedDate_;
    draft.startMinutes = selectedMinutes_;
    draft.durationMinutes = durationMinutes_;
    draft.occasion = occasion;
    draft.comment = comment;
    if (includePreorderCart) {
        draft.preorder = preorderCartModel_.items();
    }

    auto res = reservationService_.createReservation(draft);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }

    if (includePreorderCart) {
        preorderCartModel_.clear();
    }
    selectedTableId_ = tableId;
    draftTableId_ = tableId;
    reloadGuestsView();
    reloadScheduleAndDependentViews();
    emit draftBookingChanged();

    const auto created = res.value();
    logAudit(draft.channel == BookingChannel::WalkIn
                 ? QStringLiteral("Посадка Walk-in")
                 : QStringLiteral("Создание онлайн-брони"),
             QStringLiteral("reservation"),
             created.bookingCode,
             QString("Стол [%1], %2 %3, %4 чел.")
                 .arg(created.tableCode, selectedDate_.toString("yyyy-MM-dd"), selectedTimeText(), QString::number(partySize)));

    const QString actionText = (draft.channel == BookingChannel::WalkIn)
        ? QString("Гости посажены за стол #%1 [%2] • код %3")
              .arg(created.tableId).arg(created.tableCode, created.bookingCode)
        : QString("Онлайн-бронь %1 оформлена на стол #%2 [%3]")
              .arg(created.bookingCode).arg(created.tableId).arg(created.tableCode);
    showToast(actionText, QStringLiteral("success"));
    return true;
}

void AppController::setReservationFilters(const QString& searchKeyword,
                                          const QString& statusFilter,
                                          const QString& channelFilter) {
    if (isLocked_) return;
    const ParsedQrPass parsedQr = QrPassUtils::parseQrPass(searchKeyword);
    if (parsedQr.isQrPass) {
        const ReservationInfo qrRes = reservationRepo_.getReservationByBookingCode(parsedQr.bookingCode);
        if (qrRes.id > 0 && qrRes.visitDate.isValid() && qrRes.visitDate != selectedDate_) {
            selectedDate_ = qrRes.visitDate;
            selectedMinutes_ = std::clamp(
                (qrRes.startMinutes / ScheduleConfig::SLOT_MINUTES) * ScheduleConfig::SLOT_MINUTES,
                ScheduleConfig::openMinutes(),
                ScheduleConfig::closeMinutes() - ScheduleConfig::SLOT_MINUTES);
            if (durationMinutes_ > maxDurationMinutes()) {
                durationMinutes_ = maxDurationMinutes();
            }
            reloadScheduleAndDependentViews();
            emit dateTimeFilterChanged();
        }
    }
    reservationsModel_.setFilters(searchKeyword, statusFilter, channelFilter);
}

bool AppController::checkInReservation(int reservationId) {
    if (!checkUnlocked()) return false;
    const auto existing = reservationRepo_.getReservationById(reservationId);
    auto res = reservationService_.changeStatus(reservationId, ReservationStatus::Seated);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadScheduleAndDependentViews();
    logAudit(QStringLiteral("Check-in гостей"),
             QStringLiteral("reservation"),
             existing.bookingCode,
             QString("Гость «%1» посажен за стол [%2]").arg(existing.guestName, existing.tableCode));
    showToast(QStringLiteral("Гости отмечены за столом (Check-in выполнен)."), QStringLiteral("success"));
    return true;
}

bool AppController::checkOutReservation(int reservationId) {
    if (!checkUnlocked()) return false;
    const auto existing = reservationRepo_.getReservationById(reservationId);
    auto res = reservationService_.changeStatus(reservationId, ReservationStatus::Completed);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadGuestsView();
    reloadScheduleAndDependentViews();
    logAudit(QStringLiteral("Check-out (закрытие визита)"),
             QStringLiteral("reservation"),
             existing.bookingCode,
             QString("Визит гостя «%1» за столом [%2] завершён").arg(existing.guestName, existing.tableCode));
    showToast(QStringLiteral("Счёт закрыт, визит завершён (Check-out). Столик освобождён."), QStringLiteral("success"));
    return true;
}

bool AppController::cancelReservation(int reservationId) {
    if (!checkUnlocked()) return false;
    const auto existing = reservationRepo_.getReservationById(reservationId);
    if (existing.id <= 0) {
        showToast(QStringLiteral("Бронирование не найдено."), QStringLiteral("error"));
        return false;
    }
    const ReservationStatus prevStatus = existing.status;

    auto res = reservationService_.changeStatus(reservationId, ReservationStatus::Cancelled);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    lastCancelledReservationId_ = reservationId;
    lastCancelledPrevStatus_ = prevStatus;

    reloadGuestsView();
    reloadScheduleAndDependentViews();
    logAudit(QStringLiteral("Отмена бронирования"),
             QStringLiteral("reservation"),
             existing.bookingCode,
             QString("Предыдущий статус: %1").arg(statusToRussianLabel(prevStatus)));

    showToast(
        QString("Бронь %1 отменена.").arg(existing.bookingCode.isEmpty() ? QString::number(reservationId) : existing.bookingCode),
        QStringLiteral("warning"),
        QStringLiteral("Вернуть"));
    return true;
}

bool AppController::markReservationNoShow(int reservationId) {
    if (!checkUnlocked()) return false;
    const auto existing = reservationRepo_.getReservationById(reservationId);
    auto res = reservationService_.markNoShow(reservationId);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadGuestsView();
    reloadScheduleAndDependentViews();
    logAudit(QStringLiteral("Неявка гостя (No-show)"),
             QStringLiteral("reservation"),
             existing.bookingCode,
             QString("Гость «%1» не явился, счётчик неявок увеличен").arg(existing.guestName));
    showToast(
        QString("Отмечена неявка по брони %1. Столик освобождён.").arg(existing.bookingCode),
        QStringLiteral("warning"));
    return true;
}

bool AppController::rescheduleReservation(int reservationId,
                                          int newTableId,
                                          const QString& newIsoDate,
                                          int newStartMinutes,
                                          int newDurationMinutes) {
    if (!checkUnlocked()) return false;
    const auto existing = reservationRepo_.getReservationById(reservationId);
    const QDate dt = QDate::fromString(newIsoDate.trimmed(), "yyyy-MM-dd");
    auto res = reservationService_.reschedule(reservationId, newTableId, dt, newStartMinutes, newDurationMinutes);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadScheduleAndDependentViews();
    logAudit(QStringLiteral("Перенос брони"),
             QStringLiteral("reservation"),
             existing.bookingCode,
             QString("Новый слот: %1 %2, стол #%3")
                 .arg(dt.toString("yyyy-MM-dd"), ScheduleConfig::formatMinutes(newStartMinutes, true))
                 .arg(newTableId));
    showToast(QStringLiteral("Бронирование успешно перенесено."), QStringLiteral("success"));
    return true;
}

bool AppController::updateReservationComment(int reservationId, const QString& newComment) {
    if (!checkUnlocked()) return false;
    const auto existing = reservationRepo_.getReservationById(reservationId);
    auto res = reservationService_.updateComment(reservationId, newComment);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadScheduleAndDependentViews();
    logAudit(QStringLiteral("Комментарий к брони"),
             QStringLiteral("reservation"),
             existing.bookingCode,
             newComment.trimmed());
    showToast(QStringLiteral("Комментарий к брони обновлён."), QStringLiteral("success"));
    return true;
}

bool AppController::updateReservationPreorder(int reservationId, const QVariantList& items) {
    if (!checkUnlocked()) return false;

    std::vector<PreorderItem> parsedItems;
    parsedItems.reserve(static_cast<size_t>(items.size()));
    for (const QVariant& entry : items) {
        const QVariantMap m = entry.toMap();
        const int dishId = m.value(QStringLiteral("dishId")).toInt();
        const int qty = m.value(QStringLiteral("quantity")).toInt();
        if (dishId <= 0 || qty <= 0) {
            continue;
        }
        PreorderItem pi;
        pi.dishId = dishId;
        pi.dishName = m.value(QStringLiteral("dishName")).toString();
        pi.quantity = qty;
        parsedItems.push_back(std::move(pi));
    }

    auto res = reservationService_.updatePreorder(reservationId, parsedItems);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }

    refreshAll();

    const ReservationInfo updated = reservationRepo_.getReservationById(reservationId);
    const TableInfo tbl = tableRepo_.getTableById(updated.tableId);
    const Money preTotal = PricingService::calculatePreorderTotal(updated.preorder, updated.channel);
    const Money factTotal = PricingService::calculateFactBookingRevenue(updated, tbl);
    int totalPortions = 0;
    for (const auto& it : updated.preorder) {
        totalPortions += it.quantity;
    }

    logAudit(QStringLiteral("Редактирование блюд брони"),
             QStringLiteral("reservation"),
             updated.bookingCode,
             QString("Позиций: %1 (%2 шт.) • предзаказ %3 • итог визита %4")
                 .arg(static_cast<int>(updated.preorder.size()))
                 .arg(totalPortions)
                 .arg(preTotal.format(), factTotal.format()));

    if (updated.preorder.empty()) {
        const QString sumSuffix = factTotal.isPositive()
            ? QString(" (депозит стола: %1)").arg(factTotal.format())
            : QStringLiteral(" (оплата по меню)");
        showToast(
            QString("Блюда по брони %1 очищены%2.").arg(updated.bookingCode, sumSuffix),
            QStringLiteral("info"));
    } else {
        showToast(
            QString("Блюда по брони %1 сохранены • Итого: %2").arg(updated.bookingCode, factTotal.format()),
            QStringLiteral("success"));
    }
    return true;
}

QVariantMap AppController::getReservationDetails(int reservationId) const {
    if (isLocked_) {
        return QVariantMap{{QStringLiteral("found"), false}};
    }
    const ReservationInfo r = reservationRepo_.getReservationById(reservationId);
    const TableInfo t = tableRepo_.getTableById(r.tableId);
    const GuestProfile gp = (r.id > 0) ? resolveGuestProfileForReservation(r) : GuestProfile{};
    const Money rawSub = PricingService::calculateRawPreorderSubtotal(r.preorder);
    const Money discAmt = PricingService::calculateDiscountAmount(r.preorder, r.channel);
    const Money preTotal = PricingService::calculatePreorderTotal(r.preorder, r.channel);
    const Money factTotal = PricingService::calculateFactBookingRevenue(r, t);

    QVariantList itemsList;
    for (const auto& item : r.preorder) {
        const DishInfo liveDish = dishRepo_.getDishById(item.dishId);
        QVariantMap im;
        im[QStringLiteral("dishId")] = item.dishId;
        im[QStringLiteral("dishName")] = item.dishName;
        im[QStringLiteral("quantity")] = item.quantity;
        im[QStringLiteral("unitPriceMinor")] = item.unitPrice.minor();
        im[QStringLiteral("unitPriceText")] = item.unitPrice.format();
        im[QStringLiteral("lineTotalText")] = item.lineTotal().format();
        im[QStringLiteral("category")] = liveDish.category;
        im[QStringLiteral("photoUrl")] = resolveDishPhotoUrl(item.dishId, liveDish.imagePath);
        im[QStringLiteral("isActive")] = (liveDish.id > 0 && liveDish.isActive);
        itemsList.push_back(im);
    }

    QVariantMap m;
    m[QStringLiteral("found")] = (r.id > 0);
    m[QStringLiteral("id")] = r.id;
    m[QStringLiteral("bookingCode")] = r.bookingCode;
    m[QStringLiteral("guestName")] = r.guestName;
    m[QStringLiteral("guestPhone")] = r.guestPhone;
    m[QStringLiteral("guestIsVip")] = (gp.id > 0 && gp.isVip);
    m[QStringLiteral("guestIsBlacklisted")] = (gp.id > 0 && gp.isBlacklisted);
    m[QStringLiteral("guestNotes")] = gp.id > 0 ? gp.notes : QString{};
    m[QStringLiteral("guestHasAllergy")] = (gp.id > 0 && gp.hasAllergyWarning()) ||
                                           GuestProfile::textHasAllergyKeyword(r.comment);
    m[QStringLiteral("isOverdue")] = r.isOverdueAt(QDate::currentDate(), QTime::currentTime());
    m[QStringLiteral("visitDate")] = r.visitDate.toString("yyyy-MM-dd");
    m[QStringLiteral("startMinutes")] = r.startMinutes;
    m[QStringLiteral("durationMinutes")] = r.durationMinutes;
    m[QStringLiteral("intervalText")] = r.intervalString();
    m[QStringLiteral("partySize")] = r.partySize;
    m[QStringLiteral("tableId")] = r.tableId;
    m[QStringLiteral("tableCode")] = r.tableCode.isEmpty() ? t.code : r.tableCode;
    m[QStringLiteral("tableZone")] = r.tableZone.isEmpty() ? t.zone : r.tableZone;
    m[QStringLiteral("channel")] = channelToDbString(r.channel);
    m[QStringLiteral("channelLabel")] = channelToRussianLabel(r.channel);
    m[QStringLiteral("status")] = statusToDbString(r.status);
    m[QStringLiteral("statusLabel")] = statusToRussianLabel(r.status);
    m[QStringLiteral("canCheckIn")] = canTransitionStatus(r.status, ReservationStatus::Seated) && r.status != ReservationStatus::Seated;
    m[QStringLiteral("canCheckOut")] = canTransitionStatus(r.status, ReservationStatus::Completed) && r.status != ReservationStatus::Completed;
    m[QStringLiteral("canCancel")] = canTransitionStatus(r.status, ReservationStatus::Cancelled) && r.status != ReservationStatus::Cancelled;
    m[QStringLiteral("canReschedule")] = (r.status == ReservationStatus::Confirmed || r.status == ReservationStatus::Seated);
    m[QStringLiteral("canMarkNoShow")] = (r.status == ReservationStatus::Confirmed);
    m[QStringLiteral("canEditPreorder")] = (r.status == ReservationStatus::Confirmed || r.status == ReservationStatus::Seated);
    m[QStringLiteral("occasion")] = r.occasion;
    m[QStringLiteral("comment")] = r.comment;
    m[QStringLiteral("minDepositMinor")] = t.minDeposit.minor();
    m[QStringLiteral("hasDeposit")] = t.minDeposit.isPositive();
    m[QStringLiteral("depositApplied")] = (r.status != ReservationStatus::Cancelled &&
                                           t.minDeposit.isPositive() &&
                                           t.minDeposit > preTotal);
    m[QStringLiteral("depositText")] = t.minDeposit.isPositive() ? t.minDeposit.format() : QStringLiteral("Без обязательного депозита");
    m[QStringLiteral("hasPreorder")] = !r.preorder.empty();
    int totalPortions = 0;
    for (const auto& item : r.preorder) {
        totalPortions += item.quantity;
    }
    m[QStringLiteral("totalPortions")] = totalPortions;
    m[QStringLiteral("hasDiscount")] = discAmt.isPositive();
    m[QStringLiteral("rawSubtotalText")] = rawSub.format();
    m[QStringLiteral("discountPercent")] = (r.channel == BookingChannel::Online) ? PricingService::activeOnlineDiscountPercent() : 0;
    m[QStringLiteral("discountAmountText")] = discAmt.format();
    m[QStringLiteral("preorderTotalText")] = preTotal.format();
    m[QStringLiteral("finalTotalText")] = factTotal.format();
    m[QStringLiteral("items")] = itemsList;
    m[QStringLiteral("restaurantName")] = restaurantSettings_.restaurantName;
    m[QStringLiteral("restaurantSubtitle")] = restaurantSettings_.restaurantSubtitle;
    const QString qrPayload = QString("OLKHA|%1|%2|%3|%4|%5")
        .arg(r.bookingCode,
             r.visitDate.toString("yyyy-MM-dd"),
             r.startTimeString(),
             r.tableCode.isEmpty() ? t.code : r.tableCode,
             factTotal.format());
    m[QStringLiteral("qrPayload")] = qrPayload;

    const QrMatrix qr = QrCode::encodeText(qrPayload);
    QVariantList qrModules;
    if (qr.isValid()) {
        qrModules.reserve(static_cast<qsizetype>(qr.modules.size()));
        for (const uint8_t mod : qr.modules) {
            qrModules.push_back(static_cast<int>(mod));
        }
    }
    m[QStringLiteral("qrVersion")] = qr.version;
    m[QStringLiteral("qrSize")] = qr.size;
    m[QStringLiteral("qrModules")] = qrModules;
    return m;
}

QVariantMap AppController::encodeQrCode(const QString& text) const {
    const QrMatrix qr = QrCode::encodeText(text);
    QVariantList modules;
    if (qr.isValid()) {
        modules.reserve(static_cast<qsizetype>(qr.modules.size()));
        for (const uint8_t mod : qr.modules) {
            modules.push_back(static_cast<int>(mod));
        }
    }
    QVariantMap out;
    out[QStringLiteral("valid")] = qr.isValid();
    out[QStringLiteral("version")] = qr.version;
    out[QStringLiteral("size")] = qr.size;
    out[QStringLiteral("mask")] = qr.maskPattern;
    out[QStringLiteral("modules")] = modules;
    return out;
}

QString AppController::formatReceiptText(int reservationId) const {
    return formatReceiptInFormat(reservationId, QStringLiteral("txt"));
}

QString AppController::formatReceiptInFormat(int reservationId, const QString& format) const {
    if (isLocked_) return QString{};
    const ReservationInfo r = reservationRepo_.getReservationById(reservationId);
    const TableInfo t = tableRepo_.getTableById(r.tableId);
    const QString fmt = format.trimmed().toLower();
    if (fmt == QStringLiteral("csv")) {
        return ReportFormatter::formatReservationReceiptCsv(r, t);
    }
    if (fmt == QStringLiteral("html") || fmt == QStringLiteral("htm")) {
        return ReportFormatter::formatReservationReceiptHtml(r, t, restaurantSettings_.restaurantName);
    }
    return ReportFormatter::formatReservationReceipt(r, t, restaurantSettings_.restaurantName);
}

bool AppController::saveTextFile(const QString& filePathOrUrl, const QString& content) {
    if (!checkUnlocked()) return false;

    QString path = filePathOrUrl.trimmed();
    if (path.startsWith(QStringLiteral("file:"))) {
        path = QUrl(path).toLocalFile();
    }
    if (path.isEmpty()) return false;

    const QFileInfo fi(path);
    const QString ext = fi.suffix().trimmed().toLower();
    if (ext != QStringLiteral("txt") &&
        ext != QStringLiteral("csv") &&
        ext != QStringLiteral("html") &&
        ext != QStringLiteral("htm")) {
        showToast(
            QStringLiteral("Разрешено сохранение только текстовых и табличных отчётов (.txt, .csv, .html)."),
            QStringLiteral("error"));
        return false;
    }

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        showToast(QString("Не удалось сохранить файл: %1").arg(path), QStringLiteral("error"));
        return false;
    }

    // Для CSV пишем UTF-8 BOM, чтобы Microsoft Excel в Windows корректно открывал кириллицу
    if (ext == QStringLiteral("csv")) {
        file.write("\xEF\xBB\xBF", 3);
    }
    const QByteArray utf8Bytes = content.toUtf8();
    if (file.write(utf8Bytes) != utf8Bytes.size()) {
        file.close();
        showToast(QString("Ошибка записи данных в файл: %1").arg(path), QStringLiteral("error"));
        return false;
    }
    file.close();

    logAudit(QStringLiteral("Экспорт отчёта / чека"),
             QStringLiteral("file"),
             fi.fileName(),
             path);
    showToast(QString("Файл сохранён: %1").arg(path), QStringLiteral("success"));
    return true;
}

bool AppController::addWaitlist(const QString& guestName,
                                const QString& guestPhone,
                                int partySize,
                                const QString& comment) {
    if (!checkUnlocked()) return false;
    WaitlistInfo entry;
    entry.guestName = guestName.trimmed().isEmpty() ? QStringLiteral("Гость из очереди") : guestName.trimmed();
    entry.guestPhone = PhoneUtils::formatDisplayPhone(guestPhone);
    entry.visitDate = selectedDate_;
    entry.preferredMinutes = selectedMinutes_;
    entry.partySize = std::max(1, partySize);
    entry.comment = comment.trimmed();

    auto res = waitlistRepo_.addWaitlist(entry);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadScheduleAndDependentViews();
    logAudit(QStringLiteral("Добавление в лист ожидания"),
             QStringLiteral("waitlist"),
             QString::number(res.value()),
             QString("Гость «%1» (%2 чел.) на %3")
                 .arg(entry.guestName, QString::number(entry.partySize), entry.visitDate.toString("yyyy-MM-dd")));
    showToast(QString("Гость «%1» добавлен в Лист ожидания.").arg(entry.guestName), QStringLiteral("success"));
    return true;
}

bool AppController::seatFromWaitlist(int waitlistId, int preferredTableId) {
    if (!checkUnlocked()) return false;
    auto res = reservationService_.seatFromWaitlist(waitlistId, preferredTableId);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadGuestsView();
    reloadScheduleAndDependentViews();
    const auto created = res.value();
    logAudit(QStringLiteral("Посадка из листа ожидания"),
             QStringLiteral("reservation"),
             created.bookingCode,
             QString("Стол #%1 [%2]").arg(created.tableId).arg(created.tableCode));
    showToast(
        QString("Гость из очереди посажен за стол #%1 [%2] (бронь %3).")
            .arg(created.tableId).arg(created.tableCode, created.bookingCode),
        QStringLiteral("success"));
    return true;
}

bool AppController::removeFromWaitlist(int waitlistId) {
    if (!checkUnlocked()) return false;
    const auto entry = waitlistModel_.entryById(waitlistId);
    auto res = waitlistRepo_.removeWaitlist(waitlistId);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadScheduleAndDependentViews();
    logAudit(QStringLiteral("Удаление из листа ожидания"),
             QStringLiteral("waitlist"),
             QString::number(waitlistId),
             entry.guestName);
    showToast(QStringLiteral("Запись удалена из Листа ожидания."), QStringLiteral("info"));
    return true;
}

// ============================================================================
// Recommendations Actions
// ============================================================================

void AppController::runTableRecommendations(int partySize,
                                            const QString& occasion,
                                            const QString& preferredZone,
                                            bool preferWindow,
                                            bool preferQuiet,
                                            bool needOutlet,
                                            bool preferSofa) {
    if (isLocked_) return;
    TablePreference pref;
    pref.partySize = std::max(1, partySize);
    pref.visitDate = selectedDate_;
    pref.startMinutes = selectedMinutes_;
    pref.durationMinutes = durationMinutes_;
    pref.occasion = occasion;
    pref.preferredZone = preferredZone;
    pref.preferWindow = preferWindow;
    pref.preferQuiet = preferQuiet;
    pref.needOutlet = needOutlet;
    pref.preferSofa = preferSofa;

    tableRecModel_.setRecommendations(
        tableRecommender_.recommendTablesWithSchedule(pref, currentSchedule_, tableRatings_));
}

void AppController::applyRecommendedTable(int row) {
    if (!checkUnlocked()) return;
    const auto rec = tableRecModel_.recommendationAt(row);
    if (rec.table.id <= 0) return;

    const auto liveTbl = currentSchedule_.tableById(rec.table.id);
    if (liveTbl.id <= 0 || !liveTbl.isActive) {
        showToast(QStringLiteral("Рекомендованный столик был удалён или изменён. Обновите подбор."), QStringLiteral("warning"));
        return;
    }

    setSelectedTableId(liveTbl.id);
    setDraftTableId(liveTbl.id);
    setCurrentPage(1);
    showToast(
        QString("Выбран рекомендованный столик #%1 [%2] (совпадение %3%).")
            .arg(QString::number(liveTbl.id), liveTbl.code, QString::number(rec.matchScore)),
        QStringLiteral("success"));
}

void AppController::runMenuRecommendations(double maxBudgetMajor,
                                           const QString& dietaryTag,
                                           bool avoidSpicy,
                                           int maxCalories) {
    if (isLocked_) return;
    MenuPreference pref;
    pref.maxBudget = Money::fromMajor(maxBudgetMajor);
    pref.dietaryTag = (dietaryTag == QStringLiteral("Все теги") || dietaryTag == QStringLiteral("Все"))
        ? QString{}
        : dietaryTag;
    pref.avoidSpicy = avoidSpicy;
    pref.maxCalories = std::max(0, maxCalories);

    menuSetModel_.setMenuSets(menuComposer_.recommendMenuSets(pref));
}

void AppController::applyRecommendedMenuSet(int row) {
    if (!checkUnlocked()) return;
    const auto set = menuSetModel_.menuSetAt(row);
    if (set.dishes.empty()) return;

    std::vector<DishInfo> liveDishes;
    liveDishes.reserve(set.dishes.size());
    Money liveTotal;
    for (const auto& d : set.dishes) {
        const DishInfo fresh = dishRepo_.getDishById(d.id);
        if (fresh.id > 0 && fresh.isActive) {
            liveTotal += fresh.price;
            liveDishes.push_back(fresh);
        }
    }
    if (liveDishes.empty()) {
        showToast(QStringLiteral("Блюда этого сета сейчас в стоп-листе. Обновите подбор сетов."), QStringLiteral("warning"));
        return;
    }

    preorderCartModel_.clear();
    for (const auto& d : liveDishes) {
        preorderCartModel_.addDish(d.id, d.name, d.price.minor(), 1, d.category, d.imagePath);
    }
    setCurrentPage(1);
    showToast(
        QString("«%1» добавлен в корзину предзаказа (%2).")
            .arg(set.title, liveTotal.format()),
        QStringLiteral("success"));
}

// ============================================================================
// Menu Actions (CRUD только для Управляющего)
// ============================================================================

void AppController::setMenuFilters(const QString& category,
                                   const QString& tag,
                                   const QString& keyword,
                                   double maxPriceMajor) {
    if (isLocked_) return;
    dishModel_.setFilters(category, tag, keyword, maxPriceMajor);
}

QString AppController::dishPhotosDir() const {
    const QString dbPath = db_.filePath();
    if (!dbPath.isEmpty() && dbPath != QStringLiteral(":memory:")) {
        return QFileInfo(dbPath).dir().filePath(QStringLiteral("dish_photos"));
    }
    return QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
        .filePath(QStringLiteral("olkha_mem_dish_photos"));
}

QString AppController::resolveDishPhotoUrl(int dishId, const QString& imagePath) const {
    return DishPhotoUtils::resolvePhotoUrl(dishId, imagePath, dishPhotosDir());
}

QString AppController::importDishPhoto(const QString& sourceFileOrUrl) {
    if (!requireManager(QStringLiteral("Загрузка фото блюда"))) {
        return QString{};
    }
    QString localPath = sourceFileOrUrl.trimmed();
    if (localPath.isEmpty()) {
        return QString{};
    }
    const QUrl url(localPath);
    if (url.isLocalFile()) {
        localPath = url.toLocalFile();
    }
    if (!QFileInfo::exists(localPath)) {
        showToast(QStringLiteral("Выбранный файл изображения не найден."), QStringLiteral("error"));
        return QString{};
    }

    QImageReader reader(localPath);
    reader.setAutoTransform(true);
    QImage img = reader.read();
    if (img.isNull() || img.width() < 16 || img.height() < 16) {
        showToast(QStringLiteral("Не удалось прочитать изображение (поддерживаются JPG, PNG, WEBP, BMP)."),
                  QStringLiteral("error"));
        return QString{};
    }

    // Центрированный квадратный кроп и плавный даунскейл до 480×480
    const int side = std::min(img.width(), img.height());
    const int offsetX = (img.width() - side) / 2;
    const int offsetY = (img.height() - side) / 2;
    QImage square = img.copy(offsetX, offsetY, side, side);
    if (side > 480) {
        square = square.scaled(480, 480, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }

    QImage finalRgb(square.size(), QImage::Format_RGB32);
    if (square.hasAlphaChannel()) {
        finalRgb.fill(QColor(0x1B, 0x19, 0x16));
        QPainter painter(&finalRgb);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.drawImage(0, 0, square);
        painter.end();
    } else {
        finalRgb = square.convertToFormat(QImage::Format_RGB32);
    }

    const QString targetDir = dishPhotosDir();
    if (!QDir().mkpath(targetDir)) {
        showToast(QStringLiteral("Не удалось создать каталог для хранения фото блюд."), QStringLiteral("error"));
        return QString{};
    }

    const QString fileName = QString("dish_%1.jpg")
        .arg(QUuid::createUuid().toString(QUuid::Id128).left(12));
    const QString targetPath = QDir(targetDir).filePath(fileName);
    if (!finalRgb.save(targetPath, "JPEG", 86)) {
        showToast(QStringLiteral("Не удалось сохранить оптимизированное фото блюда."), QStringLiteral("error"));
        return QString{};
    }

    return QStringLiteral("custom:") + fileName;
}

QVariantList AppController::builtInDishPhotoPresets() const {
    static const QStringList labels = {
        QStringLiteral("Тартар из лосося"),
        QStringLiteral("Буррата с томатами"),
        QStringLiteral("Крем-суп из боровиков"),
        QStringLiteral("Том Ям с креветками"),
        QStringLiteral("Стейк Рибай Prime"),
        QStringLiteral("Филе палтуса"),
        QStringLiteral("Драники с щёчкой"),
        QStringLiteral("Утиная грудка Магре"),
        QStringLiteral("Ризотто с лисичками"),
        QStringLiteral("Фисташковый тирамису"),
        QStringLiteral("Сорбет Манго-Маракуйя"),
        QStringLiteral("Лимонад Лаванда"),
        QStringLiteral("Облепиховый сбор"),
        QStringLiteral("Клюквенный спритц")
    };
    QVariantList out;
    out.reserve(labels.size());
    for (int i = 1; i <= labels.size(); ++i) {
        QVariantMap item;
        item[QStringLiteral("token")] = QStringLiteral("preset:%1").arg(i, 2, 10, QLatin1Char('0'));
        item[QStringLiteral("url")] = DishPhotoUtils::presetPhotoUrl(i);
        item[QStringLiteral("label")] = labels.at(i - 1);
        out.push_back(item);
    }
    return out;
}

QVariantMap AppController::getDishDetails(int dishId) const {
    const DishInfo d = dishModel_.dishById(dishId);
    QVariantMap m;
    m[QStringLiteral("id")] = d.id;
    m[QStringLiteral("name")] = d.name;
    m[QStringLiteral("category")] = d.category;
    m[QStringLiteral("priceByn")] = d.price.toMajor();
    m[QStringLiteral("weightGrams")] = d.weightGrams;
    m[QStringLiteral("calories")] = d.calories;
    m[QStringLiteral("prepTimeMin")] = d.prepTimeMin;
    m[QStringLiteral("tags")] = d.tags;
    m[QStringLiteral("description")] = d.description;
    m[QStringLiteral("rating")] = dishModel_.ratingForDish(d.id);
    m[QStringLiteral("imagePath")] = d.imagePath;
    m[QStringLiteral("photoUrl")] = resolveDishPhotoUrl(d.id, d.imagePath);
    return m;
}

bool AppController::saveDish(int dishId,
                             const QString& name,
                             const QString& category,
                             double priceMajor,
                             int weightGrams,
                             int calories,
                             int prepTimeMin,
                             const QStringList& tags,
                             const QString& description,
                             const QString& imagePath) {
    if (!requireManager(QStringLiteral("Редактирование меню"))) {
        return false;
    }
    if (!std::isfinite(priceMajor) || priceMajor <= 0.0) {
        showToast(QStringLiteral("Цена блюда должна быть положительным числом."), QStringLiteral("error"));
        return false;
    }

    DishInfo d;
    d.id = dishId;
    d.name = name.trimmed();
    d.category = category.trimmed().isEmpty() ? QStringLiteral("Горячее") : category.trimmed();
    d.price = Money::fromMajor(priceMajor);
    d.weightGrams = std::max(1, weightGrams);
    d.calories = std::max(0, calories);
    d.prepTimeMin = std::max(1, prepTimeMin);
    d.tags = tags;
    d.description = description.trimmed();
    if (imagePath == QStringLiteral("__KEEP__")) {
        d.imagePath = (dishId > 0) ? dishModel_.dishById(dishId).imagePath : QString{};
    } else {
        d.imagePath = imagePath.trimmed();
    }

    if (dishId <= 0) {
        auto res = dishRepo_.addDish(d);
        if (!res.isOk()) {
            showToast(res.error(), QStringLiteral("error"));
            return false;
        }
        reloadDishesView();
        logAudit(QStringLiteral("Добавлено блюдо"),
                 QStringLiteral("dish"),
                 QString::number(res.value()),
                 QString("«%1» [%2] — %3").arg(d.name, d.category, d.price.format()));
        showToast(QString("Блюдо «%1» добавлено в меню.").arg(d.name), QStringLiteral("success"));
        return true;
    } else {
        auto res = dishRepo_.updateDish(d);
        if (!res.isOk()) {
            showToast(res.error(), QStringLiteral("error"));
            return false;
        }
        preorderCartModel_.updateDishInfo(d.id, d.name, d.price.minor(), d.category, d.imagePath);
        menuSetModel_.updateDishPresentation(d.id, d.name, d.category, d.imagePath);
        reloadDishesView();
        logAudit(QStringLiteral("Обновлено блюдо"),
                 QStringLiteral("dish"),
                 QString::number(d.id),
                 QString("«%1» [%2] — %3").arg(d.name, d.category, d.price.format()));
        showToast(QString("Блюдо «%1» обновлено.").arg(d.name), QStringLiteral("success"));
        return true;
    }
}

bool AppController::deleteDish(int dishId) {
    if (!requireManager(QStringLiteral("Удаление блюда из меню"))) {
        return false;
    }
    const DishInfo d = dishModel_.dishById(dishId);
    auto res = dishRepo_.softDeleteDish(dishId);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    preorderCartModel_.removeByDishId(dishId);
    reloadDishesView();
    logAudit(QStringLiteral("Скрыто блюдо из меню"),
             QStringLiteral("dish"),
             QString::number(dishId),
             d.name);
    showToast(QString("Блюдо «%1» скрыто из активного меню.").arg(d.name), QStringLiteral("info"));
    return true;
}

// ============================================================================
// Guests CRM Actions
// ============================================================================

void AppController::setGuestFilters(const QString& searchKeyword, const QString& filterMode) {
    if (isLocked_) return;
    guestModel_.setFilters(searchKeyword, filterMode);
}

QVariantMap AppController::getGuestDetails(int guestId) const {
    if (isLocked_) return {};
    const GuestProfile g = guestRepo_.getGuestById(guestId);
    QVariantMap m;
    m[QStringLiteral("id")] = g.id;
    m[QStringLiteral("name")] = g.name;
    m[QStringLiteral("phone")] = PhoneUtils::formatDisplayPhone(g.phone);
    m[QStringLiteral("isVip")] = g.isVip;
    m[QStringLiteral("isBlacklisted")] = g.isBlacklisted;
    m[QStringLiteral("noShowCount")] = g.noShowCount;
    m[QStringLiteral("visitsCount")] = g.visitsCount;
    m[QStringLiteral("totalSpentText")] = g.totalSpent.format();
    m[QStringLiteral("lastVisitDate")] = g.lastVisitDate;
    m[QStringLiteral("notes")] = g.notes;
    return m;
}

QVariantList AppController::getGuestReservations(int guestId) const {
    if (isLocked_) return {};
    QVariantList list;
    const auto history = reservationRepo_.getReservationsByGuestId(guestId);
    for (const auto& r : history) {
        QVariantMap m;
        m[QStringLiteral("reservationId")] = r.id;
        m[QStringLiteral("bookingCode")] = r.bookingCode;
        m[QStringLiteral("visitDate")] = r.visitDate.toString("yyyy-MM-dd");
        m[QStringLiteral("intervalText")] = r.intervalString();
        m[QStringLiteral("tableCode")] = r.tableCode;
        m[QStringLiteral("partySize")] = r.partySize;
        m[QStringLiteral("status")] = statusToDbString(r.status);
        m[QStringLiteral("statusLabel")] = statusToRussianLabel(r.status);
        m[QStringLiteral("occasion")] = r.occasion;
        const TableInfo tbl = tableRepo_.getTableById(r.tableId);
        const Money fact = PricingService::calculateFactBookingRevenue(r, tbl);
        m[QStringLiteral("amountText")] = fact.isPositive() ? fact.format() : QStringLiteral("По меню");
        list.push_back(m);
    }
    return list;
}

bool AppController::saveGuestProfile(int guestId,
                                     const QString& name,
                                     const QString& phone,
                                     bool isVip,
                                     bool isBlacklisted,
                                     int noShowCount,
                                     const QString& notes) {
    if (!checkUnlocked()) return false;

    // Внесение или снятие Чёрного списка доступно только Управляющему
    const GuestProfile prev = (guestId > 0) ? guestRepo_.getGuestById(guestId) : GuestProfile{};
    if (prev.isBlacklisted != isBlacklisted && !requireManager(QStringLiteral("Управление чёрным списком гостей"))) {
        return false;
    }

    GuestProfile g = prev;
    g.id = guestId;
    g.name = name.trimmed();
    g.phone = phone.trimmed();
    g.isVip = isVip;
    g.isBlacklisted = isBlacklisted;
    g.noShowCount = std::max(0, noShowCount);
    g.notes = notes.trimmed();

    auto res = guestRepo_.saveGuest(g);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }

    reloadGuestsView();
    reloadScheduleAndDependentViews();
    logAudit(guestId > 0 ? QStringLiteral("Обновлена карточка гостя") : QStringLiteral("Создан профиль гостя"),
             QStringLiteral("guest"),
             QString::number(res.value()),
             QString("«%1» (%2)%3%4")
                 .arg(g.name,
                      PhoneUtils::formatDisplayPhone(g.phone),
                      g.isVip ? QStringLiteral(" [VIP]") : QString{},
                      g.isBlacklisted ? QStringLiteral(" [BLACKLIST]") : QString{}));
    showToast(QString("Профиль гостя «%1» сохранён.").arg(g.name), QStringLiteral("success"));
    return true;
}

// ============================================================================
// Reviews & Analytics Actions
// ============================================================================

void AppController::setReviewFilters(int tableId, int dishId) {
    if (isLocked_) return;
    reviewFilterTableId_ = std::max(0, tableId);
    reviewFilterDishId_ = std::max(0, dishId);
    reloadReviewsView();
}

bool AppController::addReview(const QString& authorName,
                              int rating,
                              int tableId,
                              int dishId,
                              const QString& comment) {
    if (!checkUnlocked()) return false;
    ReviewInfo rev;
    rev.authorName = authorName;
    rev.reviewDate = selectedDate_;
    rev.rating = rating;
    rev.tableId = tableId;
    rev.dishId = dishId;
    rev.comment = comment;

    auto res = reviewRepo_.addReview(rev);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadReviewsView();
    reloadDishesView();
    reloadScheduleAndDependentViews();
    logAudit(QStringLiteral("Добавлен отзыв гостя"),
             QStringLiteral("review"),
             QString::number(res.value()),
             QString("Автор: %1, оценка %2/5").arg(authorName, QString::number(rating)));
    showToast(QStringLiteral("Отзыв гостя опубликован."), QStringLiteral("success"));
    return true;
}

bool AppController::replyToReview(int reviewId, const QString& replyText) {
    if (!requireManager(QStringLiteral("Ответ управляющего на отзыв"))) {
        return false;
    }
    auto res = reviewRepo_.updateManagerReply(reviewId, replyText);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadReviewsView();
    logAudit(QStringLiteral("Ответ управляющего на отзыв"),
             QStringLiteral("review"),
             QString::number(reviewId),
             replyText.trimmed());
    showToast(QStringLiteral("Ответ управляющего сохранён."), QStringLiteral("success"));
    return true;
}

bool AppController::deleteReview(int reviewId) {
    if (!requireManager(QStringLiteral("Удаление отзыва"))) {
        return false;
    }
    auto res = reviewRepo_.deleteReview(reviewId);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadReviewsView();
    reloadDishesView();
    reloadScheduleAndDependentViews();
    logAudit(QStringLiteral("Удалён отзыв"),
             QStringLiteral("review"),
             QString::number(reviewId),
             QStringLiteral("Отзыв удалён модератором"));
    showToast(QStringLiteral("Отзыв удалён."), QStringLiteral("info"));
    return true;
}

QString AppController::formatDailyReportText() const {
    return formatDailyReportInFormat(QStringLiteral("txt"));
}

QString AppController::formatDailyReportInFormat(const QString& format) const {
    if (isLocked_) return QString{};
    const QString fmt = format.trimmed().toLower();
    if (fmt == QStringLiteral("csv")) {
        return ReportFormatter::formatDailyAnalyticsReportCsv(analyticsSummary_, analyticsPeriodReservations_);
    }
    if (fmt == QStringLiteral("html") || fmt == QStringLiteral("htm")) {
        return ReportFormatter::formatDailyAnalyticsReportHtml(analyticsSummary_, restaurantSettings_.restaurantName);
    }
    return ReportFormatter::formatDailyAnalyticsReport(analyticsSummary_, restaurantSettings_.restaurantName);
}

// ============================================================================
// Settings, Staff, Backups & Audit Actions (Manager Only)
// ============================================================================

bool AppController::saveRestaurantSettings(const QString& name,
                                           const QString& subtitle,
                                           const QString& currency,
                                           int openMins,
                                           int closeMins,
                                           int onlineDiscountPct,
                                           double avgCheckMajorVal) {
    if (!requireManager(QStringLiteral("Изменение настроек ресторана"))) {
        return false;
    }

    RestaurantSettings next = restaurantSettings_;
    next.restaurantName = name.trimmed().isEmpty() ? QStringLiteral("Ольха") : name.trimmed();
    next.restaurantSubtitle = subtitle.trimmed().isEmpty() ? QStringLiteral("Ресторан • Минск") : subtitle.trimmed();
    next.currencyCode = currency.trimmed().isEmpty() ? QStringLiteral("BYN") : currency.trimmed().toUpper();
    if (openMins < 0 || openMins > 23 * 60 ||
        closeMins < openMins + 60 || closeMins > ScheduleConfig::MAX_OVERNIGHT_CLOSE_MINUTES) {
        showToast(QStringLiteral("Некорректные часы работы: закрытие должно быть минимум на 1 час позже открытия (до 06:00 +1)."),
                  QStringLiteral("error"));
        return false;
    }
    next.openMinutes = (openMins / ScheduleConfig::SLOT_MINUTES) * ScheduleConfig::SLOT_MINUTES;
    next.closeMinutes = (closeMins / ScheduleConfig::SLOT_MINUTES) * ScheduleConfig::SLOT_MINUTES;
    next.onlineDiscountPercent = std::clamp(onlineDiscountPct, 0, 50);
    next.avgCheckPerGuestMinor = Money::fromMajor(std::max(0.0, avgCheckMajorVal)).minor();

    auto res = settingsRepo_.saveSettings(next);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }

    applyRestaurantSettings(settingsRepo_.loadSettings());
    reloadDishesView();
    reloadGuestsView();
    reloadScheduleAndDependentViews();

    emit settingsChanged();
    emit dateTimeFilterChanged();

    logAudit(QStringLiteral("Обновлены настройки ресторана"),
             QStringLiteral("settings"),
             QStringLiteral("global"),
             QString("«%1», валюта %2, часы %3–%4, скидка онлайн %5%")
                 .arg(restaurantSettings_.restaurantName,
                      restaurantSettings_.currencyCode,
                      openTimeText(),
                      closeTimeText(),
                      QString::number(restaurantSettings_.onlineDiscountPercent)));
    showToast(QStringLiteral("Настройки ресторана сохранены и применены."), QStringLiteral("success"));
    return true;
}

bool AppController::addStaffMember(const QString& name, const QString& roleStr, const QString& pin) {
    if (!requireManager(QStringLiteral("Добавление сотрудника"))) {
        return false;
    }
    const StaffRole role = staffRoleFromDbString(roleStr);
    auto res = staffRepo_.addStaff(name, role, pin);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadStaffView();
    refreshDefaultPinsFlag();
    emit authChanged();
    logAudit(QStringLiteral("Добавлен сотрудник"),
             QStringLiteral("staff"),
             QString::number(res.value()),
             QString("«%1» (%2)").arg(name.trimmed(), staffRoleToRussianLabel(role)));
    showToast(QString("Сотрудник «%1» добавлен.").arg(name.trimmed()), QStringLiteral("success"));
    return true;
}

bool AppController::changeStaffPin(int staffId, const QString& newPin) {
    if (!requireManager(QStringLiteral("Смена PIN-кода сотрудника"))) {
        return false;
    }
    auto res = staffRepo_.updateStaffPin(staffId, newPin);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    refreshDefaultPinsFlag();
    emit authChanged();
    logAudit(QStringLiteral("Смена PIN-кода"),
             QStringLiteral("staff"),
             QString::number(staffId),
             QStringLiteral("PIN-код сотрудника обновлён"));
    showToast(QStringLiteral("Новый PIN-код сохранён."), QStringLiteral("success"));
    return true;
}

bool AppController::toggleStaffActive(int staffId, bool active) {
    if (!requireManager(QStringLiteral("Управление доступом персонала"))) {
        return false;
    }
    if (!active && staffId == currentStaff_.id) {
        showToast(QStringLiteral("Нельзя заблокировать собственную учётную запись во время активной смены."), QStringLiteral("error"));
        return false;
    }
    auto res = staffRepo_.setStaffActive(staffId, active);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    reloadStaffView();
    refreshDefaultPinsFlag();
    emit authChanged();
    logAudit(active ? QStringLiteral("Активация сотрудника") : QStringLiteral("Блокировка сотрудника"),
             QStringLiteral("staff"),
             QString::number(staffId),
             active ? QStringLiteral("Доступ к терминалу открыт") : QStringLiteral("Доступ к терминалу закрыт"));
    showToast(active ? QStringLiteral("Сотрудник активирован.") : QStringLiteral("Доступ сотрудника отключён."), QStringLiteral("info"));
    return true;
}

bool AppController::createManualBackup() {
    if (!requireManager(QStringLiteral("Резервное копирование БД"))) {
        return false;
    }
    auto res = db_.createBackup(7);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }
    emit backupsChanged();
    logAudit(QStringLiteral("Ручной бэкап БД"),
             QStringLiteral("database"),
             QFileInfo(res.value()).fileName(),
             res.value());
    showToast(QString("Резервная копия создана: %1").arg(QFileInfo(res.value()).fileName()), QStringLiteral("success"));
    return true;
}

void AppController::resetAllFilters() {
    reviewFilterTableId_ = 0;
    reviewFilterDishId_ = 0;
    if (capacityFilter_ != 0) {
        capacityFilter_ = 0;
        floorModel_.setCapacityFilter(0);
        emit capacityFilterChanged();
    }
    if (!floorSearchQuery_.isEmpty()) {
        floorSearchQuery_.clear();
        floorModel_.setSearchQuery(QString{});
        emit floorSearchQueryChanged();
    }
    if (floorEditMode_) {
        floorEditMode_ = false;
        emit floorEditModeChanged();
    }
    if (floorExpandedMode_) {
        floorExpandedMode_ = false;
        emit floorExpandedModeChanged();
    }
    reservationsModel_.setFilters(QString{}, QStringLiteral("all"), QStringLiteral("all"));
    guestModel_.setFilters(QString{}, QStringLiteral("all"));
    dishModel_.setFilters(QString{}, QString{}, QString{}, 0.0);
    auditModel_.setSearchKeyword(QString{});
    emit filtersReset();
}

bool AppController::restoreBackup(const QString& backupEntry) {
    if (!requireManager(QStringLiteral("Восстановление базы данных"))) {
        return false;
    }
    QString fileName = backupEntry.trimmed();
    const int parenIdx = fileName.indexOf(QStringLiteral(" ("));
    if (parenIdx > 0) {
        fileName = fileName.left(parenIdx).trimmed();
    }
    const int slashIdx = std::max(fileName.lastIndexOf(QLatin1Char('/')), fileName.lastIndexOf(QLatin1Char('\\')));
    if (slashIdx >= 0) {
        fileName = fileName.mid(slashIdx + 1);
    }

    auto res = db_.restoreFromBackup(fileName);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }

    preorderCartModel_.forceClear();
    lastCancelledReservationId_ = 0;
    resetAllFilters();

    applyRestaurantSettings(settingsRepo_.loadSettings());
    refreshDefaultPinsFlag();
    refreshAll();
    emit settingsChanged();
    emit dateTimeFilterChanged();
    emit backupsChanged();

    // Перепроверяем права текущей сессии в восстановленной БД
    bool stillActiveManager = false;
    for (const auto& s : staffRepo_.getAllStaff(false)) {
        if (s.id == currentStaff_.id && s.role == StaffRole::Manager) {
            currentStaff_ = s;
            stillActiveManager = true;
            break;
        }
    }

    logAudit(QStringLiteral("Восстановление БД из копии"),
             QStringLiteral("database"),
             fileName,
             QStringLiteral("База данных восстановлена из выбранного снимка (предварительно сохранена страховочная копия)"));

    if (!stillActiveManager) {
        lockTerminal();
        showToast(QString("База восстановлена из %1. Требуется повторный вход по PIN.").arg(fileName), QStringLiteral("warning"));
        return true;
    }

    emit authChanged();
    showToast(QString("База данных восстановлена из %1.").arg(fileName), QStringLiteral("success"));
    return true;
}

bool AppController::resetDemoDataToToday() {
    if (!requireManager(QStringLiteral("Обновление демо-данных на сегодня"))) {
        return false;
    }

    const bool hasFileDb = !db_.filePath().isEmpty() && db_.filePath() != QStringLiteral(":memory:");
    const QDate today = QDate::currentDate();
    auto res = db_.resetDemoDataForDate(today);
    if (!res.isOk()) {
        showToast(res.error(), QStringLiteral("error"));
        return false;
    }

    preorderCartModel_.forceClear();
    lastCancelledReservationId_ = 0;

    // Сбрасываем активные фильтры и режим конструктора, чтобы новая демо-смена сразу отображалась целиком
    resetAllFilters();

    applyRestaurantSettings(settingsRepo_.loadSettings());
    selectedDate_ = today;
    selectedMinutes_ = std::clamp(
        19 * 60,
        ScheduleConfig::openMinutes(),
        ScheduleConfig::closeMinutes() - ScheduleConfig::SLOT_MINUTES);
    durationMinutes_ = std::clamp(120, ScheduleConfig::MIN_DURATION_MINUTES, maxDurationMinutes());
    selectedTableId_ = 1;
    draftTableId_ = 1;

    refreshDefaultPinsFlag();
    refreshAll();
    emit settingsChanged();
    emit dateTimeFilterChanged();
    emit draftBookingChanged();
    emit backupsChanged();

    const QString backupNote = hasFileDb
        ? QStringLiteral(", создан страховочный бэкап")
        : QStringLiteral(", режим БД в памяти");
    logAudit(QStringLiteral("Сброс демо-данных на сегодня"),
             QStringLiteral("database"),
             today.toString("yyyy-MM-dd"),
             QString("Создана свежая демо-смена на %1 (сотрудники и журнал аудита сохранены%2)")
                 .arg(today.toString("yyyy-MM-dd"), backupNote));

    showToast(
        hasFileDb
            ? QString("Демо-данные обновлены на сегодня (%1). Страховочная копия сохранена.")
                  .arg(today.toString("yyyy-MM-dd"))
            : QString("Демо-данные обновлены на сегодня (%1).").arg(today.toString("yyyy-MM-dd")),
        QStringLiteral("success"));
    return true;
}

void AppController::setAuditSearch(const QString& keyword) {
    if (isLocked_) return;
    auditModel_.setSearchKeyword(keyword);
}

QVariantList AppController::globalSearch(const QString& query) const {
    if (isLocked_) {
        return {};
    }
    const QString q = query.trimmed().toLower();
    const QString qDigits = PhoneUtils::normalizePhone(query);
    const ParsedQrPass parsedQr = QrPassUtils::parseQrPass(query);
    QVariantList out;
    QSet<int> addedReservationIds;

    auto pushItem = [&](const QString& kind,
                        const QString& icon,
                        const QString& title,
                        const QString& subtitle,
                        const QString& badge,
                        int targetId,
                        int extraId = 0,
                        const QString& actionKey = QString{},
                        const QString& visitDate = QString{},
                        int reservationId = 0,
                        int tableId = 0) {
        if (out.size() >= 18) return;
        QVariantMap m;
        m[QStringLiteral("kind")] = kind;
        m[QStringLiteral("icon")] = icon;
        m[QStringLiteral("title")] = title;
        m[QStringLiteral("subtitle")] = subtitle;
        m[QStringLiteral("badge")] = badge;
        m[QStringLiteral("targetId")] = targetId;
        m[QStringLiteral("extraId")] = extraId;
        m[QStringLiteral("actionKey")] = actionKey;
        if (!visitDate.isEmpty()) {
            m[QStringLiteral("visitDate")] = visitDate;
        }
        if (reservationId > 0) {
            m[QStringLiteral("reservationId")] = reservationId;
        }
        if (tableId > 0) {
            m[QStringLiteral("tableId")] = tableId;
        }
        out.push_back(m);
    };

    // 0. Распознавание ISO QR-пропуска (OLKHA|BK-XXXX|YYYY-MM-DD|HH:MM|TABLE|AMOUNT) — работает на любую дату смены!
    if (parsedQr.isQrPass) {
        const ReservationInfo qrRes = reservationRepo_.getReservationByBookingCode(parsedQr.bookingCode);
        if (qrRes.id > 0) {
            const QString resDateStr = qrRes.visitDate.toString("yyyy-MM-dd");
            if (qrRes.status == ReservationStatus::Confirmed) {
                pushItem(QStringLiteral("action"),
                         QStringLiteral("qr"),
                         QString("Посадить по QR-пропуску (Check-in) • %1 — %2").arg(qrRes.bookingCode, qrRes.guestName),
                         QString("%1 • %2 • Стол [%3] • %4 чел. • Enter для мгновенной посадки")
                             .arg(resDateStr, qrRes.intervalString(), qrRes.tableCode)
                             .arg(qrRes.partySize),
                         QStringLiteral("QR CHECK-IN"),
                         qrRes.id,
                         qrRes.startMinutes,
                         QStringLiteral("qr_checkin"),
                         resDateStr,
                         qrRes.id,
                         qrRes.tableId);
            }
            pushItem(QStringLiteral("reservation"),
                     QStringLiteral("qr"),
                     QString("%1 • %2 (%3)").arg(qrRes.bookingCode, qrRes.guestName, qrRes.intervalString()),
                     QString("%1 • Стол [%2] • %3 чел. • %4")
                         .arg(resDateStr, qrRes.tableCode)
                         .arg(qrRes.partySize)
                         .arg(statusToRussianLabel(qrRes.status)),
                     qrRes.visitDate != selectedDate_ ? resDateStr : QStringLiteral("QR-ПРОПУСК"),
                     qrRes.tableId,
                     qrRes.startMinutes,
                     QString{},
                     resDateStr,
                     qrRes.id,
                     qrRes.tableId);
            addedReservationIds.insert(qrRes.id);
        }
    } else if (q.startsWith(QLatin1String("bk-")) && q.size() >= 4) {
        // Точный кросс-датовый поиск по коду брони (BK-1002), даже если открыта другая дата
        const ReservationInfo codeRes = reservationRepo_.getReservationByBookingCode(query.trimmed().toUpper());
        if (codeRes.id > 0) {
            const QString resDateStr = codeRes.visitDate.toString("yyyy-MM-dd");
            pushItem(QStringLiteral("reservation"),
                     QStringLiteral("calendar"),
                     QString("%1 • %2 (%3)").arg(codeRes.bookingCode, codeRes.guestName, codeRes.intervalString()),
                     QString("%1 • Стол [%2] • %3 чел. • %4")
                         .arg(resDateStr, codeRes.tableCode)
                         .arg(codeRes.partySize)
                         .arg(statusToRussianLabel(codeRes.status)),
                     codeRes.visitDate != selectedDate_ ? resDateStr : QStringLiteral("БРОНЬ"),
                     codeRes.tableId,
                     codeRes.startMinutes,
                     QString{},
                     resDateStr,
                     codeRes.id,
                     codeRes.tableId);
            addedReservationIds.insert(codeRes.id);
        }
    }

    // 1. Быстрые операционные команды
    struct QuickAction {
        QString key;
        QString icon;
        QString title;
        QString subtitle;
        QString badge;
        QString keywords;
    };
    const std::vector<QuickAction> actions = {
        {QStringLiteral("toggle_feed"), QStringLiteral("bell"),
         floorLiveFeedOpen_ ? QStringLiteral("Скрыть живую ленту смены на карте") : QStringLiteral("Открыть живую ленту смены (Хостес)"),
         QStringLiteral("Ближайшие визиты, гости в зале и лист ожидания рядом с 2D-планом"),
         QStringLiteral("ЗАЛ"), QStringLiteral("лента смена хостес очередь визиты")},
        {QStringLiteral("toggle_heatmap"), QStringLiteral("layers"),
         floorHeatmapMode_ ? QStringLiteral("Вернуть режим статусов 2D-карты") : QStringLiteral("Включить тепловую карту выручки столов"),
         QStringLiteral("Визуализация доходности и загрузки каждого столика на чертеже зала"),
         QStringLiteral("АНАЛИТИКА"), QStringLiteral("тепловая карта теплокарта выручка доход популярность heatmap")},
        {QStringLiteral("new_booking"), QStringLiteral("calendar"),
         QStringLiteral("Оформить новое бронирование или посадку Walk-in"),
         QStringLiteral("Переход к форме записи гостя и корзине предзаказа"),
         QStringLiteral("ЗАПИСЬ"), QStringLiteral("новая бронь запись посадить walk-in гость")},
        {QStringLiteral("open_recommend"), QStringLiteral("sparkles"),
         QStringLiteral("Умный подбор столика и Гастрономический сомелье"),
         QStringLiteral("Автоматический скоринг мест и дегустационные сеты под бюджет"),
         QStringLiteral("ПОДБОР"), QStringLiteral("рекомендации подбор сомелье сет свидание")},
        {QStringLiteral("toggle_theme"), isDarkTheme_ ? QStringLiteral("sun") : QStringLiteral("moon"),
         isDarkTheme_ ? QStringLiteral("Переключить на светлую тему («День»)") : QStringLiteral("Переключить на тёмную тему («Вечер»)"),
         QStringLiteral("Мгновенная адаптация палитры зала и заголовка окна"),
         QStringLiteral("ТЕМА"), QStringLiteral("тема светлая темная день вечер оформление")},
        {QStringLiteral("lock"), QStringLiteral("lock"),
         QStringLiteral("Заблокировать терминал смены (Ctrl+L)"),
         QStringLiteral("Переход к экрану ввода PIN-кода сотрудника"),
         QStringLiteral("БЕЗОПАСНОСТЬ"), QStringLiteral("блокировка пин выход смена lock")}
    };

    for (const auto& a : actions) {
        if (q.isEmpty() || a.title.toLower().contains(q) || a.keywords.contains(q)) {
            pushItem(QStringLiteral("action"), a.icon, a.title, a.subtitle, a.badge, 0, 0, a.key);
        }
    }

    // 2. Бронирования активного дня (по полному списку дня, независимо от фильтров Журнала)
    for (const auto& r : currentSchedule_.reservations()) {
        if (r.status == ReservationStatus::Cancelled || addedReservationIds.contains(r.id)) continue;
        const bool match = q.isEmpty()
            ? (r.status == ReservationStatus::Confirmed || r.status == ReservationStatus::Seated)
            : (r.bookingCode.toLower().contains(q) ||
               r.guestName.toLower().contains(q) ||
               r.guestPhone.toLower().contains(q) ||
               r.tableCode.toLower().contains(q) ||
               (!qDigits.isEmpty() && PhoneUtils::normalizePhone(r.guestPhone).contains(qDigits)));
        if (match) {
            const QString resDateStr = r.visitDate.toString("yyyy-MM-dd");
            pushItem(QStringLiteral("reservation"),
                     QStringLiteral("calendar"),
                     QString("%1 • %2 (%3)").arg(r.bookingCode, r.guestName, r.intervalString()),
                     QString("Стол [%1] • %2 чел. • %3").arg(r.tableCode).arg(r.partySize).arg(statusToRussianLabel(r.status)),
                     QStringLiteral("БРОНЬ"),
                     r.tableId,
                     r.startMinutes,
                     QString{},
                     resDateStr,
                     r.id,
                     r.tableId);
            addedReservationIds.insert(r.id);
        }
    }

    // 3. Столы зала
    for (const auto& t : currentSchedule_.tables()) {
        if (!q.isEmpty() &&
            !t.code.toLower().contains(q) &&
            !t.zone.toLower().contains(q) &&
            !t.description.toLower().contains(q)) {
            continue;
        }
        if (q.isEmpty() && out.size() >= 12) continue;
        pushItem(QStringLiteral("table"),
                 QStringLiteral("map"),
                 QString("Столик #%1 [%2] — %3").arg(t.id).arg(t.code, t.zone),
                 QString("До %1 перс. • %2").arg(t.capacity).arg(t.description),
                 QStringLiteral("СТОЛ"),
                 t.id);
    }

    // 4. Гости из CRM (по полной базе гостей, независимо от фильтров экрана CRM)
    for (const auto& g : guestModel_.allGuests()) {
        const QString gPhone = PhoneUtils::formatDisplayPhone(g.phone);
        const bool match = q.isEmpty()
            ? g.isVip
            : (g.name.toLower().contains(q) ||
               g.phone.toLower().contains(q) ||
               gPhone.toLower().contains(q) ||
               g.notes.toLower().contains(q) ||
               (!qDigits.isEmpty() && PhoneUtils::normalizePhone(g.phone).contains(qDigits)));
        if (match) {
            pushItem(QStringLiteral("guest"),
                     g.isVip ? QStringLiteral("crown") : QStringLiteral("user"),
                     g.name + (g.isVip ? QStringLiteral(" (VIP)") : QString{}),
                     gPhone + (g.notes.isEmpty() ? QString{} : (QStringLiteral(" • ") + g.notes)),
                     QStringLiteral("ГОСТЬ CRM"),
                     g.id);
        }
    }

    // 5. Блюда меню (быстрое добавление в предзаказ прямо из Ctrl+K)
    if (!q.isEmpty()) {
        for (const auto& d : dishModel_.allDishes()) {
            if (d.name.toLower().contains(q) ||
                d.category.toLower().contains(q) ||
                d.description.toLower().contains(q)) {
                pushItem(QStringLiteral("dish"),
                         QStringLiteral("utensils"),
                         QString("%1 — %2").arg(d.name, d.price.format()),
                         QString("%1 • %2 г • + добавить в предзаказ").arg(d.category).arg(d.weightGrams),
                         QStringLiteral("+ В ПРЕДЗАКАЗ"),
                         d.id);
            }
        }
    }

    return out;
}

// ============================================================================
// Toast Notifications & Undo
// ============================================================================

void AppController::showToast(const QString& message, const QString& kind, const QString& actionLabel) {
    if (actionLabel.isEmpty()) {
        lastCancelledReservationId_ = 0;
    }
    toastMessage_ = message;
    toastKind_ = kind;
    toastActionLabel_ = actionLabel;
    toastVisible_ = true;
    toastTimer_.start();
    emit toastChanged();
}

void AppController::triggerToastAction() {
    if (lastCancelledReservationId_ > 0) {
        if (!checkUnlocked()) return;
        const int restoreId = lastCancelledReservationId_;
        const ReservationStatus targetStatus = lastCancelledPrevStatus_;
        lastCancelledReservationId_ = 0;
        dismissToast();

        auto res = reservationService_.restoreCancelled(restoreId, targetStatus);
        if (!res.isOk()) {
            showToast(res.error(), QStringLiteral("error"));
            return;
        }
        reloadGuestsView();
        reloadScheduleAndDependentViews();

        const auto restored = reservationRepo_.getReservationById(restoreId);
        logAudit(QStringLiteral("Восстановление брони (Undo)"),
                 QStringLiteral("reservation"),
                 restored.bookingCode,
                 QString("Восстановлен статус: %1").arg(statusToRussianLabel(targetStatus)));
        showToast(
            QString("Бронь восстановлена в статус «%1».").arg(statusToRussianLabel(targetStatus)),
            QStringLiteral("success"));
    }
}

void AppController::dismissToast() {
    lastCancelledReservationId_ = 0;
    toastActionLabel_.clear();
    if (!toastVisible_) return;
    toastVisible_ = false;
    toastTimer_.stop();
    emit toastChanged();
}

} // namespace Olkha
