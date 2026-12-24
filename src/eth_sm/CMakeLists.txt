# src/eth_sm/CMakeLists.txt
# Ethernet State Management (AUTOSAR EthSM 规范实现)

cmake_minimum_required(VERSION 3.16)

# ── T5.3: 全量 -Werror（告警即构建失败）────────────────────────────────────
# 覆盖本目录及其后 add_subdirectory 的所有目标（生产库 + 本目录内单测）。
# third_party/（mbedtls / FreeRTOS 上游代码）不在本仓库可修改范围内，不注入。
add_compile_options(-Werror)

file(GLOB ETH_SM_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/*.c)

add_library(eth_sm STATIC ${ETH_SM_SOURCES})

target_include_directories(eth_sm PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../../include/eth_sm
)

if(BUILD_TESTING AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt)
    add_subdirectory(tests)
endif()
