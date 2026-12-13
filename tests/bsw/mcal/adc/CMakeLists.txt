# Adc hardware-backend contract tests.
#
# Compiles the real chip-independent driver (src/Adc.c) against the in-memory
# backend (hw/mock/Adc_Hw.c). No chip macro and no platform header is needed,
# which proves the generic layer has no hardware dependency.

cmake_minimum_required(VERSION 3.16)

set(_adc_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/adc)

add_executable(Adc_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_adc.c
    ${_adc_root}/src/Adc.c
    ${_adc_root}/hw/mock/Adc_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Adc_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_adc_root}/include
        ${_adc_root}/hw
        ${_adc_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_definitions(Adc_HwContract_UnitTest PRIVATE ADC_UNIT_TEST)

target_compile_options(Adc_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)

target_link_libraries(Adc_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Adc_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Adc_HwContract_UnitTest COMMAND Adc_HwContract_UnitTest)
