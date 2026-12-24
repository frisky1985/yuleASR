# src/telemetry/tests/CMakeLists.txt
# telemetry 单元测试 — 环形缓冲 + 事件日志 (B3.3)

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

add_executable(test_telemetry
    test_telemetry.c
)

target_include_directories(test_telemetry PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${CMAKE_CURRENT_SOURCE_DIR}/../../include/telemetry
    ${CMAKE_CURRENT_SOURCE_DIR}/../../include/autosar
)

target_link_libraries(test_telemetry PRIVATE telemetry)

add_test(NAME telemetry COMMAND test_telemetry)
