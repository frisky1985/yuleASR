# src/middleware/dds/tests/CMakeLists.txt
# DDS 核心层单元测试 — pubsub 全链路 + rtps_wire roundtrip
# 集成: 由 src/middleware/dds/CMakeLists.txt 在 BUILD_TESTING 时挂载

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

# Unity 路径
if(EXISTS ${PROJECT_SOURCE_DIR}/tests/unit/framework)
    set(DDS_UNITY_DIR ${PROJECT_SOURCE_DIR}/tests/unit/framework)
else()
    set(DDS_UNITY_DIR ${PROJECT_SOURCE_DIR}/tests/unity)
endif()

add_executable(test_dds_core
    test_dds_core.c
    ${DDS_UNITY_DIR}/unity.c
)

target_include_directories(test_dds_core PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${DDS_UNITY_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../core
    ${CMAKE_CURRENT_SOURCE_DIR}/../rtps
    ${CMAKE_CURRENT_SOURCE_DIR}/../pubsub
    ${CMAKE_CURRENT_SOURCE_DIR}/../security
    ${CMAKE_CURRENT_SOURCE_DIR}/../runtime
    ${CMAKE_CURRENT_SOURCE_DIR}/../../common/types
    ${CMAKE_CURRENT_SOURCE_DIR}/../../common/log
    ${CMAKE_CURRENT_SOURCE_DIR}/../../common/utils
    ${PROJECT_SOURCE_DIR}/include/autosar
)
target_link_libraries(test_dds_core PRIVATE eth_dds_middleware)

add_test(NAME dds_core COMMAND test_dds_core)

# 聚合目标
add_custom_target(run_dds_tests
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
    DEPENDS test_dds_core test_dds_security
)
