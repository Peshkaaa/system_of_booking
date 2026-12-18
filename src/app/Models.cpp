#include "Models.hpp"
#include <QDate>
#include <QDir>
#include <QFileInfo>
#include <QTime>
#include <QUrl>
#include <algorithm>
#include <cmath>

namespace Olkha {

namespace DishPhotoUtils {

QString presetPhotoUrl(int presetIndex) {
    if (presetIndex < 1 || presetIndex > 14) {
        return QString{};
    }
    return QStringLiteral("qrc:/qt/qml/Olkha/UI/assets/dishes/dish_%1.jpg")
        .arg(presetIndex, 2, 10, QLatin1Char('0'));
}

QString resolvePhotoUrl(int dishId,
                        const QString& imagePath,
                        const QString& customPhotosDir) {
    const QString p = imagePath.trimmed();
    if (p.compare(QLatin1String("none"), Qt::CaseInsensitive) == 0) {
        return QString{};
    }
    if (p.startsWith(QLatin1String("preset:"), Qt::CaseInsensitive)) {
        bool ok = false;
        const int idx = p.mid(7).trimmed().toInt(&ok);
        return ok ? presetPhotoUrl(idx) : QString{};
    }
    if (p.startsWith(QLatin1String("custom:"), Qt::CaseInsensitive)) {
        const QString fileName = p.mid(7).trimmed();
        if (fileName.isEmpty() ||
            fileName.contains(QLatin1Char('/')) ||
            fileName.contains(QLatin1Char('\\')) ||
            fileName.contains(QStringLiteral("..")) ||
            customPhotosDir.isEmpty()) {
            return QString{};
        }
        const QString absPath = QDir(customPhotosDir).filePath(fileName);
        return QFileInfo::exists(absPath) ? QUrl::fromLocalFile(absPath).toString() : QString{};
    }
    if (p.startsWith(QLatin1String("qrc:/qt/qml/Olkha/UI/assets/dishes/"))) {
        return p;
    }
    if (p.isEmpty() && dishId >= 1 && dishId <= 14) {
        return presetPhotoUrl(dishId);
    }
    return QString{};
}

} // namespace DishPhotoUtils

namespace {
bool isReservationLateToday(const ReservationInfo& r) {
    return r.isOverdueAt(QDate::currentDate(), QTime::currentTime());
}
} // namespace

// ============================================================================
// 1. FloorPlanModel
// ============================================================================

FloorPlanModel::FloorPlanModel(QObject* parent) : QAbstractListModel(parent) {}

int FloorPlanModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(items_.size());
}

QVariant FloorPlanModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(items_.size())) {
        return QVariant{};
    }
    const auto& it = items_[static_cast<size_t>(index.row())];
    const auto& t = it.table;

    switch (role) {
        case TableIdRole:         return t.id;
        case CodeRole:            return t.code;
        case ZoneNameRole:        return t.zone;
        case ZoneKindRole:        return zoneKindToDbString(t.zoneKind);
        case CapacityRole:        return t.capacity;
        case GridXRole:           return t.gridX;
        case GridYRole:           return t.gridY;
        case PlanXRole:           return t.planX;
        case PlanYRole:           return t.planY;
        case WidthRatioRole:      return t.widthRatio;
        case HeightRatioRole:     return t.heightRatio;
        case ShapeRole:           return t.shape;
        case HasOutletRole:       return t.hasOutlet;
        case IsQuietRole:         return t.isQuiet;
        case HasSofaRole:         return t.hasSofa;
        case NearWindowRole:      return t.nearWindow;
        case MinDepositMinorRole: return t.minDeposit.minor();
        case MinDepositTextRole:  return t.minDeposit.isPositive() ? t.minDeposit.format() : QStringLiteral("Без депозита");
        case DescriptionRole:     return t.description;
        case OccupancyRole:       return static_cast<int>(it.occupancy);
        case RatingRole:          return it.rating;
        case GuestBadgeRole:      return it.guestBadge;
        case FreeMinutesRole:     return it.freeMinutes;
        case FreeWindowTextRole:  return it.freeMinutes > 0
                                      ? QString("свободен %1").arg(ScheduleConfig::formatDuration(it.freeMinutes))
                                      : QStringLiteral("занят сейчас");
        case IsSelectedRole:          return t.id == selectedTableId_;
        case MatchesFilterRole:       return (capacityFilter_ <= 0 || t.capacity >= capacityFilter_) && itemMatchesSearch(it);
        case IsSearchMatchRole:       return !searchQuery_.isEmpty() && itemMatchesSearch(it);
        case DayReservationsRole:     return it.dayReservations;
        case DayRevenueMajorRole:     return it.dayRevenue.toMajor();
        case DayRevenueTextRole:      return it.dayRevenue.format();
        case DayBookingsCountRole:    return it.dayBookingsCount;
        case HeatRatioRole:           return it.heatRatio;
        case VisitProgressRatioRole:  return it.visitProgressRatio;
        case ActiveIntervalTextRole:  return it.activeIntervalText;
        case ActivePartySizeRole:     return it.activePartySize;
        case ActiveOccasionRole:      return it.activeOccasion;
    }
    return QVariant{};
}

QHash<int, QByteArray> FloorPlanModel::roleNames() const {
    return {
        {TableIdRole,            "tableId"},
        {CodeRole,               "code"},
        {ZoneNameRole,           "zoneName"},
        {ZoneKindRole,           "zoneKind"},
        {CapacityRole,           "capacity"},
        {GridXRole,              "gridX"},
        {GridYRole,              "gridY"},
        {PlanXRole,              "planX"},
        {PlanYRole,              "planY"},
        {WidthRatioRole,         "widthRatio"},
        {HeightRatioRole,        "heightRatio"},
        {ShapeRole,              "shape"},
        {HasOutletRole,          "hasOutlet"},
        {IsQuietRole,            "isQuiet"},
        {HasSofaRole,            "hasSofa"},
        {NearWindowRole,         "nearWindow"},
        {MinDepositMinorRole,    "minDepositMinor"},
        {MinDepositTextRole,     "minDepositText"},
        {DescriptionRole,        "description"},
        {OccupancyRole,          "occupancy"},
        {RatingRole,             "rating"},
        {GuestBadgeRole,         "guestBadge"},
        {FreeMinutesRole,        "freeMinutes"},
        {FreeWindowTextRole,     "freeWindowText"},
        {IsSelectedRole,         "isSelected"},
        {MatchesFilterRole,      "matchesFilter"},
        {IsSearchMatchRole,      "isSearchMatch"},
        {DayReservationsRole,    "dayReservations"},
        {DayRevenueMajorRole,    "dayRevenueMajor"},
        {DayRevenueTextRole,     "dayRevenueText"},
        {DayBookingsCountRole,   "dayBookingsCount"},
        {HeatRatioRole,          "heatRatio"},
        {VisitProgressRatioRole, "visitProgressRatio"},
        {ActiveIntervalTextRole, "activeIntervalText"},
        {ActivePartySizeRole,    "activePartySize"},
        {ActiveOccasionRole,     "activeOccasion"}
    };
}

