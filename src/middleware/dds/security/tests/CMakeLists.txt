# CMakeLists.txt for DDS-Security unit tests
# 集成: 由 src/middleware/dds/CMakeLists.txt 在 BUILD_TESTING 时挂载
# Unity 框架位于 tests/unit/framework (tests/unity 为兼容别名)

cmake_minimum_required(VERSION 3.16)

# ── T5.3: 单测目标同样 -Werror（告警即构建失败）──────────────────────────
# 三类既有告警来自测试框架/上游依赖，按类别豁免（只影响本目录测试目标）:
#   -Wno-error=format-truncation    仓库内 vendored 测试框架 (unity.h) 的断言格式化
#   -Wno-error=deprecated-declarations  上游 OpenSSL 3 已弃用 API (测试桩生成密钥)
#   -Wno-error=conversion             共享测试框架 unity.h 的 TEST_ASSERT_* 宏把操作数
#                                     收敛成 int (64 位句柄/uint64 → int), 属框架限制
# 其余告警（含 -Wsign-compare/-Wredundant-decls 等）仍然阻断。
add_compile_options(-Werror -Wno-error=format-truncation -Wno-error=deprecated-declarations
                    -Wno-error=conversion)

# Unity 路径 (兼容旧 tests/unity 引用)
if(EXISTS ${PROJECT_SOURCE_DIR}/tests/unity)
    set(DDS_TEST_UNITY_DIR ${PROJECT_SOURCE_DIR}/tests/unity)
elseif(EXISTS ${PROJECT_SOURCE_DIR}/tests/unit/framework)
    set(DDS_TEST_UNITY_DIR ${PROJECT_SOURCE_DIR}/tests/unit/framework)
else()
    set(DDS_TEST_UNITY_DIR ${PROJECT_SOURCE_DIR}/tests/unity)
endif()

# Security tests
add_executable(test_dds_security
    test_dds_auth.c
    test_dds_access.c
    test_dds_crypto.c
    test_dds_security_manager.c
    test_runner.c
    ${DDS_TEST_UNITY_DIR}/unity.c
)

target_include_directories(test_dds_security
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/..
        ${CMAKE_CURRENT_SOURCE_DIR}/../../core
        ${CMAKE_CURRENT_SOURCE_DIR}/../../rtps
        ${CMAKE_CURRENT_SOURCE_DIR}/../../pubsub
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../common/types
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../common/log
        ${CMAKE_CURRENT_SOURCE_DIR}/../../../common/utils
        ${DDS_TEST_UNITY_DIR}
        ${PROJECT_SOURCE_DIR}/include/autosar
)

target_link_libraries(test_dds_security
    PRIVATE
        eth_dds_middleware
        mbedtls
)

# Add test
add_test(NAME dds_security COMMAND test_dds_security)
