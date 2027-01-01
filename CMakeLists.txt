cmake_minimum_required(VERSION 3.21)

if(APPLE AND NOT IOS)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "14.0" CACHE STRING "Minimum macOS deployment version")
endif()

set(ARIAFLOW_VERSION "0.1.0" CACHE STRING "Application version (MAJOR.MINOR.PATCH)")
if(NOT ARIAFLOW_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "ARIAFLOW_VERSION must match MAJOR.MINOR.PATCH, got: '${ARIAFLOW_VERSION}'")
endif()

project(AriaFlow VERSION ${ARIAFLOW_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

if(MSVC)
    add_compile_options(/utf-8)
endif()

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

option(ARIAFLOW_REQUIRE_LIBTORRENT "Fail configure if libtorrent-rasterbar is not found" OFF)
if(ARIAFLOW_REQUIRE_LIBTORRENT)
    find_package(LibtorrentRasterbar CONFIG REQUIRED)
else()
    find_package(LibtorrentRasterbar CONFIG QUIET)
endif()

qt_standard_project_setup(REQUIRES 6.5)

set(APP_ICON_MACOS "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/AriaFlow.icns")
set_source_files_properties(${APP_ICON_MACOS} PROPERTIES
    MACOSX_PACKAGE_LOCATION "Resources"
)

set(APP_PLATFORM_SOURCES)
if(APPLE AND NOT IOS)
    list(APPEND APP_PLATFORM_SOURCES ${APP_ICON_MACOS})
elseif(WIN32)
    set(ARIAFLOW_WIN_ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/AriaFlow.ico")
    set(ARIAFLOW_WIN_MANIFEST_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/windows/ariaflow.manifest")
    set(ARIAFLOW_WIN_RC "${CMAKE_CURRENT_BINARY_DIR}/ariaflow.rc")
    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/windows/ariaflow.rc.in"
        "${ARIAFLOW_WIN_RC}"
        @ONLY
    )
    set_source_files_properties("${ARIAFLOW_WIN_RC}" PROPERTIES
        OBJECT_DEPENDS "${ARIAFLOW_WIN_ICON_PATH}"
    )
    list(APPEND APP_PLATFORM_SOURCES "${ARIAFLOW_WIN_RC}" "${ARIAFLOW_WIN_MANIFEST_PATH}")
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
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/resources/macos/Info.plist.in"
    WIN32_EXECUTABLE TRUE
)

if(NOT APPLE)
    # Avoid colliding with the QML module directory "AriaFlow/" on Linux/Windows
    set_target_properties(AriaFlow PROPERTIES OUTPUT_NAME "ariaflow")
endif()

target_include_directories(AriaFlow PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(AriaFlow PRIVATE
    ARIAFLOW_VERSION="${PROJECT_VERSION}"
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

include(GNUInstallDirs)
if(UNIX AND NOT APPLE AND NOT ANDROID)
    install(TARGETS AriaFlow RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/resources/linux/ariaflow.desktop"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/applications"
    )
    install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/appicon.png"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps"
        RENAME "ariaflow.png"
    )
endif()

option(ARIAFLOW_BUILD_TESTS "Build unit tests" ON)
if(ARIAFLOW_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
