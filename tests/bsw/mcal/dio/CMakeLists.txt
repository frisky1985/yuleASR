# Dio hardware-backend contract tests.
#
# Compiles the real chip-independent driver (src/Dio.c) against the in-memory
# backend (hw/mock/Dio_Hw.c). No chip macro and no platform header is needed,
# which proves the generic layer has no hardware dependency.

cmake_minimum_required(VERSION 3.16)

set(_dio_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/dio)

add_executable(Dio_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_dio.c
    ${_dio_root}/src/Dio.c
    ${_dio_root}/src/Dio_Lcfg.c
    ${_dio_root}/hw/mock/Dio_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Dio_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_dio_root}/include
        ${_dio_root}/hw
        ${_dio_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_definitions(Dio_HwContract_UnitTest PRIVATE DIO_UNIT_TEST)

target_compile_options(Dio_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)

target_link_libraries(Dio_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Dio_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Dio_HwContract_UnitTest COMMAND Dio_HwContract_UnitTest)
