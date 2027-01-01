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
    QuickLayouts
    Network
)

qt_standard_project_setup(REQUIRES 6.5)

qt_add_executable(AriaFlow
    src/main.cpp
    src/core/DownloadTask.h
    src/core/SystemProxyHelper.h
    src/core/SystemProxyHelper.cpp
    src/core/Aria2RpcClient.h
    src/core/Aria2RpcClient.cpp
    src/core/Aria2EngineInstaller.h
    src/core/Aria2EngineInstaller.cpp
    src/core/Aria2ProcessManager.h
    src/core/Aria2ProcessManager.cpp
    src/core/TaskListModel.h
    src/core/TaskListModel.cpp
    src/core/AppController.h
    src/core/AppController.cpp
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
    MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.wangchaozhi.ariaflow"
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    WIN32_EXECUTABLE TRUE
)

target_include_directories(AriaFlow PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(AriaFlow PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickLayouts
    Qt6::Network
)

option(ARIAFLOW_BUILD_TESTS "Build unit tests" ON)
if(ARIAFLOW_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
