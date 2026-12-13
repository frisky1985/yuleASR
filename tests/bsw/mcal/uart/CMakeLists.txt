# Uart hardware-backend contract tests.
#
# Compiles the real chip-independent driver (src/Uart.c) against the in-memory
# backend (hw/mock/Uart_Hw.c). No chip macro and no platform header is needed,
# which proves the generic layer has no hardware dependency.

cmake_minimum_required(VERSION 3.16)

set(_uart_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/uart)

add_executable(Uart_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_uart.c
    ${_uart_root}/src/Uart.c
    ${_uart_root}/hw/mock/Uart_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Uart_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_uart_root}/include
        ${_uart_root}/hw
        ${_uart_root}/hw/mock
        ${_uart_root}/../gpt/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_definitions(Uart_HwContract_UnitTest PRIVATE UART_UNIT_TEST)

target_compile_options(Uart_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)

target_link_libraries(Uart_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Uart_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Uart_HwContract_UnitTest COMMAND Uart_HwContract_UnitTest)
