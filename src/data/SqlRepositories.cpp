#include "SqlRepositories.hpp"
#include "SqlRow.hpp"
#include "core/services/PricingService.hpp"
#include <QMetaType>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QUuid>
#include <QVariant>
#include <algorithm>

namespace Olkha {

static QString nonNullStr(const QString& s) {
    const QString t = s.trimmed();
    return t.isEmpty() ? QStringLiteral("") : t;
}

// ============================================================================
// SqlTableRepository
// ============================================================================

SqlTableRepository::SqlTableRepository(Database& db) : db_(db) {}

void SqlTableRepository::applyProportionalSize(TableInfo& t) {
    if (t.shape == QLatin1String("bar")) {
        t.widthRatio = 0.141;
        t.heightRatio = 0.163;
    } else if (t.shape == QLatin1String("round")) {
        t.widthRatio = (t.capacity <= 2) ? 0.132 : 0.138;
        t.heightRatio = (t.capacity <= 2) ? 0.211 : 0.220;
    } else if (t.shape == QLatin1String("booth")) {
        t.widthRatio = (t.capacity >= 8) ? 0.213 : 0.180;
        t.heightRatio = (t.capacity >= 8) ? 0.194 : 0.186;
    } else {
        t.widthRatio = (t.capacity >= 6) ? 0.195 : ((t.capacity <= 2) ? 0.145 : 0.171);
        t.heightRatio = (t.capacity >= 6) ? 0.190 : 0.183;
    }
}

int SqlTableRepository::ensureZoneId(const QString& zoneName, int fallbackZoneId) {
    const QString clean = zoneName.trimmed();
    if (!clean.isEmpty()) {
        QSqlQuery q(db_.connection());
        q.prepare(QStringLiteral("SELECT id FROM zones WHERE name = ? LIMIT 1"));
        q.addBindValue(clean);
        if (q.exec() && q.next()) {
            return q.value(0).toInt();
        }

        // Создаём запрошенную зону автоматически (важно при работе с чистой БД и смене зоны стола)
        QString kindStr = QStringLiteral("main_hall");
        if (clean.contains(QStringLiteral("окн"), Qt::CaseInsensitive))        kindStr = QStringLiteral("window");
        else if (clean.contains(QStringLiteral("террас"), Qt::CaseInsensitive)) kindStr = QStringLiteral("terrace");
        else if (clean.contains(QStringLiteral("бар"), Qt::CaseInsensitive))    kindStr = QStringLiteral("bar");
        else if (clean.contains(QStringLiteral("vip"), Qt::CaseInsensitive))    kindStr = QStringLiteral("vip");

        QSqlQuery ins(db_.connection());
        ins.prepare(QStringLiteral("INSERT INTO zones (name, kind, sort_order) VALUES (?, ?, 10)"));
        ins.addBindValue(clean);
        ins.addBindValue(kindStr);
        if (ins.exec()) {
            return ins.lastInsertId().toInt();
        }
    }

    if (fallbackZoneId > 0) {
        QSqlQuery fb(db_.connection());
        fb.prepare(QStringLiteral("SELECT id FROM zones WHERE id = ? LIMIT 1"));
        fb.addBindValue(fallbackZoneId);
        if (fb.exec() && fb.next()) {
            return fb.value(0).toInt();
        }
    }

    QSqlQuery anyZ(db_.connection());
    if (anyZ.exec(QStringLiteral("SELECT id FROM zones ORDER BY id ASC LIMIT 1")) && anyZ.next()) {
        return anyZ.value(0).toInt();
    }

    QSqlQuery insDef(db_.connection());
    insDef.prepare(QStringLiteral("INSERT INTO zones (name, kind, sort_order) VALUES (?, 'main_hall', 10)"));
    insDef.addBindValue(QStringLiteral("Основной зал"));
    if (insDef.exec()) {
        return insDef.lastInsertId().toInt();
    }
    return fallbackZoneId > 0 ? fallbackZoneId : 3;
}

std::vector<TableInfo> SqlTableRepository::getAllTables() const {
    std::vector<TableInfo> list;
    QSqlQuery q(db_.connection());
    if (q.exec(QStringLiteral(
            "SELECT t.id, t.code, t.zone_id, z.name, z.kind, t.capacity, t.grid_x, t.grid_y, "
            "       t.plan_x, t.plan_y, t.width_ratio, t.height_ratio, t.shape, t.has_outlet, "
            "       t.is_quiet, t.has_sofa, t.near_window, t.min_deposit_minor, t.description, t.is_active "
            "FROM dining_tables t JOIN zones z ON t.zone_id = z.id "
            "WHERE t.is_active = 1 "
            "ORDER BY t.id ASC"))) {
        while (q.next()) {
            list.push_back(SqlRow::mapTable(q));
        }
    }
    return list;
}

std::vector<TableInfo> SqlTableRepository::getAllTablesIncludingInactive() const {
    std::vector<TableInfo> list;
    QSqlQuery q(db_.connection());
    if (q.exec(QStringLiteral(
            "SELECT t.id, t.code, t.zone_id, z.name, z.kind, t.capacity, t.grid_x, t.grid_y, "
            "       t.plan_x, t.plan_y, t.width_ratio, t.height_ratio, t.shape, t.has_outlet, "
            "       t.is_quiet, t.has_sofa, t.near_window, t.min_deposit_minor, t.description, t.is_active "
            "FROM dining_tables t JOIN zones z ON t.zone_id = z.id "
            "ORDER BY t.id ASC"))) {
        while (q.next()) {
            list.push_back(SqlRow::mapTable(q));
        }
    }
    return list;
}

TableInfo SqlTableRepository::getTableById(int id) const {
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "SELECT t.id, t.code, t.zone_id, z.name, z.kind, t.capacity, t.grid_x, t.grid_y, "
        "       t.plan_x, t.plan_y, t.width_ratio, t.height_ratio, t.shape, t.has_outlet, "
        "       t.is_quiet, t.has_sofa, t.near_window, t.min_deposit_minor, t.description, t.is_active "
        "FROM dining_tables t JOIN zones z ON t.zone_id = z.id "
        "WHERE t.id = ?"));
    q.addBindValue(id);
    if (q.exec() && q.next()) {
        return SqlRow::mapTable(q);
    }
    return TableInfo{};
}

Result<int> SqlTableRepository::addTable(TableInfo& table) {
    const QString code = table.code.trimmed().toUpper();
    if (code.isEmpty()) {
        return Result<int>::err(QStringLiteral("Код столика не может быть пустым (например, M5)."));
    }

    SqlImmediateTransaction tx(db_.connection());
    if (!tx.isActive()) {
        return Result<int>::err(QStringLiteral("База данных временно занята."));
    }

    QSqlQuery dup(db_.connection());
    dup.prepare(QStringLiteral("SELECT id FROM dining_tables WHERE UPPER(code) = ?"));
    dup.addBindValue(code);
    if (dup.exec() && dup.next()) {
        return Result<int>::err(QString("Столик с кодом «%1» уже существует.").arg(code));
    }

    table.code = code;
    table.capacity = std::clamp(table.capacity, 1, 20);
    table.zoneId = ensureZoneId(table.zone, table.zoneId);
    table.planX = std::clamp(table.planX > 0.01 ? table.planX : 0.50, 0.08, 0.92);
    table.planY = std::clamp(table.planY > 0.01 ? table.planY : 0.52, 0.12, 0.90);
    applyProportionalSize(table);

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "INSERT INTO dining_tables "
        "(code, zone_id, capacity, grid_x, grid_y, plan_x, plan_y, width_ratio, height_ratio, "
        " shape, has_outlet, is_quiet, has_sofa, near_window, min_deposit_minor, description, is_active) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 1)"));
    q.addBindValue(table.code);
    q.addBindValue(table.zoneId);
    q.addBindValue(table.capacity);
    q.addBindValue(table.gridX);
    q.addBindValue(table.gridY);
    q.addBindValue(table.planX);
    q.addBindValue(table.planY);
    q.addBindValue(table.widthRatio);
    q.addBindValue(table.heightRatio);
    q.addBindValue(table.shape.trimmed().isEmpty() ? QStringLiteral("rect") : table.shape.trimmed());
    q.addBindValue(table.hasOutlet ? 1 : 0);
    q.addBindValue(table.isQuiet ? 1 : 0);
    q.addBindValue(table.hasSofa ? 1 : 0);
    q.addBindValue(table.nearWindow ? 1 : 0);
    q.addBindValue(std::max<qint64>(0, table.minDeposit.minor()));
    q.addBindValue(nonNullStr(table.description));

    if (!q.exec()) {
        return Result<int>::err(q.lastError().text());
    }
    table.id = q.lastInsertId().toInt();
    if (!tx.commit()) {
        return Result<int>::err(db_.connection().lastError().text());
    }
    return Result<int>::ok(table.id);
}