void FloorPlanModel::updateFloor(const DaySchedule& schedule,
                                 int activeMinutes,
                                 int durationMinutes,
                                 const QMap<int, double>& ratingsByTable,
                                 int selectedTableId,
                                 int capacityFilter) {
    selectedTableId_ = selectedTableId;
    capacityFilter_ = capacityFilter;

    std::vector<Item> nextItems;
    nextItems.reserve(schedule.tables().size());
    qint64 maxRevMinor = 0;

    for (const auto& t : schedule.tables()) {
        Item item;
        item.table = t;
        item.occupancy = schedule.occupancyStatus(t.id, activeMinutes, durationMinutes);
        item.rating = ratingsByTable.value(t.id, 0.0);
        item.guestBadge = schedule.activeGuestBadge(t.id, activeMinutes, durationMinutes);
        item.freeMinutes = schedule.freeMinutesFrom(t.id, activeMinutes);

        const auto tblRes = schedule.reservationsForTable(t.id);
        QStringList haystackParts{t.code, t.zone};
        const ReservationInfo* bestActive = nullptr;

        for (const auto& r : tblRes) {
            if (r.status == ReservationStatus::Cancelled) continue;
            ++item.dayBookingsCount;
            item.dayRevenue += PricingService::calculateFactBookingRevenue(r, t)
                             + PricingService::calculateForecastExtraRevenue(r, t);

            if (r.status == ReservationStatus::Seated || r.status == ReservationStatus::Confirmed) {
                const int effDur = std::max(
                    ScheduleConfig::MIN_DURATION_MINUTES,
                    std::min(durationMinutes, schedule.closeMinutes() - activeMinutes));
                const bool overlaps = (r.startMinutes < activeMinutes + effDur) && (r.endMinutes() > activeMinutes);
                if (overlaps) {
                    if (!bestActive || (r.status == ReservationStatus::Seated && bestActive->status != ReservationStatus::Seated)) {
                        bestActive = &r;
                    }
                }
            }

            haystackParts << r.bookingCode << r.guestName << r.guestPhone << PhoneUtils::normalizePhone(r.guestPhone);
            QVariantMap rm;
            rm[QStringLiteral("reservationId")] = r.id;
            rm[QStringLiteral("bookingCode")] = r.bookingCode;
            rm[QStringLiteral("guestName")] = r.guestName;
            rm[QStringLiteral("guestPhone")] = r.guestPhone;
            rm[QStringLiteral("partySize")] = r.partySize;
            rm[QStringLiteral("startMinutes")] = r.startMinutes;
            rm[QStringLiteral("durationMinutes")] = r.durationMinutes;
            rm[QStringLiteral("endMinutes")] = r.endMinutes();
            rm[QStringLiteral("intervalText")] = r.intervalString();
            rm[QStringLiteral("status")] = statusToDbString(r.status);
            rm[QStringLiteral("statusLabel")] = statusToRussianLabel(r.status);
            rm[QStringLiteral("channel")] = channelToDbString(r.channel);
            rm[QStringLiteral("isOverdue")] = isReservationLateToday(r);
            item.dayReservations.push_back(rm);
        }

        if (bestActive) {
            item.activeIntervalText = bestActive->intervalString();
            item.activePartySize = bestActive->partySize;
            item.activeOccasion = bestActive->occasion;
            if (activeMinutes >= bestActive->startMinutes) {
                const double denom = static_cast<double>(std::max(30, bestActive->durationMinutes));
                item.visitProgressRatio = std::clamp((activeMinutes - bestActive->startMinutes) / denom, 0.08, 1.0);
            } else {
                item.visitProgressRatio = 0.0;
            }
        }

        maxRevMinor = std::max(maxRevMinor, item.dayRevenue.minor());
        item.searchHaystack = haystackParts.join(QLatin1Char(' ')).toLower();
        nextItems.push_back(std::move(item));
    }

    for (auto& it : nextItems) {
        if (maxRevMinor > 0 && it.dayRevenue.isPositive()) {
            it.heatRatio = std::clamp(static_cast<double>(it.dayRevenue.minor()) / static_cast<double>(maxRevMinor), 0.12, 1.0);
        } else {
            it.heatRatio = 0.0;
        }
    }

    if (items_.size() != nextItems.size()) {
        beginResetModel();
        items_ = std::move(nextItems);
        endResetModel();
        emit countChanged();
    } else {
        items_ = std::move(nextItems);
        if (!items_.empty()) {
            emit dataChanged(index(0), index(static_cast<int>(items_.size()) - 1));
        }
    }
}

void FloorPlanModel::setSelectedTableId(int tableId) {
    if (selectedTableId_ == tableId) return;
    selectedTableId_ = tableId;
    if (!items_.empty()) {
        emit dataChanged(index(0), index(static_cast<int>(items_.size()) - 1), {IsSelectedRole});
    }
}

void FloorPlanModel::setCapacityFilter(int minCapacity) {
    if (capacityFilter_ == minCapacity) return;
    capacityFilter_ = minCapacity;
    if (!items_.empty()) {
        emit dataChanged(index(0), index(static_cast<int>(items_.size()) - 1), {MatchesFilterRole});
    }
}

bool FloorPlanModel::itemMatchesSearch(const Item& it) const {
    if (searchQuery_.isEmpty()) return true;
    return it.searchHaystack.contains(searchQuery_);
}

void FloorPlanModel::setSearchQuery(const QString& query) {
    const QString norm = query.trimmed().toLower();
    if (searchQuery_ == norm) return;
    searchQuery_ = norm;
    if (!items_.empty()) {
        emit dataChanged(index(0), index(static_cast<int>(items_.size()) - 1), {MatchesFilterRole, IsSearchMatchRole});
    }
}

int FloorPlanModel::tableIdAtRow(int row) const {
    if (row < 0 || row >= static_cast<int>(items_.size())) return 0;
    return items_[static_cast<size_t>(row)].table.id;
}

QString FloorPlanModel::tableCodeAtRow(int row) const {
    if (row < 0 || row >= static_cast<int>(items_.size())) return QString{};
    return items_[static_cast<size_t>(row)].table.code;
}

// ============================================================================
// 2. TimelineSlotModel
// ============================================================================

TimelineSlotModel::TimelineSlotModel(QObject* parent) : QAbstractListModel(parent) {}

int TimelineSlotModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(slots_.size());
}

QVariant TimelineSlotModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(slots_.size())) {
        return QVariant{};
    }
    const auto& s = slots_[static_cast<size_t>(index.row())];
    switch (role) {
        case StartMinutesRole:   return s.startMinutes;
        case TimeTextRole:       return ScheduleConfig::formatMinutes(s.startMinutes, true);
        case IsFullHourRole:     return (s.startMinutes % 60) == 0;
        case HourNumberRole:     return (s.startMinutes / 60) % 24;
        case StatusRole:         return static_cast<int>(s.status);
        case ReservationIdRole:  return s.reservationId;
        case GuestShortNameRole: return s.guestShortName;
        case BookingCodeRole:    return s.bookingCode;
        case IsActiveSlotRole:   return s.startMinutes >= activeStart_ && s.startMinutes < activeEnd_;
    }
    return QVariant{};
}

QHash<int, QByteArray> TimelineSlotModel::roleNames() const {
    return {
        {StartMinutesRole,   "startMinutes"},
        {TimeTextRole,       "timeText"},
        {IsFullHourRole,     "isFullHour"},
        {HourNumberRole,     "hourNumber"},
        {StatusRole,         "status"},
        {ReservationIdRole,  "reservationId"},
        {GuestShortNameRole, "guestShortName"},
        {BookingCodeRole,    "bookingCode"},
        {IsActiveSlotRole,   "isActiveSlot"}
    };
}

