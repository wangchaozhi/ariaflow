find_package(Qt6 REQUIRED COMPONENTS Test Network Sql)

add_executable(ariaflow_tests
    test_task_model.cpp
    ../src/core/DownloadTask.h
    ../src/core/TaskListModel.h
    ../src/core/TaskListModel.cpp
)

target_include_directories(ariaflow_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/core
)

target_link_libraries(ariaflow_tests PRIVATE
    Qt6::Test
    Qt6::Core
)

add_test(NAME TaskModelTests COMMAND ariaflow_tests)

add_executable(ariaflow_proxy_tests
    test_system_proxy.cpp
    ../src/core/SystemProxyHelper.h
    ../src/core/SystemProxyHelper.cpp
    ../src/core/Aria2EngineInstaller.h
    ../src/core/Aria2EngineInstaller.cpp
    ../src/core/BtTrackerManager.h
    ../src/core/BtTrackerManager.cpp
)

target_include_directories(ariaflow_proxy_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/core
)

target_link_libraries(ariaflow_proxy_tests PRIVATE
    Qt6::Test
    Qt6::Core
    Qt6::Network
)

add_test(NAME SystemProxyTests COMMAND ariaflow_proxy_tests)

add_executable(ariaflow_torrent_tests
    test_torrent_parser.cpp
    ../src/core/DownloadTask.h
    ../src/core/TorrentParser.h
    ../src/core/TorrentParser.cpp
)

target_include_directories(ariaflow_torrent_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/core
)

target_link_libraries(ariaflow_torrent_tests PRIVATE
    Qt6::Test
    Qt6::Core
)

add_test(NAME TorrentParserTests COMMAND ariaflow_torrent_tests)

add_executable(ariaflow_history_tests
    test_history_database.cpp
    ../src/core/DownloadTask.h
    ../src/core/HistoryDatabase.h
    ../src/core/HistoryDatabase.cpp
)

target_include_directories(ariaflow_history_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/core
)

target_link_libraries(ariaflow_history_tests PRIVATE
    Qt6::Test
    Qt6::Core
    Qt6::Sql
)

add_test(NAME HistoryDatabaseTests COMMAND ariaflow_history_tests)

add_executable(ariaflow_rpc_tests
    test_rpc_client.cpp
    ../src/core/DownloadTask.h
    ../src/core/TorrentParser.h
    ../src/core/TorrentParser.cpp
    ../src/core/Aria2RpcClient.h
    ../src/core/Aria2RpcClient.cpp
)

target_include_directories(ariaflow_rpc_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/core
)

target_compile_definitions(ariaflow_rpc_tests PRIVATE
    ARIAFLOW_VERSION="${PROJECT_VERSION}"
)

target_link_libraries(ariaflow_rpc_tests PRIVATE
    Qt6::Test
    Qt6::Core
    Qt6::Network
)

if(Qt6WebSockets_FOUND)
    target_link_libraries(ariaflow_rpc_tests PRIVATE Qt6::WebSockets)
    target_compile_definitions(ariaflow_rpc_tests PRIVATE ARIAFLOW_HAS_WEBSOCKETS=1)
endif()

add_test(NAME RpcClientTests COMMAND ariaflow_rpc_tests)

add_executable(ariaflow_libtorrent_tests
    test_libtorrent_engine.cpp
    ../src/core/DownloadTask.h
    ../src/core/LibtorrentEngine.h
    ../src/core/LibtorrentEngine.cpp
)

target_include_directories(ariaflow_libtorrent_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/core
)

target_link_libraries(ariaflow_libtorrent_tests PRIVATE
    Qt6::Test
    Qt6::Core
)

if(LibtorrentRasterbar_FOUND)
    target_link_libraries(ariaflow_libtorrent_tests PRIVATE
        LibtorrentRasterbar::torrent-rasterbar
    )
    target_compile_definitions(ariaflow_libtorrent_tests PRIVATE ARIAFLOW_HAS_LIBTORRENT=1)
endif()

add_test(NAME LibtorrentEngineTests COMMAND ariaflow_libtorrent_tests)

add_executable(ariaflow_roadmap_tests
    test_roadmap_features.cpp
    ../src/core/DownloadTask.h
    ../src/core/TorrentParser.h
    ../src/core/TorrentParser.cpp
    ../src/core/Aria2RpcClient.h
    ../src/core/Aria2RpcClient.cpp
    ../src/core/SpeedLimitScheduler.h
    ../src/core/SpeedLimitScheduler.cpp
    ../src/core/ClipboardMonitor.h
    ../src/core/ClipboardMonitor.cpp
    ../src/core/NodeProfileManager.h
    ../src/core/NodeProfileManager.cpp
    ../src/core/BrowserBridgeServer.h
    ../src/core/BrowserBridgeServer.cpp
)

target_include_directories(ariaflow_roadmap_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/core
)

target_compile_definitions(ariaflow_roadmap_tests PRIVATE
    ARIAFLOW_VERSION="${PROJECT_VERSION}"
)

target_link_libraries(ariaflow_roadmap_tests PRIVATE
    Qt6::Test
    Qt6::Core
    Qt6::Gui
    Qt6::Network
)

if(Qt6WebSockets_FOUND)
    target_link_libraries(ariaflow_roadmap_tests PRIVATE Qt6::WebSockets)
    target_compile_definitions(ariaflow_roadmap_tests PRIVATE ARIAFLOW_HAS_WEBSOCKETS=1)
endif()

add_test(NAME RoadmapFeatureTests COMMAND ariaflow_roadmap_tests)

add_executable(ariaflow_native_http_tests
    test_native_http_engine.cpp
    ../src/core/DownloadTask.h
    ../src/core/NativeHttpEngine.h
    ../src/core/NativeHttpEngine.cpp
)

target_include_directories(ariaflow_native_http_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../src
    ${CMAKE_CURRENT_SOURCE_DIR}/../src/core
)

target_compile_definitions(ariaflow_native_http_tests PRIVATE
    ARIAFLOW_VERSION="${PROJECT_VERSION}"
)

target_link_libraries(ariaflow_native_http_tests PRIVATE
    Qt6::Test
    Qt6::Core
    Qt6::Network
)

add_test(NAME NativeHttpEngineTests COMMAND ariaflow_native_http_tests)
