#!/usr/bin/env bash
# =============================================================================
# P0 五项统一门禁 (production-readiness-plan §7.5 / T5.4)
#
# 五项门禁全部 fail-closed：任一项失败，本脚本退出码非 0。
#   G1 MISRA      .yuleosh/tools/misra_full_scan.py --gate（全量扫描 + ratchet + 证据溯源）
#   G2 覆盖率     tools/check_coverage_gate.py（证据有效性 + 全局/模块阈值）
#   G3 -Werror    src/ 49 个 CMakeLists 全部注入 + 全量构建 0 error
#   G4 配置门禁   config/tools/verify_all.sh --fast
#   G5 回归用例   pytest tests/e2e/test_misra_ci.py tests/e2e/test_coverage_gate.py
#
# 用法:
#   bash scripts/p0_gate.sh                # 默认构建目录 build-native
#   P0_BUILD_DIR=build-p0 bash scripts/p0_gate.sh
#
# 注意: G1/G2 的两份证据都必须由**已提交**的 HEAD 产生（git_dirty=false），
#       否则门禁会以 stale/dirty 阻断 —— 这是设计意图，不是缺陷。
# =============================================================================
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 1

BUILD_DIR="${P0_BUILD_DIR:-build-native}"
RESULTS=()
FAILED=0

log() { printf '%s\n' "$*"; }

record() {
    # $1 编号  $2 名称  $3 PASS/FAIL  $4 备注
    RESULTS+=("$1|$2|$3|$4")
    if [ "$3" != "PASS" ]; then
        FAILED=1
    fi
}

# ── G1: MISRA 基线 + 门禁 ────────────────────────────────────────────────────
gate_misra() {
    local log_file
    log_file="$(mktemp /tmp/p0g_misra.XXXXXX.log)"
    if python3 .yuleosh/tools/misra_full_scan.py \
            --out=.yuleosh/reports/misra-scan.json --gate >"$log_file" 2>&1; then
        record G1 "MISRA (cppcheck + ratchet + 证据溯源)" PASS "$(grep -m1 'GATE-PASS' "$log_file" | cut -c1-90)"
    else
        record G1 "MISRA (cppcheck + ratchet + 证据溯源)" FAIL "见 $log_file：$(grep -m1 'GATE-FAIL' "$log_file" | cut -c1-90)"
    fi
}

# ── G2: 覆盖率证据 + 阈值 ────────────────────────────────────────────────────
gate_coverage() {
    local log_file
    log_file="$(mktemp /tmp/p0g_cov.XXXXXX.log)"
    if python3 tools/check_coverage_gate.py .yuleosh/reports/c-coverage.json >"$log_file" 2>&1; then
        record G2 "覆盖率 (证据有效性 + 全局/13 模块阈值)" PASS "$(grep -m1 'Lines:' "$log_file" | sed 's/^ *//')"
    else
        record G2 "覆盖率 (证据有效性 + 全局/13 模块阈值)" FAIL "见 $log_file：$(grep -m1 '❌' "$log_file" | sed 's/^ *//' | cut -c1-90)"
    fi
}