void TimelineSlotModel::setSlotsData(std::vector<TimelineSlotInfo> slotsData,
                                     int activeStartMinutes,
                                     int activeDurationMinutes) {
    activeStart_ = activeStartMinutes;
    activeEnd_ = activeStartMinutes + activeDurationMinutes;

    if (slots_.size() != slotsData.size()) {
        beginResetModel();
        slots_ = std::move(slotsData);
        endResetModel();
        emit countChanged();
    } else {
        slots_ = std::move(slotsData);
        if (!slots_.empty()) {
            emit dataChanged(index(0), index(static_cast<int>(slots_.size()) - 1));
        }
    }
}

// ============================================================================
// 3. ReservationListModel
// ============================================================================

ReservationListModel::ReservationListModel(QObject* parent) : QAbstractListModel(parent) {}

int ReservationListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(filtered_.size());
}

QVariant ReservationListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(filtered_.size())) {
        return QVariant{};
    }
    const auto& r = filtered_[static_cast<size_t>(index.row())];
    const auto tbl = tablesById_.value(r.tableId);

    switch (role) {
        case ReservationIdRole:   return r.id;
        case BookingCodeRole:     return r.bookingCode;
        case GuestNameRole:       return r.guestName;
        case GuestPhoneRole:      return r.guestPhone;
        case VisitDateRole:       return r.visitDate.toString("yyyy-MM-dd");
        case StartMinutesRole:    return r.startMinutes;
        case DurationMinutesRole: return r.durationMinutes;
        case IntervalTextRole:    return r.intervalString();
        case PartySizeRole:       return r.partySize;
        case TableIdRole:         return r.tableId;
        case TableCodeRole:       return r.tableCode.isEmpty() ? tbl.code : r.tableCode;
        case TableZoneRole:       return r.tableZone.isEmpty() ? tbl.zone : r.tableZone;
        case ChannelRole:         return channelToDbString(r.channel);
        case ChannelLabelRole:    return channelToRussianLabel(r.channel);
        case StatusRole:          return statusToDbString(r.status);
        case StatusLabelRole:     return statusToRussianLabel(r.status);
        case OccasionRole:        return r.occasion;
        case CommentRole:         return r.comment;
        case PreorderSummaryRole: {
            if (r.preorder.empty()) return QStringLiteral("Без предзаказа");
            QStringList parts;
            for (const auto& item : r.preorder) {
                parts << QString("%1 ×%2").arg(item.dishName).arg(item.quantity);
            }
            const Money total = PricingService::calculatePreorderTotal(r.preorder, r.channel);
            return QString("%1 (%2)").arg(parts.join(QStringLiteral(", ")), total.format());
        }
        case PreorderCountRole: {
            int count = 0;
            for (const auto& item : r.preorder) {
                count += item.quantity;
            }
            return count;
        }
        case TotalAmountTextRole: {
            const Money fact = PricingService::calculateFactBookingRevenue(r, tbl);
            return fact.isPositive() ? fact.format() : QStringLiteral("По меню");
        }
        case CanCheckInRole:      return canTransitionStatus(r.status, ReservationStatus::Seated) && r.status != ReservationStatus::Seated;
        case CanCheckOutRole:     return canTransitionStatus(r.status, ReservationStatus::Completed) && r.status != ReservationStatus::Completed;
        case CanCancelRole:       return canTransitionStatus(r.status, ReservationStatus::Cancelled) && r.status != ReservationStatus::Cancelled;
        case CanRescheduleRole:   return r.status == ReservationStatus::Confirmed || r.status == ReservationStatus::Seated;
        case CanMarkNoShowRole:   return r.status == ReservationStatus::Confirmed;
        case CanEditPreorderRole: return r.status == ReservationStatus::Confirmed || r.status == ReservationStatus::Seated;
        case IsOverdueRole:       return isReservationLateToday(r);
        case GuestIsVipRole:      return guestForReservation(r).isVip;
        case GuestNotesRole:      return guestForReservation(r).notes;
        case GuestHasAllergyRole: {
            const GuestProfile gp = guestForReservation(r);
            return gp.hasAllergyWarning() || GuestProfile::textHasAllergyKeyword(r.comment);
        }
    }
    return QVariant{};
}

QHash<int, QByteArray> ReservationListModel::roleNames() const {
    return {
        {ReservationIdRole,   "reservationId"},
        {BookingCodeRole,     "bookingCode"},
        {GuestNameRole,       "guestName"},
        {GuestPhoneRole,      "guestPhone"},
        {VisitDateRole,       "visitDate"},
        {StartMinutesRole,    "startMinutes"},
        {DurationMinutesRole, "durationMinutes"},
        {IntervalTextRole,    "intervalText"},
        {PartySizeRole,       "partySize"},
        {TableIdRole,         "tableId"},
        {TableCodeRole,       "tableCode"},
        {TableZoneRole,       "tableZone"},
        {ChannelRole,         "channel"},
        {ChannelLabelRole,    "channelLabel"},
        {StatusRole,          "status"},
        {StatusLabelRole,     "statusLabel"},
        {OccasionRole,        "occasion"},
        {CommentRole,         "comment"},
        {PreorderSummaryRole, "preorderSummary"},
        {PreorderCountRole,   "preorderCount"},
        {TotalAmountTextRole, "totalAmountText"},
        {CanCheckInRole,      "canCheckIn"},
        {CanCheckOutRole,     "canCheckOut"},
        {CanCancelRole,       "canCancel"},
        {CanRescheduleRole,   "canReschedule"},
        {CanMarkNoShowRole,   "canMarkNoShow"},
        {CanEditPreorderRole, "canEditPreorder"},
        {IsOverdueRole,       "isOverdue"},
        {GuestIsVipRole,      "guestIsVip"},
        {GuestNotesRole,      "guestNotes"},
        {GuestHasAllergyRole, "guestHasAllergy"}
    };
}

GuestProfile ReservationListModel::guestForReservation(const ReservationInfo& r) const {
    if (r.guestId > 0) {
        const auto it = guestsById_.constFind(r.guestId);
        if (it != guestsById_.constEnd()) {
            return it.value();
        }
    }
    const QString norm = PhoneUtils::normalizePhone(r.guestPhone);
    if (!norm.isEmpty()) {
        const auto pit = guestsByPhone_.constFind(norm);
        if (pit != guestsByPhone_.constEnd()) {
            return pit.value();
        }
    }
    return GuestProfile{};
}

void ReservationListModel::setReservations(std::vector<ReservationInfo> allReservations,
                                           const QMap<int, TableInfo>& tablesById,
                                           const QMap<int, GuestProfile>& guestsById,
                                           const QMap<QString, GuestProfile>& guestsByPhone) {
    all_ = std::move(allReservations);
    tablesById_ = tablesById;
    guestsById_ = guestsById;
    guestsByPhone_ = guestsByPhone;
    rebuildFiltered();
}

void ReservationListModel::setFilters(const QString& searchKeyword,
                                      const QString& statusFilter,
                                      const QString& channelFilter) {
    searchKeyword_ = searchKeyword.trimmed();
    statusFilter_ = statusFilter.trimmed();
    channelFilter_ = channelFilter.trimmed();
    rebuildFiltered();
}

