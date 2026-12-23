# RTE (Runtime Environment) CMakeLists.txt

cmake_minimum_required(VERSION 3.16)

# ── T5.3: 全量 -Werror（告警即构建失败）────────────────────────────────────
# 覆盖本目录及其后 add_subdirectory 的所有目标（生产库 + 本目录内单测）。
# third_party/（mbedtls / FreeRTOS 上游代码）不在本仓库可修改范围内，不注入。
add_compile_options(-Werror)

file(GLOB RTE_SOURCES 
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/generated/*.c
)

add_library(Rte STATIC ${RTE_SOURCES})

target_include_directories(Rte
    PUBLIC 
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/generated
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src/common/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../services/com/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../services/nvm/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../application/communication_manager/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../application/diagnostic_manager/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../application/engine_control/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../application/io_control/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../application/mode_manager/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../application/storage_manager/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../application/vehicle_dynamics/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../application/watchdog_manager/include
)

set_target_properties(Rte PROPERTIES
    C_STANDARD 99
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib/bsw/rte
)

message(STATUS "RTE configured")
