#include "ReservationService.hpp"
#include <algorithm>

namespace Olkha {

ReservationService::ReservationService(const ITableRepository& tableRepo,
                                       const IDishRepository& dishRepo,
                                       IReservationRepository& reservationRepo,
                                       IWaitlistRepository& waitlistRepo,
                                       const AvailabilityService& availability,
                                       const TableRecommender& tableRecommender,
                                       IGuestRepository* guestRepo)
    : tableRepo_(tableRepo)
    , dishRepo_(dishRepo)
    , reservationRepo_(reservationRepo)
    , waitlistRepo_(waitlistRepo)
    , availability_(availability)
    , tableRecommender_(tableRecommender)
    , guestRepo_(guestRepo) {}

Result<CreatedReservation> ReservationService::createReservation(const ReservationInfo& draft) {
    const TableInfo tbl = tableRepo_.getTableById(draft.tableId);
    if (tbl.id == 0 || !tbl.isActive) {
        return Result<CreatedReservation>::err(QStringLiteral("Указанный столик не существует или выведен из зала."));
    }
    if (draft.partySize < 1) {
        return Result<CreatedReservation>::err(QStringLiteral("Количество гостей должно быть не менее 1."));
    }
    if (tbl.capacity < draft.partySize) {
        return Result<CreatedReservation>::err(
            QString("Столик #%1 [%2] рассчитан максимум на %3 чел. (вы указали %4 чел.).")
                .arg(tbl.id).arg(tbl.code).arg(tbl.capacity).arg(draft.partySize));
    }
    if (!draft.visitDate.isValid()) {
        return Result<CreatedReservation>::err(QStringLiteral("Указана некорректная дата визита."));
    }

    const int openM = ScheduleConfig::openMinutes();
    const int closeM = ScheduleConfig::closeMinutes();
    if (draft.durationMinutes < ScheduleConfig::MIN_DURATION_MINUTES ||
        draft.durationMinutes > ScheduleConfig::MAX_DURATION_MINUTES) {
        return Result<CreatedReservation>::err(
            QString("Длительность визита должна быть от %1 до %2 минут.")
                .arg(ScheduleConfig::MIN_DURATION_MINUTES)
                .arg(ScheduleConfig::MAX_DURATION_MINUTES));
    }
    if (draft.startMinutes < openM ||
        draft.startMinutes + draft.durationMinutes > closeM) {
        return Result<CreatedReservation>::err(
            QString("Интервал %1 выходит за часы работы ресторана (%2–%3).")
                .arg(draft.intervalString(),
                     ScheduleConfig::formatMinutes(openM),
                     ScheduleConfig::formatMinutes(closeM, true)));
    }

    if (guestRepo_ != nullptr) {
        const GuestProfile gp = guestRepo_->findGuestByPhone(draft.guestPhone);
        if (gp.id > 0 && gp.isBlacklisted) {
            return Result<CreatedReservation>::err(
                QString("Гость «%1» находится в чёрном списке ресторана. Требуется решение управляющего.")
                    .arg(gp.name));
        }
    }

    if (!availability_.isTableAvailable(draft.tableId, draft.visitDate, draft.startMinutes, draft.durationMinutes)) {
        return Result<CreatedReservation>::err(
            QString("Столик #%1 [%2] уже занят в интервале %3 на дату %4.")
                .arg(tbl.id)
                .arg(tbl.code)
                .arg(draft.intervalString())
                .arg(draft.visitDate.toString("yyyy-MM-dd")));
    }

    ReservationInfo normalized = draft;
    normalized.guestName = draft.guestName.trimmed().isEmpty()
        ? QStringLiteral("Гость")
        : draft.guestName.trimmed();
    normalized.guestPhone = PhoneUtils::formatDisplayPhone(draft.guestPhone);
    normalized.comment = draft.comment.trimmed();
    normalized.occasion = draft.occasion.trimmed().isEmpty()
        ? QStringLiteral("Обычный визит")
        : draft.occasion.trimmed();
    normalized.status = (draft.channel == BookingChannel::WalkIn)
        ? ReservationStatus::Seated
        : ReservationStatus::Confirmed;

    // Если в CRM уже есть гость с таким телефоном и введено дефолтное «Гость», подставляем настоящее имя из CRM
    if (guestRepo_ != nullptr && PhoneUtils::isPlaceholderGuestName(normalized.guestName)) {
        const GuestProfile gp = guestRepo_->findGuestByPhone(draft.guestPhone);
        if (gp.id > 0 && !PhoneUtils::isPlaceholderGuestName(gp.name)) {
            normalized.guestName = gp.name;
        }
    }

    // Валидируем и фиксируем актуальные цены блюд предзаказа (исключая стоп-лист)
    std::vector<PreorderItem> validPreorder;
    validPreorder.reserve(normalized.preorder.size());
    for (auto item : normalized.preorder) {
        if (item.quantity <= 0 || item.dishId <= 0) {
            continue;
        }
        const DishInfo d = dishRepo_.getDishById(item.dishId);
        if (d.id <= 0 || !d.isActive) {
            const QString badName = !d.name.isEmpty() ? d.name
                : (!item.dishName.isEmpty() ? item.dishName : QString("#%1").arg(item.dishId));
            return Result<CreatedReservation>::err(
                QString("Блюдо «%1» недоступно (выведено в стоп-лист или удалено из меню).").arg(badName));
        }
        item.unitPrice = d.price;
        item.dishName = d.name;
        validPreorder.push_back(std::move(item));
    }
    normalized.preorder = std::move(validPreorder);

    QString code;
    auto insRes = reservationRepo_.insertReservation(normalized, code);
    if (!insRes.isOk()) {
        return Result<CreatedReservation>::err(insRes.error());
    }

    return Result<CreatedReservation>::ok(CreatedReservation{
        insRes.value(),
        code,
        tbl.id,
        tbl.code
    });
}

StatusResult ReservationService::changeStatus(int reservationId, ReservationStatus newStatus) {
    const ReservationInfo cur = reservationRepo_.getReservationById(reservationId);
    if (cur.id == 0) {
        return StatusResult::err(QStringLiteral("Бронирование не найдено."));
    }
    if (cur.status == newStatus) {
        return StatusResult::ok();
    }
    if (!canTransitionStatus(cur.status, newStatus)) {
        if (cur.status == ReservationStatus::Completed) {
            return StatusResult::err(QStringLiteral("Этот визит уже завершён и закрыт."));
        }
        if (cur.status == ReservationStatus::Cancelled) {
            return StatusResult::err(QStringLiteral("Отменённую бронь можно восстановить только через возврат отмены."));
        }
        if (cur.status == ReservationStatus::Seated && newStatus == ReservationStatus::Confirmed) {
            return StatusResult::err(QStringLiteral("Нельзя вернуть уже посаженных за стол гостей в статус «Подтверждена»."));
        }
        return StatusResult::err(
            QString("Недопустимый переход статуса: «%1» → «%2».")
                .arg(statusToRussianLabel(cur.status), statusToRussianLabel(newStatus)));
    }

    // При восстановлении отменённой брони проверяем, что стол активен и свободен
    if (cur.status == ReservationStatus::Cancelled && newStatus == ReservationStatus::Confirmed) {
        const TableInfo tbl = tableRepo_.getTableById(cur.tableId);
        if (tbl.id <= 0 || !tbl.isActive) {
            return StatusResult::err(QStringLiteral("Невозможно восстановить бронь: столик выведен из зала."));
        }
        if (!availability_.isTableAvailable(cur.tableId, cur.visitDate, cur.startMinutes, cur.durationMinutes, cur.id)) {
            return StatusResult::err(
                QString("Невозможно восстановить бронь %1: столик уже занят на интервал %2.")
                    .arg(cur.bookingCode, cur.intervalString()));
        }
    }

    return reservationRepo_.updateStatus(reservationId, newStatus);
}

StatusResult ReservationService::restoreCancelled(int reservationId, ReservationStatus previousStatus) {
    const ReservationInfo cur = reservationRepo_.getReservationById(reservationId);
    if (cur.id == 0) {
        return StatusResult::err(QStringLiteral("Бронирование не найдено."));
    }
    if (cur.status != ReservationStatus::Cancelled) {
        return StatusResult::err(QStringLiteral("Восстановить можно только отменённую запись."));
    }
    const TableInfo tbl = tableRepo_.getTableById(cur.tableId);
    if (tbl.id <= 0 || !tbl.isActive) {
        return StatusResult::err(QStringLiteral("Невозможно восстановить запись: столик выведен из зала."));
    }
    const ReservationStatus target = (previousStatus == ReservationStatus::Seated)
        ? ReservationStatus::Seated
        : ReservationStatus::Confirmed;

    if (!availability_.isTableAvailable(cur.tableId, cur.visitDate, cur.startMinutes, cur.durationMinutes, cur.id)) {
        return StatusResult::err(
            QString("Невозможно восстановить %1: столик уже занят на интервал %2.")
                .arg(cur.bookingCode, cur.intervalString()));
    }
    return reservationRepo_.updateStatus(reservationId, target);
}

StatusResult ReservationService::markNoShow(int reservationId) {
    const ReservationInfo cur = reservationRepo_.getReservationById(reservationId);
    if (cur.id == 0) {
        return StatusResult::err(QStringLiteral("Бронирование не найдено."));
    }
    if (cur.status != ReservationStatus::Confirmed) {
        return StatusResult::err(QStringLiteral("Отметить неявку можно только для ожидаемой брони."));
    }
    auto st = reservationRepo_.updateStatus(reservationId, ReservationStatus::Cancelled);
    if (!st.isOk()) return st;

    if (guestRepo_ != nullptr) {
        int targetGuestId = cur.guestId;
        if (targetGuestId <= 0 && !PhoneUtils::normalizePhone(cur.guestPhone).isEmpty()) {
            targetGuestId = guestRepo_->findGuestByPhone(cur.guestPhone).id;
        }
        if (targetGuestId > 0) {
            auto nsRes = guestRepo_->incrementNoShow(targetGuestId);
            if (!nsRes.isOk()) return nsRes;
        }
    }
    return StatusResult::ok();
}

StatusResult ReservationService::reschedule(int reservationId,
                                            int newTableId,
                                            const QDate& newDate,
                                            int newStartMinutes,
                                            int newDurationMinutes) {
    const ReservationInfo cur = reservationRepo_.getReservationById(reservationId);
    if (cur.id == 0) {
        return StatusResult::err(QStringLiteral("Бронирование не найдено."));
    }
    if (cur.status == ReservationStatus::Completed || cur.status == ReservationStatus::Cancelled) {
        return StatusResult::err(QStringLiteral("Нельзя перенести уже завершённую или отменённую бронь."));
    }

    const TableInfo tbl = tableRepo_.getTableById(newTableId);
    if (tbl.id == 0 || !tbl.isActive) {
        return StatusResult::err(QStringLiteral("Выбранный столик не существует или выведен из зала."));
    }
    if (tbl.capacity < cur.partySize) {
        return StatusResult::err(
            QString("Новый столик #%1 [%2] вмещает только %3 чел. (в брони %4 чел.).")
                .arg(newTableId).arg(tbl.code).arg(tbl.capacity).arg(cur.partySize));
    }
    if (!newDate.isValid()) {
        return StatusResult::err(QStringLiteral("Указана некорректная дата переноса."));
    }
    const int openM = ScheduleConfig::openMinutes();
    const int closeM = ScheduleConfig::closeMinutes();
    if (newDurationMinutes < ScheduleConfig::MIN_DURATION_MINUTES ||
        newDurationMinutes > ScheduleConfig::MAX_DURATION_MINUTES) {
        return StatusResult::err(
            QString("Длительность визита должна быть от %1 до %2 минут.")
                .arg(ScheduleConfig::MIN_DURATION_MINUTES)
                .arg(ScheduleConfig::MAX_DURATION_MINUTES));
    }
    if (newStartMinutes < openM ||
        newStartMinutes + newDurationMinutes > closeM) {
        return StatusResult::err(
            QString("Новое время выходит за часы работы ресторана (%1–%2).")
                .arg(ScheduleConfig::formatMinutes(openM),
                     ScheduleConfig::formatMinutes(closeM, true)));
    }
    if (!availability_.isTableAvailable(newTableId, newDate, newStartMinutes, newDurationMinutes, reservationId)) {
        return StatusResult::err(QStringLiteral("Выбранный столик уже занят на указанный интервал времени."));
    }

    return reservationRepo_.updateSchedule(reservationId, newTableId, newDate, newStartMinutes, newDurationMinutes);
}

StatusResult ReservationService::updateComment(int reservationId, const QString& newComment) {
    const ReservationInfo cur = reservationRepo_.getReservationById(reservationId);
    if (cur.id == 0) {
        return StatusResult::err(QStringLiteral("Бронирование не найдено."));
    }
    return reservationRepo_.updateComment(reservationId, newComment.trimmed());
}

StatusResult ReservationService::updatePreorder(int reservationId, const std::vector<PreorderItem>& items) {
    const ReservationInfo cur = reservationRepo_.getReservationById(reservationId);
    if (cur.id == 0) {
        return StatusResult::err(QStringLiteral("Бронирование не найдено."));
    }
    if (cur.status != ReservationStatus::Confirmed && cur.status != ReservationStatus::Seated) {
        return StatusResult::err(
            QStringLiteral("Редактировать блюда можно только для подтверждённой брони или гостей за столом."));
    }

    // Валидируем каждое блюдо через dishRepo_ (исключая стоп-лист), фиксируем актуальную цену из БД
    // и объединяем дубликаты dishId
    std::vector<PreorderItem> validPreorder;
    QMap<int, size_t> indexByDishId;
    validPreorder.reserve(items.size());

    for (auto item : items) {
        if (item.quantity <= 0 || item.dishId <= 0) {
            continue;
        }
        const DishInfo d = dishRepo_.getDishById(item.dishId);
        if (d.id <= 0 || !d.isActive) {
            const QString badName = !d.name.isEmpty() ? d.name
                : (!item.dishName.isEmpty() ? item.dishName : QString("#%1").arg(item.dishId));
            return StatusResult::err(
                QString("Блюдо «%1» недоступно (выведено в стоп-лист или удалено из меню).").arg(badName));
        }
        const auto existingIt = indexByDishId.find(d.id);
        if (existingIt != indexByDishId.end()) {
            const qint64 sumQty = static_cast<qint64>(validPreorder[existingIt.value()].quantity) +
                                  static_cast<qint64>(item.quantity);
            validPreorder[existingIt.value()].quantity = static_cast<int>(std::clamp<qint64>(sumQty, 1, 999));
        } else {
            item.dishId = d.id;
            item.dishName = d.name;
            item.unitPrice = d.price;
            item.quantity = std::clamp(item.quantity, 1, 999);
            indexByDishId[d.id] = validPreorder.size();
            validPreorder.push_back(std::move(item));
        }
    }

    return reservationRepo_.updatePreorder(reservationId, validPreorder);
}

Result<CreatedReservation> ReservationService::seatFromWaitlist(int waitlistId, int preferredTableId) {
    const WaitlistInfo w = waitlistRepo_.getWaitlistById(waitlistId);
    if (w.id == 0) {
        return Result<CreatedReservation>::err(QStringLiteral("Запись в листе ожидания не найдена."));
    }

    const int openM = ScheduleConfig::openMinutes();
    const int closeM = ScheduleConfig::closeMinutes();
    if (w.preferredMinutes < openM || w.preferredMinutes >= closeM) {
        return Result<CreatedReservation>::err(
            QString("Предпочтительное время (%1) выходит за часы работы ресторана (%2–%3).")
                .arg(w.preferredTimeString(),
                     ScheduleConfig::formatMinutes(openM),
                     ScheduleConfig::formatMinutes(closeM, true)));
    }

    const int dur = std::min(120, closeM - w.preferredMinutes);
    if (dur < ScheduleConfig::MIN_DURATION_MINUTES) {
        return Result<CreatedReservation>::err(QStringLiteral("Предпочтительное время слишком близко к закрытию."));
    }

    int targetTable = 0;
    if (preferredTableId > 0) {
        const TableInfo t = tableRepo_.getTableById(preferredTableId);
        if (t.id > 0 && t.isActive && t.capacity >= w.partySize &&
            availability_.isTableAvailable(t.id, w.visitDate, w.preferredMinutes, dur)) {
            targetTable = t.id;
        }
    }

    if (targetTable == 0) {
        TablePreference pref;
        pref.partySize = w.partySize;
        pref.visitDate = w.visitDate;
        pref.startMinutes = w.preferredMinutes;
        pref.durationMinutes = dur;
        pref.occasion = QStringLiteral("Обычный визит");
        const auto recs = tableRecommender_.recommendTables(pref);
        if (!recs.empty()) {
            targetTable = recs.front().table.id;
        }
    }

    if (targetTable == 0) {
        return Result<CreatedReservation>::err(
            QString("На %1 в %2 пока нет свободных столов на %3 чел.")
                .arg(w.visitDate.toString("yyyy-MM-dd"),
                     w.preferredTimeString(),
                     QString::number(w.partySize)));
    }

    ReservationInfo res;
    res.guestName = w.guestName;
    res.guestPhone = w.guestPhone;
    res.visitDate = w.visitDate;
    res.startMinutes = w.preferredMinutes;
    res.durationMinutes = dur;
    res.partySize = w.partySize;
    res.tableId = targetTable;
    res.channel = BookingChannel::WalkIn;
    res.status = ReservationStatus::Seated;
    res.occasion = QStringLiteral("Посадка из Листа ожидания");
    res.comment = w.comment;

    auto created = createReservation(res);
    if (created.isOk()) {
        (void)waitlistRepo_.removeWaitlist(waitlistId);
    }
    return created;
}

} // namespace Olkha
