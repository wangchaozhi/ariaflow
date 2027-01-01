cmake_minimum_required(VERSION 3.21)

project(AriaFlow VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Gui
    Qml
    Quick
    QuickControls2
    QuickDialogs2
    QuickLayouts
    Network
    Sql
)

find_package(LibtorrentRasterbar CONFIG QUIET)

qt_standard_project_setup(REQUIRES 6.5)

set(APP_ICON_MACOS "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/AriaFlow.icns")
set_source_files_properties(${APP_ICON_MACOS} PROPERTIES
    MACOSX_PACKAGE_LOCATION "Resources"
)

set(APP_PLATFORM_SOURCES)
if(APPLE AND NOT IOS)
    list(APPEND APP_PLATFORM_SOURCES ${APP_ICON_MACOS})
elseif(WIN32)
    list(APPEND APP_PLATFORM_SOURCES resources/windows/ariaflow.rc)
endif()

qt_add_executable(AriaFlow
    src/main.cpp
    src/core/DownloadTask.h
    src/core/TorrentParser.h
    src/core/TorrentParser.cpp
    src/core/LibtorrentEngine.h
    src/core/LibtorrentEngine.cpp
    src/core/HistoryDatabase.h
    src/core/HistoryDatabase.cpp
    src/core/SystemProxyHelper.h
    src/core/SystemProxyHelper.cpp
    src/core/Aria2RpcClient.h
    src/core/Aria2RpcClient.cpp
    src/core/BtTrackerManager.h
    src/core/BtTrackerManager.cpp
    src/core/Aria2EngineInstaller.h
    src/core/Aria2EngineInstaller.cpp
    src/core/Aria2ProcessManager.h
    src/core/Aria2ProcessManager.cpp
    src/core/TaskListModel.h
    src/core/TaskListModel.cpp
    src/core/AppController.h
    src/core/AppController.cpp
    ${APP_PLATFORM_SOURCES}
)

qt_add_resources(AriaFlow "app_icons"
    PREFIX "/icons"
    BASE "resources/icons"
    FILES
        resources/icons/appicon.png
)

set_source_files_properties(qml/theme/Theme.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(AriaFlow
    URI AriaFlow
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/theme/Theme.qml
        qml/components/TaskCard.qml
        qml/components/TaskInspector.qml
        qml/components/NewTaskDialog.qml
        qml/components/ProxySettingsDialog.qml
)

set_target_properties(AriaFlow PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_ICON_FILE "AriaFlow.icns"
    MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.wangchaozhi.ariaflow"
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    WIN32_EXECUTABLE TRUE
)

if(NOT APPLE)
    # Avoid colliding with the QML module directory "AriaFlow/" on Linux/Windows
    set_target_properties(AriaFlow PROPERTIES OUTPUT_NAME "ariaflow")
endif()

target_include_directories(AriaFlow PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(AriaFlow PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickDialogs2
    Qt6::QuickLayouts
    Qt6::Network
    Qt6::Sql
)

if(LibtorrentRasterbar_FOUND)
    # Prevent ABI mismatch when linking Release-built libtorrent-rasterbar (e.g. Homebrew) in Debug builds.
    get_target_property(_lt_defs LibtorrentRasterbar::torrent-rasterbar INTERFACE_COMPILE_DEFINITIONS)
    if(_lt_defs)
        list(REMOVE_ITEM _lt_defs "$<$<CONFIG:Debug>:TORRENT_USE_ASSERTS>")
        set_target_properties(LibtorrentRasterbar::torrent-rasterbar PROPERTIES
            INTERFACE_COMPILE_DEFINITIONS "${_lt_defs}"
        )
    endif()
    message(STATUS "AriaFlow: libtorrent-rasterbar enabled (dual-engine BT/uTP mode)")
    target_link_libraries(AriaFlow PRIVATE LibtorrentRasterbar::torrent-rasterbar)
    target_compile_definitions(AriaFlow PRIVATE ARIAFLOW_HAS_LIBTORRENT=1)
else()
    message(STATUS "AriaFlow: libtorrent-rasterbar not found, using aria2-only mode")
endif()

option(ARIAFLOW_BUILD_TESTS "Build unit tests" ON)
if(ARIAFLOW_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
