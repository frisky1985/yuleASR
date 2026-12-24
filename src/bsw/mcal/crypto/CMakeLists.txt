# Crypto (MCAL) module-level CMakeLists
# ---------------------------------------------------------------------------
# The production library target `mcal_crypto` is created by
# src/bsw/mcal/CMakeLists.txt (file(GLOB) over <module>/src/*.c).
# This file only mounts the module's host unit tests so that they can live
# next to the driver sources instead of under tests/unit/.

# ── T5.3: 全量 -Werror（告警即构建失败）────────────────────────────────────
# 覆盖本目录及其后 add_subdirectory 的所有目标（生产库 + 本目录内单测）。
# third_party/（mbedtls / FreeRTOS 上游代码）不在本仓库可修改范围内，不注入。
add_compile_options(-Werror)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
