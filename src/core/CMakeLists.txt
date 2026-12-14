add_library(olkha_core STATIC
    domain/Result.hpp
    domain/Money.hpp
    domain/TimeRange.hpp
    domain/Enums.hpp
    domain/Entities.hpp
    domain/QrCode.hpp
    domain/QrCode.cpp
    ports/IRepositories.hpp
    services/DaySchedule.hpp
    services/DaySchedule.cpp
    services/PricingService.hpp
    services/RecommendationServices.hpp
    services/RecommendationServices.cpp
    services/ReservationService.hpp
    services/ReservationService.cpp
    services/AnalyticsService.hpp
    services/AnalyticsService.cpp
)

target_include_directories(olkha_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_link_libraries(olkha_core PUBLIC
    Qt6::Core
)
