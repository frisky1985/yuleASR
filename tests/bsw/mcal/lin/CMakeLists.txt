# Lin hardware-backend contract tests.
# The chip-independent driver is linked only with the in-memory provider; the
# S32K312 provider is tested separately for its capability refusal (no vendor
# LIN driver is bound on that chip).

cmake_minimum_required(VERSION 3.16)

set(_lin_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/lin)

add_executable(Lin_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_lin_hw_contract.c
    ${_lin_root}/src/Lin.c
    ${_lin_root}/hw/mock/Lin_Hw.c
)

target_include_directories(Lin_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_lin_root}/include
        ${_lin_root}/hw
        ${_lin_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
)

target_compile_options(Lin_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)
target_link_libraries(Lin_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Lin_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Lin_HwContract_UnitTest COMMAND Lin_HwContract_UnitTest)

add_executable(Lin_S32K312Provider_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_lin_s32k312.c
    ${_lin_root}/src/Lin.c
    ${_lin_root}/hw/s32k312/Lin_Hw.c
)

target_include_directories(Lin_S32K312Provider_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_lin_root}/include
        ${_lin_root}/hw
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
)

target_compile_options(Lin_S32K312Provider_UnitTest PRIVATE -Wall -Wextra -g -O0)
target_link_libraries(Lin_S32K312Provider_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Lin_S32K312Provider_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Lin_S32K312Provider_UnitTest COMMAND Lin_S32K312Provider_UnitTest)
