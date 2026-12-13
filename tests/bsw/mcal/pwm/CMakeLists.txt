# Pwm hardware-backend contract tests.
#
# Compiles the real chip-independent driver (src/Pwm.c) against the in-memory
# backend (hw/mock/Pwm_Hw.c). No chip macro and no platform header is needed,
# which proves the generic layer has no hardware dependency.

cmake_minimum_required(VERSION 3.16)

set(_pwm_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/pwm)

add_executable(Pwm_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_pwm.c
    ${_pwm_root}/src/Pwm.c
    ${_pwm_root}/hw/mock/Pwm_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Pwm_HwContract_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_pwm_root}/include
        ${_pwm_root}/hw
        ${_pwm_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_definitions(Pwm_HwContract_UnitTest PRIVATE PWM_UNIT_TEST)

target_compile_options(Pwm_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)

target_link_libraries(Pwm_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Pwm_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Pwm_HwContract_UnitTest COMMAND Pwm_HwContract_UnitTest)
