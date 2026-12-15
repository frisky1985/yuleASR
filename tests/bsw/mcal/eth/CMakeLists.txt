# Eth hardware-backend contract tests.
# The chip-independent driver is linked only with the in-memory provider; the
# S32K312 provider is tested separately for its capability refusal (the chip
# has no on-chip Ethernet MAC).

cmake_minimum_required(VERSION 3.16)

set(_eth_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/eth)

add_executable(Eth_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_eth_hw_contract.c
    ${_eth_root}/src/Eth.c
    ${_eth_root}/hw/mock/Eth_Hw.c
)

target_include_directories(Eth_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_eth_root}/include
        ${_eth_root}/hw
        ${_eth_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
)

target_compile_options(Eth_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)
target_link_libraries(Eth_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Eth_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Eth_HwContract_UnitTest COMMAND Eth_HwContract_UnitTest)

add_executable(Eth_S32K312Provider_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_eth_s32k312.c
    ${_eth_root}/src/Eth.c
    ${_eth_root}/hw/s32k312/Eth_Hw.c
)

target_include_directories(Eth_S32K312Provider_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_eth_root}/include
        ${_eth_root}/hw
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
)

target_compile_options(Eth_S32K312Provider_UnitTest PRIVATE -Wall -Wextra -g -O0)
target_link_libraries(Eth_S32K312Provider_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Eth_S32K312Provider_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Eth_S32K312Provider_UnitTest COMMAND Eth_S32K312Provider_UnitTest)