void ReservationListModel::rebuildFiltered() {
    beginResetModel();
    filtered_.clear();
    const ParsedQrPass parsedQr = QrPassUtils::parseQrPass(searchKeyword_);
    const QString normPhoneSearch = PhoneUtils::normalizePhone(searchKeyword_);

    if (parsedQr.isQrPass) {
        // При сканировании ISO QR-пропуска всегда показываем точную бронь первым результатом,
        // независимо от ранее выбранных фильтров статуса/канала
        std::vector<ReservationInfo> partialMatches;
        for (const auto& r : all_) {
            if (r.bookingCode.compare(parsedQr.bookingCode, Qt::CaseInsensitive) == 0) {
                filtered_.push_back(r);
            } else if (r.bookingCode.contains(parsedQr.bookingCode, Qt::CaseInsensitive)) {
                partialMatches.push_back(r);
            }
        }
        if (filtered_.empty()) {
            filtered_ = std::move(partialMatches);
        }
        endResetModel();
        emit countChanged();
        return;
    }

    for (const auto& r : all_) {
        if (!statusFilter_.isEmpty() && statusFilter_ != QStringLiteral("all")) {
            if (statusToDbString(r.status) != statusFilter_) continue;
        }
        if (!channelFilter_.isEmpty() && channelFilter_ != QStringLiteral("all")) {
            if (channelToDbString(r.channel) != channelFilter_) continue;
        }
        if (!searchKeyword_.isEmpty()) {
            const bool match =
                r.bookingCode.contains(searchKeyword_, Qt::CaseInsensitive) ||
                r.guestName.contains(searchKeyword_, Qt::CaseInsensitive) ||
                r.guestPhone.contains(searchKeyword_, Qt::CaseInsensitive) ||
                (!normPhoneSearch.isEmpty() && PhoneUtils::normalizePhone(r.guestPhone).contains(normPhoneSearch)) ||
                r.tableCode.contains(searchKeyword_, Qt::CaseInsensitive) ||
                r.comment.contains(searchKeyword_, Qt::CaseInsensitive);
            if (!match) continue;
        }
        filtered_.push_back(r);
    }
    endResetModel();
    emit countChanged();
}

ReservationInfo ReservationListModel::reservationAtRow(int row) const {
    if (row < 0 || row >= static_cast<int>(filtered_.size())) return ReservationInfo{};
    return filtered_[static_cast<size_t>(row)];
}

ReservationInfo ReservationListModel::reservationById(int reservationId) const {
    for (const auto& r : all_) {
        if (r.id == reservationId) return r;
    }
    return ReservationInfo{};
}

// ============================================================================
// 4. WaitlistModel
// ============================================================================

WaitlistModel::WaitlistModel(QObject* parent) : QAbstractListModel(parent) {}

int WaitlistModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(entries_.size());
}

QVariant WaitlistModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(entries_.size())) {
        return QVariant{};
    }
    const auto& w = entries_[static_cast<size_t>(index.row())];
    switch (role) {
        case WaitlistIdRole:        return w.id;
        case GuestNameRole:         return w.guestName;
        case GuestPhoneRole:        return w.guestPhone;
        case VisitDateRole:         return w.visitDate.toString("yyyy-MM-dd");
        case PreferredMinutesRole:  return w.preferredMinutes;
        case PreferredTimeTextRole: return w.preferredTimeString();
        case PartySizeRole:         return w.partySize;
        case CommentRole:           return w.comment;
    }
    return QVariant{};
}

QHash<int, QByteArray> WaitlistModel::roleNames() const {
    return {
        {WaitlistIdRole,        "waitlistId"},
        {GuestNameRole,         "guestName"},
        {GuestPhoneRole,        "guestPhone"},
        {VisitDateRole,         "visitDate"},
        {PreferredMinutesRole,  "preferredMinutes"},
        {PreferredTimeTextRole, "preferredTimeText"},
        {PartySizeRole,         "partySize"},
        {CommentRole,           "comment"}
    };
}

void WaitlistModel::setEntries(std::vector<WaitlistInfo> entries) {
    beginResetModel();
    entries_ = std::move(entries);
    endResetModel();
    emit countChanged();
}

WaitlistInfo WaitlistModel::entryById(int waitlistId) const {
    for (const auto& w : entries_) {
        if (w.id == waitlistId) return w;
    }
    return WaitlistInfo{};
}

// ============================================================================
// 5. PreorderCartModel
// ============================================================================

PreorderCartModel::PreorderCartModel(QObject* parent) : QAbstractListModel(parent) {}

int PreorderCartModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(items_.size());
}

QVariant PreorderCartModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(items_.size())) {
        return QVariant{};
    }
    const auto& item = items_[static_cast<size_t>(index.row())];
    const auto meta = dishMeta_.value(item.dishId);
    switch (role) {
        case DishIdRole:        return item.dishId;
        case DishNameRole:      return item.dishName;
        case UnitPriceTextRole: return item.unitPrice.format();
        case QuantityRole:      return item.quantity;
        case LineTotalTextRole: return item.lineTotal().format();
        case CategoryRole:      return meta.category;
        case PhotoUrlRole:      return DishPhotoUtils::resolvePhotoUrl(item.dishId, meta.imagePath, customPhotosDir_);
    }
    return QVariant{};
}

QHash<int, QByteArray> PreorderCartModel::roleNames() const {
    return {
        {DishIdRole,        "dishId"},
        {DishNameRole,      "dishName"},
        {UnitPriceTextRole, "unitPriceText"},
        {QuantityRole,      "quantity"},
        {LineTotalTextRole, "lineTotalText"},
        {CategoryRole,      "category"},
        {PhotoUrlRole,      "photoUrl"}
    };
}

void PreorderCartModel::setCustomPhotosDir(const QString& dirPath) {
    customPhotosDir_ = dirPath;
}

void PreorderCartModel::setIsOnline(bool online) {
    if (locked_ || isOnline_ == online) return;
    isOnline_ = online;
    emit cartChanged();
}

void PreorderCartModel::notifyPricingParametersChanged() {
    if (!items_.empty()) {
        emit dataChanged(index(0), index(static_cast<int>(items_.size()) - 1),
                         {UnitPriceTextRole, LineTotalTextRole});
    }
    emit cartChanged();
}

int PreorderCartModel::totalDishesCount() const noexcept {
    int sum = 0;
    for (const auto& item : items_) {
        if (item.quantity > 0) sum += item.quantity;
    }
    return sum;
}

QString PreorderCartModel::rawSubtotalText() const {
    return PricingService::calculateRawPreorderSubtotal(items_).format();
}

QString PreorderCartModel::discountText() const {
    const auto ch = isOnline_ ? BookingChannel::Online : BookingChannel::WalkIn;
    return PricingService::calculateDiscountAmount(items_, ch).format();
}

QString PreorderCartModel::finalTotalText() const {
    const auto ch = isOnline_ ? BookingChannel::Online : BookingChannel::WalkIn;
    return PricingService::calculatePreorderTotal(items_, ch).format();
}

