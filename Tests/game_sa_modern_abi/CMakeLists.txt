cmake_minimum_required(VERSION 3.16)
project(MtaSaModernAbiContract LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()

add_executable(mta_network_bridge_protocol_tests network_bridge_protocol_tests.c)
add_test(NAME mta_network_bridge_protocol_tests COMMAND mta_network_bridge_protocol_tests)

add_executable(mta_network_bitstream_snapshot_tests network_bitstream_snapshot_tests.cpp)
add_test(NAME mta_network_bitstream_snapshot_tests COMMAND mta_network_bitstream_snapshot_tests)

if(WIN32)
    add_executable(mta_network_bridge_win32_pipe_smoke network_bridge_win32_pipe_smoke.c)
    add_test(NAME mta_network_bridge_win32_pipe_smoke
        COMMAND mta_network_bridge_win32_pipe_smoke)
endif()

if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    add_executable(mta_network_bridge_process_integration
        network_bridge_process_integration.c)
    add_test(NAME mta_network_bridge_process_integration
        COMMAND mta_network_bridge_process_integration
            "${CMAKE_BINARY_DIR}/../net-bridge-helper-win32/bin/$<CONFIG>/mta_net_bridge_helper.exe")
    set_tests_properties(mta_network_bridge_process_integration PROPERTIES TIMEOUT 20)
endif()

set(SA_MODERN_SDK_DIR "${CMAKE_CURRENT_LIST_DIR}/../../Client/sdk/game_sa_modern")

add_library(mta_sa_modern_api_client STATIC
    "${SA_MODERN_SDK_DIR}/MtaSaModernApiClient.cpp"
    "${SA_MODERN_SDK_DIR}/MtaSaModernGameApi.cpp"
    "${SA_MODERN_SDK_DIR}/MtaSaModernGameSession.cpp"
    "${SA_MODERN_SDK_DIR}/MtaSaModernGameModuleClient.cpp"
    "${SA_MODERN_SDK_DIR}/MtaSaModernPadAdapter.cpp"
    "${SA_MODERN_SDK_DIR}/MtaSaModernInputBridge.cpp")
target_include_directories(mta_sa_modern_api_client PUBLIC "${SA_MODERN_SDK_DIR}")

add_executable(mta_sa_modern_api_client_tests api_client_tests.cpp)
target_compile_definitions(mta_sa_modern_api_client_tests PRIVATE MTA_SAMODERN_HOST_BUILD)
target_link_libraries(mta_sa_modern_api_client_tests PRIVATE mta_sa_modern_api_client)
add_test(NAME mta_sa_modern_api_client_tests COMMAND mta_sa_modern_api_client_tests)

# Exercises ABI compatibility, local-player operations, streaming/model leases and session lifecycle.

add_executable(mta_sa_modern_api_c_header_smoke api_header_c_smoke.c)
target_include_directories(mta_sa_modern_api_c_header_smoke PRIVATE "${SA_MODERN_SDK_DIR}")
add_test(NAME mta_sa_modern_api_c_header_smoke COMMAND mta_sa_modern_api_c_header_smoke)

add_executable(mta_sa_modern_game_module_api_c_smoke game_module_api_c_smoke.c)
target_include_directories(mta_sa_modern_game_module_api_c_smoke PRIVATE
    "${SA_MODERN_SDK_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}/../../Client/game_sa_modern")
add_test(NAME mta_sa_modern_game_module_api_c_smoke
    COMMAND mta_sa_modern_game_module_api_c_smoke)

add_executable(mta_sa_modern_game_module_client_tests game_module_client_tests.cpp)
target_link_libraries(mta_sa_modern_game_module_client_tests PRIVATE
    mta_sa_modern_api_client)
add_test(NAME mta_sa_modern_game_module_client_tests
    COMMAND mta_sa_modern_game_module_client_tests)

add_executable(mta_sa_modern_pad_adapter_tests pad_adapter_tests.cpp)
target_link_libraries(mta_sa_modern_pad_adapter_tests PRIVATE
    mta_sa_modern_api_client)
add_test(NAME mta_sa_modern_pad_adapter_tests COMMAND mta_sa_modern_pad_adapter_tests)

add_executable(mta_sa_modern_input_bridge_tests input_bridge_tests.cpp)
target_link_libraries(mta_sa_modern_input_bridge_tests PRIVATE mta_sa_modern_api_client)
add_test(NAME mta_sa_modern_input_bridge_tests COMMAND mta_sa_modern_input_bridge_tests)

add_executable(mta_sa_modern_control_composer_tests control_composer_tests.cpp)
target_include_directories(mta_sa_modern_control_composer_tests PRIVATE "${SA_MODERN_SDK_DIR}")
add_test(NAME mta_sa_modern_control_composer_tests COMMAND mta_sa_modern_control_composer_tests)

add_executable(mta_sa_modern_input_controller_tests input_controller_tests.cpp)
target_link_libraries(mta_sa_modern_input_controller_tests PRIVATE mta_sa_modern_api_client)
add_test(NAME mta_sa_modern_input_controller_tests COMMAND mta_sa_modern_input_controller_tests)

# Compile the actual x64 game-module entry point on Windows CI. The object is
# linked into a smoke-test executable so its exported bootstrap surface can be
# checked without loading a real game process.
add_library(mta_sa_modern_game_module SHARED
    "${CMAKE_CURRENT_LIST_DIR}/../../Client/game_sa_modern/MtaSaModernGameModule.cpp")
target_include_directories(mta_sa_modern_game_module PRIVATE
    "${SA_MODERN_SDK_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}/../../Client/game_sa_modern")
target_compile_definitions(mta_sa_modern_game_module PRIVATE
    MTA_SAMODERN_GAME_MODULE_BUILD)
target_link_libraries(mta_sa_modern_game_module PRIVATE mta_sa_modern_api_client)

add_executable(mta_sa_modern_game_module_smoke game_module_smoke.cpp)
target_include_directories(mta_sa_modern_game_module_smoke PRIVATE
    "${SA_MODERN_SDK_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}/../../Client/game_sa_modern")
target_link_libraries(mta_sa_modern_game_module_smoke PRIVATE
    mta_sa_modern_game_module
    mta_sa_modern_api_client)
add_test(NAME mta_sa_modern_game_module_smoke COMMAND mta_sa_modern_game_module_smoke)

add_executable(mta_sa_modern_control_binding_state_tests control_binding_state_tests.cpp)
target_include_directories(mta_sa_modern_control_binding_state_tests PRIVATE "${SA_MODERN_SDK_DIR}")
add_test(NAME mta_sa_modern_control_binding_state_tests
    COMMAND mta_sa_modern_control_binding_state_tests)

add_executable(mta_sa_modern_key_event_policy_tests key_event_policy_tests.cpp)
target_include_directories(mta_sa_modern_key_event_policy_tests PRIVATE "${SA_MODERN_SDK_DIR}")
add_test(NAME mta_sa_modern_key_event_policy_tests
    COMMAND mta_sa_modern_key_event_policy_tests)

add_executable(mta_sa_modern_fixed_server_config_tests fixed_server_config_tests.cpp)
target_include_directories(mta_sa_modern_fixed_server_config_tests PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../../Client/core")
add_test(NAME mta_sa_modern_fixed_server_config_tests
    COMMAND mta_sa_modern_fixed_server_config_tests)
