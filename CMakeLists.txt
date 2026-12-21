cmake_minimum_required(VERSION 3.21)

project(OlkhaBooking
    VERSION 1.0.0
    DESCRIPTION "Ольха — Система бронирования и управления залом ресторана (Qt 6 / QML / SQLite)"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /utf-8 /Zc:__cplusplus)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -finput-charset=UTF-8 -fexec-charset=UTF-8)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Gui
    Sql
    Qml
    Quick
    QuickControls2
    QuickTemplates2
    Svg
    Test
    QuickTest
)

qt_standard_project_setup(REQUIRES 6.5)
if(POLICY QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()

enable_testing()

add_subdirectory(src/core)
add_subdirectory(src/data)
add_subdirectory(qml/Olkha/UI)

set(OLKHA_APP_RESOURCES
    resources/app_resources.qrc
)
if(WIN32)
    list(APPEND OLKHA_APP_RESOURCES resources/app.rc)
endif()

qt_add_executable(OlkhaBooking
    src/main.cpp
    ${OLKHA_APP_RESOURCES}
)

set_target_properties(OlkhaBooking PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)

target_link_libraries(OlkhaBooking PRIVATE
    olkha_core
    olkha_data
    olkha_ui
    olkha_uiplugin
    Qt6::Core
    Qt6::Gui
    Qt6::Sql
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Svg
)

if(WIN32)
    target_link_libraries(OlkhaBooking PRIVATE ole32 uuid)
endif()

add_subdirectory(tools/snapshot)
add_subdirectory(tests)

include(cmake/Deploy.cmake)
