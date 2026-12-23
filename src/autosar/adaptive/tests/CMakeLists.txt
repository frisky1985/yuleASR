# src/autosar/adaptive/tests/CMakeLists.txt
# Adaptive exec / sm 平台服务宿主机单元测试 (P3 覆盖率提升)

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

add_executable(test_adaptive_exec
    test_adaptive_exec.c
)
target_link_libraries(test_adaptive_exec PRIVATE eth_adaptive_exec)
add_test(NAME adaptive_exec COMMAND test_adaptive_exec)

add_executable(test_adaptive_sm
    test_adaptive_sm.c
)
target_link_libraries(test_adaptive_sm PRIVATE eth_adaptive_sm)
add_test(NAME adaptive_sm COMMAND test_adaptive_sm)
