# Platform Layer CMakeLists.txt
# Multi-chip S32K3 platform support. The target chip is selected with
# -DYULE_TARGET_CHIP=<Chip>; source dir, register headers, chip macros and
# linker script are all derived from that single variable.

cmake_minimum_required(VERSION 3.16)

# ── T5.3: 全量 -Werror（告警即构建失败）────────────────────────────────────
# 覆盖本目录及其后 add_subdirectory 的所有目标（生产库 + 本目录内单测）。
# third_party/（mbedtls / FreeRTOS 上游代码）不在本仓库可修改范围内，不注入。
add_compile_options(-Werror)

# Global includes for Std_Types.h, etc.
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/../bsw/os/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../bsw/services/det/include
    ${CMAKE_SOURCE_DIR}/src/bsw/services/ramsafety/include
    ${CMAKE_SOURCE_DIR}/src/bsw/services/nvm/include
    ${CMAKE_SOURCE_DIR}/src/bsw/mcal/mcu/include
    ${CMAKE_SOURCE_DIR}/include/autosar
)

option(PLATFORM_S32K312 "Enable S32K312 platform support" ON)
option(YULE_USE_NXP_RTD "Use NXP RTD official register definitions (target build)" OFF)
# YULE_TARGET_CHIP cache entry is owned by cmake/modules/PlatformConfig.cmake.
if(NOT DEFINED YULE_TARGET_CHIP)
    set(YULE_TARGET_CHIP "S32K312" CACHE STRING "Target chip within S32K3 family")
endif()
set(YULE_LINKER_SCRIPT "" CACHE FILEPATH "Linker script override; empty = <chip>/linker/<chip>.ld, chip template, generated map, then s32k312 fallback")

if(NOT PLATFORM_S32K312)
    message(STATUS "Platform support disabled")
    return()
endif()

string(TOLOWER ${YULE_TARGET_CHIP} _chip_lower)

# Chip source directory: exact match wins, otherwise the shared S32K3 sources
# are used (chip deltas come from Platform_ChipSelect.h and the NXP register
# headers selected below).
set(PLATFORM_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/${_chip_lower})
if(NOT IS_DIRECTORY ${PLATFORM_SRC_DIR})
    set(PLATFORM_SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/s32k312)
    if(NOT "${YULE_TARGET_CHIP}" STREQUAL "S32K312")
        message(STATUS "${YULE_TARGET_CHIP}: no dedicated platform dir, using shared s32k312 sources")
    endif()
endif()

