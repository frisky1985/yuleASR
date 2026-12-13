# Eep tests for the existing Fls-backed implementation. Eep has no chip
# provider; these tests exercise its real backing-store error propagation.

cmake_minimum_required(VERSION 3.16)

set(_eep_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/eep)
set(_fls_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/fls)

add_executable(Eep_FlsBackend_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_eep_fls_backend.c
    ${_eep_root}/src/Eep.c
    ${_fls_root}/src/Fls.c
    ${_fls_root}/hw/mock/Fls_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Eep_FlsBackend_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_eep_root}/include
        ${_fls_root}/include
        ${_fls_root}/hw
        ${_fls_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_definitions(Eep_FlsBackend_UnitTest PRIVATE EEP_USE_FLS_BACKEND=STD_ON)
target_compile_options(Eep_FlsBackend_UnitTest PRIVATE -Wall -Wextra -g -O0)
target_link_libraries(Eep_FlsBackend_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Eep_FlsBackend_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Eep_FlsBackend_UnitTest COMMAND Eep_FlsBackend_UnitTest)