void PreorderCartModel::addDish(int dishId,
                                const QString& dishName,
                                qint64 unitPriceMinor,
                                int quantity,
                                const QString& category,
                                const QString& imagePath) {
    if (locked_ || dishId <= 0 || quantity <= 0) return;
    const qint64 safePriceMinor = std::max<qint64>(0, unitPriceMinor);
    const int safeQty = std::clamp(quantity, 1, 99);

    auto& meta = dishMeta_[dishId];
    if (!category.isEmpty()) meta.category = category;
    if (!imagePath.isEmpty()) meta.imagePath = imagePath;

    for (size_t i = 0; i < items_.size(); ++i) {
        if (items_[i].dishId == dishId) {
            items_[i].quantity = std::min(99, items_[i].quantity + safeQty);
            emit dataChanged(index(static_cast<int>(i)), index(static_cast<int>(i)),
                             {QuantityRole, LineTotalTextRole, CategoryRole, PhotoUrlRole});
            emit cartChanged();
            return;
        }
    }

    beginInsertRows(QModelIndex(), static_cast<int>(items_.size()), static_cast<int>(items_.size()));
    items_.push_back(PreorderItem{
        dishId,
        dishName,
        Money::fromMinor(safePriceMinor),
        safeQty
    });
    endInsertRows();
    emit cartChanged();
}

void PreorderCartModel::changeQuantityAt(int row, int delta) {
    if (locked_ || row < 0 || row >= static_cast<int>(items_.size())) return;
    const int nextQty = std::min(99, items_[static_cast<size_t>(row)].quantity + delta);
    if (nextQty <= 0) {
        removeAt(row);
        return;
    }
    if (items_[static_cast<size_t>(row)].quantity == nextQty) return;
    items_[static_cast<size_t>(row)].quantity = nextQty;
    emit dataChanged(index(row), index(row), {QuantityRole, LineTotalTextRole});
    emit cartChanged();
}

void PreorderCartModel::removeAt(int row) {
    if (locked_ || row < 0 || row >= static_cast<int>(items_.size())) return;
    const int removedDishId = items_[static_cast<size_t>(row)].dishId;
    beginRemoveRows(QModelIndex(), row, row);
    items_.erase(items_.begin() + row);
    endRemoveRows();
    dishMeta_.remove(removedDishId);
    emit cartChanged();
}

void PreorderCartModel::clear() {
    if (locked_ || items_.empty()) return;
    forceClear();
}

void PreorderCartModel::forceClear() {
    if (items_.empty()) return;
    beginResetModel();
    items_.clear();
    dishMeta_.clear();
    endResetModel();
    emit cartChanged();
}

void PreorderCartModel::removeByDishId(int dishId) {
    dishMeta_.remove(dishId);
    for (int i = static_cast<int>(items_.size()) - 1; i >= 0; --i) {
        if (items_[static_cast<size_t>(i)].dishId == dishId) {
            beginRemoveRows(QModelIndex(), i, i);
            items_.erase(items_.begin() + i);
            endRemoveRows();
            emit cartChanged();
        }
    }
}

void PreorderCartModel::updateDishInfo(int dishId,
                                       const QString& dishName,
                                       qint64 unitPriceMinor,
                                       const QString& category,
                                       const QString& imagePath) {
    const qint64 safePriceMinor = std::max<qint64>(0, unitPriceMinor);
    if (dishMeta_.contains(dishId) || !category.isEmpty() || imagePath != QLatin1String("__KEEP__")) {
        auto& meta = dishMeta_[dishId];
        if (!category.isEmpty()) meta.category = category;
        if (imagePath != QLatin1String("__KEEP__")) meta.imagePath = imagePath;
    }
    for (size_t i = 0; i < items_.size(); ++i) {
        if (items_[i].dishId == dishId) {
            items_[i].dishName = dishName;
            items_[i].unitPrice = Money::fromMinor(safePriceMinor);
            emit dataChanged(index(static_cast<int>(i)), index(static_cast<int>(i)),
                             {DishNameRole, UnitPriceTextRole, LineTotalTextRole, CategoryRole, PhotoUrlRole});
            emit cartChanged();
        }
    }
}

// ============================================================================
// 6. DishListModel
// ============================================================================

DishListModel::DishListModel(QObject* parent) : QAbstractListModel(parent) {}

int DishListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(filtered_.size());
}

QVariant DishListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(filtered_.size())) {
        return QVariant{};
    }
    const auto& d = filtered_[static_cast<size_t>(index.row())];
    switch (role) {
        case DishIdRole:      return d.id;
        case NameRole:        return d.name;
        case CategoryRole:    return d.category;
        case PriceMinorRole:  return d.price.minor();
        case PriceMajorRole:  return d.price.toMajor();
        case PriceTextRole:   return d.price.format();
        case WeightGramsRole: return d.weightGrams;
        case CaloriesRole:    return d.calories;
        case PrepTimeMinRole: return d.prepTimeMin;
        case TagsListRole:    return d.tags;
        case TagsTextRole:    return d.tags.isEmpty() ? QStringLiteral("—") : QStringLiteral("#") + d.tags.join(QStringLiteral("  #"));
        case DescriptionRole: return d.description;
        case RatingRole:      return ratings_.value(d.id, 0.0);
        case IsChefHitRole:   return d.tags.contains(QStringLiteral("хит шефа"), Qt::CaseInsensitive);
        case ImagePathRole:   return d.imagePath;
        case PhotoUrlRole:    return DishPhotoUtils::resolvePhotoUrl(d.id, d.imagePath, customPhotosDir_);
    }
    return QVariant{};
}

QHash<int, QByteArray> DishListModel::roleNames() const {
    return {
        {DishIdRole,      "dishId"},
        {NameRole,        "name"},
        {CategoryRole,    "category"},
        {PriceMinorRole,  "priceMinor"},
        {PriceMajorRole,  "priceMajor"},
        {PriceTextRole,   "priceText"},
        {WeightGramsRole, "weightGrams"},
        {CaloriesRole,    "calories"},
        {PrepTimeMinRole, "prepTimeMin"},
        {TagsListRole,    "tagsList"},
        {TagsTextRole,    "tagsText"},
        {DescriptionRole, "description"},
        {RatingRole,      "rating"},
        {IsChefHitRole,   "isChefHit"},
        {ImagePathRole,   "imagePath"},
        {PhotoUrlRole,    "photoUrl"}
    };
}

void DishListModel::setCustomPhotosDir(const QString& dirPath) {
    customPhotosDir_ = dirPath;
}

void DishListModel::setDishes(std::vector<DishInfo> dishes, const QMap<int, double>& ratingsByDish) {
    all_ = std::move(dishes);
    ratings_ = ratingsByDish;
    rebuildFiltered();
}

void DishListModel::setFilters(const QString& category,
                               const QString& tag,
                               const QString& keyword,
                               double maxPriceMajor) {
    categoryFilter_ = category.trimmed();
    tagFilter_ = tag.trimmed();
    keywordFilter_ = keyword.trimmed();
    maxPriceMajor_ = maxPriceMajor;
    rebuildFiltered();
}

void DishListModel::rebuildFiltered() {
    beginResetModel();
    filtered_.clear();
    const Money maxPrice = Money::fromMajor(maxPriceMajor_);

    for (const auto& d : all_) {
        if (!categoryFilter_.isEmpty() &&
            categoryFilter_ != QStringLiteral("Все категории") &&
            d.category != categoryFilter_) {
            continue;
        }
        if (!tagFilter_.isEmpty() &&
            tagFilter_ != QStringLiteral("Все теги") &&
            !d.tags.contains(tagFilter_, Qt::CaseInsensitive)) {
            continue;
        }
        if (maxPriceMajor_ > 0.0 && d.price > maxPrice) {
            continue;
        }
        if (!keywordFilter_.isEmpty()) {
            const bool match =
                d.name.contains(keywordFilter_, Qt::CaseInsensitive) ||
                d.description.contains(keywordFilter_, Qt::CaseInsensitive) ||
                d.category.contains(keywordFilter_, Qt::CaseInsensitive);
            if (!match) continue;
        }
        filtered_.push_back(d);
    }
    endResetModel();
    emit countChanged();
}

