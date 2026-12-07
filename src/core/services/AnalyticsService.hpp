#ifndef OLKHA_CORE_SERVICES_ANALYTICS_SERVICE_HPP
#define OLKHA_CORE_SERVICES_ANALYTICS_SERVICE_HPP

#include "../domain/Entities.hpp"
#include "../ports/IRepositories.hpp"
#include "DaySchedule.hpp"

namespace Olkha {

class AnalyticsService {
public:
    AnalyticsService(const IWaitlistRepository& waitlistRepo,
                     const IReviewRepository& reviewRepo);

    [[nodiscard]] DailyAnalyticsSummary computeDailySummary(
        const DaySchedule& schedule,
        int activeMinutes,
        int activeDurationMinutes,
        const std::vector<TableInfo>& allTablesIncludingInactive = {}) const;

    [[nodiscard]] DailyAnalyticsSummary computePeriodSummary(
        const std::vector<TableInfo>& tables,
        const std::vector<ReservationInfo>& reservations,
        const QDate& fromDate,
        const QDate& toDate,
        const std::vector<TableInfo>& allTablesIncludingInactive = {}) const;

private:
    const IWaitlistRepository& waitlistRepo_;
    const IReviewRepository& reviewRepo_;
};

class ReportFormatter {
public:
    [[nodiscard]] static QString formatReservationReceipt(
        const ReservationInfo& res,
        const TableInfo& table,
        const QString& restaurantName = QStringLiteral("Ольха"));

    [[nodiscard]] static QString formatReservationReceiptCsv(
        const ReservationInfo& res,
        const TableInfo& table);

    [[nodiscard]] static QString formatReservationReceiptHtml(
        const ReservationInfo& res,
        const TableInfo& table,
        const QString& restaurantName = QStringLiteral("Ольха"));

    [[nodiscard]] static QString formatDailyAnalyticsReport(
        const DailyAnalyticsSummary& summary,
        const QString& restaurantName = QStringLiteral("Ольха"));

    [[nodiscard]] static QString formatDailyAnalyticsReportCsv(
        const DailyAnalyticsSummary& summary,
        const std::vector<ReservationInfo>& reservations = {});

    [[nodiscard]] static QString formatDailyAnalyticsReportHtml(
        const DailyAnalyticsSummary& summary,
        const QString& restaurantName = QStringLiteral("Ольха"));
};

} // namespace Olkha

#endif // OLKHA_CORE_SERVICES_ANALYTICS_SERVICE_HPP
