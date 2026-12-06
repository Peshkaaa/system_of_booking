#ifndef OLKHA_CORE_SERVICES_PRICING_SERVICE_HPP
#define OLKHA_CORE_SERVICES_PRICING_SERVICE_HPP

#include "../domain/Entities.hpp"
#include <algorithm>
#include <vector>

namespace Olkha {

class PricingService {
public:
    static constexpr int ONLINE_DISCOUNT_PERCENT = 5;
    static constexpr qint64 AVG_CHECK_PER_GUEST_MINOR = 4500; // 45,00 BYN по умолчанию

    [[nodiscard]] static int activeOnlineDiscountPercent() noexcept {
        return runtimeOnlineDiscountRef();
    }

    [[nodiscard]] static qint64 activeAvgCheckMinor() noexcept {
        return runtimeAvgCheckRef();
    }

    static void setRuntimeParameters(int onlineDiscountPct, qint64 avgCheckMinor) noexcept {
        runtimeOnlineDiscountRef() = std::clamp(onlineDiscountPct, 0, 50);
        runtimeAvgCheckRef() = std::max<qint64>(0, avgCheckMinor);
    }

    static void resetRuntimeParameters() noexcept {
        runtimeOnlineDiscountRef() = ONLINE_DISCOUNT_PERCENT;
        runtimeAvgCheckRef() = AVG_CHECK_PER_GUEST_MINOR;
    }

    [[nodiscard]] static Money calculateRawPreorderSubtotal(const std::vector<PreorderItem>& items) noexcept {
        Money sum;
        for (const auto& item : items) {
            if (item.quantity > 0) {
                sum += item.unitPrice * item.quantity;
            }
        }
        return sum;
    }

    [[nodiscard]] static Money calculatePreorderTotal(const std::vector<PreorderItem>& items,
                                                      BookingChannel channel,
                                                      int onlineDiscountPct = -1) noexcept {
        const Money raw = calculateRawPreorderSubtotal(items);
        const int effDiscount = onlineDiscountPct >= 0 ? onlineDiscountPct : activeOnlineDiscountPercent();
        if (channel == BookingChannel::Online) {
            return raw.withDiscountPercent(effDiscount);
        }
        return raw;
    }

    [[nodiscard]] static Money calculateDiscountAmount(const std::vector<PreorderItem>& items,
                                                       BookingChannel channel,
                                                       int onlineDiscountPct = -1) noexcept {
        const Money raw = calculateRawPreorderSubtotal(items);
        const Money discounted = calculatePreorderTotal(items, channel, onlineDiscountPct);
        return raw - discounted;
    }

    [[nodiscard]] static Money calculateFactBookingRevenue(const ReservationInfo& res,
                                                           const TableInfo& table) noexcept {
        if (res.status == ReservationStatus::Cancelled) {
            return Money(0);
        }
        const Money pre = calculatePreorderTotal(res.preorder, res.channel);
        return pre >= table.minDeposit ? pre : table.minDeposit;
    }

    [[nodiscard]] static Money calculateForecastExtraRevenue(const ReservationInfo& res,
                                                             const TableInfo& table) noexcept {
        if (res.status == ReservationStatus::Cancelled) {
            return Money(0);
        }
        const Money fact = calculateFactBookingRevenue(res, table);
        if (fact.isPositive()) {
            return Money(0);
        }
        return Money::fromMinor(activeAvgCheckMinor() * std::max(1, res.partySize));
    }

private:
    static int& runtimeOnlineDiscountRef() noexcept {
        static int val = ONLINE_DISCOUNT_PERCENT;
        return val;
    }

    static qint64& runtimeAvgCheckRef() noexcept {
        static qint64 val = AVG_CHECK_PER_GUEST_MINOR;
        return val;
    }
};

} // namespace Olkha

#endif // OLKHA_CORE_SERVICES_PRICING_SERVICE_HPP
