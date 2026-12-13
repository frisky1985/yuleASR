# Port hardware-backend contract tests.
#
# Compiles the real chip-independent driver (src/Port.c) against the in-memory
# backend (hw/mock/Port_Hw.c). No chip macro and no platform header is needed,
# which proves the generic layer has no hardware dependency.

cmake_minimum_required(VERSION 3.16)

set(_port_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/port)

add_executable(Port_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_port.c
    ${_port_root}/src/Port.c
    ${_port_root}/src/Port_Lcfg.c
    ${_port_root}/hw/mock/Port_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Port_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_port_root}/include
        ${_port_root}/hw
        ${_port_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_definitions(Port_HwContract_UnitTest PRIVATE PORT_UNIT_TEST)

target_compile_options(Port_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)

target_link_libraries(Port_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Port_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Port_HwContract_UnitTest COMMAND Port_HwContract_UnitTest)