StatusResult SqlTableRepository::updateTable(const TableInfo& src) {
    if (src.id <= 0 || src.code.trimmed().isEmpty()) {
        return StatusResult::err(QStringLiteral("Некорректные параметры столика."));
    }

    SqlImmediateTransaction tx(db_.connection());
    if (!tx.isActive()) {
        return StatusResult::err(QStringLiteral("База данных временно занята."));
    }

    TableInfo table = src;
    table.code = table.code.trimmed().toUpper();
    table.capacity = std::clamp(table.capacity, 1, 20);

    QSqlQuery dup(db_.connection());
    dup.prepare(QStringLiteral("SELECT id FROM dining_tables WHERE UPPER(code) = ? AND id != ?"));
    dup.addBindValue(table.code);
    dup.addBindValue(table.id);
    if (dup.exec() && dup.next()) {
        return StatusResult::err(QString("Столик с кодом «%1» уже существует.").arg(table.code));
    }

    table.zoneId = ensureZoneId(table.zone, table.zoneId);
    applyProportionalSize(table);

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "UPDATE dining_tables SET code = ?, zone_id = ?, capacity = ?, width_ratio = ?, height_ratio = ?, "
        "shape = ?, has_outlet = ?, is_quiet = ?, has_sofa = ?, near_window = ?, "
        "min_deposit_minor = ?, description = ? WHERE id = ?"));
    q.addBindValue(table.code);
    q.addBindValue(table.zoneId);
    q.addBindValue(table.capacity);
    q.addBindValue(table.widthRatio);
    q.addBindValue(table.heightRatio);
    q.addBindValue(table.shape.trimmed().isEmpty() ? QStringLiteral("rect") : table.shape.trimmed());
    q.addBindValue(table.hasOutlet ? 1 : 0);
    q.addBindValue(table.isQuiet ? 1 : 0);
    q.addBindValue(table.hasSofa ? 1 : 0);
    q.addBindValue(table.nearWindow ? 1 : 0);
    q.addBindValue(std::max<qint64>(0, table.minDeposit.minor()));
    q.addBindValue(nonNullStr(table.description));
    q.addBindValue(table.id);

    if (!q.exec() || q.numRowsAffected() == 0) {
        return StatusResult::err(QStringLiteral("Не удалось обновить параметры столика."));
    }
    if (!tx.commit()) {
        return StatusResult::err(db_.connection().lastError().text());
    }
    return StatusResult::ok();
}

StatusResult SqlTableRepository::updateTablePosition(int tableId, double planX, double planY) {
    const double cx = std::clamp(planX, 0.06, 0.94);
    const double cy = std::clamp(planY, 0.10, 0.92);

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral("UPDATE dining_tables SET plan_x = ?, plan_y = ? WHERE id = ?"));
    q.addBindValue(cx);
    q.addBindValue(cy);
    q.addBindValue(tableId);
    if (!q.exec() || q.numRowsAffected() == 0) {
        return StatusResult::err(QStringLiteral("Столик не найден для перемещения."));
    }
    return StatusResult::ok();
}

StatusResult SqlTableRepository::softDeleteTable(int tableId) {
    SqlImmediateTransaction tx(db_.connection());
    if (!tx.isActive()) {
        return StatusResult::err(QStringLiteral("База данных временно занята."));
    }

    QSqlQuery activeRes(db_.connection());
    activeRes.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM reservations WHERE table_id = ? AND status IN ('confirmed', 'seated')"));
    activeRes.addBindValue(tableId);
    if (activeRes.exec() && activeRes.next() && activeRes.value(0).toInt() > 0) {
        return StatusResult::err(QStringLiteral("Нельзя удалить столик с активными или ожидаемыми бронями."));
    }

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral("UPDATE dining_tables SET is_active = 0 WHERE id = ?"));
    q.addBindValue(tableId);
    if (!q.exec() || q.numRowsAffected() == 0) {
        return StatusResult::err(QStringLiteral("Столик не найден."));
    }
    if (!tx.commit()) {
        return StatusResult::err(db_.connection().lastError().text());
    }
    return StatusResult::ok();
}

// ============================================================================
// SqlDishRepository
// ============================================================================

SqlDishRepository::SqlDishRepository(Database& db) : db_(db) {}

QMap<int, QStringList> SqlDishRepository::loadTagsByDishId() const {
    QMap<int, QStringList> map;
    QSqlQuery q(db_.connection());
    if (q.exec(QStringLiteral(
            "SELECT dt.dish_id, tg.name "
            "FROM dish_tags dt JOIN tags tg ON dt.tag_id = tg.id "
            "ORDER BY tg.id ASC"))) {
        while (q.next()) {
            map[q.value(0).toInt()].push_back(q.value(1).toString());
        }
    }
    return map;
}

std::vector<DishInfo> SqlDishRepository::getAllDishes(bool includeInactive) const {
    std::vector<DishInfo> list;
    const auto tagsMap = loadTagsByDishId();
    QSqlQuery q(db_.connection());
    const QString sql = includeInactive
        ? QStringLiteral(
              "SELECT d.id, d.category_id, c.name, c.course, d.name, d.price_minor, "
              "       d.weight_g, d.kcal, d.prep_min, d.description, d.is_active, COALESCE(d.image_path, '') "
              "FROM dishes d JOIN dish_categories c ON d.category_id = c.id "
              "ORDER BY d.id ASC")
        : QStringLiteral(
              "SELECT d.id, d.category_id, c.name, c.course, d.name, d.price_minor, "
              "       d.weight_g, d.kcal, d.prep_min, d.description, d.is_active, COALESCE(d.image_path, '') "
              "FROM dishes d JOIN dish_categories c ON d.category_id = c.id "
              "WHERE d.is_active = 1 "
              "ORDER BY d.id ASC");

    if (q.exec(sql)) {
        while (q.next()) {
            DishInfo d = SqlRow::mapDish(q);
            d.tags = tagsMap.value(d.id);
            list.push_back(std::move(d));
        }
    }
    return list;
}

DishInfo SqlDishRepository::getDishById(int id) const {
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "SELECT d.id, d.category_id, c.name, c.course, d.name, d.price_minor, "
        "       d.weight_g, d.kcal, d.prep_min, d.description, d.is_active, COALESCE(d.image_path, '') "
        "FROM dishes d JOIN dish_categories c ON d.category_id = c.id "
        "WHERE d.id = ?"));
    q.addBindValue(id);
    if (q.exec() && q.next()) {
        DishInfo d = SqlRow::mapDish(q);
        QSqlQuery tq(db_.connection());
        tq.prepare(QStringLiteral(
            "SELECT tg.name FROM dish_tags dt JOIN tags tg ON dt.tag_id = tg.id "
            "WHERE dt.dish_id = ? ORDER BY tg.id ASC"));
        tq.addBindValue(d.id);
        if (tq.exec()) {
            while (tq.next()) {
                d.tags.push_back(tq.value(0).toString());
            }
        }
        return d;
    }
    return DishInfo{};
}

int SqlDishRepository::ensureCategoryId(const QString& categoryName) {
    const QString name = categoryName.trimmed().isEmpty()
        ? QStringLiteral("Горячее")
        : categoryName.trimmed();

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral("SELECT id FROM dish_categories WHERE name = ?"));
    q.addBindValue(name);
    if (q.exec() && q.next()) {
        return q.value(0).toInt();
    }

    const Course c = courseFromCategoryName(name);
    QString courseStr = QStringLiteral("main");
    switch (c) {
        case Course::Starter: courseStr = QStringLiteral("starter"); break;
        case Course::Soup:    courseStr = QStringLiteral("soup");    break;
        case Course::Main:    courseStr = QStringLiteral("main");    break;
        case Course::Dessert: courseStr = QStringLiteral("dessert"); break;
        case Course::Drink:   courseStr = QStringLiteral("drink");   break;
    }

    QSqlQuery ins(db_.connection());
    ins.prepare(QStringLiteral("INSERT INTO dish_categories (name, course, sort_order) VALUES (?, ?, 10)"));
    ins.addBindValue(name);
    ins.addBindValue(courseStr);
    if (ins.exec()) {
        return ins.lastInsertId().toInt();
    }
    return 3; // Горячее по умолчанию
}

StatusResult SqlDishRepository::replaceDishTags(int dishId, const QStringList& tags) {
    QSqlQuery del(db_.connection());
    del.prepare(QStringLiteral("DELETE FROM dish_tags WHERE dish_id = ?"));
    del.addBindValue(dishId);
    if (!del.exec()) {
        return StatusResult::err(del.lastError().text());
    }

    for (const QString& rawTag : tags) {
        const QString tag = rawTag.trimmed();
        if (tag.isEmpty()) continue;

        QSqlQuery insTag(db_.connection());
        insTag.prepare(QStringLiteral("INSERT OR IGNORE INTO tags (name) VALUES (?)"));
        insTag.addBindValue(tag);
        if (!insTag.exec()) {
            return StatusResult::err(insTag.lastError().text());
        }

        QSqlQuery selTag(db_.connection());
        selTag.prepare(QStringLiteral("SELECT id FROM tags WHERE name = ?"));
        selTag.addBindValue(tag);
        if (selTag.exec() && selTag.next()) {
            const int tagId = selTag.value(0).toInt();
            QSqlQuery link(db_.connection());
            link.prepare(QStringLiteral("INSERT OR IGNORE INTO dish_tags (dish_id, tag_id) VALUES (?, ?)"));
            link.addBindValue(dishId);
            link.addBindValue(tagId);
            if (!link.exec()) {
                return StatusResult::err(link.lastError().text());
            }
        }
    }
    return StatusResult::ok();
}

Result<int> SqlDishRepository::addDish(DishInfo& dish) {
    if (dish.name.trimmed().isEmpty()) {
        return Result<int>::err(QStringLiteral("Название блюда не может быть пустым."));
    }
    if (dish.price.minor() < 0) {
        return Result<int>::err(QStringLiteral("Цена блюда не может быть отрицательной."));
    }

    SqlTransaction tx(db_.connection());
    const int catId = ensureCategoryId(dish.category);

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "INSERT INTO dishes (category_id, name, price_minor, weight_g, kcal, prep_min, description, image_path, is_active) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, 1)"));
    q.addBindValue(catId);
    q.addBindValue(dish.name.trimmed());
    q.addBindValue(dish.price.minor());
    q.addBindValue(std::max(1, dish.weightGrams));
    q.addBindValue(std::max(0, dish.calories));
    q.addBindValue(std::max(1, dish.prepTimeMin));
    q.addBindValue(nonNullStr(dish.description));
    q.addBindValue(nonNullStr(dish.imagePath));

    if (!q.exec()) {
        return Result<int>::err(q.lastError().text());
    }

    dish.id = q.lastInsertId().toInt();
    dish.categoryId = catId;

    auto tagRes = replaceDishTags(dish.id, dish.tags);
    if (!tagRes.isOk()) {
        return Result<int>::err(tagRes.error());
    }

    if (!tx.commit()) {
        return Result<int>::err(db_.connection().lastError().text());
    }
    return Result<int>::ok(dish.id);
}

