# Gpt hardware-backend contract tests.
#
# Compiles the real chip-independent driver (src/Gpt.c) against the in-memory
# backend (hw/mock/Gpt_Hw.c). No chip macro and no platform header is needed,
# which proves the generic layer has no hardware dependency.

cmake_minimum_required(VERSION 3.16)

set(_gpt_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/gpt)

add_executable(Gpt_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_gpt.c
    ${_gpt_root}/src/Gpt.c
    ${_gpt_root}/src/Gpt_Lcfg.c
    ${_gpt_root}/hw/mock/Gpt_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Gpt_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_gpt_root}/include
        ${_gpt_root}/hw
        ${_gpt_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_definitions(Gpt_HwContract_UnitTest PRIVATE GPT_UNIT_TEST)

target_compile_options(Gpt_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)

target_link_libraries(Gpt_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Gpt_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Gpt_HwContract_UnitTest COMMAND Gpt_HwContract_UnitTest)