DishInfo DishListModel::dishById(int dishId) const {
    for (const auto& d : all_) {
        if (d.id == dishId) return d;
    }
    return DishInfo{};
}

// ============================================================================
// 7. ReviewListModel
// ============================================================================

ReviewListModel::ReviewListModel(QObject* parent) : QAbstractListModel(parent) {}

int ReviewListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(reviews_.size());
}

QVariant ReviewListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(reviews_.size())) {
        return QVariant{};
    }
    const auto& r = reviews_[static_cast<size_t>(index.row())];
    switch (role) {
        case ReviewIdRole:     return r.id;
        case AuthorNameRole:   return r.authorName;
        case ReviewDateRole:   return r.reviewDate.toString("yyyy-MM-dd");
        case RatingRole:       return r.rating;
        case TableIdRole:      return r.tableId;
        case TableCodeRole:    return r.tableCode;
        case DishIdRole:       return r.dishId;
        case DishNameRole:     return r.dishName;
        case TargetBadgeRole: {
            QStringList parts;
            if (r.tableId > 0) parts << QString("Стол #%1 [%2]").arg(r.tableId).arg(r.tableCode);
            if (r.dishId > 0)  parts << r.dishName;
            return parts.isEmpty() ? QStringLiteral("Общий отзыв о ресторане") : parts.join(QStringLiteral(" • "));
        }
        case CommentRole:      return r.comment;
        case ManagerReplyRole: return r.managerReply;
        case HasReplyRole:     return !r.managerReply.trimmed().isEmpty();
    }
    return QVariant{};
}

QHash<int, QByteArray> ReviewListModel::roleNames() const {
    return {
        {ReviewIdRole,     "reviewId"},
        {AuthorNameRole,   "authorName"},
        {ReviewDateRole,   "reviewDate"},
        {RatingRole,       "rating"},
        {TableIdRole,      "tableId"},
        {TableCodeRole,    "tableCode"},
        {DishIdRole,       "dishId"},
        {DishNameRole,     "dishName"},
        {TargetBadgeRole,  "targetBadge"},
        {CommentRole,      "comment"},
        {ManagerReplyRole, "managerReply"},
        {HasReplyRole,     "hasReply"}
    };
}

void ReviewListModel::setReviews(std::vector<ReviewInfo> reviews) {
    beginResetModel();
    reviews_ = std::move(reviews);
    endResetModel();
    emit countChanged();
}

ReviewInfo ReviewListModel::reviewById(int reviewId) const {
    for (const auto& r : reviews_) {
        if (r.id == reviewId) return r;
    }
    return ReviewInfo{};
}

// ============================================================================
// 8. TableRecommendationModel
// ============================================================================

TableRecommendationModel::TableRecommendationModel(QObject* parent) : QAbstractListModel(parent) {}

int TableRecommendationModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(recs_.size());
}

QVariant TableRecommendationModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(recs_.size())) {
        return QVariant{};
    }
    const auto& rec = recs_[static_cast<size_t>(index.row())];
    switch (role) {
        case TableIdRole:        return rec.table.id;
        case CodeRole:           return rec.table.code;
        case ZoneRole:           return rec.table.zone;
        case CapacityRole:       return rec.table.capacity;
        case MatchScoreRole:     return rec.matchScore;
        case AvgRatingRole:      return rec.avgRating;
        case FreeMinutesRole:    return rec.freeMinutesWindow;
        case FreeWindowTextRole: return ScheduleConfig::formatDuration(rec.freeMinutesWindow);
        case MinDepositTextRole: return rec.table.minDeposit.isPositive()
                                     ? rec.table.minDeposit.format()
                                     : QStringLiteral("Без депозита");
        case ReasonsListRole:    return rec.reasons;
        case ReasonsTextRole:    return rec.reasons.join(QStringLiteral(" • "));
    }
    return QVariant{};
}

QHash<int, QByteArray> TableRecommendationModel::roleNames() const {
    return {
        {TableIdRole,        "tableId"},
        {CodeRole,           "code"},
        {ZoneRole,           "zone"},
        {CapacityRole,       "capacity"},
        {MatchScoreRole,     "matchScore"},
        {AvgRatingRole,      "avgRating"},
        {FreeMinutesRole,    "freeMinutes"},
        {FreeWindowTextRole, "freeWindowText"},
        {MinDepositTextRole, "minDepositText"},
        {ReasonsListRole,    "reasonsList"},
        {ReasonsTextRole,    "reasonsText"}
    };
}

void TableRecommendationModel::setRecommendations(std::vector<TableRecommendation> recs) {
    beginResetModel();
    recs_ = std::move(recs);
    endResetModel();
    emit countChanged();
}

TableRecommendation TableRecommendationModel::recommendationAt(int row) const {
    if (row < 0 || row >= static_cast<int>(recs_.size())) return TableRecommendation{};
    return recs_[static_cast<size_t>(row)];
}

// ============================================================================
// 9. MenuSetListModel
// ============================================================================

MenuSetListModel::MenuSetListModel(QObject* parent) : QAbstractListModel(parent) {}

int MenuSetListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(sets_.size());
}

QVariant MenuSetListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(sets_.size())) {
        return QVariant{};
    }
    const auto& s = sets_[static_cast<size_t>(index.row())];
    switch (role) {
        case SetIndexRole:       return index.row();
        case TitleRole:          return s.title;
        case ExplanationRole:    return s.explanation;
        case TotalPriceTextRole: return s.totalPrice.format();
        case TotalCaloriesRole:  return s.totalCalories;
        case MaxPrepTimeMinRole: return s.maxPrepTimeMin;
        case DishesListRole: {
            QVariantList list;
            for (const auto& d : s.dishes) {
                QVariantMap m;
                m[QStringLiteral("dishId")] = d.id;
                m[QStringLiteral("name")] = d.name;
                m[QStringLiteral("category")] = d.category;
                m[QStringLiteral("priceText")] = d.price.format();
                m[QStringLiteral("calories")] = d.calories;
                m[QStringLiteral("imagePath")] = d.imagePath;
                m[QStringLiteral("photoUrl")] = DishPhotoUtils::resolvePhotoUrl(d.id, d.imagePath, customPhotosDir_);
                list.push_back(m);
            }
            return list;
        }
        case DishesSummaryRole: {
            QStringList lines;
            for (const auto& d : s.dishes) {
                lines << QString("• [%1] %2 — %3 (%4 ккал)")
                             .arg(d.category, d.name, d.price.format())
                             .arg(d.calories);
            }
            return lines.join(QLatin1Char('\n'));
        }
    }
    return QVariant{};
}

QHash<int, QByteArray> MenuSetListModel::roleNames() const {
    return {
        {SetIndexRole,       "setIndex"},
        {TitleRole,          "title"},
        {ExplanationRole,    "explanation"},
        {TotalPriceTextRole, "totalPriceText"},
        {TotalCaloriesRole,  "totalCalories"},
        {MaxPrepTimeMinRole, "maxPrepTimeMin"},
        {DishesListRole,     "dishesList"},
        {DishesSummaryRole,  "dishesSummary"}
    };
}

void MenuSetListModel::setCustomPhotosDir(const QString& dirPath) {
    customPhotosDir_ = dirPath;
}