StatusResult SqlDishRepository::updateDish(const DishInfo& dish) {
    if (dish.id <= 0 || dish.name.trimmed().isEmpty()) {
        return StatusResult::err(QStringLiteral("Некорректные данные блюда для обновления."));
    }
    if (dish.price.minor() < 0) {
        return StatusResult::err(QStringLiteral("Цена блюда не может быть отрицательной."));
    }

    SqlTransaction tx(db_.connection());
    const int catId = ensureCategoryId(dish.category);

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "UPDATE dishes SET category_id = ?, name = ?, price_minor = ?, weight_g = ?, "
        "kcal = ?, prep_min = ?, description = ?, image_path = ? WHERE id = ?"));
    q.addBindValue(catId);
    q.addBindValue(dish.name.trimmed());
    q.addBindValue(dish.price.minor());
    q.addBindValue(std::max(1, dish.weightGrams));
    q.addBindValue(std::max(0, dish.calories));
    q.addBindValue(std::max(1, dish.prepTimeMin));
    q.addBindValue(nonNullStr(dish.description));
    q.addBindValue(nonNullStr(dish.imagePath));
    q.addBindValue(dish.id);

    if (!q.exec() || q.numRowsAffected() == 0) {
        return StatusResult::err(QStringLiteral("Блюдо не найдено для обновления."));
    }

    auto tagRes = replaceDishTags(dish.id, dish.tags);
    if (!tagRes.isOk()) {
        return tagRes;
    }

    if (!tx.commit()) {
        return StatusResult::err(db_.connection().lastError().text());
    }
    return StatusResult::ok();
}

StatusResult SqlDishRepository::softDeleteDish(int dishId) {
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral("UPDATE dishes SET is_active = 0 WHERE id = ?"));
    q.addBindValue(dishId);
    if (!q.exec() || q.numRowsAffected() == 0) {
        return StatusResult::err(QStringLiteral("Блюдо не найдено."));
    }
    return StatusResult::ok();
}

// ============================================================================
// SqlReservationRepository
// ============================================================================

SqlReservationRepository::SqlReservationRepository(Database& db) : db_(db) {}

void SqlReservationRepository::attachPreordersBatch(std::vector<ReservationInfo>& reservations) const {
    if (reservations.empty()) return;

    // Чанкинг по 400 ID для гарантии отсутствия превышения SQLITE_MAX_VARIABLE_NUMBER (999)
    constexpr size_t CHUNK_SIZE = 400;
    for (size_t offset = 0; offset < reservations.size(); offset += CHUNK_SIZE) {
        const size_t end = std::min(reservations.size(), offset + CHUNK_SIZE);
        QStringList placeholders;
        QMap<int, size_t> indexById;
        for (size_t i = offset; i < end; ++i) {
            placeholders.push_back(QStringLiteral("?"));
            indexById[reservations[i].id] = i;
        }

        QSqlQuery q(db_.connection());
        q.prepare(QString(
            "SELECT ri.reservation_id, ri.dish_id, d.name, ri.unit_price_minor, ri.quantity "
            "FROM reservation_items ri JOIN dishes d ON ri.dish_id = d.id "
            "WHERE ri.reservation_id IN (%1) "
            "ORDER BY ri.reservation_id ASC, ri.dish_id ASC")
            .arg(placeholders.join(QLatin1Char(','))));

        for (size_t i = offset; i < end; ++i) {
            q.addBindValue(reservations[i].id);
        }

        if (q.exec()) {
            while (q.next()) {
                const int resId = q.value(0).toInt();
                const auto it = indexById.find(resId);
                if (it == indexById.end()) continue;

                PreorderItem item;
                item.dishId = q.value(1).toInt();
                item.dishName = q.value(2).toString();
                item.unitPrice = Money::fromMinor(q.value(3).toLongLong());
                item.quantity = q.value(4).toInt();
                reservations[it.value()].preorder.push_back(std::move(item));
            }
        }
    }
}

std::vector<ReservationInfo> SqlReservationRepository::getReservationsByDate(const QDate& date) const {
    return getReservationsByDateRange(date, date);
}

std::vector<ReservationInfo> SqlReservationRepository::getReservationsByDateRange(const QDate& fromDate,
                                                                                  const QDate& toDate) const {
    std::vector<ReservationInfo> list;
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "SELECT r.id, r.booking_code, COALESCE(r.guest_id, 0), r.guest_name, r.guest_phone, "
        "       r.table_id, t.code, z.name, r.visit_date, r.start_minutes, "
        "       r.duration_minutes, r.party_size, r.channel, r.status, r.occasion, r.comment "
        "FROM reservations r "
        "JOIN dining_tables t ON r.table_id = t.id "
        "JOIN zones z ON t.zone_id = z.id "
        "WHERE r.visit_date BETWEEN ? AND ? "
        "ORDER BY r.visit_date ASC, r.start_minutes ASC, r.id ASC"));
    q.addBindValue(fromDate.toString("yyyy-MM-dd"));
    q.addBindValue(toDate.toString("yyyy-MM-dd"));
    if (q.exec()) {
        while (q.next()) {
            list.push_back(SqlRow::mapReservation(q));
        }
    }
    attachPreordersBatch(list);
    return list;
}

std::vector<ReservationInfo> SqlReservationRepository::getAllReservations() const {
    std::vector<ReservationInfo> list;
    QSqlQuery q(db_.connection());
    if (q.exec(QStringLiteral(
            "SELECT r.id, r.booking_code, COALESCE(r.guest_id, 0), r.guest_name, r.guest_phone, "
            "       r.table_id, t.code, z.name, r.visit_date, r.start_minutes, "
            "       r.duration_minutes, r.party_size, r.channel, r.status, r.occasion, r.comment "
            "FROM reservations r "
            "JOIN dining_tables t ON r.table_id = t.id "
            "JOIN zones z ON t.zone_id = z.id "
            "ORDER BY r.visit_date DESC, r.start_minutes ASC, r.id ASC"))) {
        while (q.next()) {
            list.push_back(SqlRow::mapReservation(q));
        }
    }
    attachPreordersBatch(list);
    return list;
}

std::vector<ReservationInfo> SqlReservationRepository::getReservationsByGuestId(int guestId) const {
    std::vector<ReservationInfo> list;
    if (guestId <= 0) return list;

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "SELECT r.id, r.booking_code, COALESCE(r.guest_id, 0), r.guest_name, r.guest_phone, "
        "       r.table_id, t.code, z.name, r.visit_date, r.start_minutes, "
        "       r.duration_minutes, r.party_size, r.channel, r.status, r.occasion, r.comment "
        "FROM reservations r "
        "JOIN dining_tables t ON r.table_id = t.id "
        "JOIN zones z ON t.zone_id = z.id "
        "WHERE r.guest_id = ? "
        "ORDER BY r.visit_date DESC, r.start_minutes DESC, r.id DESC"));
    q.addBindValue(guestId);
    if (q.exec()) {
        while (q.next()) {
            list.push_back(SqlRow::mapReservation(q));
        }
    }
    attachPreordersBatch(list);
    return list;
}

ReservationInfo SqlReservationRepository::getReservationById(int id) const {
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "SELECT r.id, r.booking_code, COALESCE(r.guest_id, 0), r.guest_name, r.guest_phone, "
        "       r.table_id, t.code, z.name, r.visit_date, r.start_minutes, "
        "       r.duration_minutes, r.party_size, r.channel, r.status, r.occasion, r.comment "
        "FROM reservations r "
        "JOIN dining_tables t ON r.table_id = t.id "
        "JOIN zones z ON t.zone_id = z.id "
        "WHERE r.id = ?"));
    q.addBindValue(id);
    if (q.exec() && q.next()) {
        std::vector<ReservationInfo> single{SqlRow::mapReservation(q)};
        attachPreordersBatch(single);
        return single.front();
    }
    return ReservationInfo{};
}

ReservationInfo SqlReservationRepository::getReservationByBookingCode(const QString& bookingCode) const {
    const QString clean = bookingCode.trimmed().toUpper();
    if (clean.isEmpty()) return ReservationInfo{};

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "SELECT r.id, r.booking_code, COALESCE(r.guest_id, 0), r.guest_name, r.guest_phone, "
        "       r.table_id, t.code, z.name, r.visit_date, r.start_minutes, "
        "       r.duration_minutes, r.party_size, r.channel, r.status, r.occasion, r.comment "
        "FROM reservations r "
        "JOIN dining_tables t ON r.table_id = t.id "
        "JOIN zones z ON t.zone_id = z.id "
        "WHERE UPPER(r.booking_code) = ? "
        "LIMIT 1"));
    q.addBindValue(clean);
    if (q.exec() && q.next()) {
        std::vector<ReservationInfo> single{SqlRow::mapReservation(q)};
        attachPreordersBatch(single);
        return single.front();
    }
    return ReservationInfo{};
}

