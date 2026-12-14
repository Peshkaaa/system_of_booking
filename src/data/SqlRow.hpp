#ifndef OLKHA_DATA_SQL_ROW_HPP
#define OLKHA_DATA_SQL_ROW_HPP

#include "core/domain/Entities.hpp"
#include <QSqlQuery>
#include <QVariant>

namespace Olkha::SqlRow {

[[nodiscard]] inline TableInfo mapTable(const QSqlQuery& q) {
    // SELECT t.id, t.code, t.zone_id, z.name, z.kind, t.capacity, t.grid_x, t.grid_y,
    //        t.plan_x, t.plan_y, t.width_ratio, t.height_ratio, t.shape, t.has_outlet,
    //        t.is_quiet, t.has_sofa, t.near_window, t.min_deposit_minor, t.description, t.is_active
    TableInfo t;
    t.id = q.value(0).toInt();
    t.code = q.value(1).toString();
    t.zoneId = q.value(2).toInt();
    t.zone = q.value(3).toString();
    t.zoneKind = zoneKindFromDbString(q.value(4).toString());
    t.capacity = q.value(5).toInt();
    t.gridX = q.value(6).toInt();
    t.gridY = q.value(7).toInt();
    t.planX = q.value(8).toDouble();
    t.planY = q.value(9).toDouble();
    t.widthRatio = q.value(10).toDouble();
    t.heightRatio = q.value(11).toDouble();
    t.shape = q.value(12).toString();
    t.hasOutlet = q.value(13).toInt() != 0;
    t.isQuiet = q.value(14).toInt() != 0;
    t.hasSofa = q.value(15).toInt() != 0;
    t.nearWindow = q.value(16).toInt() != 0;
    t.minDeposit = Money::fromMinor(q.value(17).toLongLong());
    t.description = q.value(18).toString();
    t.isActive = q.value(19).toInt() != 0;
    return t;
}

[[nodiscard]] inline DishInfo mapDish(const QSqlQuery& q) {
    // SELECT d.id, d.category_id, c.name, c.course, d.name, d.price_minor,
    //        d.weight_g, d.kcal, d.prep_min, d.description, d.is_active, COALESCE(d.image_path, '')
    DishInfo d;
    d.id = q.value(0).toInt();
    d.categoryId = q.value(1).toInt();
    d.category = q.value(2).toString();
    const QString courseDb = q.value(3).toString().trimmed().toLower();
    if (courseDb == QLatin1String("starter"))      d.course = Course::Starter;
    else if (courseDb == QLatin1String("soup"))    d.course = Course::Soup;
    else if (courseDb == QLatin1String("main"))    d.course = Course::Main;
    else if (courseDb == QLatin1String("dessert")) d.course = Course::Dessert;
    else if (courseDb == QLatin1String("drink"))   d.course = Course::Drink;
    else                                           d.course = courseFromCategoryName(d.category);
    d.name = q.value(4).toString();
    d.price = Money::fromMinor(q.value(5).toLongLong());
    d.weightGrams = q.value(6).toInt();
    d.calories = q.value(7).toInt();
    d.prepTimeMin = q.value(8).toInt();
    d.description = q.value(9).toString();
    d.isActive = q.value(10).toInt() != 0;
    d.imagePath = q.value(11).toString();
    return d;
}

[[nodiscard]] inline ReservationInfo mapReservation(const QSqlQuery& q) {
    // SELECT r.id, r.booking_code, COALESCE(r.guest_id, 0), r.guest_name, r.guest_phone,
    //        r.table_id, t.code, z.name, r.visit_date, r.start_minutes,
    //        r.duration_minutes, r.party_size, r.channel, r.status, r.occasion, r.comment
    ReservationInfo r;
    r.id = q.value(0).toInt();
    r.bookingCode = q.value(1).toString();
    r.guestId = q.value(2).toInt();
    r.guestName = q.value(3).toString();
    r.guestPhone = q.value(4).toString();
    r.tableId = q.value(5).toInt();
    r.tableCode = q.value(6).toString();
    r.tableZone = q.value(7).toString();
    r.visitDate = QDate::fromString(q.value(8).toString(), "yyyy-MM-dd");
    r.startMinutes = q.value(9).toInt();
    r.durationMinutes = q.value(10).toInt();
    r.partySize = q.value(11).toInt();
    r.channel = channelFromDbString(q.value(12).toString());
    r.status = statusFromDbString(q.value(13).toString());
    r.occasion = q.value(14).toString();
    r.comment = q.value(15).toString();
    return r;
}

[[nodiscard]] inline WaitlistInfo mapWaitlist(const QSqlQuery& q) {
    // SELECT id, guest_name, guest_phone, visit_date, preferred_minutes, party_size, comment
    WaitlistInfo w;
    w.id = q.value(0).toInt();
    w.guestName = q.value(1).toString();
    w.guestPhone = q.value(2).toString();
    w.visitDate = QDate::fromString(q.value(3).toString(), "yyyy-MM-dd");
    w.preferredMinutes = q.value(4).toInt();
    w.partySize = q.value(5).toInt();
    w.comment = q.value(6).toString();
    return w;
}

[[nodiscard]] inline ReviewInfo mapReview(const QSqlQuery& q) {
    // SELECT rev.id, rev.author_name, rev.review_date, rev.rating,
    //        COALESCE(rev.table_id, 0), COALESCE(t.code, ''),
    //        COALESCE(rev.dish_id, 0), COALESCE(d.name, ''),
    //        rev.comment, rev.manager_reply
    ReviewInfo r;
    r.id = q.value(0).toInt();
    r.authorName = q.value(1).toString();
    r.reviewDate = QDate::fromString(q.value(2).toString(), "yyyy-MM-dd");
    r.rating = q.value(3).toInt();
    r.tableId = q.value(4).toInt();
    r.tableCode = q.value(5).toString();
    r.dishId = q.value(6).toInt();
    r.dishName = q.value(7).toString();
    r.comment = q.value(8).toString();
    r.managerReply = q.value(9).toString();
    return r;
}

} // namespace Olkha::SqlRow

#endif // OLKHA_DATA_SQL_ROW_HPP
