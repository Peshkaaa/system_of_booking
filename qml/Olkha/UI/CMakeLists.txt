qt_policy(SET QTP0004 NEW)

set_source_files_properties(theme/Theme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(olkha_ui
    URI Olkha.UI
    VERSION 1.0
    STATIC
    SOURCES
        ${CMAKE_SOURCE_DIR}/src/app/Models.hpp
        ${CMAKE_SOURCE_DIR}/src/app/Models.cpp
        ${CMAKE_SOURCE_DIR}/src/app/DishImageProvider.hpp
        ${CMAKE_SOURCE_DIR}/src/app/DishImageProvider.cpp
        ${CMAKE_SOURCE_DIR}/src/app/AppController.hpp
        ${CMAKE_SOURCE_DIR}/src/app/AppController.cpp
    QML_FILES
        Main.qml
        AppShell.qml
        theme/Theme.qml
        components/OIcon.qml
        components/OCard.qml
        components/OButton.qml
        components/OChip.qml
        components/OStatusPill.qml
        components/OTextField.qml
        components/OComboBox.qml
        components/OSpinBox.qml
        components/OKpiCard.qml
        components/OToast.qml
        components/OToolTip.qml
        components/OEmptyState.qml
        components/OCalendarPopup.qml
        components/BarChart.qml
        components/DonutChart.qml
        components/ODishPhoto.qml
        floor/TableTimeline.qml
        floor/DayGanttView.qml
        floor/FloorPlan.qml
        floor/TableCard.qml
        dialogs/ConfirmDialog.qml
        dialogs/PinLockScreen.qml
        dialogs/TableEditorDialog.qml
        dialogs/RescheduleDialog.qml
        dialogs/CommentDialog.qml
        dialogs/ReceiptDialog.qml
        dialogs/DishEditorDialog.qml
        dialogs/PreorderEditorDialog.qml
        pages/FloorPage.qml
        pages/BookingPage.qml
        pages/RecommendPage.qml
        pages/MenuPage.qml
        pages/GuestsPage.qml
        pages/ReviewsPage.qml
        pages/SettingsPage.qml
    RESOURCES
        assets/dishes/dish_01.jpg
        assets/dishes/dish_02.jpg
        assets/dishes/dish_03.jpg
        assets/dishes/dish_04.jpg
        assets/dishes/dish_05.jpg
        assets/dishes/dish_06.jpg
        assets/dishes/dish_07.jpg
        assets/dishes/dish_08.jpg
        assets/dishes/dish_09.jpg
        assets/dishes/dish_10.jpg
        assets/dishes/dish_11.jpg
        assets/dishes/dish_12.jpg
        assets/dishes/dish_13.jpg
        assets/dishes/dish_14.jpg
)

target_include_directories(olkha_ui PUBLIC
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/src/app
)

target_link_libraries(olkha_ui PUBLIC
    olkha_core
    olkha_data
    Qt6::Core
    Qt6::Gui
    Qt6::Sql
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickTemplates2
    Qt6::Svg
)