int SqlReservationRepository::ensureGuest(const QString& guestName, const QString& guestPhone) {
    const QString normPhone = PhoneUtils::normalizePhone(guestPhone);
    // Анонимный Walk-in без валидного номера телефона: НЕ засоряем CRM фейковыми записями, возвращаем 0 (NULL в БД)
    if (normPhone.isEmpty()) {
        return 0;
    }

    const QString displayPhone = PhoneUtils::formatDisplayPhone(guestPhone);
    const QString name = guestName.trimmed().isEmpty() ? QStringLiteral("Гость") : guestName.trimmed();

    QSqlQuery sel(db_.connection());
    sel.prepare(QStringLiteral("SELECT id, name FROM guests WHERE phone_norm = ? OR phone = ? LIMIT 1"));
    sel.addBindValue(normPhone);
    sel.addBindValue(displayPhone);
    if (sel.exec() && sel.next()) {
        const int gId = sel.value(0).toInt();
        const QString existingName = sel.value(1).toString();

        // Никогда не затираем реальное имя гостя заглушкой «Гость»!
        const bool shouldUpdateName = !PhoneUtils::isPlaceholderGuestName(name) && (name != existingName);
        if (shouldUpdateName) {
            QSqlQuery upd(db_.connection());
            upd.prepare(QStringLiteral("UPDATE guests SET name = ?, phone = ?, phone_norm = ? WHERE id = ?"));
            upd.addBindValue(name);
            upd.addBindValue(displayPhone);
            upd.addBindValue(normPhone);
            upd.addBindValue(gId);
            upd.exec();
        }
        return gId;
    }

    QSqlQuery ins(db_.connection());
    ins.prepare(QStringLiteral(
        "INSERT INTO guests (name, phone, phone_norm, created_at) "
        "VALUES (?, ?, ?, datetime('now', 'localtime'))"));
    ins.addBindValue(name);
    ins.addBindValue(displayPhone);
    ins.addBindValue(normPhone);
    if (ins.exec()) {
        return ins.lastInsertId().toInt();
    }
    return 0;
}

QString SqlReservationRepository::findGuestNameByPhone(const QString& phone) const {
    const QString norm = PhoneUtils::normalizePhone(phone);
    if (norm.isEmpty()) return QString{};

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral("SELECT name FROM guests WHERE phone_norm = ? OR phone = ? LIMIT 1"));
    q.addBindValue(norm);
    q.addBindValue(phone.trimmed());
    if (q.exec() && q.next()) {
        return q.value(0).toString();
    }
    return QString{};
}

bool SqlReservationRepository::hasOverlappingActiveReservation(int tableId,
                                                               const QDate& date,
                                                               int startMinutes,
                                                               int durationMinutes,
                                                               int ignoreReservationId) const {
    const int endMinutes = startMinutes + durationMinutes;
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "SELECT COUNT(*) FROM reservations "
        "WHERE table_id = ? AND visit_date = ? AND id != ? "
        "  AND status IN ('confirmed', 'seated') "
        "  AND ? < (start_minutes + duration_minutes) "
        "  AND ? > start_minutes"));
    q.addBindValue(tableId);
    q.addBindValue(date.toString("yyyy-MM-dd"));
    q.addBindValue(ignoreReservationId);
    q.addBindValue(startMinutes);
    q.addBindValue(endMinutes);
    if (q.exec() && q.next()) {
        return q.value(0).toInt() > 0;
    }
    return false;
}

Result<int> SqlReservationRepository::insertReservation(const ReservationInfo& res, QString& outBookingCode) {
    // Атомарная пишущая транзакция BEGIN IMMEDIATE полностью исключает TOCTOU двойное бронирование
    SqlImmediateTransaction tx(db_.connection());
    if (!tx.isActive()) {
        return Result<int>::err(QStringLiteral("База данных занята другой операцией, повторите попытку."));
    }

    if (res.status == ReservationStatus::Confirmed || res.status == ReservationStatus::Seated) {
        QSqlQuery tblQ(db_.connection());
        tblQ.prepare(QStringLiteral("SELECT capacity, is_active FROM dining_tables WHERE id = ?"));
        tblQ.addBindValue(res.tableId);
        if (!tblQ.exec() || !tblQ.next() || tblQ.value(1).toInt() == 0) {
            return Result<int>::err(QStringLiteral("Указанный столик не существует или выведен из зала."));
        }
        if (tblQ.value(0).toInt() < res.partySize) {
            return Result<int>::err(QStringLiteral("Выбранный столик не вмещает указанное количество гостей."));
        }
        if (hasOverlappingActiveReservation(res.tableId, res.visitDate, res.startMinutes, res.durationMinutes, 0)) {
            return Result<int>::err(QStringLiteral("Столик был только что занят на выбранное время."));
        }
    }

    int nextId = 1001;
    QSqlQuery maxQ(db_.connection());
    if (maxQ.exec(QStringLiteral("SELECT MAX(id) FROM reservations")) && maxQ.next()) {
        nextId = std::max(1001, maxQ.value(0).toInt() + 1);
    }
    outBookingCode = QString("BK-%1").arg(nextId);

    const int guestId = ensureGuest(res.guestName, res.guestPhone);
    const QString displayPhone = PhoneUtils::formatDisplayPhone(res.guestPhone);

    QSqlQuery ins(db_.connection());
    ins.prepare(QStringLiteral(
        "INSERT INTO reservations "
        "(id, booking_code, guest_id, guest_name, guest_phone, table_id, visit_date, "
        " start_minutes, duration_minutes, party_size, channel, status, occasion, comment) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    ins.addBindValue(nextId);
    ins.addBindValue(outBookingCode);
    ins.addBindValue(guestId > 0 ? QVariant(guestId) : QVariant(QMetaType(QMetaType::Int)));
    ins.addBindValue(res.guestName.trimmed().isEmpty() ? QStringLiteral("Гость") : res.guestName.trimmed());
    ins.addBindValue(displayPhone);
    ins.addBindValue(res.tableId);
    ins.addBindValue(res.visitDate.toString("yyyy-MM-dd"));
    ins.addBindValue(res.startMinutes);
    ins.addBindValue(res.durationMinutes);
    ins.addBindValue(res.partySize);
    ins.addBindValue(channelToDbString(res.channel));
    ins.addBindValue(statusToDbString(res.status));
    ins.addBindValue(nonNullStr(res.occasion).isEmpty() ? QStringLiteral("Обычный визит") : nonNullStr(res.occasion));
    ins.addBindValue(nonNullStr(res.comment));

    if (!ins.exec()) {
        return Result<int>::err(ins.lastError().text());
    }

    QMap<int, PreorderItem> mergedItems;
    for (const auto& item : res.preorder) {
        if (item.quantity <= 0 || item.dishId <= 0) continue;
        if (mergedItems.contains(item.dishId)) {
            mergedItems[item.dishId].quantity += item.quantity;
        } else {
            mergedItems[item.dishId] = item;
        }
    }

    for (auto it = mergedItems.cbegin(); it != mergedItems.cend(); ++it) {
        QSqlQuery pIns(db_.connection());
        pIns.prepare(QStringLiteral(
            "INSERT INTO reservation_items (reservation_id, dish_id, quantity, unit_price_minor) "
            "VALUES (?, ?, ?, ?)"));
        pIns.addBindValue(nextId);
        pIns.addBindValue(it.value().dishId);
        pIns.addBindValue(it.value().quantity);
        pIns.addBindValue(it.value().unitPrice.minor());
        if (!pIns.exec()) {
            return Result<int>::err(pIns.lastError().text());
        }
    }

    if (!tx.commit()) {
        return Result<int>::err(db_.connection().lastError().text());
    }
    return Result<int>::ok(nextId);
}

StatusResult SqlReservationRepository::updateStatus(int reservationId, ReservationStatus newStatus) {
    SqlImmediateTransaction tx(db_.connection());
    if (!tx.isActive()) {
        return StatusResult::err(QStringLiteral("База данных временно занята."));
    }

    // При восстановлении в активный статус проверяем активность стола и отсутствие конфликта под BEGIN IMMEDIATE
    if (newStatus == ReservationStatus::Confirmed || newStatus == ReservationStatus::Seated) {
        QSqlQuery curQ(db_.connection());
        curQ.prepare(QStringLiteral(
            "SELECT r.status, r.table_id, r.visit_date, r.start_minutes, r.duration_minutes, t.is_active "
            "FROM reservations r JOIN dining_tables t ON r.table_id = t.id WHERE r.id = ?"));
        curQ.addBindValue(reservationId);
        if (curQ.exec() && curQ.next()) {
            const ReservationStatus curSt = statusFromDbString(curQ.value(0).toString());
            if (curSt == ReservationStatus::Cancelled) {
                if (curQ.value(5).toInt() == 0) {
                    return StatusResult::err(QStringLiteral("Невозможно восстановить: столик выведен из зала."));
                }
                const int tblId = curQ.value(1).toInt();
                const QDate dt = QDate::fromString(curQ.value(2).toString(), "yyyy-MM-dd");
                const int stMin = curQ.value(3).toInt();
                const int durMin = curQ.value(4).toInt();
                if (hasOverlappingActiveReservation(tblId, dt, stMin, durMin, reservationId)) {
                    return StatusResult::err(QStringLiteral("Невозможно восстановить: столик уже занят."));
                }
            }
        }
    }

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral("UPDATE reservations SET status = ? WHERE id = ?"));
    q.addBindValue(statusToDbString(newStatus));
    q.addBindValue(reservationId);
    if (!q.exec() || q.numRowsAffected() == 0) {
        return StatusResult::err(QStringLiteral("Не удалось обновить статус брони."));
    }
    if (!tx.commit()) {
        return StatusResult::err(db_.connection().lastError().text());
    }
    return StatusResult::ok();
}

StatusResult SqlReservationRepository::updateComment(int reservationId, const QString& newComment) {
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral("UPDATE reservations SET comment = ? WHERE id = ?"));
    q.addBindValue(nonNullStr(newComment));
    q.addBindValue(reservationId);
    if (!q.exec() || q.numRowsAffected() == 0) {
        return StatusResult::err(QStringLiteral("Не удалось обновить комментарий к брони."));
    }
    return StatusResult::ok();
}

