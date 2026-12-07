#include "RecommendationServices.hpp"
#include <algorithm>
#include <cmath>

namespace Olkha {

TableRecommender::TableRecommender(const AvailabilityService& availability,
                                   const IReviewRepository& reviewRepo)
    : availability_(availability)
    , reviewRepo_(reviewRepo) {}

std::vector<TableRecommendation> TableRecommender::recommendTables(const TablePreference& pref) const {
    const DaySchedule schedule = availability_.loadDaySchedule(pref.visitDate);
    const QMap<int, double> ratings = reviewRepo_.getAverageRatingsByTable();
    return recommendTablesWithSchedule(pref, schedule, ratings);
}

std::vector<TableRecommendation> TableRecommender::recommendTablesWithSchedule(
    const TablePreference& pref,
    const DaySchedule& schedule,
    const QMap<int, double>& tableRatings) const {

    std::vector<TableRecommendation> recs;
    if (pref.startMinutes < schedule.openMinutes() ||
        pref.startMinutes + ScheduleConfig::MIN_DURATION_MINUTES > schedule.closeMinutes()) {
        return recs;
    }
    const int effDur = std::max(
        ScheduleConfig::MIN_DURATION_MINUTES,
        std::min(pref.durationMinutes, schedule.closeMinutes() - pref.startMinutes));

    for (const auto& t : schedule.tables()) {
        if (!t.isActive) continue;
        if (t.capacity < pref.partySize) continue;
        if (!pref.preferredZone.isEmpty() &&
            pref.preferredZone != QStringLiteral("Любая зона") &&
            t.zone != pref.preferredZone) {
            continue;
        }
        if (!schedule.isTableAvailable(t.id, pref.startMinutes, effDur)) {
            continue;
        }

        TableRecommendation rec;
        rec.table = t;
        rec.avgRating = tableRatings.value(t.id, 0.0);
        rec.freeMinutesWindow = schedule.freeMinutesFrom(t.id, pref.startMinutes);
        int score = 50;

        const int extra = t.capacity - pref.partySize;
        if (extra == 0) {
            score += 18;
            rec.reasons << QString("Точное совпадение вместимости (%1 чел.)").arg(t.capacity);
        } else if (extra <= 2) {
            score += 10;
            rec.reasons << QString("Комфортный запас мест (%1 чел.)").arg(t.capacity);
        } else {
            score -= std::min(15, extra * 3);
        }

        if (pref.occasion.contains(QStringLiteral("Свидание"), Qt::CaseInsensitive)) {
            if (t.nearWindow) { score += 15; rec.reasons << QStringLiteral("Панорамный вид на Свислочь для романтики"); }
            if (t.isQuiet)    { score += 10; rec.reasons << QStringLiteral("Тихое уединённое расположение"); }
        } else if (pref.occasion.contains(QStringLiteral("Деловая"), Qt::CaseInsensitive)) {
            if (t.isQuiet)    { score += 16; rec.reasons << QStringLiteral("Тихая зона для деловых переговоров"); }
            if (t.hasOutlet)  { score += 12; rec.reasons << QStringLiteral("Розетка 220В/USB для ноутбука"); }
            if (t.zoneKind == ZoneKind::Vip) { score += 10; rec.reasons << QStringLiteral("Статусная обстановка VIP-зала у камина"); }
        } else if (pref.occasion.contains(QStringLiteral("День рождения"), Qt::CaseInsensitive)) {
            if (t.hasSofa)    { score += 14; rec.reasons << QStringLiteral("Просторные диваны для компании"); }
            if (t.zoneKind == ZoneKind::Vip || t.zoneKind == ZoneKind::Terrace) {
                score += 12;
                rec.reasons << QStringLiteral("Отличная зона для торжества");
            }
        } else if (pref.occasion.contains(QStringLiteral("Семейный"), Qt::CaseInsensitive)) {
            if (t.hasSofa)    { score += 14; rec.reasons << QStringLiteral("Мягкие диваны для отдыха с семьёй"); }
            if (t.isQuiet)    { score += 8;  rec.reasons << QStringLiteral("Спокойная семейная обстановка"); }
        }

        if (pref.preferWindow && t.nearWindow) { score += 10; rec.reasons << QStringLiteral("Выполнено: у панорамного окна"); }
        if (pref.preferQuiet && t.isQuiet)     { score += 10; rec.reasons << QStringLiteral("Выполнено: тихая зона"); }
        if (pref.needOutlet && t.hasOutlet)    { score += 10; rec.reasons << QStringLiteral("Выполнено: розетка 220В"); }
        if (pref.preferSofa && t.hasSofa)      { score += 10; rec.reasons << QStringLiteral("Выполнено: мягкий диван"); }

        if (rec.avgRating >= 4.5) {
            score += 8;
            rec.reasons << QString("Высокий рейтинг гостей (%1/5.0)").arg(rec.avgRating, 0, 'f', 1);
        }

        rec.matchScore = std::clamp(score, 10, 99);
        if (rec.reasons.isEmpty()) {
            rec.reasons << QStringLiteral("Свободный подходящий столик");
        }
        recs.push_back(std::move(rec));
    }

    std::sort(recs.begin(), recs.end(), [](const TableRecommendation& a, const TableRecommendation& b) {
        if (a.matchScore != b.matchScore) return a.matchScore > b.matchScore;
        return a.avgRating > b.avgRating;
    });
    return recs;
}

MenuComposer::MenuComposer(const IDishRepository& dishRepo,
                           const IReviewRepository& reviewRepo)
    : dishRepo_(dishRepo)
    , reviewRepo_(reviewRepo) {}

std::vector<MenuSetRecommendation> MenuComposer::recommendMenuSets(const MenuPreference& pref) const {
    std::vector<MenuSetRecommendation> sets;
    const auto allDishes = dishRepo_.getAllDishes(false);
    const QMap<int, double> dishRatings = reviewRepo_.getAverageRatingsByDish();

    auto matchesPref = [&pref](const DishInfo& d) {
        if (pref.avoidSpicy && d.tags.contains(QStringLiteral("острое"), Qt::CaseInsensitive)) return false;
        if (!pref.dietaryTag.isEmpty() &&
            pref.dietaryTag != QStringLiteral("Все") &&
            pref.dietaryTag != QStringLiteral("Все теги") &&
            !d.tags.contains(pref.dietaryTag, Qt::CaseInsensitive)) {
            return false;
        }
        return true;
    };

    std::vector<DishInfo> starters, mains, desserts, drinks;
    for (const auto& d : allDishes) {
        if (!matchesPref(d)) continue;
        if (d.course == Course::Starter || d.course == Course::Soup) starters.push_back(d);
        else if (d.course == Course::Main) mains.push_back(d);
        else if (d.course == Course::Dessert) desserts.push_back(d);
        else if (d.course == Course::Drink) drinks.push_back(d);
    }

    if (drinks.empty()) {
        for (const auto& d : allDishes) {
            if (d.course == Course::Drink &&
                (!pref.avoidSpicy || !d.tags.contains(QStringLiteral("острое"), Qt::CaseInsensitive))) {
                drinks.push_back(d);
            }
        }
    }
    const bool strictDietRequested = !pref.dietaryTag.isEmpty() &&
        pref.dietaryTag != QStringLiteral("Все") &&
        pref.dietaryTag != QStringLiteral("Все теги");
    if (desserts.empty() && !strictDietRequested) {
        for (const auto& d : allDishes) {
            if (d.course == Course::Dessert &&
                (!pref.avoidSpicy || !d.tags.contains(QStringLiteral("острое"), Qt::CaseInsensitive))) {
                desserts.push_back(d);
            }
        }
    }

    auto dishRank = [&dishRatings](const DishInfo& a, const DishInfo& b) {
        const double scoreA = dishRatings.value(a.id, 0.0) + (a.tags.contains(QStringLiteral("хит шефа"), Qt::CaseInsensitive) ? 0.4 : 0.0);
        const double scoreB = dishRatings.value(b.id, 0.0) + (b.tags.contains(QStringLiteral("хит шефа"), Qt::CaseInsensitive) ? 0.4 : 0.0);
        if (std::abs(scoreA - scoreB) > 0.05) return scoreA > scoreB;
        return a.price < b.price;
    };

    std::sort(starters.begin(), starters.end(), dishRank);
    std::sort(mains.begin(), mains.end(), dishRank);
    std::sort(desserts.begin(), desserts.end(), dishRank);
    std::sort(drinks.begin(), drinks.end(), dishRank);

    const Money starterBudgetLimit = Money::fromMinor(pref.maxBudget.minor() * 88 / 100);

    for (size_t i = 0; i < mains.size() && sets.size() < 3; ++i) {
        if (mains[i].price > pref.maxBudget) continue;
        if (pref.maxCalories > 0 && mains[i].calories > pref.maxCalories) continue;

        MenuSetRecommendation s;
        s.dishes.push_back(mains[i]);
        s.totalPrice += mains[i].price;
        s.totalCalories += mains[i].calories;
        s.maxPrepTimeMin = mains[i].prepTimeMin;

        for (size_t k = 0; k < starters.size(); ++k) {
            const auto& st = starters[(i + k) % starters.size()];
            if (s.totalPrice + st.price <= starterBudgetLimit &&
                (pref.maxCalories <= 0 || s.totalCalories + st.calories <= pref.maxCalories)) {
                s.dishes.insert(s.dishes.begin(), st);
                s.totalPrice += st.price;
                s.totalCalories += st.calories;
                s.maxPrepTimeMin = std::max(s.maxPrepTimeMin, st.prepTimeMin);
                break;
            }
        }
        for (size_t k = 0; k < drinks.size(); ++k) {
            const auto& dr = drinks[(i + k) % drinks.size()];
            if (s.totalPrice + dr.price <= pref.maxBudget &&
                (pref.maxCalories <= 0 || s.totalCalories + dr.calories <= pref.maxCalories)) {
                s.dishes.push_back(dr);
                s.totalPrice += dr.price;
                s.totalCalories += dr.calories;
                s.maxPrepTimeMin = std::max(s.maxPrepTimeMin, dr.prepTimeMin);
                break;
            }
        }
        for (size_t k = 0; k < desserts.size(); ++k) {
            const auto& ds = desserts[(i + k) % desserts.size()];
            if (s.totalPrice + ds.price <= pref.maxBudget &&
                (pref.maxCalories <= 0 || s.totalCalories + ds.calories <= pref.maxCalories)) {
                s.dishes.push_back(ds);
                s.totalPrice += ds.price;
                s.totalCalories += ds.calories;
                s.maxPrepTimeMin = std::max(s.maxPrepTimeMin, ds.prepTimeMin);
                break;
            }
        }

        if (sets.empty()) {
            s.title = QStringLiteral("Сет №1 «Выбор Шефа и Гостей»");
            s.explanation = QStringLiteral("Лидеры рейтинга отзывов в рамках вашего бюджета");
        } else if (sets.size() == 1) {
            s.title = QStringLiteral("Сет №2 «Белорусско-европейская гармония»");
            s.explanation = QStringLiteral("Авторский курс с акцентом на локальные и сезонные продукты");
        } else {
            s.title = QStringLiteral("Сет №3 «Лёгкий вечер у Свислочи»");
            s.explanation = QStringLiteral("Сбалансированный курс по калорийности и скорости подачи");
        }
        sets.push_back(std::move(s));
    }
    return sets;
}

} // namespace Olkha
