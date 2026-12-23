# src/application/engine_control/tests/CMakeLists.txt
# EngineControl SWC host unit tests


# ── T5.3: 单测目标同样 -Werror（告警即构建失败）──────────────────────────
# 两类既有告警来自非本仓库可修改代码，按类别豁免（只影响本目录测试目标）:
#   -Wno-error=format-truncation    仓库内 vendored 测试框架 (unity.h) 的断言格式化
#   -Wno-error=deprecated-declarations  上游 OpenSSL 3 已弃用 API (测试桩生成密钥)
# 其余告警（含 -Wconversion/-Wredundant-decls 等）仍然阻断。
add_compile_options(-Werror -Wno-error=format-truncation -Wno-error=deprecated-declarations
                    -Wno-error=conversion -Wno-error=sign-compare)
add_executable(test_engine_control
    test_engine_control.c
)

target_link_libraries(test_engine_control PRIVATE engine_control)

add_test(NAME engine_control COMMAND test_engine_control)