StatusResult SqlReservationRepository::updatePreorder(int reservationId, const std::vector<PreorderItem>& items) {
    SqlImmediateTransaction tx(db_.connection());
    if (!tx.isActive()) {
        return StatusResult::err(QStringLiteral("База данных временно занята."));
    }

    QSqlQuery curQ(db_.connection());
    curQ.prepare(QStringLiteral("SELECT status FROM reservations WHERE id = ?"));
    curQ.addBindValue(reservationId);
    if (!curQ.exec() || !curQ.next()) {
        return StatusResult::err(QStringLiteral("Бронирование не найдено."));
    }
    const ReservationStatus curSt = statusFromDbString(curQ.value(0).toString());
    if (curSt != ReservationStatus::Confirmed && curSt != ReservationStatus::Seated) {
        return StatusResult::err(
            QStringLiteral("Редактировать предзаказ можно только для подтверждённой брони или гостей за столом."));
    }

    QSqlQuery delQ(db_.connection());
    delQ.prepare(QStringLiteral("DELETE FROM reservation_items WHERE reservation_id = ?"));
    delQ.addBindValue(reservationId);
    if (!delQ.exec()) {
        return StatusResult::err(delQ.lastError().text());
    }

    QMap<int, PreorderItem> mergedItems;
    for (const auto& item : items) {
        if (item.quantity <= 0 || item.dishId <= 0) continue;
        if (mergedItems.contains(item.dishId)) {
            const qint64 sumQty = static_cast<qint64>(mergedItems[item.dishId].quantity) +
                                  static_cast<qint64>(item.quantity);
            mergedItems[item.dishId].quantity = static_cast<int>(std::clamp<qint64>(sumQty, 1, 999));
            mergedItems[item.dishId].unitPrice = item.unitPrice;
        } else {
            PreorderItem copy = item;
            copy.quantity = std::clamp(copy.quantity, 1, 999);
            mergedItems[item.dishId] = std::move(copy);
        }
    }

    for (auto it = mergedItems.cbegin(); it != mergedItems.cend(); ++it) {
        QSqlQuery pIns(db_.connection());
        pIns.prepare(QStringLiteral(
            "INSERT INTO reservation_items (reservation_id, dish_id, quantity, unit_price_minor) "
            "VALUES (?, ?, ?, ?)"));
        pIns.addBindValue(reservationId);
        pIns.addBindValue(it.value().dishId);
        pIns.addBindValue(it.value().quantity);
        pIns.addBindValue(std::max<qint64>(0, it.value().unitPrice.minor()));
        if (!pIns.exec()) {
            return StatusResult::err(pIns.lastError().text());
        }
    }

    if (!tx.commit()) {
        return StatusResult::err(db_.connection().lastError().text());
    }
    return StatusResult::ok();
}

StatusResult SqlReservationRepository::updateSchedule(int reservationId,
                                                      int newTableId,
                                                      const QDate& newDate,
                                                      int newStartMinutes,
                                                      int newDurationMinutes) {
    SqlImmediateTransaction tx(db_.connection());
    if (!tx.isActive()) {
        return StatusResult::err(QStringLiteral("База данных временно занята."));
    }

    QSqlQuery curQ(db_.connection());
    curQ.prepare(QStringLiteral("SELECT status, party_size FROM reservations WHERE id = ?"));
    curQ.addBindValue(reservationId);
    if (!curQ.exec() || !curQ.next()) {
        return StatusResult::err(QStringLiteral("Бронирование не найдено."));
    }
    const ReservationStatus curSt = statusFromDbString(curQ.value(0).toString());
    if (curSt != ReservationStatus::Confirmed && curSt != ReservationStatus::Seated) {
        return StatusResult::err(QStringLiteral("Нельзя перенести уже завершённую или отменённую бронь."));
    }
    const int partySize = curQ.value(1).toInt();

    QSqlQuery tblQ(db_.connection());
    tblQ.prepare(QStringLiteral("SELECT capacity, is_active FROM dining_tables WHERE id = ?"));
    tblQ.addBindValue(newTableId);
    if (!tblQ.exec() || !tblQ.next() || tblQ.value(1).toInt() == 0) {
        return StatusResult::err(QStringLiteral("Выбранный столик не существует или выведен из зала."));
    }
    if (tblQ.value(0).toInt() < partySize) {
        return StatusResult::err(QStringLiteral("Выбранный столик не вмещает указанное количество гостей."));
    }

    if (hasOverlappingActiveReservation(newTableId, newDate, newStartMinutes, newDurationMinutes, reservationId)) {
        return StatusResult::err(QStringLiteral("Выбранный столик уже занят на указанный интервал времени."));
    }

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "UPDATE reservations SET table_id = ?, visit_date = ?, start_minutes = ?, duration_minutes = ? "
        "WHERE id = ?"));
    q.addBindValue(newTableId);
    q.addBindValue(newDate.toString("yyyy-MM-dd"));
    q.addBindValue(newStartMinutes);
    q.addBindValue(newDurationMinutes);
    q.addBindValue(reservationId);
    if (!q.exec() || q.numRowsAffected() == 0) {
        return StatusResult::err(QStringLiteral("Не удалось перенести бронь."));
    }
    if (!tx.commit()) {
        return StatusResult::err(db_.connection().lastError().text());
    }
    return StatusResult::ok();
}

// ============================================================================
// SqlWaitlistRepository
// ============================================================================

SqlWaitlistRepository::SqlWaitlistRepository(Database& db) : db_(db) {}

std::vector<WaitlistInfo> SqlWaitlistRepository::getAllWaitlist() const {
    std::vector<WaitlistInfo> list;
    QSqlQuery q(db_.connection());
    if (q.exec(QStringLiteral(
            "SELECT id, guest_name, guest_phone, visit_date, preferred_minutes, party_size, comment "
            "FROM waitlist ORDER BY visit_date ASC, preferred_minutes ASC, id ASC"))) {
        while (q.next()) {
            list.push_back(SqlRow::mapWaitlist(q));
        }
    }
    return list;
}

std::vector<WaitlistInfo> SqlWaitlistRepository::getWaitlistByDate(const QDate& date) const {
    std::vector<WaitlistInfo> list;
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "SELECT id, guest_name, guest_phone, visit_date, preferred_minutes, party_size, comment "
        "FROM waitlist WHERE visit_date = ? ORDER BY preferred_minutes ASC, id ASC"));
    q.addBindValue(date.toString("yyyy-MM-dd"));
    if (q.exec()) {
        while (q.next()) {
            list.push_back(SqlRow::mapWaitlist(q));
        }
    }
    return list;
}

WaitlistInfo SqlWaitlistRepository::getWaitlistById(int id) const {
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "SELECT id, guest_name, guest_phone, visit_date, preferred_minutes, party_size, comment "
        "FROM waitlist WHERE id = ?"));
    q.addBindValue(id);
    if (q.exec() && q.next()) {
        return SqlRow::mapWaitlist(q);
    }
    return WaitlistInfo{};
}

Result<int> SqlWaitlistRepository::addWaitlist(const WaitlistInfo& entry) {
    if (!entry.visitDate.isValid()) {
        return Result<int>::err(QStringLiteral("Указана некорректная дата для листа ожидания."));
    }
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "INSERT INTO waitlist (guest_name, guest_phone, visit_date, preferred_minutes, party_size, comment) "
        "VALUES (?, ?, ?, ?, ?, ?)"));
    q.addBindValue(entry.guestName.trimmed().isEmpty() ? QStringLiteral("Гость из очереди") : entry.guestName.trimmed());
    q.addBindValue(PhoneUtils::formatDisplayPhone(entry.guestPhone));
    q.addBindValue(entry.visitDate.toString("yyyy-MM-dd"));
    q.addBindValue(std::clamp(entry.preferredMinutes,
                              ScheduleConfig::openMinutes(),
                              std::max(ScheduleConfig::openMinutes(), ScheduleConfig::closeMinutes() - 30)));
    q.addBindValue(std::max(1, entry.partySize));
    q.addBindValue(nonNullStr(entry.comment));
    if (!q.exec()) {
        return Result<int>::err(q.lastError().text());
    }
    return Result<int>::ok(q.lastInsertId().toInt());
}

StatusResult SqlWaitlistRepository::removeWaitlist(int waitlistId) {
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral("DELETE FROM waitlist WHERE id = ?"));
    q.addBindValue(waitlistId);
    if (!q.exec() || q.numRowsAffected() == 0) {
        return StatusResult::err(QStringLiteral("Запись в листе ожидания не найдена."));
    }
    return StatusResult::ok();
}

// ============================================================================
// SqlReviewRepository
// ============================================================================

SqlReviewRepository::SqlReviewRepository(Database& db) : db_(db) {}