void MenuSetListModel::setMenuSets(std::vector<MenuSetRecommendation> sets) {
    beginResetModel();
    sets_ = std::move(sets);
    endResetModel();
    emit countChanged();
}

void MenuSetListModel::updateDishPresentation(int dishId,
                                              const QString& name,
                                              const QString& category,
                                              const QString& imagePath) {
    if (sets_.empty()) return;
    bool changed = false;
    for (auto& set : sets_) {
        for (auto& d : set.dishes) {
            if (d.id == dishId) {
                d.name = name;
                d.category = category;
                d.imagePath = imagePath;
                changed = true;
            }
        }
    }
    if (changed) {
        emit dataChanged(index(0), index(static_cast<int>(sets_.size()) - 1),
                         {DishesListRole, DishesSummaryRole});
    }
}

MenuSetRecommendation MenuSetListModel::menuSetAt(int row) const {
    if (row < 0 || row >= static_cast<int>(sets_.size())) return MenuSetRecommendation{};
    return sets_[static_cast<size_t>(row)];
}

// ============================================================================
// 10. HourlyLoadModel и 11. ZoneRevenueModel
// ============================================================================

HourlyLoadModel::HourlyLoadModel(QObject* parent) : QAbstractListModel(parent) {}

int HourlyLoadModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(points_.size());
}

QVariant HourlyLoadModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(points_.size())) {
        return QVariant{};
    }
    const auto& pt = points_[static_cast<size_t>(index.row())];
    switch (role) {
        case HourRole:          return pt.hour;
        case HourTextRole:      return QString("%1:00").arg(pt.hour % 24, 2, 10, QChar('0'));
        case OccupiedCountRole: return pt.occupiedTables;
        case TotalTablesRole:   return pt.totalTables;
        case LoadRatioRole:     return pt.ratio();
        case LoadPercentRole:   return static_cast<int>(std::round(pt.ratio() * 100.0));
    }
    return QVariant{};
}

QHash<int, QByteArray> HourlyLoadModel::roleNames() const {
    return {
        {HourRole,          "hour"},
        {HourTextRole,      "hourText"},
        {OccupiedCountRole, "occupiedCount"},
        {TotalTablesRole,   "totalTables"},
        {LoadRatioRole,     "loadRatio"},
        {LoadPercentRole,   "loadPercent"}
    };
}

void HourlyLoadModel::setPoints(std::vector<HourlyOccupancyPoint> points) {
    int nextPeak = 0;
    for (const auto& pt : points) {
        if (pt.occupiedTables > nextPeak) {
            nextPeak = pt.occupiedTables;
        }
    }
    if (points_.size() != points.size()) {
        beginResetModel();
        points_ = std::move(points);
        peakOccupied_ = nextPeak;
        endResetModel();
        emit countChanged();
    } else {
        points_ = std::move(points);
        peakOccupied_ = nextPeak;
        if (!points_.empty()) {
            emit dataChanged(index(0), index(static_cast<int>(points_.size()) - 1));
        }
    }
    emit peakChanged();
}

ZoneRevenueModel::ZoneRevenueModel(QObject* parent) : QAbstractListModel(parent) {}

int ZoneRevenueModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(points_.size());
}

QVariant ZoneRevenueModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(points_.size())) {
        return QVariant{};
    }
    const auto& pt = points_[static_cast<size_t>(index.row())];
    switch (role) {
        case ZoneNameRole:           return pt.zoneName;
        case ZoneKindRole:           return zoneKindToDbString(pt.zoneKind);
        case FactRevenueMajorRole:   return pt.factRevenue.toMajor();
        case FactRevenueTextRole:    return pt.factRevenue.format();
        case TotalExpectedMajorRole: return pt.totalExpected().toMajor();
        case TotalExpectedTextRole:  return pt.totalExpected().format();
        case ShareRatioRole:         return totalExpectedSumMinor_ > 0
                                         ? static_cast<double>(pt.totalExpected().minor()) / static_cast<double>(totalExpectedSumMinor_)
                                         : 0.0;
        case BookingsCountRole:      return pt.bookingsCount;
        case GuestsCountRole:        return pt.guestsCount;
    }
    return QVariant{};
}

QHash<int, QByteArray> ZoneRevenueModel::roleNames() const {
    return {
        {ZoneNameRole,           "zoneName"},
        {ZoneKindRole,           "zoneKind"},
        {FactRevenueMajorRole,   "factRevenueMajor"},
        {FactRevenueTextRole,    "factRevenueText"},
        {TotalExpectedMajorRole, "totalExpectedMajor"},
        {TotalExpectedTextRole,  "totalExpectedText"},
        {ShareRatioRole,         "shareRatio"},
        {BookingsCountRole,      "bookingsCount"},
        {GuestsCountRole,        "guestsCount"}
    };
}

QVariantList ZoneRevenueModel::segments() const {
    QVariantList out;
    out.reserve(static_cast<qsizetype>(points_.size()));
    for (const auto& pt : points_) {
        QVariantMap m;
        m[QStringLiteral("zoneName")] = pt.zoneName;
        m[QStringLiteral("factRevenueText")] = pt.factRevenue.format();
        m[QStringLiteral("totalExpectedText")] = pt.totalExpected().format();
        m[QStringLiteral("shareRatio")] = totalExpectedSumMinor_ > 0
            ? static_cast<double>(pt.totalExpected().minor()) / static_cast<double>(totalExpectedSumMinor_)
            : 0.0;
        m[QStringLiteral("bookingsCount")] = pt.bookingsCount;
        m[QStringLiteral("guestsCount")] = pt.guestsCount;
        out.push_back(m);
    }
    return out;
}

void ZoneRevenueModel::setPoints(std::vector<ZoneRevenuePoint> points) {
    qint64 nextSumMinor = 0;
    for (const auto& p : points) {
        nextSumMinor += p.totalExpected().minor();
    }
    if (points_.size() != points.size()) {
        beginResetModel();
        points_ = std::move(points);
        totalExpectedSumMinor_ = nextSumMinor;
        endResetModel();
        emit countChanged();
    } else {
        points_ = std::move(points);
        totalExpectedSumMinor_ = nextSumMinor;
        if (!points_.empty()) {
            emit dataChanged(index(0), index(static_cast<int>(points_.size()) - 1));
        }
    }
    emit segmentsChanged();
}

// ============================================================================
// 12. GuestListModel
// ============================================================================

GuestListModel::GuestListModel(QObject* parent) : QAbstractListModel(parent) {}

int GuestListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(filtered_.size());
}

QVariant GuestListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(filtered_.size())) {
        return QVariant{};
    }
    const auto& g = filtered_[static_cast<size_t>(index.row())];
    switch (role) {
        case GuestIdRole:        return g.id;
        case NameRole:           return g.name;
        case PhoneRole:          return PhoneUtils::formatDisplayPhone(g.phone);
        case IsVipRole:          return g.isVip;
        case IsBlacklistedRole:  return g.isBlacklisted;
        case NoShowCountRole:    return g.noShowCount;
        case VisitsCountRole:    return g.visitsCount;
        case TotalSpentTextRole: return g.totalSpent.format();
        case LastVisitDateRole:  return g.lastVisitDate.isEmpty() ? QStringLiteral("—") : g.lastVisitDate;
        case NotesRole:          return g.notes;
    }
    return QVariant{};
}

