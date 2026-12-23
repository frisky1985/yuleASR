# Diagnostics Module CMakeLists.txt
# UDS Diagnostic Stack Implementation

cmake_minimum_required(VERSION 3.16)

# ── T5.3: 全量 -Werror（告警即构建失败）────────────────────────────────────
# 覆盖本目录及其后 add_subdirectory 的所有目标（生产库 + 本目录内单测）。
# third_party/（mbedtls / FreeRTOS 上游代码）不在本仓库可修改范围内，不注入。
add_compile_options(-Werror)

# Add subdirectories
add_subdirectory(isotp)
# DoIP: 使用主线 AUTOSAR 实现 (src/bsw/services/doip)，diagnostics/doip stub 版已删除
# add_subdirectory(dcm)  # Already handled separately
# add_subdirectory(dem)  # Future implementation