std::vector<ReviewInfo> SqlReviewRepository::getReviews(int filterTableId, int filterDishId) const {
    std::vector<ReviewInfo> list;
    QSqlQuery q(db_.connection());
    if (q.exec(QStringLiteral(
            "SELECT rev.id, rev.author_name, rev.review_date, rev.rating, "
            "       COALESCE(rev.table_id, 0), COALESCE(t.code, ''), "
            "       COALESCE(rev.dish_id, 0), COALESCE(d.name, ''), "
            "       rev.comment, rev.manager_reply "
            "FROM reviews rev "
            "LEFT JOIN dining_tables t ON rev.table_id = t.id "
            "LEFT JOIN dishes d ON rev.dish_id = d.id "
            "ORDER BY rev.id DESC"))) {
        while (q.next()) {
            ReviewInfo r = SqlRow::mapReview(q);
            if (filterTableId > 0 && r.tableId != filterTableId) continue;
            if (filterDishId > 0 && r.dishId != filterDishId) continue;
            list.push_back(std::move(r));
        }
    }
    return list;
}

Result<int> SqlReviewRepository::addReview(const ReviewInfo& review) {
    if (review.comment.trimmed().isEmpty()) {
        return Result<int>::err(QStringLiteral("Текст отзыва не может быть пустым."));
    }

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "INSERT INTO reviews (author_name, review_date, rating, table_id, dish_id, comment, manager_reply) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)"));
    q.addBindValue(review.authorName.trimmed().isEmpty() ? QStringLiteral("Гость") : review.authorName.trimmed());
    q.addBindValue((review.reviewDate.isValid() ? review.reviewDate : QDate::currentDate()).toString("yyyy-MM-dd"));
    q.addBindValue(std::clamp(review.rating, 1, 5));
    q.addBindValue(review.tableId > 0 ? QVariant(review.tableId) : QVariant(QMetaType(QMetaType::Int)));
    q.addBindValue(review.dishId > 0 ? QVariant(review.dishId) : QVariant(QMetaType(QMetaType::Int)));
    q.addBindValue(nonNullStr(review.comment));
    q.addBindValue(nonNullStr(review.managerReply));

    if (!q.exec()) {
        return Result<int>::err(q.lastError().text());
    }
    return Result<int>::ok(q.lastInsertId().toInt());
}

StatusResult SqlReviewRepository::updateManagerReply(int reviewId, const QString& reply) {
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral("UPDATE reviews SET manager_reply = ? WHERE id = ?"));
    q.addBindValue(nonNullStr(reply));
    q.addBindValue(reviewId);
    if (!q.exec() || q.numRowsAffected() == 0) {
        return StatusResult::err(QStringLiteral("Отзыв не найден."));
    }
    return StatusResult::ok();
}

StatusResult SqlReviewRepository::deleteReview(int reviewId) {
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral("DELETE FROM reviews WHERE id = ?"));
    q.addBindValue(reviewId);
    if (!q.exec() || q.numRowsAffected() == 0) {
        return StatusResult::err(QStringLiteral("Отзыв не найден."));
    }
    return StatusResult::ok();
}

QMap<int, double> SqlReviewRepository::getAverageRatingsByTable() const {
    QMap<int, double> map;
    QSqlQuery q(db_.connection());
    if (q.exec(QStringLiteral(
            "SELECT table_id, AVG(rating) FROM reviews "
            "WHERE table_id IS NOT NULL AND table_id > 0 GROUP BY table_id"))) {
        while (q.next()) {
            map[q.value(0).toInt()] = q.value(1).toDouble();
        }
    }
    return map;
}

QMap<int, double> SqlReviewRepository::getAverageRatingsByDish() const {
    QMap<int, double> map;
    QSqlQuery q(db_.connection());
    if (q.exec(QStringLiteral(
            "SELECT dish_id, AVG(rating) FROM reviews "
            "WHERE dish_id IS NOT NULL AND dish_id > 0 GROUP BY dish_id"))) {
        while (q.next()) {
            map[q.value(0).toInt()] = q.value(1).toDouble();
        }
    }
    return map;
}

double SqlReviewRepository::getOverallAverageRating() const {
    QSqlQuery q(db_.connection());
    if (q.exec(QStringLiteral("SELECT AVG(rating) FROM reviews")) && q.next() && !q.value(0).isNull()) {
        return q.value(0).toDouble();
    }
    return 0.0;
}

int SqlReviewRepository::getTotalReviewsCount() const {
    QSqlQuery q(db_.connection());
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM reviews")) && q.next()) {
        return q.value(0).toInt();
    }
    return 0;
}

// ============================================================================
// SqlGuestRepository (CRM)
// ============================================================================

SqlGuestRepository::SqlGuestRepository(Database& db) : db_(db) {}

GuestProfile SqlGuestRepository::mapGuestWithStats(const QSqlQuery& q) const {
    // SELECT g.id, g.name, g.phone, g.is_vip, g.is_blacklisted, g.no_show_count, g.notes,
    //        visits_cnt, last_visit, spent_minor
    GuestProfile gp;
    gp.id = q.value(0).toInt();
    gp.name = q.value(1).toString();
    gp.phone = q.value(2).toString();
    gp.isVip = q.value(3).toInt() != 0;
    gp.isBlacklisted = q.value(4).toInt() != 0;
    gp.noShowCount = q.value(5).toInt();
    gp.notes = q.value(6).toString();
    gp.visitsCount = q.value(7).toInt();
    gp.lastVisitDate = q.value(8).toString();
    gp.totalSpent = Money::fromMinor(q.value(9).toLongLong());
    return gp;
}

static const QString GUEST_CRM_SELECT_SQL = QStringLiteral(
    "SELECT g.id, g.name, g.phone, g.is_vip, g.is_blacklisted, g.no_show_count, g.notes, "
    "       COALESCE((SELECT COUNT(*) FROM reservations r "
    "                 WHERE r.guest_id = g.id AND r.status != 'cancelled'), 0) AS visits_cnt, "
    "       COALESCE((SELECT MAX(r.visit_date) FROM reservations r "
    "                 WHERE r.guest_id = g.id AND r.status != 'cancelled'), '') AS last_visit, "
    "       0 AS spent_minor "
    "FROM guests g ");

QMap<int, Money> SqlGuestRepository::loadActualSpentByGuestId() const {
    QMap<int, Money> spentMap;
    QSqlQuery q(db_.connection());
    if (q.exec(QStringLiteral(
            "SELECT r.guest_id, r.channel, t.min_deposit_minor, "
            "       COALESCE(SUM(ri.quantity * ri.unit_price_minor), 0) AS raw_pre_minor "
            "FROM reservations r "
            "JOIN dining_tables t ON r.table_id = t.id "
            "LEFT JOIN reservation_items ri ON ri.reservation_id = r.id "
            "WHERE r.guest_id IS NOT NULL AND r.status != 'cancelled' "
            "GROUP BY r.id"))) {
        const int onlineDisc = PricingService::activeOnlineDiscountPercent();
        while (q.next()) {
            const int gId = q.value(0).toInt();
            const BookingChannel ch = channelFromDbString(q.value(1).toString());
            const Money minDep = Money::fromMinor(q.value(2).toLongLong());
            const Money rawPre = Money::fromMinor(q.value(3).toLongLong());
            const Money effPre = (ch == BookingChannel::Online)
                ? rawPre.withDiscountPercent(onlineDisc)
                : rawPre;
            const Money billed = (effPre >= minDep) ? effPre : minDep;
            spentMap[gId] += billed;
        }
    }
    return spentMap;
}

Money SqlGuestRepository::loadActualSpentForGuest(int guestId) const {
    if (guestId <= 0) return Money(0);
    Money total;
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "SELECT r.channel, t.min_deposit_minor, "
        "       COALESCE(SUM(ri.quantity * ri.unit_price_minor), 0) AS raw_pre_minor "
        "FROM reservations r "
        "JOIN dining_tables t ON r.table_id = t.id "
        "LEFT JOIN reservation_items ri ON ri.reservation_id = r.id "
        "WHERE r.guest_id = ? AND r.status != 'cancelled' "
        "GROUP BY r.id"));
    q.addBindValue(guestId);
    if (q.exec()) {
        const int onlineDisc = PricingService::activeOnlineDiscountPercent();
        while (q.next()) {
            const BookingChannel ch = channelFromDbString(q.value(0).toString());
            const Money minDep = Money::fromMinor(q.value(1).toLongLong());
            const Money rawPre = Money::fromMinor(q.value(2).toLongLong());
            const Money effPre = (ch == BookingChannel::Online)
                ? rawPre.withDiscountPercent(onlineDisc)
                : rawPre;
            total += (effPre >= minDep) ? effPre : minDep;
        }
    }
    return total;
}

std::vector<GuestProfile> SqlGuestRepository::getAllGuests() const {
    std::vector<GuestProfile> list;
    const QMap<int, Money> spentMap = loadActualSpentByGuestId();
    QSqlQuery q(db_.connection());
    if (q.exec(GUEST_CRM_SELECT_SQL + QStringLiteral("ORDER BY g.is_vip DESC, visits_cnt DESC, g.id ASC"))) {
        while (q.next()) {
            GuestProfile gp = mapGuestWithStats(q);
            gp.totalSpent = spentMap.value(gp.id, Money(0));
            list.push_back(std::move(gp));
        }
    }
    return list;
}

GuestProfile SqlGuestRepository::getGuestById(int id) const {
    QSqlQuery q(db_.connection());
    q.prepare(GUEST_CRM_SELECT_SQL + QStringLiteral("WHERE g.id = ?"));
    q.addBindValue(id);
    if (q.exec() && q.next()) {
        GuestProfile gp = mapGuestWithStats(q);
        gp.totalSpent = loadActualSpentForGuest(gp.id);
        return gp;
    }
    return GuestProfile{};
}

