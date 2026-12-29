find_package(Qt6 REQUIRED COMPONENTS Test QuickTest)

set(HYPRSPACE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../src")

qt_add_executable(tst_core tst_core.cpp)
target_link_libraries(tst_core PRIVATE horizon_core Qt6::Test)
target_compile_definitions(tst_core PRIVATE HYPRSPACE_SOURCE_DIR="${HYPRSPACE_SOURCE_DIR}")
add_test(NAME core COMMAND tst_core)

qt_add_executable(tst_engine tst_engine.cpp FakeHyprctl.hpp)
target_link_libraries(tst_engine PRIVATE horizon_core Qt6::Test)
add_test(NAME engine COMMAND tst_engine)

# Persistence runs only inside temporary directories.
qt_add_executable(tst_store tst_store.cpp)
target_link_libraries(tst_store PRIVATE horizon_core Qt6::Test)
add_test(NAME store COMMAND tst_store)

qt_add_executable(tst_profiles tst_profiles.cpp FakeConfig.hpp FakeHyprctl.hpp)
target_link_libraries(tst_profiles PRIVATE horizon_core Qt6::Test)
add_test(NAME profiles COMMAND tst_profiles)

qt_add_executable(tst_persistence tst_persistence.cpp FakeConfig.hpp FakeHyprctl.hpp)
target_link_libraries(tst_persistence PRIVATE horizon_core Qt6::Test)
add_test(NAME persistence COMMAND tst_persistence)

qt_add_executable(tst_qml tst_qml.cpp FakeConfig.hpp FakeHyprctl.hpp)
target_link_libraries(tst_qml PRIVATE horizon_core horizon_uiplugin Qt6::QuickTest Qt6::Quick Qt6::QuickControls2)
target_compile_definitions(tst_qml PRIVATE QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml")
add_test(NAME qml COMMAND tst_qml)
set_tests_properties(qml PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

# The real application must start and load its QML without contacting the compositor.
add_test(NAME smoke COMMAND hyprspace-settings --smoke-test)
set_tests_properties(smoke PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT 15)

# Optional end-to-end transport check. The server is a private test socket.
find_program(HORIZON_HYPRCTL hyprctl)
find_package(Lua 5.3 QUIET)
if(LUA_FOUND)
    target_compile_definitions(tst_store PRIVATE HORIZON_HAVE_LUA)
    target_include_directories(tst_store PRIVATE ${LUA_INCLUDE_DIR})
    target_link_libraries(tst_store PRIVATE ${LUA_LIBRARIES})
endif()
if(HORIZON_HYPRCTL AND LUA_FOUND AND TARGET Qt6::Network)
    qt_add_executable(tst_transport tst_transport.cpp)
    target_compile_definitions(tst_transport PRIVATE TEST_HYPRCTL="${HORIZON_HYPRCTL}")
    target_include_directories(tst_transport PRIVATE ${LUA_INCLUDE_DIR})
    target_link_libraries(tst_transport PRIVATE horizon_core Qt6::Test Qt6::Network ${LUA_LIBRARIES})
    add_test(NAME transport COMMAND tst_transport)
    set_tests_properties(transport PROPERTIES TIMEOUT 30 ENVIRONMENT "HYPRLAND_INSTANCE_SIGNATURE=studio_test")
endif()