# ── G3: -Werror 覆盖 + 全量构建零 error ──────────────────────────────────────
gate_werror() {
    local total covered log_file errors build_rc compiled
    total=$(find src -name CMakeLists.txt | wc -l | tr -d ' ')
    # 只认"未被 # 注释掉"的 Werror（`^[^#]*Werror`）：
    # 否则在注释里写一句 -Werror 就能凑数。
    covered=$(grep -rlE '^[^#]*Werror' $(find src -name CMakeLists.txt) 2>/dev/null | wc -l | tr -d ' ')
    if [ "$total" -eq 0 ] || [ "$covered" -ne "$total" ]; then
        record G3 "-Werror 覆盖 49/49 + 构建 0 error" FAIL "CMakeLists 带 -Werror: ${covered}/${total}"
        return
    fi
    log_file="$(mktemp /tmp/p0g_build.XXXXXX.log)"
    if [ ! -f "$BUILD_DIR/CMakeCache.txt" ]; then
        if ! cmake -S . -B "$BUILD_DIR" -DBUILD_TESTING=ON >"$log_file" 2>&1; then
            record G3 "-Werror 覆盖 49/49 + 构建 0 error" FAIL "configure 失败：见 $log_file"
            return
        fi
    fi
    # 必须同时满足"构建退出码 0"和"日志里没有 error:"：
    # 只看日志 grep 会漏掉不打印 "error:" 的失败（cmake 用法错误、No rule to make
    # target 等），只看退出码又会漏掉 -k 下继续跑完的多文件告警。
    # keep-going 旗标与生成器强相关：Make 用 `-k`，Ninja 的 `-k` 需要一个参数
    # （`-k 0` 表示不提前停止），直接传 `-k` 会让 ninja 报 option requires an argument。
    build_rc=0
    if [ "${P0_CMAKE_GENERATOR:-}" = "Ninja" ] || \
       grep -q "^CMAKE_GENERATOR:INTERNAL=Ninja$" "$BUILD_DIR/CMakeCache.txt" 2>/dev/null; then
        cmake --build "$BUILD_DIR" -j"$(nproc)" -- -k 0 >>"$log_file" 2>&1 || build_rc=$?
    else
        cmake --build "$BUILD_DIR" -j"$(nproc)" -- -k >>"$log_file" 2>&1 || build_rc=$?
    fi
    errors=$(grep -c "error:" "$log_file" || true)
    compiled=$(grep -cE "Building (C|CXX|ASM) object" "$log_file" || true)
    if [ "$build_rc" -eq 0 ] && [ "$errors" -eq 0 ]; then
        # 编译单元=0 说明目录已是最新，本次"0 error"由前置构建提供，本地重复运行时据此说明，
        # 避免把空增量误读成"已验证告警面"。
        note="${covered}/${total} CMakeLists，error=0，编译单元=${compiled}"
        if [ "$compiled" -eq 0 ]; then
            note="$note（增量构建：本次无重编译，告警面以最初一次干净构建为准）"
        fi
        record G3 "-Werror 覆盖 49/49 + 构建 0 error" PASS "$note"
    else
        record G3 "-Werror 覆盖 49/49 + 构建 0 error" FAIL "build_rc=${build_rc} error=${errors} 条：见 $log_file"
    fi
}

# ── G4: 配置/头文件一致性门禁 ────────────────────────────────────────────────
gate_config() {
    local log_file
    log_file="$(mktemp /tmp/p0g_cfg.XXXXXX.log)"
    if bash config/tools/verify_all.sh --fast >"$log_file" 2>&1; then
        record G4 "配置门禁 (verify_all --fast)" PASS "全部检查通过"
    else
        record G4 "配置门禁 (verify_all --fast)" FAIL "见 $log_file"
    fi
}

# ── G5: 门禁自身回归用例 ────────────────────────────────────────────────────
gate_tests() {
    local log_file
    log_file="$(mktemp /tmp/p0g_pytest.XXXXXX.log)"
    if python3 -m pytest tests/e2e/test_misra_ci.py tests/e2e/test_coverage_gate.py -q \
            >"$log_file" 2>&1; then
        record G5 "门禁回归用例 (pytest e2e)" PASS "$(tail -1 "$log_file" | tr -s ' ')"
    else
        record G5 "门禁回归用例 (pytest e2e)" FAIL "见 $log_file"
    fi
}

log "P0 统一门禁 — HEAD $(git rev-parse --short HEAD 2>/dev/null || echo unknown) / build-dir=${BUILD_DIR}"
log ""

gate_misra
gate_coverage
gate_werror
gate_config
gate_tests

log ""
log "============================ P0 门禁矩阵 ============================"
pass=0
for r in "${RESULTS[@]}"; do
    IFS='|' read -r id name status note <<<"$r"
    [ "$status" = "PASS" ] && pass=$((pass + 1))
    printf '%-4s %-46s %-5s %s\n' "$id" "$name" "$status" "$note"
done
log "--------------------------------------------------------------------"
log "结果: ${pass}/${#RESULTS[@]} PASS"
log "===================================================================="

if [ "$FAILED" -ne 0 ]; then
    log "P0 GATE: FAIL"
    exit 1
fi
log "P0 GATE: PASS"
exit 0