GuestProfile SqlGuestRepository::findGuestByPhone(const QString& phone) const {
    const QString norm = PhoneUtils::normalizePhone(phone);
    if (norm.isEmpty()) return GuestProfile{};

    QSqlQuery q(db_.connection());
    q.prepare(GUEST_CRM_SELECT_SQL + QStringLiteral("WHERE g.phone_norm = ? OR g.phone = ? LIMIT 1"));
    q.addBindValue(norm);
    q.addBindValue(phone.trimmed());
    if (q.exec() && q.next()) {
        GuestProfile gp = mapGuestWithStats(q);
        gp.totalSpent = loadActualSpentForGuest(gp.id);
        return gp;
    }
    return GuestProfile{};
}

Result<int> SqlGuestRepository::saveGuest(GuestProfile& guest) {
    const QString name = guest.name.trimmed();
    if (name.isEmpty()) {
        return Result<int>::err(QStringLiteral("Имя гостя в CRM не может быть пустым."));
    }
    const QString norm = PhoneUtils::normalizePhone(guest.phone);
    if (norm.isEmpty()) {
        return Result<int>::err(QStringLiteral("Укажите корректный телефон гостя (минимум 7 цифр)."));
    }
    const QString displayPhone = PhoneUtils::formatDisplayPhone(guest.phone);

    SqlImmediateTransaction tx(db_.connection());
    if (!tx.isActive()) {
        return Result<int>::err(QStringLiteral("База данных временно занята."));
    }

    // Проверяем уникальность телефона среди других гостей
    QSqlQuery dup(db_.connection());
    dup.prepare(QStringLiteral("SELECT id FROM guests WHERE (phone_norm = ? OR phone = ?) AND id != ?"));
    dup.addBindValue(norm);
    dup.addBindValue(displayPhone);
    dup.addBindValue(guest.id);
    if (dup.exec() && dup.next()) {
        return Result<int>::err(QString("Гость с номером %1 уже зарегистрирован в CRM.").arg(displayPhone));
    }

    guest.name = name;
    guest.phone = displayPhone;

    if (guest.id <= 0) {
        QSqlQuery ins(db_.connection());
        ins.prepare(QStringLiteral(
            "INSERT INTO guests (name, phone, phone_norm, is_vip, is_blacklisted, no_show_count, notes, created_at) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, datetime('now', 'localtime'))"));
        ins.addBindValue(guest.name);
        ins.addBindValue(guest.phone);
        ins.addBindValue(norm);
        ins.addBindValue(guest.isVip ? 1 : 0);
        ins.addBindValue(guest.isBlacklisted ? 1 : 0);
        ins.addBindValue(std::max(0, guest.noShowCount));
        ins.addBindValue(nonNullStr(guest.notes));
        if (!ins.exec()) {
            return Result<int>::err(ins.lastError().text());
        }
        guest.id = ins.lastInsertId().toInt();
        if (!tx.commit()) {
            return Result<int>::err(db_.connection().lastError().text());
        }
        return Result<int>::ok(guest.id);
    } else {
        QSqlQuery upd(db_.connection());
        upd.prepare(QStringLiteral(
            "UPDATE guests SET name = ?, phone = ?, phone_norm = ?, is_vip = ?, "
            "is_blacklisted = ?, no_show_count = ?, notes = ? WHERE id = ?"));
        upd.addBindValue(guest.name);
        upd.addBindValue(guest.phone);
        upd.addBindValue(norm);
        upd.addBindValue(guest.isVip ? 1 : 0);
        upd.addBindValue(guest.isBlacklisted ? 1 : 0);
        upd.addBindValue(std::max(0, guest.noShowCount));
        upd.addBindValue(nonNullStr(guest.notes));
        upd.addBindValue(guest.id);
        if (!upd.exec() || upd.numRowsAffected() == 0) {
            return Result<int>::err(QStringLiteral("Не удалось обновить карточку гостя."));
        }
        if (!tx.commit()) {
            return Result<int>::err(db_.connection().lastError().text());
        }
        return Result<int>::ok(guest.id);
    }
}

StatusResult SqlGuestRepository::incrementNoShow(int guestId) {
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral("UPDATE guests SET no_show_count = no_show_count + 1 WHERE id = ?"));
    q.addBindValue(guestId);
    if (!q.exec() || q.numRowsAffected() == 0) {
        return StatusResult::err(QStringLiteral("Гость не найден."));
    }
    return StatusResult::ok();
}

// ============================================================================
// SqlSettingsRepository
// ============================================================================

SqlSettingsRepository::SqlSettingsRepository(Database& db) : db_(db) {}

RestaurantSettings SqlSettingsRepository::loadSettings() const {
    RestaurantSettings s;
    QSqlQuery q(db_.connection());
    if (q.exec(QStringLiteral("SELECT key, value FROM settings;"))) {
        while (q.next()) {
            const QString k = q.value(0).toString();
            const QString v = q.value(1).toString();
            if (k == QLatin1String("restaurant_name") && !v.trimmed().isEmpty()) {
                s.restaurantName = v.trimmed();
            } else if (k == QLatin1String("restaurant_subtitle") && !v.trimmed().isEmpty()) {
                s.restaurantSubtitle = v.trimmed();
            } else if (k == QLatin1String("currency_code") && !v.trimmed().isEmpty()) {
                s.currencyCode = v.trimmed().toUpper();
            } else if (k == QLatin1String("open_minutes")) {
                s.openMinutes = std::clamp(v.toInt(), 0, 23 * 60);
            } else if (k == QLatin1String("close_minutes")) {
                s.closeMinutes = std::clamp(v.toInt(), 60, ScheduleConfig::MAX_OVERNIGHT_CLOSE_MINUTES);
            } else if (k == QLatin1String("slot_minutes")) {
                s.slotMinutes = 30;
            } else if (k == QLatin1String("online_discount_pct")) {
                s.onlineDiscountPercent = std::clamp(v.toInt(), 0, 50);
            } else if (k == QLatin1String("avg_check_minor")) {
                s.avgCheckPerGuestMinor = std::max<qint64>(0, v.toLongLong());
            }
        }
    }
    if (s.closeMinutes < s.openMinutes + 60) {
        s.closeMinutes = s.openMinutes + 60;
    }
    return s;
}

StatusResult SqlSettingsRepository::saveSettings(const RestaurantSettings& settings) {
    if (settings.restaurantName.trimmed().isEmpty()) {
        return StatusResult::err(QStringLiteral("Название ресторана не может быть пустым."));
    }
    if (settings.currencyCode.trimmed().isEmpty()) {
        return StatusResult::err(QStringLiteral("Укажите код валюты расчётов (например, BYN)."));
    }
    if (settings.openMinutes < 0 || settings.openMinutes > 23 * 60) {
        return StatusResult::err(QStringLiteral("Время открытия должно быть в пределах 00:00–23:00."));
    }
    if (settings.closeMinutes < settings.openMinutes + 60 ||
        settings.closeMinutes > ScheduleConfig::MAX_OVERNIGHT_CLOSE_MINUTES) {
        return StatusResult::err(QStringLiteral("Время закрытия должно быть минимум на 1 час позже открытия (до 06:00 след. утра)."));
    }

    SqlTransaction tx(db_.connection());
    const QVector<QPair<QString, QString>> kv = {
        {QStringLiteral("restaurant_name"),     settings.restaurantName.trimmed()},
        {QStringLiteral("restaurant_subtitle"), settings.restaurantSubtitle.trimmed()},
        {QStringLiteral("currency_code"),       settings.currencyCode.trimmed().toUpper()},
        {QStringLiteral("open_minutes"),        QString::number(settings.openMinutes)},
        {QStringLiteral("close_minutes"),       QString::number(settings.closeMinutes)},
        {QStringLiteral("slot_minutes"),        QStringLiteral("30")},
        {QStringLiteral("online_discount_pct"), QString::number(std::clamp(settings.onlineDiscountPercent, 0, 50))},
        {QStringLiteral("avg_check_minor"),     QString::number(std::max<qint64>(0, settings.avgCheckPerGuestMinor))}
    };

    for (const auto& pair : kv) {
        QSqlQuery q(db_.connection());
        q.prepare(QStringLiteral("INSERT OR REPLACE INTO settings (key, value) VALUES (?, ?)"));
        q.addBindValue(pair.first);
        q.addBindValue(pair.second);
        if (!q.exec()) {
            return StatusResult::err(q.lastError().text());
        }
    }

    if (!tx.commit()) {
        return StatusResult::err(db_.connection().lastError().text());
    }
    return StatusResult::ok();
}

// ============================================================================
// SqlStaffRepository
// ============================================================================

SqlStaffRepository::SqlStaffRepository(Database& db) : db_(db) {}

std::vector<StaffUser> SqlStaffRepository::getAllStaff(bool includeInactive) const {
    std::vector<StaffUser> list;
    QSqlQuery q(db_.connection());
    const QString sql = includeInactive
        ? QStringLiteral("SELECT id, name, role, is_active FROM staff_users ORDER BY role DESC, id ASC")
        : QStringLiteral("SELECT id, name, role, is_active FROM staff_users WHERE is_active = 1 ORDER BY role DESC, id ASC");
    if (q.exec(sql)) {
        while (q.next()) {
            StaffUser u;
            u.id = q.value(0).toInt();
            u.name = q.value(1).toString();
            u.role = staffRoleFromDbString(q.value(2).toString());
            u.isActive = q.value(3).toInt() != 0;
            list.push_back(std::move(u));
        }
    }
    return list;
}

int SqlStaffRepository::findStaffIdByPin(const QString& cleanPin, bool includeInactive) const {
    if (cleanPin.size() < 4 || cleanPin.size() > 8) return 0;

    QSqlQuery q(db_.connection());
    const QString sql = includeInactive
        ? QStringLiteral("SELECT id, pin_salt, pin_hash FROM staff_users")
        : QStringLiteral("SELECT id, pin_salt, pin_hash FROM staff_users WHERE is_active = 1");
    if (q.exec(sql)) {
        while (q.next()) {
            const QString salt = q.value(1).toString();
            const QString expectedHash = q.value(2).toString();
            if (Database::verifyPinWithSalt(cleanPin, salt, expectedHash)) {
                return q.value(0).toInt();
            }
        }
    }
    return 0;
}

