#!/usr/bin/env bash
# =============================================================================
#  collect_coverage.sh — T5.2：HEAD 可复现的覆盖率证据收集
# =============================================================================
#  与 tools/rebuild_coverage.sh 的区别：
#    - 只依赖 gcc / gcov / gcovr（rebuild_coverage.sh 还依赖 lcov + genhtml）；
#    - 产出带 provenance 的报告（git_sha 绑定 HEAD、git_dirty、gcovr 版本），
#      这是 check_coverage_gate.py 的证据有效性硬要求；
#    - 任何一步失败即中断，不用 `|| echo` 吞错后继续。
#
#  provenance 在**收集开始时**固化：构建目录与报告文件本身都被 gitignore，
#  不应让"跑了一次收集"反过来把证据判成 dirty。若开始时工作树就有未提交改动，
#  git_dirty 会如实记为 true，门禁据此拒绝这份证据。
#
#  用法： bash tools/collect_coverage.sh
#  依赖： cmake、gcc/gcov、gcovr（pip install gcovr）
# =============================================================================
set -euo pipefail

cd "$(dirname "$0")/.."

BUILD_DIR="${BUILD_DIR:-build-coverage}"
REPORT=".yuleosh/reports/c-coverage.json"

GIT_SHA="$(git rev-parse HEAD)"
if [ -n "$(git status --porcelain)" ]; then GIT_DIRTY=true; else GIT_DIRTY=false; fi
GCOVR_VERSION="$(gcovr --version | head -1 | awk '{print $2}')"
echo "[..] provenance: git_sha=${GIT_SHA:0:12} git_dirty=${GIT_DIRTY} gcovr=${GCOVR_VERSION}"
if [ "${GIT_DIRTY}" = true ]; then
  echo "[WARN] 工作树存在未提交改动，这份证据会被门禁判为 dirty —— 请先提交再收集"
fi

echo "[1/4] 配置覆盖率构建（--coverage -O0）"
cmake -B "${BUILD_DIR}" -S . \
  -DBUILD_TESTING=ON -DENABLE_COVERAGE=ON -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_C_FLAGS="--coverage -g -O0" \
  -DCMAKE_EXE_LINKER_FLAGS="--coverage" > /dev/null

echo "[2/4] 全量编译"
cmake --build "${BUILD_DIR}" -j"$(nproc)" > /dev/null

echo "[3/4] 运行单元测试"
ctest --test-dir "${BUILD_DIR}" -j"$(nproc)" --output-on-failure

echo "[4/4] gcovr 汇总 + 注入 provenance"
TMP_JSON="$(mktemp)"
trap 'rm -f "${TMP_JSON}"' EXIT
# 过滤口径与 .github/workflows/ci.yml 的 coverage job 保持一致。
gcovr --root . \
  --filter "src/.*" \
  --exclude "tests/.*" \
  --exclude "third_party/.*" \
  --exclude "src/.*/tests/.*" \
  --exclude "src/.*/test/.*" \
  --exclude-unreachable-branches \
  --json --output "${TMP_JSON}" "${BUILD_DIR}" > /dev/null

mkdir -p "$(dirname "${REPORT}")"
GIT_SHA="${GIT_SHA}" GIT_DIRTY="${GIT_DIRTY}" GCOVR_VERSION="${GCOVR_VERSION}" \
RAW_JSON="${TMP_JSON}" REPORT="${REPORT}" python3 - <<'PY'
import json
import os

raw = os.environ["RAW_JSON"]
with open(raw, encoding="utf-8") as handle:
    report = json.load(handle)

files = report.get("files", [])
hit = found = branch_hit = branch_found = func_hit = func_found = 0
for entry in files:
    for line in entry.get("lines", []):
        found += 1
        if line.get("count", 0) > 0:
            hit += 1
        for branch in line.get("branches", []):
            branch_found += 1
            if branch.get("count", 0) > 0:
                branch_hit += 1
    for function in entry.get("functions", []):
        func_found += 1
        if function.get("execution_count", 0) > 0:
            func_hit += 1

# check_coverage_gate.py 的证据校验要求内联 totals 与逐文件数据完全一致，
# 这里直接由逐文件数据求和，不写死任何数字。
report["totals"] = {
    "lines": {"found": found, "hit": hit},
    "branches": {"found": branch_found, "hit": branch_hit},
    "functions": {"found": func_found, "hit": func_hit},
}
report["total_files"] = len(files)
report["provenance"] = {
    "git_sha": os.environ["GIT_SHA"],
    "git_dirty": os.environ["GIT_DIRTY"] == "true",
    "tool": {"gcovr": os.environ["GCOVR_VERSION"]},
    "generator": "tools/collect_coverage.sh",
}

with open(os.environ["REPORT"], "w", encoding="utf-8") as handle:
    json.dump(report, handle)

line_pct = 100.0 * hit / found if found else 0.0
branch_pct = 100.0 * branch_hit / branch_found if branch_found else 0.0
print(f"    实测：{len(files)} 文件，行 {hit}/{found} = {line_pct:.2f}%，"
      f"分支 {branch_hit}/{branch_found} = {branch_pct:.2f}%")
PY

python3 tools/check_coverage_gate.py "${REPORT}"
