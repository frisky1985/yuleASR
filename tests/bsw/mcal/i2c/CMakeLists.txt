# I2c hardware-backend contract tests.
#
# Compiles the real chip-independent driver (src/I2c.c) against the in-memory
# backend (hw/mock/I2c_Hw.c). No chip macro and no platform header is needed.

cmake_minimum_required(VERSION 3.16)

set(_i2c_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/i2c)

add_executable(I2c_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_i2c_contract.c
    ${_i2c_root}/src/I2c.c
    ${_i2c_root}/hw/mock/I2c_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(I2c_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_i2c_root}/include
        ${_i2c_root}/hw
        ${_i2c_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_definitions(I2c_HwContract_UnitTest PRIVATE I2C_UNIT_TEST)

target_compile_options(I2c_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)

target_link_libraries(I2c_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(I2c_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME I2c_HwContract_UnitTest COMMAND I2c_HwContract_UnitTest)
