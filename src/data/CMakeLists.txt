set(CMAKE_AUTORCC ON)

add_library(olkha_data STATIC
    Database.hpp
    Database.cpp
    SqlRow.hpp
    SqlRepositories.hpp
    SqlRepositories.cpp
    sql/sql_resources.qrc
)

target_include_directories(olkha_data PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_link_libraries(olkha_data PUBLIC
    olkha_core
    Qt6::Core
    Qt6::Sql
)
