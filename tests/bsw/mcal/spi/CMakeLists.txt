# Spi hardware-backend contract tests.
#
# Compiles the real chip-independent driver (src/Spi.c) against the in-memory
# backend (hw/mock/Spi_Hw.c). No chip macro and no platform header is needed,
# which proves the generic layer has no hardware dependency.

cmake_minimum_required(VERSION 3.16)

set(_spi_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/spi)

add_executable(Spi_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_spi.c
    ${_spi_root}/src/Spi.c
    ${_spi_root}/hw/mock/Spi_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Spi_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_spi_root}/include
        ${_spi_root}/hw
        ${_spi_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_definitions(Spi_HwContract_UnitTest PRIVATE SPI_UNIT_TEST)

target_compile_options(Spi_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)

target_link_libraries(Spi_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Spi_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Spi_HwContract_UnitTest COMMAND Spi_HwContract_UnitTest)
