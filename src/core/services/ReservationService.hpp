#ifndef OLKHA_CORE_SERVICES_RESERVATION_SERVICE_HPP
#define OLKHA_CORE_SERVICES_RESERVATION_SERVICE_HPP

#include "../domain/Entities.hpp"
#include "../domain/Result.hpp"
#include "../ports/IRepositories.hpp"
#include "DaySchedule.hpp"
#include "RecommendationServices.hpp"

namespace Olkha {

struct CreatedReservation {
    int id = 0;
    QString bookingCode;
    int tableId = 0;
    QString tableCode;
};

class ReservationService {
public:
    ReservationService(const ITableRepository& tableRepo,
                       const IDishRepository& dishRepo,
                       IReservationRepository& reservationRepo,
                       IWaitlistRepository& waitlistRepo,
                       const AvailabilityService& availability,
                       const TableRecommender& tableRecommender,
                       IGuestRepository* guestRepo = nullptr);

    [[nodiscard]] Result<CreatedReservation> createReservation(const ReservationInfo& draft);

    [[nodiscard]] StatusResult changeStatus(int reservationId, ReservationStatus newStatus);

    [[nodiscard]] StatusResult restoreCancelled(int reservationId, ReservationStatus previousStatus);

    [[nodiscard]] StatusResult markNoShow(int reservationId);

    [[nodiscard]] StatusResult reschedule(int reservationId,
                                          int newTableId,
                                          const QDate& newDate,
                                          int newStartMinutes,
                                          int newDurationMinutes);

    [[nodiscard]] StatusResult updateComment(int reservationId, const QString& newComment);

    [[nodiscard]] StatusResult updatePreorder(int reservationId, const std::vector<PreorderItem>& items);

    [[nodiscard]] Result<CreatedReservation> seatFromWaitlist(int waitlistId, int preferredTableId = 0);

private:
    const ITableRepository& tableRepo_;
    const IDishRepository& dishRepo_;
    IReservationRepository& reservationRepo_;
    IWaitlistRepository& waitlistRepo_;
    const AvailabilityService& availability_;
    const TableRecommender& tableRecommender_;
    IGuestRepository* guestRepo_ = nullptr;
};

} // namespace Olkha

#endif // OLKHA_CORE_SERVICES_RESERVATION_SERVICE_HPP
