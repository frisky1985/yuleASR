# Icu hardware-backend contract tests.
#
# Compiles the real chip-independent driver (src/Icu.c) against the in-memory
# backend (hw/mock/Icu_Hw.c). No chip macro and no platform header is needed,
# which proves the generic layer has no hardware dependency.

cmake_minimum_required(VERSION 3.16)

set(_icu_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/icu)

add_executable(Icu_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_icu_contract.c
    ${_icu_root}/src/Icu.c
    ${_icu_root}/hw/mock/Icu_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Icu_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_icu_root}/include
        ${_icu_root}/hw
        ${_icu_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_definitions(Icu_HwContract_UnitTest PRIVATE ICU_UNIT_TEST)

target_compile_options(Icu_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)

target_link_libraries(Icu_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Icu_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Icu_HwContract_UnitTest COMMAND Icu_HwContract_UnitTest)