# Platform sources
file(GLOB PLATFORM_SOURCES
    ${PLATFORM_SRC_DIR}/src/*.c
)

# Platform startup assembly (if exists)
file(GLOB PLATFORM_ASM
    ${PLATFORM_SRC_DIR}/src/*.S
    ${PLATFORM_SRC_DIR}/src/*.s
)

# Create platform library (target name kept stable for all consumers)
add_library(Platform STATIC ${PLATFORM_SOURCES} ${PLATFORM_ASM})

target_include_directories(Platform
    PUBLIC
        ${PLATFORM_SRC_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../bsw/mcal/mcu/include
)

# Chip selection macro is always exported, independent of RTD headers, so that
# Platform_ChipSelect.h resolves the right variant in every build type.
target_compile_definitions(Platform PUBLIC YULE_TARGET_CHIP_${YULE_TARGET_CHIP})

# NXP RTD official register definitions (target build)
set(_rtd_status "OFF")
if(YULE_USE_NXP_RTD)
    set(NXP_RTD_DIR ${CMAKE_SOURCE_DIR}/third_party/nxp/${_chip_lower}/include)
    if(EXISTS ${NXP_RTD_DIR}/${YULE_TARGET_CHIP}_COMMON.h)
        target_include_directories(Platform PUBLIC ${NXP_RTD_DIR})
        target_compile_definitions(Platform PUBLIC YULE_USE_NXP_RTD)
        set(_rtd_status "ON (${YULE_TARGET_CHIP})")
        message(STATUS "NXP RTD enabled: ${YULE_TARGET_CHIP} -> ${NXP_RTD_DIR}")
    else()
        set(_rtd_status "OFF (headers missing)")
        message(WARNING "YULE_USE_NXP_RTD=ON but RTD headers not found at ${NXP_RTD_DIR}")
    endif()
endif()

target_compile_definitions(Platform PRIVATE S32K3XX)
# Legacy chip macro kept only for the default chip; other variants must rely on
# YULE_TARGET_CHIP_<CHIP> instead of a hardcoded S32K312 define.
if("${YULE_TARGET_CHIP}" STREQUAL "S32K312")
    target_compile_definitions(Platform PRIVATE S32K312)
endif()

# Assembly flags for startup code
if(PLATFORM_ASM)
    set_source_files_properties(${PLATFORM_ASM} PROPERTIES
        LANGUAGE ASM
    )
endif()

set_target_properties(Platform PROPERTIES
    C_STANDARD 99
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib/platform
)

# Linker script selection (highest priority first):
#   1. explicit -DYULE_LINKER_SCRIPT=<file>
#   2. <chip>.ld committed for the derivative
#   3. <chip>.ld.in template
#   4. shared s32k3xx.ld.in generated from YULE_FLASH_SIZE / YULE_SRAM_SIZE
#   5. s32k312.ld fallback (warning: layout may not match the derivative)
if(YULE_LINKER_SCRIPT)
    message(STATUS "Linker script (override): ${YULE_LINKER_SCRIPT}")
elseif(EXISTS ${PLATFORM_SRC_DIR}/linker/${_chip_lower}.ld)
    set(YULE_LINKER_SCRIPT ${PLATFORM_SRC_DIR}/linker/${_chip_lower}.ld)
elseif(EXISTS ${PLATFORM_SRC_DIR}/linker/${_chip_lower}.ld.in)
    configure_file(
        ${PLATFORM_SRC_DIR}/linker/${_chip_lower}.ld.in
        ${CMAKE_BINARY_DIR}/${_chip_lower}.ld
        @ONLY
    )
    set(YULE_LINKER_SCRIPT ${CMAKE_BINARY_DIR}/${_chip_lower}.ld)
    message(STATUS "Generated linker script: ${YULE_LINKER_SCRIPT}")
elseif(EXISTS ${PLATFORM_SRC_DIR}/linker/s32k3xx.ld.in)
    # Memory map comes from PlatformConfig.cmake; the partition scheme mirrors
    # the validated S32K312 layout (1KB boot reserve + 256B vectors + 32KB NVM
    # at the top; 64KB safe RAM + 32B handshake + 64KB shared RAM).
    if(NOT DEFINED YULE_FLASH_SIZE OR NOT DEFINED YULE_SRAM_SIZE)
        message(FATAL_ERROR "YULE_FLASH_SIZE/YULE_SRAM_SIZE undefined - PlatformConfig.cmake was not included")
    endif()
    if(YULE_FLASH_SIZE LESS 0x8500)
        message(FATAL_ERROR "${YULE_TARGET_CHIP}: flash size ${YULE_FLASH_SIZE} too small for the partition scheme")
    endif()

    math(EXPR _flash_mb "${YULE_FLASH_SIZE} / 1048576")
    math(EXPR _sram_kb "${YULE_SRAM_SIZE} / 1024")
    set(FLASH_SIZE_HUMAN "${_flash_mb}MB")
    if(_sram_kb GREATER_EQUAL 1024)
        math(EXPR _sram_mb "${_sram_kb} / 1024")
        set(SRAM_SIZE_HUMAN "${_sram_mb}MB")
    else()
        set(SRAM_SIZE_HUMAN "${_sram_kb}KB")
    endif()
    math(EXPR FLASH_TEXT_LENGTH "${YULE_FLASH_SIZE} - 0x500 - 0x8000" OUTPUT_FORMAT HEXADECIMAL)
    math(EXPR FLASH_NVM_ORIGIN "${YULE_FLASH_SIZE} - 0x8000" OUTPUT_FORMAT HEXADECIMAL)
    set(RAM_BASE 0x20000000)
    math(EXPR RAM_HANDSHAKE_ORIGIN "0x20000000 + 0xFFE0" OUTPUT_FORMAT HEXADECIMAL)
    math(EXPR RAM_GENERAL_ORIGIN "0x20000000 + 0x10000" OUTPUT_FORMAT HEXADECIMAL)
    math(EXPR RAM_GENERAL_LENGTH "${YULE_SRAM_SIZE} - 0x20000" OUTPUT_FORMAT HEXADECIMAL)
    math(EXPR RAM_SHARED_ORIGIN "0x20000000 + ${YULE_SRAM_SIZE} - 0x10000" OUTPUT_FORMAT HEXADECIMAL)
    math(EXPR STACK_TOP "0x20000000 + ${YULE_SRAM_SIZE}" OUTPUT_FORMAT HEXADECIMAL)
    if(YULE_SRAM_SIZE GREATER_EQUAL 0x80000)
        set(STACK_SIZE 0x20000)
    else()
        set(STACK_SIZE 0x10000)
    endif()
    set(HEAP_SIZE 0x1000)

    configure_file(
        ${PLATFORM_SRC_DIR}/linker/s32k3xx.ld.in
        ${CMAKE_BINARY_DIR}/${_chip_lower}.ld
        @ONLY
    )
    set(YULE_LINKER_SCRIPT ${CMAKE_BINARY_DIR}/${_chip_lower}.ld)
    message(STATUS "Generated linker script: ${YULE_LINKER_SCRIPT} (derived layout - verify against board)")
elseif(EXISTS ${PLATFORM_SRC_DIR}/linker/s32k312.ld)
    set(YULE_LINKER_SCRIPT ${PLATFORM_SRC_DIR}/linker/s32k312.ld)
    message(WARNING "${YULE_TARGET_CHIP}: no dedicated linker script, using s32k312.ld - verify FLASH/SRAM layout before target build")
endif()
message(STATUS "Linker script: ${YULE_LINKER_SCRIPT}")

message(STATUS "Platform configured: ${YULE_TARGET_CHIP} (RTD: ${_rtd_status})")
