#ifndef OLKHA_CORE_SERVICES_RECOMMENDATION_SERVICES_HPP
#define OLKHA_CORE_SERVICES_RECOMMENDATION_SERVICES_HPP

#include "../domain/Entities.hpp"
#include "../ports/IRepositories.hpp"
#include "DaySchedule.hpp"
#include <vector>

namespace Olkha {

class TableRecommender {
public:
    TableRecommender(const AvailabilityService& availability,
                     const IReviewRepository& reviewRepo);

    [[nodiscard]] std::vector<TableRecommendation> recommendTables(const TablePreference& pref) const;
    [[nodiscard]] std::vector<TableRecommendation> recommendTablesWithSchedule(
        const TablePreference& pref,
        const DaySchedule& schedule,
        const QMap<int, double>& tableRatings) const;

private:
    const AvailabilityService& availability_;
    const IReviewRepository& reviewRepo_;
};

class MenuComposer {
public:
    MenuComposer(const IDishRepository& dishRepo,
                 const IReviewRepository& reviewRepo);

    [[nodiscard]] std::vector<MenuSetRecommendation> recommendMenuSets(const MenuPreference& pref) const;

private:
    const IDishRepository& dishRepo_;
    const IReviewRepository& reviewRepo_;
};

} // namespace Olkha

#endif // OLKHA_CORE_SERVICES_RECOMMENDATION_SERVICES_HPP
