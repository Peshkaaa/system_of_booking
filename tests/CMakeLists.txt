qt_add_executable(tst_core
    core/tst_core.cpp
)
target_link_libraries(tst_core PRIVATE
    olkha_core
    Qt6::Core
    Qt6::Test
)
add_test(NAME tst_core COMMAND tst_core)

qt_add_executable(tst_data
    data/tst_data.cpp
)
target_link_libraries(tst_data PRIVATE
    olkha_core
    olkha_data
    Qt6::Core
    Qt6::Sql
    Qt6::Test
)
add_test(NAME tst_data COMMAND tst_data)

qt_add_executable(tst_app
    app/tst_app.cpp
)
target_link_libraries(tst_app PRIVATE
    olkha_core
    olkha_data
    olkha_ui
    olkha_uiplugin
    Qt6::Core
    Qt6::Gui
    Qt6::Sql
    Qt6::Qml
    Qt6::Quick
    Qt6::Test
)
add_test(NAME tst_app COMMAND tst_app)

qt_add_executable(tst_qml
    qml/tst_qml.cpp
)
target_link_libraries(tst_qml PRIVATE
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
add_test(NAME tst_qml COMMAND tst_qml -platform offscreen)
