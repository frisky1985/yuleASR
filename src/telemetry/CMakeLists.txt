# src/telemetry/CMakeLists.txt
# Telemetry (环形缓冲 + 事件日志 + DDS/诊断桥接)

cmake_minimum_required(VERSION 3.16)

# ── T5.3: 全量 -Werror（告警即构建失败）────────────────────────────────────
# 覆盖本目录及其后 add_subdirectory 的所有目标（生产库 + 本目录内单测）。
# third_party/（mbedtls / FreeRTOS 上游代码）不在本仓库可修改范围内，不注入。
add_compile_options(-Werror)

file(GLOB TEL_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/*.c)

add_library(telemetry STATIC ${TEL_SOURCES})

target_include_directories(telemetry PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../../include/telemetry
    ${CMAKE_CURRENT_SOURCE_DIR}/../../include/autosar
)

if(BUILD_TESTING AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt)
    add_subdirectory(tests)
endif()
