# Platform RAM self-test unit tests (March C- / checkerboard)
#
# Compiles the real platform component against a RAM buffer, verifying that
# the algorithms run over the supplied region and reject invalid geometry.

cmake_minimum_required(VERSION 3.16)

set(PLATFORM_RAMTEST_SRC
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../src/platform/s32k312/src/Platform_RamTest.c
)

add_executable(PlatformRamTest_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_platform_ramtest.c
    ${PLATFORM_RAMTEST_SRC}
)

target_include_directories(PlatformRamTest_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../src/platform/s32k312/include
)

target_compile_options(PlatformRamTest_UnitTest PRIVATE
    -Wall
    -Wextra
    -g
    -O0
)

set_target_properties(PlatformRamTest_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

target_link_libraries(PlatformRamTest_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

add_test(NAME PlatformRamTest_UnitTest COMMAND PlatformRamTest_UnitTest)

# Chip selection tests: one source, several compile-time variants. Guards the
# "default must not override an explicit selection" rule and the per-chip
# memory/peripheral values in Platform_ChipSelect.h.
function(add_chipselect_test TARGET_NAME)
    add_executable(${TARGET_NAME}
        ${CMAKE_CURRENT_SOURCE_DIR}/test_platform_chipselect.c
    )

    target_include_directories(${TARGET_NAME}
        PRIVATE
            ${TEST_FRAMEWORK_INCLUDE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../../../src/platform/s32k312/include
    )

    target_compile_options(${TARGET_NAME} PRIVATE -Wall -Wextra -g -O0)

    if(ARGN)
        target_compile_definitions(${TARGET_NAME} PRIVATE ${ARGN})
    endif()

    set_target_properties(${TARGET_NAME} PROPERTIES
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
    )

    target_link_libraries(${TARGET_NAME} PRIVATE ${TEST_FRAMEWORK_LIB})

    add_test(NAME ${TARGET_NAME} COMMAND ${TARGET_NAME})
endfunction()

add_chipselect_test(ChipSelect_Default_UnitTest)
add_chipselect_test(ChipSelect_S32K322_UnitTest YULE_TARGET_CHIP_S32K322)
add_chipselect_test(ChipSelect_S32K344_UnitTest YULE_TARGET_CHIP_S32K344)
add_chipselect_test(ChipSelect_S32K348_UnitTest YULE_TARGET_CHIP_S32K348)

