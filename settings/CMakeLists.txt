cmake_minimum_required(VERSION 3.21)
project(HyprspaceSettings LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(GNUInstallDirs)

option(HORIZON_BUILD_TESTS "Build Horizon Studio automated tests" ON)

find_package(Qt6 REQUIRED COMPONENTS Core Concurrent Quick QuickControls2)
qt_standard_project_setup(REQUIRES 6.5)
if(QT_KNOWN_POLICY_QTP0004 OR Qt6_VERSION VERSION_GREATER_EQUAL "6.8")
    qt_policy(SET QTP0004 NEW)
endif()

# Typed schema, validation, Lua serialization and session engine (no QML dependency).
qt_add_library(horizon_core STATIC
    core/SettingsSchema.cpp core/SettingsSchema.hpp
    core/Values.cpp core/Values.hpp
    core/CommandRunner.cpp core/CommandRunner.hpp
    core/SessionEngine.cpp core/SessionEngine.hpp
    core/SessionController.cpp core/SessionController.hpp
    core/SafeFile.cpp core/SafeFile.hpp
    core/OverrideStore.cpp core/OverrideStore.hpp
    core/ProfileStore.cpp core/ProfileStore.hpp
    core/Persistence.cpp core/Persistence.hpp
)
target_include_directories(horizon_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/core)
target_link_libraries(horizon_core PUBLIC Qt6::Core Qt6::Concurrent)
qt_add_resources(horizon_core horizon_schema PREFIX /horizon FILES schema/settings.json)

# QML user interface as a static module, shared by the application and QML tests.
qt_add_library(horizon_ui STATIC)
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(horizon_ui
    URI Horizon
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Horizon"
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/HText.qml
        qml/HButton.qml
        qml/HSwitch.qml
        qml/HSlider.qml
        qml/HScroll.qml
        qml/Glyph.qml
        qml/PreviewStrip.qml
        qml/ConfirmDialog.qml
        qml/StudioPage.qml
        qml/SettingRow.qml
        qml/StoragePanel.qml
        qml/ProfileSection.qml
        qml/AppRulesSection.qml
        qml/HField.qml
        qml/NumberField.qml
        qml/Strings.js
)
qt_add_resources(horizon_ui horizon_brand PREFIX /horizon BASE ../assets FILES ../assets/brand/logo.svg)
target_link_libraries(horizon_ui PRIVATE Qt6::Quick Qt6::QuickControls2)

qt_add_executable(hyprspace-settings main.cpp)
target_link_libraries(hyprspace-settings PRIVATE horizon_core horizon_uiplugin Qt6::Quick Qt6::QuickControls2)

# The menu entry holds the full path, so it also works when a graphical session does
# not have the folder in PATH. Choose the prefix when configuring, not when installing.
configure_file(packaging/hyprspace-settings.desktop.in hyprspace-settings.desktop @ONLY)
install(TARGETS hyprspace-settings RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/hyprspace-settings.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ../assets/brand/app-icon.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME hyprspace-settings.svg)

if(HORIZON_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
