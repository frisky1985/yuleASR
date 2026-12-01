# Platform Layer CMakeLists.txt
# Multi-chip S32K3 platform support. The target chip is selected with
# -DYULE_TARGET_CHIP=<Chip>; source dir, register headers, chip macros and
# linker script are all derived from that single variable.

cmake_minimum_required(VERSION 3.16)

# Global includes for Std_Types.h, etc.
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/../bsw/os/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../bsw/services/det/include
    ${CMAKE_SOURCE_DIR}/src/bsw/services/ramsafety/include
    ${CMAKE_SOURCE_DIR}/src/bsw/services/nvm/include
    ${CMAKE_SOURCE_DIR}/src/bsw/mcal/mcu/include
    ${CMAKE_SOURCE_DIR}/config/input/services
    ${CMAKE_SOURCE_DIR}/include/autosar
)

option(PLATFORM_S32K312 "Enable S32K312 platform support" ON)
option(YULE_USE_NXP_RTD "Use NXP RTD official register definitions (target build)" OFF)
set(YULE_TARGET_CHIP "S32K312" CACHE STRING "Target chip within S32K3 family (S32K312/S32K314/S32K322/S32K324/S32K328/S32K344/S32K348)")
set(YULE_LINKER_SCRIPT "" CACHE FILEPATH "Linker script override; empty = <chip>/linker/<chip>.ld with s32k312.ld fallback")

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

# Linker script selection: per-chip template > explicit override > per-chip
# script > s32k312 fallback (identical layout only; warning emitted otherwise).
if(EXISTS ${PLATFORM_SRC_DIR}/linker/${_chip_lower}.ld.in)
    configure_file(
        ${PLATFORM_SRC_DIR}/linker/${_chip_lower}.ld.in
        ${CMAKE_BINARY_DIR}/${_chip_lower}.ld
        @ONLY
    )
    set(YULE_LINKER_SCRIPT ${CMAKE_BINARY_DIR}/${_chip_lower}.ld)
    message(STATUS "Generated linker script: ${YULE_LINKER_SCRIPT}")
elseif(NOT YULE_LINKER_SCRIPT)
    if(EXISTS ${PLATFORM_SRC_DIR}/linker/${_chip_lower}.ld)
        set(YULE_LINKER_SCRIPT ${PLATFORM_SRC_DIR}/linker/${_chip_lower}.ld)
    elseif(EXISTS ${PLATFORM_SRC_DIR}/linker/s32k312.ld)
        set(YULE_LINKER_SCRIPT ${PLATFORM_SRC_DIR}/linker/s32k312.ld)
        if(NOT "${YULE_TARGET_CHIP}" STREQUAL "S32K312")
            message(WARNING "${YULE_TARGET_CHIP}: no dedicated linker script, using s32k312.ld - verify FLASH/SRAM layout before target build")
        endif()
    endif()
endif()
message(STATUS "Linker script: ${YULE_LINKER_SCRIPT}")

message(STATUS "Platform configured: ${YULE_TARGET_CHIP} (RTD: ${_rtd_status})")
