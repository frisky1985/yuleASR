# Crypto Stack CMake Configuration
# Includes CSM, CryIf, KeyM, and SecOC modules

cmake_minimum_required(VERSION 3.10)

# ── T5.3: 全量 -Werror（告警即构建失败）────────────────────────────────────
# 覆盖本目录及其后 add_subdirectory 的所有目标（生产库 + 本目录内单测）。
# third_party/（mbedtls / FreeRTOS 上游代码）不在本仓库可修改范围内，不注入。
add_compile_options(-Werror)

# Crypto Stack library
add_library(crypto_stack STATIC
    # CSM (Crypto Services Manager)
    csm/csm_core.c
    csm/csm_jobs.c
    
    # CryIf (Crypto Interface)
    cryif/cryif_core.c
    
    # KeyM (Key Manager)
    keym/keym_core.c
    keym/keym_key_store.c   # T1.3: 明文密钥材料唯一持有者 (后端)
    
    # SecOC (existing)
    secoc/secoc_core.c
    secoc/secoc_freshness.c
    secoc/secoc_dds_integration.c
)

# Include directories
target_include_directories(crypto_stack PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/csm
    ${CMAKE_CURRENT_SOURCE_DIR}/cryif
    ${CMAKE_CURRENT_SOURCE_DIR}/keym
    ${CMAKE_CURRENT_SOURCE_DIR}/secoc
    ${CMAKE_CURRENT_SOURCE_DIR}/../dds/security
    ${CMAKE_CURRENT_SOURCE_DIR}/../dds/core
    ${CMAKE_CURRENT_SOURCE_DIR}/../common/types
    # T1.3: keym_core.h 使用 Crypto_Hsm_KeyHandleType (不透明句柄)
    ${CMAKE_CURRENT_SOURCE_DIR}/../bsw/mcal/crypto/include
    ${CMAKE_SOURCE_DIR}/include/autosar
)

# Link with DDS middleware (eth_dds_middleware provides dds_crypto/dds_security types)
# KeyM/CSM 真实密码原语: mbedTLS 软件后端 (SHA-256/HMAC/AES, 与 Csm_Cfg.c 同后端)
target_link_libraries(crypto_stack PUBLIC
    eth_dds_middleware
    mbedcrypto
)

# Compiler flags for security
target_compile_options(crypto_stack PRIVATE
    -Wall
    -Wextra
    -Werror=implicit-function-declaration
    -fstack-protector-strong
    -D_FORTIFY_SOURCE=2
)

# Tests (顶层 BUILD_TESTING 门控, 由 tests/CMakeLists.txt 定义)
if(BUILD_TESTING AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt)
    add_subdirectory(tests)
endif()
