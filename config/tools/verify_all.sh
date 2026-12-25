#!/usr/bin/env bash
# 一键闭环校验：契约 → 漂移 → 头/源同源 → 生成 → 编译 → 单元测试
#
# 用法：
#   bash config/tools/verify_all.sh            # 全量
#   bash config/tools/verify_all.sh --fast     # 跳过单元测试
#
# 任一步失败即退出非 0，用于 CI 与本地提交前自查。
set -uo pipefail

cd "$(dirname "$0")/../.." || exit 1
ROOT="$(pwd)"
OUT="${TMPDIR:-/tmp}/verify_all_generated"
FAST=0
[ "${1:-}" = "--fast" ] && FAST=1

step=0
fail=0

run() {
  local name="$1"; shift
  step=$((step + 1))
  printf '\n=== [%d] %s ===\n' "$step" "$name"
  if "$@"; then
    printf '   -> OK\n'
  else
    printf '   -> FAIL\n'
    fail=1
  fi
}

run "契约校验（88 份契约 ↔ defaultsSource）" python3 config/tools/check_contracts.py
run "配置漂移（bsw_config → 生成头）" bash config/tools/check_config_drift.sh

rm -rf "$OUT"
run "生成配置产物" python3 config/tools/generate_bsw_config.py --output "$OUT" --no-rte -q
run "同源门禁（生成头/源 ↔ 编译输入，strict）" \
  python3 config/tools/check_header_sync.py --generated-dir "$OUT" --strict
run "编译生成产物（-Wall -Wextra -Werror）" bash config/tools/compile_generated.sh "$OUT"
run "遗留输入目录渗透检查（strict）" python3 config/tools/check_legacy_include.py --strict
run "交付头宏冲突检查（strict）" python3 config/tools/check_macro_conflicts.py --strict
run "Std_Types.h 副本语义一致性" python3 config/tools/check_std_types_consistency.py
run "位表分配唯一性（EcuM 唤醒源 / Os 事件）" python3 config/tools/check_mask_tables.py
run "容器实例唯一性 / 多重性" python3 config/tools/check_config_instances.py
run "变体互斥性（T3.3：PB 参数仅入 PBcfg）" \
  python3 tools/yuleasr-configurator/scripts/check_variant_exclusivity.py --generated-dir "$OUT"
run "工具鉴定（T4.1/T4.3：TCL/TQL 定级与交叉引用）" python3 tools/check_tool_qualification.py
run "生成器 golden 基线（T4.2：逐产物 sha256）" python3 tools/yuleasr-configurator/scripts/golden_baseline.py
run "门禁变异检出（T4.2：10/10 变异须被检出）" python3 tools/yuleasr-configurator/scripts/mutation_check.py
run "FFI/MPU 决策（启用隔离或有效偏差登记）" python3 tools/check_ffi_decision.py

if [ "$FAST" -eq 0 ]; then
  CTEST_LOG="${TMPDIR:-/tmp}/verify_all_ctest.log"
  # 保留 ctest 日志并在失败时回显尾部，避免 "FAIL 但无证据" 的误判排查成本。
  run_ctest() {
    make test >"$CTEST_LOG" 2>&1
    local rc=$?
    if [ "$rc" -eq 0 ]; then
      grep -E 'tests passed|tests failed' "$CTEST_LOG" | tail -1
    else
      printf 'ctest 失败（exit=%d），完整日志：%s\n' "$rc" "$CTEST_LOG"
      tail -20 "$CTEST_LOG"
    fi
    return "$rc"
  }
  run "单元测试（ctest）" run_ctest
fi

run "对齐审计（趋势门禁：八维差距不得上升）" python3 config/tools/audit_alignment.py --check-baseline

printf '\n============================================\n'
if [ "$fail" -eq 0 ]; then
  printf '闭环校验通过（%d 步）\n' "$step"
else
  printf '闭环校验失败（%d 步中至少一步失败）\n' "$step"
fi
printf '============================================\n'
exit "$fail"
