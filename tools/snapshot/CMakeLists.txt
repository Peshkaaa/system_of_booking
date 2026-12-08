qt_add_executable(olkha_snapshot
    main.cpp
)

target_link_libraries(olkha_snapshot PRIVATE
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
    Qt6::Test
)
