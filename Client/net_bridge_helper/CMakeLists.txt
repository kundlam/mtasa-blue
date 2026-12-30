cmake_minimum_required(VERSION 3.16)
project(MtaNetBridgeHelper LANGUAGES C)

if(NOT WIN32)
    message(FATAL_ERROR "The MTA network bridge helper is Windows-only")
endif()

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "The network bridge helper must be built for Win32/x86")
endif()

add_executable(mta_net_bridge_helper main.c)
target_compile_features(mta_net_bridge_helper PRIVATE c_std_11)
target_include_directories(mta_net_bridge_helper PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../../sdk/net")
target_compile_definitions(mta_net_bridge_helper PRIVATE WIN32_LEAN_AND_MEAN)
target_link_libraries(mta_net_bridge_helper PRIVATE bcrypt)
set_target_properties(mta_net_bridge_helper PROPERTIES
    OUTPUT_NAME "mta_net_bridge_helper"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
