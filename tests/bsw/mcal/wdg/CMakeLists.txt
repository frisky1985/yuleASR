# Wdg hardware-backend contract tests.
#
# Compiles the real chip-independent driver (src/Wdg.c) against the in-memory
# backend (hw/mock/Wdg_Hw.c). No chip macro and no platform header is needed.

cmake_minimum_required(VERSION 3.16)

set(_wdg_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/wdg)

add_executable(Wdg_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_wdg_contract.c
    ${_wdg_root}/src/Wdg.c
    ${_wdg_root}/hw/mock/Wdg_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Wdg_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_wdg_root}/include
        ${_wdg_root}/hw
        ${_wdg_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_definitions(Wdg_HwContract_UnitTest PRIVATE WDG_UNIT_TEST)

target_compile_options(Wdg_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)

target_link_libraries(Wdg_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Wdg_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Wdg_HwContract_UnitTest COMMAND Wdg_HwContract_UnitTest)
