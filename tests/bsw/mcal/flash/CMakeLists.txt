# Legacy Flash compatibility-port tests using the real Fls driver and the
# in-memory Fls provider. Flash itself deliberately has no chip backend.

cmake_minimum_required(VERSION 3.16)

set(_flash_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/flash)
set(_fls_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/fls)

add_executable(Flash_LegacyPort_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_flash_port.c
    ${_flash_root}/src/Flash_FlsPort.c
    ${_fls_root}/src/Fls.c
    ${_fls_root}/hw/mock/Fls_Hw.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks/mock_det.c
)

target_include_directories(Flash_LegacyPort_UnitTest
    PRIVATE
        ${TEST_FRAMEWORK_INCLUDE}
        ${_flash_root}/include
        ${_fls_root}/include
        ${_fls_root}/hw
        ${_fls_root}/hw/mock
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/os/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../mocks
)

target_compile_options(Flash_LegacyPort_UnitTest PRIVATE -Wall -Wextra -g -O0)
target_link_libraries(Flash_LegacyPort_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Flash_LegacyPort_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Flash_LegacyPort_UnitTest COMMAND Flash_LegacyPort_UnitTest)
