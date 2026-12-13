# Fls hardware-backend contract tests.
# The chip-independent driver is linked only with the in-memory provider; no
# platform register header or register mock is part of this test target.

cmake_minimum_required(VERSION 3.16)

set(_fls_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/fls)

add_executable(Fls_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_fls_contract.c
    ${_fls_root}/src/Fls.c
    ${_fls_root}/hw/mock/Fls_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Fls_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_fls_root}/include
        ${_fls_root}/hw
        ${_fls_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_definitions(Fls_HwContract_UnitTest PRIVATE FLS_UNIT_TEST)
target_compile_options(Fls_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)
target_link_libraries(Fls_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Fls_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Fls_HwContract_UnitTest COMMAND Fls_HwContract_UnitTest)

add_executable(Fls_S32K312Unavailable_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_fls_unavailable.c
    ${_fls_root}/src/Fls.c
    ${_fls_root}/hw/s32k312/Fls_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Fls_S32K312Unavailable_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_fls_root}/include
        ${_fls_root}/hw
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_definitions(Fls_S32K312Unavailable_UnitTest PRIVATE FLS_UNIT_TEST)
target_compile_options(Fls_S32K312Unavailable_UnitTest PRIVATE -Wall -Wextra -g -O0)
target_link_libraries(Fls_S32K312Unavailable_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Fls_S32K312Unavailable_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Fls_S32K312Unavailable_UnitTest COMMAND Fls_S32K312Unavailable_UnitTest)
