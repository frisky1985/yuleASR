# Mcu hardware-backend contract tests.
# The chip-independent driver is linked only with the in-memory provider; no
# platform register header or register mock is part of this test target.

cmake_minimum_required(VERSION 3.16)

set(_mcu_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/mcu)

add_executable(Mcu_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_mcu_contract.c
    ${_mcu_root}/src/Mcu.c
    ${_mcu_root}/hw/mock/Mcu_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Mcu_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_mcu_root}/include
        ${_mcu_root}/hw
        ${_mcu_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_options(Mcu_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)
target_link_libraries(Mcu_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Mcu_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Mcu_HwContract_UnitTest COMMAND Mcu_HwContract_UnitTest)

add_executable(Mcu_S32K312Unavailable_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_mcu_unavailable.c
    ${_mcu_root}/src/Mcu.c
    ${_mcu_root}/hw/s32k312/Mcu_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Mcu_S32K312Unavailable_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_mcu_root}/include
        ${_mcu_root}/hw
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_options(Mcu_S32K312Unavailable_UnitTest PRIVATE -Wall -Wextra -g -O0)
target_link_libraries(Mcu_S32K312Unavailable_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Mcu_S32K312Unavailable_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Mcu_S32K312Unavailable_UnitTest COMMAND Mcu_S32K312Unavailable_UnitTest)