StaffUser SqlStaffRepository::authenticateByPin(const QString& plainPin) const {
    const QString cleanPin = plainPin.trimmed();
    if (cleanPin.size() < 4 || cleanPin.size() > 8) return StaffUser{};

    QSqlQuery q(db_.connection());
    if (q.exec(QStringLiteral("SELECT id, name, role, pin_salt, pin_hash FROM staff_users WHERE is_active = 1"))) {
        while (q.next()) {
            const QString salt = q.value(3).toString();
            const QString expectedHash = q.value(4).toString();
            if (Database::verifyPinWithSalt(cleanPin, salt, expectedHash)) {
                StaffUser u;
                u.id = q.value(0).toInt();
                u.name = q.value(1).toString();
                u.role = staffRoleFromDbString(q.value(2).toString());
                u.isActive = true;
                return u;
            }
        }
    }
    return StaffUser{};
}

StaffUser SqlStaffRepository::authenticateStaffByPin(int staffId, const QString& plainPin) const {
    if (staffId <= 0) return StaffUser{};
    const QString cleanPin = plainPin.trimmed();
    if (cleanPin.size() < 4 || cleanPin.size() > 8) return StaffUser{};

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "SELECT id, name, role, pin_salt, pin_hash FROM staff_users WHERE id = ? AND is_active = 1 LIMIT 1"));
    q.addBindValue(staffId);
    if (q.exec() && q.next()) {
        const QString salt = q.value(3).toString();
        const QString expectedHash = q.value(4).toString();
        if (Database::verifyPinWithSalt(cleanPin, salt, expectedHash)) {
            StaffUser u;
            u.id = q.value(0).toInt();
            u.name = q.value(1).toString();
            u.role = staffRoleFromDbString(q.value(2).toString());
            u.isActive = true;
            return u;
        }
    }
    return StaffUser{};
}

bool SqlStaffRepository::hasDefaultDemoPins() const {
    return authenticateByPin(QStringLiteral("0000")).id > 0 ||
           authenticateByPin(QStringLiteral("1111")).id > 0;
}

Result<int> SqlStaffRepository::addStaff(const QString& name, StaffRole role, const QString& plainPin) {
    const QString cleanName = name.trimmed();
    const QString cleanPin = plainPin.trimmed();
    if (cleanName.isEmpty()) {
        return Result<int>::err(QStringLiteral("Укажите имя сотрудника."));
    }
    if (cleanPin.size() < 4 || cleanPin.size() > 8) {
        return Result<int>::err(QStringLiteral("PIN-код должен состоять из 4–8 цифр."));
    }
    for (const QChar c : cleanPin) {
        if (!c.isDigit()) {
            return Result<int>::err(QStringLiteral("PIN-код должен содержать только цифры."));
        }
    }

    SqlImmediateTransaction tx(db_.connection());
    if (!tx.isActive()) {
        return Result<int>::err(QStringLiteral("База данных временно занята."));
    }

    if (findStaffIdByPin(cleanPin, true) > 0) {
        return Result<int>::err(QStringLiteral("Этот PIN-код уже используется другим сотрудником."));
    }
    for (qsizetype len = 4; len < cleanPin.size(); ++len) {
        if (findStaffIdByPin(cleanPin.left(len), true) > 0) {
            return Result<int>::err(QStringLiteral("PIN-код не может начинаться с действующего короткого PIN другого сотрудника."));
        }
    }

    const QString salt = QUuid::createUuid().toString(QUuid::Id128).left(16);
    const QString hash = Database::hashPinWithSalt(cleanPin, salt);

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "INSERT INTO staff_users (name, role, pin_salt, pin_hash, is_active) VALUES (?, ?, ?, ?, 1)"));
    q.addBindValue(cleanName);
    q.addBindValue(staffRoleToDbString(role));
    q.addBindValue(salt);
    q.addBindValue(hash);
    if (!q.exec()) {
        return Result<int>::err(q.lastError().text());
    }
    const int newId = q.lastInsertId().toInt();
    if (!tx.commit()) {
        return Result<int>::err(db_.connection().lastError().text());
    }
    return Result<int>::ok(newId);
}

StatusResult SqlStaffRepository::updateStaffPin(int staffId, const QString& newPlainPin) {
    const QString cleanPin = newPlainPin.trimmed();
    if (cleanPin.size() < 4 || cleanPin.size() > 8) {
        return StatusResult::err(QStringLiteral("PIN-код должен состоять из 4–8 цифр."));
    }
    for (const QChar c : cleanPin) {
        if (!c.isDigit()) {
            return StatusResult::err(QStringLiteral("PIN-код должен содержать только цифры."));
        }
    }

    SqlImmediateTransaction tx(db_.connection());
    if (!tx.isActive()) {
        return StatusResult::err(QStringLiteral("База данных временно занята."));
    }

    const int otherId = findStaffIdByPin(cleanPin, true);
    if (otherId > 0 && otherId != staffId) {
        return StatusResult::err(QStringLiteral("Этот PIN-код уже занят другим сотрудником."));
    }
    for (qsizetype len = 4; len < cleanPin.size(); ++len) {
        const int prefixOwner = findStaffIdByPin(cleanPin.left(len), true);
        if (prefixOwner > 0 && prefixOwner != staffId) {
            return StatusResult::err(QStringLiteral("PIN-код не может начинаться с действующего короткого PIN другого сотрудника."));
        }
    }

    const QString salt = QUuid::createUuid().toString(QUuid::Id128).left(16);
    const QString hash = Database::hashPinWithSalt(cleanPin, salt);

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral("UPDATE staff_users SET pin_salt = ?, pin_hash = ? WHERE id = ?"));
    q.addBindValue(salt);
    q.addBindValue(hash);
    q.addBindValue(staffId);
    if (!q.exec() || q.numRowsAffected() == 0) {
        return StatusResult::err(QStringLiteral("Сотрудник не найден."));
    }
    if (!tx.commit()) {
        return StatusResult::err(db_.connection().lastError().text());
    }
    return StatusResult::ok();
}

StatusResult SqlStaffRepository::setStaffActive(int staffId, bool active) {
    SqlImmediateTransaction tx(db_.connection());
    if (!tx.isActive()) {
        return StatusResult::err(QStringLiteral("База данных временно занята."));
    }

    if (!active) {
        // Не позволяем деактивировать последнего активного управляющего!
        QSqlQuery roleQ(db_.connection());
        roleQ.prepare(QStringLiteral("SELECT role, is_active FROM staff_users WHERE id = ?"));
        roleQ.addBindValue(staffId);
        if (roleQ.exec() && roleQ.next() &&
            roleQ.value(0).toString() == QLatin1String("manager") &&
            roleQ.value(1).toInt() != 0) {
            QSqlQuery mgrCount(db_.connection());
            if (mgrCount.exec(QStringLiteral(
                    "SELECT COUNT(*) FROM staff_users WHERE role = 'manager' AND is_active = 1")) &&
                mgrCount.next() && mgrCount.value(0).toInt() <= 1) {
                return StatusResult::err(QStringLiteral("Нельзя отключить единственного активного управляющего."));
            }
        }
    }

    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral("UPDATE staff_users SET is_active = ? WHERE id = ?"));
    q.addBindValue(active ? 1 : 0);
    q.addBindValue(staffId);
    if (!q.exec() || q.numRowsAffected() == 0) {
        return StatusResult::err(QStringLiteral("Сотрудник не найден."));
    }
    if (!tx.commit()) {
        return StatusResult::err(db_.connection().lastError().text());
    }
    return StatusResult::ok();
}

// ============================================================================
// SqlAuditRepository
// ============================================================================

SqlAuditRepository::SqlAuditRepository(Database& db) : db_(db) {}

void SqlAuditRepository::appendLog(const QString& staffName,
                                   StaffRole staffRole,
                                   const QString& action,
                                   const QString& entityType,
                                   const QString& entityId,
                                   const QString& details) {
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "INSERT INTO audit_log (staff_name, staff_role, action, entity_type, entity_id, details) "
        "VALUES (?, ?, ?, ?, ?, ?)"));
    q.addBindValue(staffName.trimmed().isEmpty() ? QStringLiteral("Система") : staffName.trimmed());
    q.addBindValue(staffRoleToDbString(staffRole));
    q.addBindValue(action);
    q.addBindValue(entityType);
    q.addBindValue(entityId);
    q.addBindValue(details);
    q.exec();
}

std::vector<AuditEntry> SqlAuditRepository::getRecentLogs(int limit) const {
    std::vector<AuditEntry> list;
    QSqlQuery q(db_.connection());
    q.prepare(QStringLiteral(
        "SELECT id, created_at, staff_name, staff_role, action, entity_type, entity_id, details "
        "FROM audit_log ORDER BY id DESC LIMIT ?"));
    q.addBindValue(std::clamp(limit, 1, 1000));
    if (q.exec()) {
        while (q.next()) {
            AuditEntry e;
            e.id = q.value(0).toInt();
            e.createdAt = q.value(1).toString();
            e.staffName = q.value(2).toString();
            e.staffRole = staffRoleFromDbString(q.value(3).toString());
            e.action = q.value(4).toString();
            e.entityType = q.value(5).toString();
            e.entityId = q.value(6).toString();
            e.details = q.value(7).toString();
            list.push_back(std::move(e));
        }
    }
    return list;
}

} // namespace Olkha