QHash<int, QByteArray> GuestListModel::roleNames() const {
    return {
        {GuestIdRole,        "guestId"},
        {NameRole,           "name"},
        {PhoneRole,          "phone"},
        {IsVipRole,          "isVip"},
        {IsBlacklistedRole,  "isBlacklisted"},
        {NoShowCountRole,    "noShowCount"},
        {VisitsCountRole,    "visitsCount"},
        {TotalSpentTextRole, "totalSpentText"},
        {LastVisitDateRole,  "lastVisitDate"},
        {NotesRole,          "notes"}
    };
}

void GuestListModel::setGuests(std::vector<GuestProfile> guests) {
    all_ = std::move(guests);
    rebuildFiltered();
}

void GuestListModel::setFilters(const QString& searchKeyword, const QString& filterMode) {
    searchKeyword_ = searchKeyword.trimmed();
    filterMode_ = filterMode.trimmed().isEmpty() ? QStringLiteral("all") : filterMode.trimmed();
    rebuildFiltered();
}

void GuestListModel::rebuildFiltered() {
    beginResetModel();
    filtered_.clear();
    const QString normPhoneSearch = PhoneUtils::normalizePhone(searchKeyword_);
    for (const auto& g : all_) {
        if (filterMode_ == QStringLiteral("vip") && !g.isVip) continue;
        if (filterMode_ == QStringLiteral("regular") && g.visitsCount < 2) continue;
        if (filterMode_ == QStringLiteral("blacklist") && !g.isBlacklisted) continue;

        if (!searchKeyword_.isEmpty()) {
            const QString dispPhone = PhoneUtils::formatDisplayPhone(g.phone);
            const QString normGuestPhone = PhoneUtils::normalizePhone(g.phone);
            const bool match =
                g.name.contains(searchKeyword_, Qt::CaseInsensitive) ||
                g.phone.contains(searchKeyword_, Qt::CaseInsensitive) ||
                dispPhone.contains(searchKeyword_, Qt::CaseInsensitive) ||
                (!normPhoneSearch.isEmpty() && normGuestPhone.contains(normPhoneSearch)) ||
                g.notes.contains(searchKeyword_, Qt::CaseInsensitive);
            if (!match) continue;
        }
        filtered_.push_back(g);
    }
    endResetModel();
    emit countChanged();
}

GuestProfile GuestListModel::guestById(int guestId) const {
    for (const auto& g : all_) {
        if (g.id == guestId) return g;
    }
    return GuestProfile{};
}

int GuestListModel::vipCount() const noexcept {
    int c = 0;
    for (const auto& g : all_) {
        if (g.isVip) ++c;
    }
    return c;
}

int GuestListModel::blacklistedCount() const noexcept {
    int c = 0;
    for (const auto& g : all_) {
        if (g.isBlacklisted) ++c;
    }
    return c;
}

// ============================================================================
// 13. StaffListModel
// ============================================================================

StaffListModel::StaffListModel(QObject* parent) : QAbstractListModel(parent) {}

int StaffListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(staff_.size());
}

QVariant StaffListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(staff_.size())) {
        return QVariant{};
    }
    const auto& s = staff_[static_cast<size_t>(index.row())];
    switch (role) {
        case StaffIdRole:   return s.id;
        case NameRole:      return s.name;
        case RoleRole:      return staffRoleToDbString(s.role);
        case RoleLabelRole: return staffRoleToRussianLabel(s.role);
        case IsActiveRole:  return s.isActive;
    }
    return QVariant{};
}

QHash<int, QByteArray> StaffListModel::roleNames() const {
    return {
        {StaffIdRole,   "staffId"},
        {NameRole,      "name"},
        {RoleRole,      "role"},
        {RoleLabelRole, "roleLabel"},
        {IsActiveRole,  "isActive"}
    };
}

void StaffListModel::setStaff(std::vector<StaffUser> staff) {
    beginResetModel();
    staff_ = std::move(staff);
    endResetModel();
    emit countChanged();
}

QVariantMap StaffListModel::preferredActiveStaff(int preferredId) const {
    const StaffUser* chosen = nullptr;
    if (preferredId > 0) {
        for (const auto& s : staff_) {
            if (s.isActive && s.id == preferredId) {
                chosen = &s;
                break;
            }
        }
    }
    if (!chosen) {
        for (const auto& s : staff_) {
            if (s.isActive) {
                chosen = &s;
                break;
            }
        }
    }
    QVariantMap m;
    if (chosen) {
        m[QStringLiteral("found")] = true;
        m[QStringLiteral("staffId")] = chosen->id;
        m[QStringLiteral("name")] = chosen->name;
        m[QStringLiteral("role")] = staffRoleToDbString(chosen->role);
        m[QStringLiteral("roleLabel")] = staffRoleToRussianLabel(chosen->role);
    } else {
        m[QStringLiteral("found")] = false;
        m[QStringLiteral("staffId")] = 0;
        m[QStringLiteral("name")] = QString{};
        m[QStringLiteral("role")] = QString{};
        m[QStringLiteral("roleLabel")] = QString{};
    }
    return m;
}

// ============================================================================
// 14. AuditLogModel
// ============================================================================

AuditLogModel::AuditLogModel(QObject* parent) : QAbstractListModel(parent) {}

int AuditLogModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(filtered_.size());
}

QVariant AuditLogModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(filtered_.size())) {
        return QVariant{};
    }
    const auto& e = filtered_[static_cast<size_t>(index.row())];
    switch (role) {
        case AuditIdRole:        return e.id;
        case CreatedAtRole:      return e.createdAt;
        case StaffNameRole:      return e.staffName;
        case StaffRoleRole:      return staffRoleToDbString(e.staffRole);
        case StaffRoleLabelRole: return staffRoleToRussianLabel(e.staffRole);
        case ActionRole:         return e.action;
        case EntityTypeRole:     return e.entityType;
        case EntityIdRole:       return e.entityId;
        case DetailsRole:        return e.details;
    }
    return QVariant{};
}

QHash<int, QByteArray> AuditLogModel::roleNames() const {
    return {
        {AuditIdRole,        "auditId"},
        {CreatedAtRole,      "createdAt"},
        {StaffNameRole,      "staffName"},
        {StaffRoleRole,      "staffRole"},
        {StaffRoleLabelRole, "staffRoleLabel"},
        {ActionRole,         "action"},
        {EntityTypeRole,     "entityType"},
        {EntityIdRole,       "entityId"},
        {DetailsRole,        "details"}
    };
}

void AuditLogModel::setEntries(std::vector<AuditEntry> entries) {
    all_ = std::move(entries);
    rebuildFiltered();
}

void AuditLogModel::setSearchKeyword(const QString& keyword) {
    searchKeyword_ = keyword.trimmed();
    rebuildFiltered();
}

void AuditLogModel::rebuildFiltered() {
    beginResetModel();
    filtered_.clear();
    for (const auto& e : all_) {
        if (!searchKeyword_.isEmpty()) {
            const bool match =
                e.staffName.contains(searchKeyword_, Qt::CaseInsensitive) ||
                e.action.contains(searchKeyword_, Qt::CaseInsensitive) ||
                e.entityType.contains(searchKeyword_, Qt::CaseInsensitive) ||
                e.entityId.contains(searchKeyword_, Qt::CaseInsensitive) ||
                e.details.contains(searchKeyword_, Qt::CaseInsensitive);
            if (!match) continue;
        }
        filtered_.push_back(e);
    }
    endResetModel();
    emit countChanged();
}

} // namespace Olkha
