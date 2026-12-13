# Ocu hardware-backend contract tests.
#
# Compiles the real chip-independent driver (src/Ocu.c + src/Ocu_Irq.c) against
# the in-memory backend (hw/mock/Ocu_Hw.c). No chip macro and no platform
# header is needed, which proves the generic layer has no hardware dependency.

cmake_minimum_required(VERSION 3.16)

set(_ocu_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/ocu)

add_executable(Ocu_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_ocu_contract.c
    ${_ocu_root}/src/Ocu.c
    ${_ocu_root}/src/Ocu_Irq.c
    ${_ocu_root}/hw/mock/Ocu_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Ocu_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_ocu_root}/include
        ${_ocu_root}/hw
        ${_ocu_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_definitions(Ocu_HwContract_UnitTest PRIVATE OCU_UNIT_TEST)

target_compile_options(Ocu_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)

target_link_libraries(Ocu_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Ocu_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Ocu_HwContract_UnitTest COMMAND Ocu_HwContract_UnitTest)
