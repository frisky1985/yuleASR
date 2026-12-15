# Crypto HSM/TRNG hardware-backend contract tests.
# The chip-independent service layer is linked only with the in-memory
# provider; the S32K312 provider is tested separately for its capability
# refusal (no HSM firmware client is bound on that chip).

cmake_minimum_required(VERSION 3.16)

set(_crypto_root ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/mcal/crypto)

set(_crypto_test_includes
    ${TEST_FRAMEWORK_INCLUDE}
    ${_crypto_root}/include
    ${_crypto_root}/hw
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/bsw/services/det/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../include/autosar
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../src/common/include
)

add_executable(Crypto_HwContract_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_crypto_hw_contract.c
    ${_crypto_root}/src/Crypto_S32K312_Hsm.c
    ${_crypto_root}/src/Crypto_HwTrng.c
    ${_crypto_root}/hw/mock/Crypto_Hw.c
)

target_include_directories(Crypto_HwContract_UnitTest
    PRIVATE
        ${_crypto_test_includes}
        ${_crypto_root}/hw/mock
)

target_compile_options(Crypto_HwContract_UnitTest PRIVATE -Wall -Wextra -g -O0)
target_link_libraries(Crypto_HwContract_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Crypto_HwContract_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Crypto_HwContract_UnitTest COMMAND Crypto_HwContract_UnitTest)

add_executable(Crypto_S32K312Provider_UnitTest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_crypto_s32k312.c
    ${_crypto_root}/src/Crypto_S32K312_Hsm.c
    ${_crypto_root}/src/Crypto_HwTrng.c
    ${_crypto_root}/hw/s32k312/Crypto_Hw.c
)

target_include_directories(Crypto_S32K312Provider_UnitTest
    PRIVATE
        ${_crypto_test_includes}
)

target_compile_options(Crypto_S32K312Provider_UnitTest PRIVATE -Wall -Wextra -g -O0)
target_link_libraries(Crypto_S32K312Provider_UnitTest PRIVATE ${TEST_FRAMEWORK_LIB})

set_target_properties(Crypto_S32K312Provider_UnitTest PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

add_test(NAME Crypto_S32K312Provider_UnitTest COMMAND Crypto_S32K312Provider_UnitTest)
