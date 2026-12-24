# src/ethernet/CMakeLists.txt
# Ethernet driver (MAC/DMA/PHY/Manager)

cmake_minimum_required(VERSION 3.16)

# ── T5.3: 全量 -Werror（告警即构建失败）────────────────────────────────────
# 覆盖本目录及其后 add_subdirectory 的所有目标（生产库 + 本目录内单测）。
# third_party/（mbedtls / FreeRTOS 上游代码）不在本仓库可修改范围内，不注入。
add_compile_options(-Werror)

file(GLOB_RECURSE ETH_DRV_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/*.c)

add_library(eth_driver STATIC ${ETH_DRV_SOURCES})

target_include_directories(eth_driver PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/driver
    ${CMAKE_CURRENT_SOURCE_DIR}/../common/types
    ${CMAKE_CURRENT_SOURCE_DIR}/../common/log
)

if(BUILD_TESTING AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt)
    add_subdirectory(tests)
endif()
