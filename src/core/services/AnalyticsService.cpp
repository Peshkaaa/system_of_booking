#include "AnalyticsService.hpp"
#include "PricingService.hpp"
#include <QMap>
#include <algorithm>

namespace Olkha {

static QString htmlEscape(const QString& s) {
    QString out = s;
    out.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
    out.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
    out.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
    out.replace(QLatin1Char('"'), QStringLiteral("&quot;"));
    return out;
}

static QString csvEscape(const QString& s) {
    QString clean = s;
    clean.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    clean.replace(QLatin1Char('\r'), QLatin1Char(' '));
    clean.replace(QLatin1Char('\n'), QLatin1Char(' '));
    return QString("\"%1\"").arg(clean);
}

AnalyticsService::AnalyticsService(const IWaitlistRepository& waitlistRepo,
                                   const IReviewRepository& reviewRepo)
    : waitlistRepo_(waitlistRepo)
    , reviewRepo_(reviewRepo) {}

DailyAnalyticsSummary AnalyticsService::computeDailySummary(
    const DaySchedule& schedule,
    int activeMinutes,
    int activeDurationMinutes,
    const std::vector<TableInfo>& allTablesIncludingInactive) const {

    DailyAnalyticsSummary summary;
    summary.date = schedule.date();
    summary.periodEndDate = schedule.date();
    summary.periodDays = 1;
    summary.totalTables = static_cast<int>(schedule.tables().size());

    // Статус столов в выбранный момент времени
    for (const auto& t : schedule.tables()) {
        const auto occ = schedule.occupancyStatus(t.id, activeMinutes, activeDurationMinutes);
        if (occ == TableOccupancy::Free)   ++summary.freeNowTables;
        if (occ == TableOccupancy::Seated) ++summary.seatedNowTables;
    }

    // Группировка выручки по зонам (в фиксированном порядке зон)
    struct ZoneBucket {
        QString name;
        ZoneKind kind = ZoneKind::MainHall;
        Money fact;
        Money forecastExtra;
        int bookings = 0;
        int guests = 0;
    };
    QMap<int, TableInfo> tableLookup;
    for (const auto& t : allTablesIncludingInactive) {
        tableLookup[t.id] = t;
    }
    QMap<QString, ZoneBucket> zoneMap;
    QStringList zoneOrder;
    for (const auto& t : schedule.tables()) {
        tableLookup[t.id] = t;
        if (!zoneMap.contains(t.zone)) {
            zoneMap[t.zone] = ZoneBucket{t.zone, t.zoneKind, Money(0), Money(0), 0, 0};
            zoneOrder.push_back(t.zone);
        }
    }

    for (const auto& b : schedule.reservations()) {
        if (b.status == ReservationStatus::Cancelled) {
            ++summary.cancelledBookings;
            continue;
        }
        if (b.channel == BookingChannel::Online) ++summary.onlineBookings;
        else ++summary.walkInBookings;

        summary.totalGuests += b.partySize;

        const TableInfo tbl = tableLookup.value(b.tableId, schedule.tableById(b.tableId));
        const Money fact = PricingService::calculateFactBookingRevenue(b, tbl);
        const Money extra = PricingService::calculateForecastExtraRevenue(b, tbl);

        summary.factRevenue += fact;
        summary.forecastRevenue += (fact + extra);

        const QString zoneName = !tbl.zone.isEmpty() ? tbl.zone : b.tableZone;
        if (!zoneName.isEmpty()) {
            if (!zoneMap.contains(zoneName)) {
                zoneMap[zoneName] = ZoneBucket{zoneName, tbl.zoneKind, Money(0), Money(0), 0, 0};
                zoneOrder.push_back(zoneName);
            }
            auto& zb = zoneMap[zoneName];
            zb.fact += fact;
            zb.forecastExtra += extra;
            zb.bookings += 1;
            zb.guests += b.partySize;
        }
    }

    for (const auto& zName : zoneOrder) {
        const auto& zb = zoneMap[zName];
        summary.zoneRevenues.push_back(ZoneRevenuePoint{
            zb.name,
            zb.kind,
            zb.fact,
            zb.forecastExtra,
            zb.bookings,
            zb.guests
        });
    }

    summary.waitlistCount = static_cast<int>(waitlistRepo_.getWaitlistByDate(schedule.date()).size());
    summary.overallRating = reviewRepo_.getOverallAverageRating();
    summary.totalReviewsCount = reviewRepo_.getTotalReviewsCount();
    summary.hourlyLoad = schedule.hourlyOccupiedTablesCount();

    return summary;
}

DailyAnalyticsSummary AnalyticsService::computePeriodSummary(
    const std::vector<TableInfo>& tables,
    const std::vector<ReservationInfo>& reservations,
    const QDate& fromDate,
    const QDate& toDate,
    const std::vector<TableInfo>& allTablesIncludingInactive) const {

    DailyAnalyticsSummary summary;
    const QDate safeFrom = (fromDate <= toDate) ? fromDate : toDate;
    const QDate safeTo = (fromDate <= toDate) ? toDate : fromDate;
    summary.date = safeFrom;
    summary.periodEndDate = safeTo;
    summary.periodDays = std::max(1, static_cast<int>(safeFrom.daysTo(safeTo)) + 1);
    summary.totalTables = static_cast<int>(tables.size());

    struct ZoneBucket {
        QString name;
        ZoneKind kind = ZoneKind::MainHall;
        Money fact;
        Money forecastExtra;
        int bookings = 0;
        int guests = 0;
    };
    QMap<int, TableInfo> tableById;
    for (const auto& t : allTablesIncludingInactive) {
        tableById[t.id] = t;
    }
    QMap<QString, ZoneBucket> zoneMap;
    QStringList zoneOrder;
    for (const auto& t : tables) {
        tableById[t.id] = t;
        if (!zoneMap.contains(t.zone)) {
            zoneMap[t.zone] = ZoneBucket{t.zone, t.zoneKind, Money(0), Money(0), 0, 0};
            zoneOrder.push_back(t.zone);
        }
    }

    QMap<QDate, std::vector<ReservationInfo>> activeByDate;
    for (const auto& b : reservations) {
        if (b.visitDate < safeFrom || b.visitDate > safeTo) continue;
        if (b.status == ReservationStatus::Cancelled) {
            ++summary.cancelledBookings;
            continue;
        }
        if (b.channel == BookingChannel::Online) ++summary.onlineBookings;
        else ++summary.walkInBookings;

        summary.totalGuests += b.partySize;
        activeByDate[b.visitDate].push_back(b);

        const TableInfo tbl = tableById.value(b.tableId);
        const Money fact = PricingService::calculateFactBookingRevenue(b, tbl);
        const Money extra = PricingService::calculateForecastExtraRevenue(b, tbl);

        summary.factRevenue += fact;
        summary.forecastRevenue += (fact + extra);

        const QString zoneName = !tbl.zone.isEmpty() ? tbl.zone : b.tableZone;
        if (!zoneName.isEmpty()) {
            if (!zoneMap.contains(zoneName)) {
                zoneMap[zoneName] = ZoneBucket{zoneName, tbl.zoneKind, Money(0), Money(0), 0, 0};
                zoneOrder.push_back(zoneName);
            }
            auto& zb = zoneMap[zoneName];
            zb.fact += fact;
            zb.forecastExtra += extra;
            zb.bookings += 1;
            zb.guests += b.partySize;
        }
    }

    for (const auto& zName : zoneOrder) {
        const auto& zb = zoneMap[zName];
        summary.zoneRevenues.push_back(ZoneRevenuePoint{
            zb.name,
            zb.kind,
            zb.fact,
            zb.forecastExtra,
            zb.bookings,
            zb.guests
        });
    }

    // Суммарная почасовая загрузка по всем активным дням периода
    const int openM = ScheduleConfig::openMinutes();
    const int closeM = ScheduleConfig::closeMinutes();
    const int openH = openM / 60;
    const int closeH = (closeM + 59) / 60;
    const int activeDays = std::max(1, static_cast<int>(activeByDate.size()));
    const int capacityDenom = std::max(1, summary.totalTables * activeDays);

    summary.hourlyLoad.reserve(static_cast<size_t>(std::max(1, closeH - openH)));
    for (int h = openH; h < closeH; ++h) {
        const int hStart = std::max(openM, h * 60);
        const int hEnd = std::min(closeM, (h + 1) * 60);
        int occupiedTableSlots = 0;
        for (auto it = activeByDate.cbegin(); it != activeByDate.cend(); ++it) {
            const auto& dayList = it.value();
            for (const auto& t : tables) {
                bool busy = false;
                for (const auto& r : dayList) {
                    if (r.tableId != t.id) continue;
                    if (r.startMinutes < hEnd && r.endMinutes() > hStart) {
                        busy = true;
                        break;
                    }
                }
                if (busy) ++occupiedTableSlots;
            }
        }
        summary.hourlyLoad.push_back(HourlyOccupancyPoint{h, occupiedTableSlots, capacityDenom});
    }

    int wlCount = 0;
    for (const auto& w : waitlistRepo_.getAllWaitlist()) {
        if (w.visitDate >= safeFrom && w.visitDate <= safeTo) {
            ++wlCount;
        }
    }
    summary.waitlistCount = wlCount;
    summary.overallRating = reviewRepo_.getOverallAverageRating();
    summary.totalReviewsCount = reviewRepo_.getTotalReviewsCount();

    return summary;
}

QString ReportFormatter::formatReservationReceipt(
    const ReservationInfo& res,
    const TableInfo& table,
    const QString& restaurantName) {

    if (res.id == 0) {
        return QStringLiteral("Бронирование не найдено.");
    }

    const QString restUpper = restaurantName.trimmed().isEmpty()
        ? QStringLiteral("ОЛЬХА")
        : restaurantName.trimmed().toUpper();

    QString out;
    out += QStringLiteral("========================================================\n");
    out += QString("        КВИТАНЦИЯ БРОНИРОВАНИЯ • РЕСТОРАН «%1»\n").arg(restUpper);
    out += QStringLiteral("========================================================\n");
    out += QString("Код брони:       %1 (ID: %2)\n").arg(res.bookingCode, QString::number(res.id));
    out += QString("Канал записи:    %1\n").arg(channelToRussianLabel(res.channel));
    out += QString("Статус:          %1\n").arg(statusToRussianLabel(res.status));
    out += QString("Гость:           %1\n").arg(res.guestName);
    out += QString("Телефон:         %1\n").arg(res.guestPhone);
    out += QString("Дата и время:    %1, %2 (%3)\n")
        .arg(res.visitDate.toString("yyyy-MM-dd"),
             res.intervalString(),
             ScheduleConfig::formatDuration(res.durationMinutes));
    out += QString("Столик:          #%1 [%2] — %3 (до %4 чел.)\n")
        .arg(QString::number(table.id), table.code, table.zone, QString::number(table.capacity));
    out += QString("Персон в группе: %1 | Повод: %2\n").arg(QString::number(res.partySize), res.occasion);
    out += QString("Пожелания:       %1\n").arg(res.comment.isEmpty() ? QStringLiteral("—") : res.comment);

    if (table.minDeposit.isPositive()) {
        out += QString("Мин. депозит:    %1\n").arg(table.minDeposit.format());
    }

    const Money factTotal = PricingService::calculateFactBookingRevenue(res, table);
    if (!res.preorder.empty()) {
        out += QStringLiteral("--------------------------------------------------------\n"
                              "Предзаказ по меню:\n");
        for (const auto& item : res.preorder) {
            out += QString("  • %1 ×%2 = %3\n")
                .arg(item.dishName, QString::number(item.quantity), item.lineTotal().format());
        }
        const Money raw = PricingService::calculateRawPreorderSubtotal(res.preorder);
        const int discPct = PricingService::activeOnlineDiscountPercent();
        const Money discounted = PricingService::calculatePreorderTotal(res.preorder, res.channel, discPct);
        if (res.channel == BookingChannel::Online && discPct > 0) {
            out += QString("Сумма без скидки: %1\n").arg(raw.format());
            out += QString("Предзаказ со скидкой %1%: %2\n").arg(QString::number(discPct), discounted.format());
        } else {
            out += QString("Сумма предзаказа: %1\n").arg(discounted.format());
        }
    }
    if (res.status != ReservationStatus::Cancelled && (table.minDeposit.isPositive() || !res.preorder.empty())) {
        out += QString("ИТОГО (к зачёту визита): %1\n").arg(factTotal.format());
    }
    out += QStringLiteral("========================================================\n");
    return out;
}

QString ReportFormatter::formatReservationReceiptCsv(
    const ReservationInfo& res,
    const TableInfo& table) {
    if (res.id == 0) return QString{};
    QString csv = QStringLiteral("Поле;Значение\n");
    csv += QString("Код брони;%1\n").arg(csvEscape(res.bookingCode));
    csv += QString("Канал;%1\n").arg(csvEscape(channelToRussianLabel(res.channel)));
    csv += QString("Статус;%1\n").arg(csvEscape(statusToRussianLabel(res.status)));
    csv += QString("Гость;%1\n").arg(csvEscape(res.guestName));
    csv += QString("Телефон;%1\n").arg(csvEscape(res.guestPhone));
    csv += QString("Дата;%1\n").arg(csvEscape(res.visitDate.toString("yyyy-MM-dd")));
    csv += QString("Время;%1\n").arg(csvEscape(res.intervalString()));
    csv += QString("Стол;%1\n").arg(csvEscape(QString("#%1 [%2] (%3)").arg(QString::number(table.id), table.code, table.zone)));
    csv += QString("Персон;%1\n").arg(res.partySize);
    csv += QString("Повод;%1\n").arg(csvEscape(res.occasion));
    csv += QString("Пожелания;%1\n").arg(csvEscape(res.comment));
    if (table.minDeposit.isPositive()) {
        csv += QString("Мин. депозит;%1\n").arg(csvEscape(table.minDeposit.format()));
    }
    const Money factTotal = PricingService::calculateFactBookingRevenue(res, table);
    if (!res.preorder.empty()) {
        csv += QStringLiteral("\nБлюдо;Количество;Цена за ед.;Сумма\n");
        for (const auto& item : res.preorder) {
            csv += QString("%1;%2;%3;%4\n")
                .arg(csvEscape(item.dishName),
                     QString::number(item.quantity),
                     csvEscape(item.unitPrice.format()),
                     csvEscape(item.lineTotal().format()));
        }
        const int discPct = PricingService::activeOnlineDiscountPercent();
        if (res.channel == BookingChannel::Online && discPct > 0) {
            const Money discAmt = PricingService::calculateDiscountAmount(res.preorder, res.channel, discPct);
            csv += QString("Скидка онлайн (%1%);;;%2\n").arg(QString::number(discPct), csvEscape(QStringLiteral("-") + discAmt.format()));
        }
    }
    csv += QString("ИТОГО (к зачёту);;;%1\n").arg(csvEscape(factTotal.format()));
    return csv;
}

QString ReportFormatter::formatReservationReceiptHtml(
    const ReservationInfo& res,
    const TableInfo& table,
    const QString& restaurantName) {
    if (res.id == 0) return QStringLiteral("<p>Бронирование не найдено.</p>");
    const QString rName = htmlEscape(restaurantName.trimmed().isEmpty() ? QStringLiteral("Ольха") : restaurantName.trimmed());
    const Money factTotal = PricingService::calculateFactBookingRevenue(res, table);
    const Money preTotal = PricingService::calculatePreorderTotal(res.preorder, res.channel);
    const int discPct = PricingService::activeOnlineDiscountPercent();

    QString itemsHtml;
    if (!res.preorder.empty()) {
        itemsHtml += QStringLiteral("<h3>Предзаказ по меню</h3><table><thead><tr><th>Блюдо</th><th>Кол-во</th><th>Цена</th><th>Сумма</th></tr></thead><tbody>");
        for (const auto& item : res.preorder) {
            itemsHtml += QString("<tr><td>%1</td><td>%2</td><td>%3</td><td><b>%4</b></td></tr>")
                .arg(htmlEscape(item.dishName),
                     QString::number(item.quantity),
                     htmlEscape(item.unitPrice.format()),
                     htmlEscape(item.lineTotal().format()));
        }
        if (res.channel == BookingChannel::Online && discPct > 0) {
            const Money discAmt = PricingService::calculateDiscountAmount(res.preorder, res.channel, discPct);
            itemsHtml += QString("<tr><td colspan=\"3\">Скидка онлайн-предзаказа (−%1%)</td><td>−%2</td></tr>")
                .arg(QString::number(discPct), htmlEscape(discAmt.format()));
        }
        if (table.minDeposit.isPositive() && table.minDeposit > preTotal && res.status != ReservationStatus::Cancelled) {
            itemsHtml += QString("<tr><td colspan=\"3\">Минимальный депозит стола</td><td>%1</td></tr>")
                .arg(htmlEscape(table.minDeposit.format()));
        }
        itemsHtml += QString("</tbody><tfoot><tr><td colspan=\"3\"><b>ИТОГО (к зачёту визита)</b></td><td><b>%1</b></td></tr></tfoot></table>")
            .arg(htmlEscape(factTotal.format()));
    } else if (table.minDeposit.isPositive()) {
        itemsHtml += QString("<h3>Условия посадки</h3><table><tr><th>Минимальный депозит стола</th><td><b>%1</b></td></tr>"
                             "<tr><th>ИТОГО (к зачёту визита)</th><td><b>%2</b></td></tr></table>")
            .arg(htmlEscape(table.minDeposit.format()), htmlEscape(factTotal.format()));
    }

    return QString(
        "<!DOCTYPE html><html lang=\"ru\"><head><meta charset=\"UTF-8\">"
        "<title>Квитанция %1 — %2</title>"
        "<style>"
        "body{font-family:'Segoe UI',sans-serif;max-width:680px;margin:28px auto;color:#221F1B;line-height:1.5;}"
        ".card{border:1px solid #C5B9A8;border-radius:12px;padding:24px;background:#FAF7F2;}"
        "h1{margin:0 0 4px 0;color:#C06231;font-size:22px;} .sub{color:#5C544B;font-size:13px;margin-bottom:18px;}"
        "table{width:100%;border-collapse:collapse;margin-top:12px;}"
        "th,td{border-bottom:1px solid #DED5C8;padding:8px 10px;text-align:left;font-size:13px;}"
        "th{background:#EFE8DD;}"
        "</style></head><body><div class=\"card\">"
        "<h1>Квитанция бронирования %1</h1>"
        "<div class=\"sub\">Ресторан «%2» • Дата визита: %3 (%4)</div>"
        "<table>"
        "<tr><th>Гость</th><td>%5 (%6)</td></tr>"
        "<tr><th>Столик и зона</th><td>#%7 [%8] — %9 (до %10 чел.)</td></tr>"
        "<tr><th>Персон / Повод</th><td>%11 чел. • %12</td></tr>"
        "<tr><th>Канал / Статус</th><td>%13 • %14</td></tr>"
        "<tr><th>Пожелания</th><td>%15</td></tr>"
        "</table>%16</div></body></html>")
        .arg(htmlEscape(res.bookingCode),
             rName,
             htmlEscape(res.visitDate.toString("yyyy-MM-dd")),
             htmlEscape(res.intervalString()),
             htmlEscape(res.guestName),
             htmlEscape(res.guestPhone),
             QString::number(table.id),
             htmlEscape(table.code),
             htmlEscape(table.zone),
             QString::number(table.capacity),
             QString::number(res.partySize),
             htmlEscape(res.occasion),
             htmlEscape(channelToRussianLabel(res.channel)),
             htmlEscape(statusToRussianLabel(res.status)),
             htmlEscape(res.comment.isEmpty() ? QStringLiteral("—") : res.comment),
             itemsHtml);
}

QString ReportFormatter::formatDailyAnalyticsReport(
    const DailyAnalyticsSummary& summary,
    const QString& restaurantName) {
    const QString restUpper = restaurantName.trimmed().isEmpty()
        ? QStringLiteral("ОЛЬХА")
        : restaurantName.trimmed().toUpper();

    QString report;
    report += QStringLiteral("========================================================\n");
    report += QString("        АНАЛИТИЧЕСКИЙ ОТЧЁТ • РЕСТОРАН «%1»\n").arg(restUpper);
    report += QString("   Период отчёта: %1 | Валюта: %2\n").arg(summary.periodLabel(), Money::defaultCurrency());
    report += QStringLiteral("========================================================\n");
    report += QString("Активных броней:         %1 (Онлайн: %2 | Walk-in: %3 | Отменено: %4)\n")
        .arg(QString::number(summary.onlineBookings + summary.walkInBookings),
             QString::number(summary.onlineBookings),
             QString::number(summary.walkInBookings),
             QString::number(summary.cancelledBookings));
    report += QString("Ожидаемое число гостей:  %1 чел. | Лист ожидания: %2\n")
        .arg(QString::number(summary.totalGuests),
             TextUtils::formatCountRu(summary.waitlistCount,
                                      QStringLiteral("группа"),
                                      QStringLiteral("группы"),
                                      QStringLiteral("групп")));
    report += QString("Выручка (факт):          %1 (предзаказы и депозиты)\n").arg(summary.factRevenue.format());
    report += QString("Прогноз с учётом ср.чека:%1\n").arg(summary.forecastRevenue.format());
    report += QString("Средний рейтинг:         %1 / 5.0 (всего отзывов: %2)\n")
        .arg(QString::number(summary.overallRating, 'f', 2), QString::number(summary.totalReviewsCount));
    report += QStringLiteral("--------------------------------------------------------\n"
                             "Выручка по зонам зала:\n");

    for (const auto& zr : summary.zoneRevenues) {
        report += QString("  • %1: факт %2 | с прогнозом %3 (%4 брон., %5 чел.)\n")
            .arg(zr.zoneName, zr.factRevenue.format(), zr.totalExpected().format(),
                 QString::number(zr.bookingsCount), QString::number(zr.guestsCount));
    }

    report += QStringLiteral("--------------------------------------------------------\n"
                             "Почасовая загрузка столов:\n");

    for (const auto& pt : summary.hourlyLoad) {
        const int denom = std::max(1, pt.totalTables);
        const int pct = pt.occupiedTables * 100 / denom;
        report += QString("  %1 — занято %2 из %3 (%4%)\n")
            .arg(ScheduleConfig::formatMinutes(pt.hour * 60, true),
                 QString::number(pt.occupiedTables),
                 QString::number(denom),
                 QString::number(pct));
    }
    report += QStringLiteral("========================================================\n");
    return report;
}

QString ReportFormatter::formatDailyAnalyticsReportCsv(
    const DailyAnalyticsSummary& summary,
    const std::vector<ReservationInfo>& reservations) {
    QString csv = QStringLiteral("Показатель;Значение\n");
    csv += QString("Период отчёта;%1\n").arg(csvEscape(summary.periodLabel()));
    csv += QString("Активных броней;%1\n").arg(summary.onlineBookings + summary.walkInBookings);
    csv += QString("Онлайн-броней;%1\n").arg(summary.onlineBookings);
    csv += QString("Walk-in посадок;%1\n").arg(summary.walkInBookings);
    csv += QString("Отмен;%1\n").arg(summary.cancelledBookings);
    csv += QString("Ожидается гостей;%1\n").arg(summary.totalGuests);
    csv += QString("Выручка (факт);%1\n").arg(csvEscape(summary.factRevenue.format()));
    csv += QString("Прогноз выручки;%1\n").arg(csvEscape(summary.forecastRevenue.format()));

    csv += QStringLiteral("\nЗона зала;Броней;Гостей;Факт;С прогнозом\n");
    for (const auto& zr : summary.zoneRevenues) {
        csv += QString("%1;%2;%3;%4;%5\n")
            .arg(csvEscape(zr.zoneName),
                 QString::number(zr.bookingsCount),
                 QString::number(zr.guestsCount),
                 csvEscape(zr.factRevenue.format()),
                 csvEscape(zr.totalExpected().format()));
    }

    if (!reservations.empty()) {
        csv += QStringLiteral("\nКод брони;Время;Стол;Гость;Телефон;Персон;Канал;Статус;Повод\n");
        for (const auto& r : reservations) {
            csv += QString("%1;%2;%3;%4;%5;%6;%7;%8;%9\n")
                .arg(csvEscape(r.bookingCode),
                     csvEscape(r.intervalString()),
                     csvEscape(r.tableCode),
                     csvEscape(r.guestName),
                     csvEscape(r.guestPhone),
                     QString::number(r.partySize),
                     csvEscape(channelToRussianLabel(r.channel)),
                     csvEscape(statusToRussianLabel(r.status)),
                     csvEscape(r.occasion));
        }
    }
    return csv;
}

QString ReportFormatter::formatDailyAnalyticsReportHtml(
    const DailyAnalyticsSummary& summary,
    const QString& restaurantName) {
    const QString rName = htmlEscape(restaurantName.trimmed().isEmpty() ? QStringLiteral("Ольха") : restaurantName.trimmed());

    QString zonesRows;
    for (const auto& zr : summary.zoneRevenues) {
        zonesRows += QString("<tr><td>%1</td><td>%2</td><td>%3</td><td>%4</td><td><b>%5</b></td></tr>")
            .arg(htmlEscape(zr.zoneName),
                 QString::number(zr.bookingsCount),
                 QString::number(zr.guestsCount),
                 htmlEscape(zr.factRevenue.format()),
                 htmlEscape(zr.totalExpected().format()));
    }

    QString hoursRows;
    for (const auto& pt : summary.hourlyLoad) {
        const int denom = std::max(1, pt.totalTables);
        const int pct = pt.occupiedTables * 100 / denom;
        hoursRows += QString("<tr><td>%1</td><td>%2 из %3</td><td>%4%</td></tr>")
            .arg(htmlEscape(ScheduleConfig::formatMinutes(pt.hour * 60, true)),
                 QString::number(pt.occupiedTables),
                 QString::number(denom),
                 QString::number(pct));
    }

    return QString(
        "<!DOCTYPE html><html lang=\"ru\"><head><meta charset=\"UTF-8\">"
        "<title>Отчёт за %1 — «%2»</title>"
        "<style>"
        "body{font-family:'Segoe UI',sans-serif;max-width:780px;margin:28px auto;color:#221F1B;line-height:1.5;}"
        ".card{border:1px solid #C5B9A8;border-radius:12px;padding:24px;background:#FAF7F2;}"
        "h1{margin:0 0 4px 0;color:#C06231;font-size:22px;} h2{font-size:16px;margin-top:20px;color:#5C544B;}"
        ".kpis{display:grid;grid-template-columns:repeat(4,1fr);gap:10px;margin:16px 0;}"
        ".kpi{background:#fff;border:1px solid #DED5C8;border-radius:8px;padding:10px;}"
        ".kpi b{display:block;font-size:16px;color:#221F1B;}"
        "table{width:100%;border-collapse:collapse;margin-top:8px;}"
        "th,td{border-bottom:1px solid #DED5C8;padding:7px 10px;text-align:left;font-size:13px;}"
        "th{background:#EFE8DD;}"
        "</style></head><body><div class=\"card\">"
        "<h1>Аналитический отчёт ресторана «%2»</h1>"
        "<div>Период: <b>%1</b> • Рейтинг: <b>%3 / 5.0</b> (отзывов: %4)</div>"
        "<div class=\"kpis\">"
        "<div class=\"kpi\">Активных броней<b>%5</b></div>"
        "<div class=\"kpi\">Гостей за период<b>%6 чел.</b></div>"
        "<div class=\"kpi\">Выручка (факт)<b>%7</b></div>"
        "<div class=\"kpi\">Прогноз выручки<b>%8</b></div>"
        "</div>"
        "<h2>Выручка по зонам зала</h2>"
        "<table><thead><tr><th>Зона</th><th>Броней</th><th>Гостей</th><th>Факт</th><th>С прогнозом</th></tr></thead><tbody>%9</tbody></table>"
        "<h2>Почасовая загрузка столов</h2>"
        "<table><thead><tr><th>Час</th><th>Занято столов</th><th>Загрузка</th></tr></thead><tbody>%10</tbody></table>"
        "</div></body></html>")
        .arg(htmlEscape(summary.periodLabel()),
             rName,
             QString::number(summary.overallRating, 'f', 2),
             QString::number(summary.totalReviewsCount),
             QString::number(summary.onlineBookings + summary.walkInBookings),
             QString::number(summary.totalGuests),
             htmlEscape(summary.factRevenue.format()),
             htmlEscape(summary.forecastRevenue.format()),
             zonesRows,
             hoursRows);
}

} // namespace Olkha
