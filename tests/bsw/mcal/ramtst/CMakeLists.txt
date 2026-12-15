# RamTst hardware-backend contract tests.
# The chip-independent driver is linked only with the in-memory provider; the
# S32K312 provider is tested separately for its SRAM address qualification.

cmake_minimum_required(VERSION 3.16)

set(_ramtst_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/ramtst)

add_executable(RamTst_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_ramtst_contract.c
    ${_ramtst_root}/src/RamTst.c
    ${_ramtst_root}/hw/mock/RamTst_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(RamTst_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_ramtst_root}/include
        ${_ramtst_root}/hw
        ${_ramtst_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_options(RamTst_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)
target_link_libraries(RamTst_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(RamTst_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME RamTst_HwContract_UnitTest COMMAND RamTst_HwContract_UnitTest)

add_executable(RamTst_S32K312Provider_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_ramtst_s32k312.c
    ${_ramtst_root}/hw/s32k312/RamTst_Hw.c
)

target_include_directories(RamTst_S32K312Provider_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_ramtst_root}/include
        ${_ramtst_root}/hw
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/platform/s32k312/include
)

target_compile_options(RamTst_S32K312Provider_UnitTest PRIVATE -Wall -Wextra -g -O0)
target_link_libraries(RamTst_S32K312Provider_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(RamTst_S32K312Provider_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME RamTst_S32K312Provider_UnitTest COMMAND RamTst_S32K312Provider_UnitTest)
