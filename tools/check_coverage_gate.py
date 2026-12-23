#!/usr/bin/env python3
"""
Coverage Gate Check (P0-4) — Updated for yuleOSH CI

Supports both:
  - gcovr JSON format (format_version 0.14+)  [from ci.yml gcovr pipeline]
  - lcov-based JSON format (lines.found/hit)  [from batch10_coverage.sh / local runs]

Uses .yuleosh/ci-config.yaml as the single source of truth:
  coverage.threshold_line / coverage.threshold_branch   全局下限
  coverage.module_thresholds                            每模块行覆盖率下限
  coverage.min_files / coverage.min_lines               证据最小测量规模
  coverage.c_fail_under                                 CI 硬阻断线 (本脚本判定)
Fallbacks when the config is absent: line 20.0 / branch 10.0, no module floors.

Usage:
    python3 tools/check_coverage_gate.py [path/to/coverage.json]
"""

import json
import os
import re
import subprocess
import sys

BASE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
COVERAGE_JSON = os.path.join(BASE_DIR, ".yuleosh", "reports", "c-coverage.json")
CI_CONFIG = os.path.join(BASE_DIR, ".yuleosh", "ci-config.yaml")


def compute_totals_gcovr(report):
    """
    Compute totals from gcovr format_version 0.14+ JSON.

    gcovr JSON schema:
      {
        "files": [
          {
            "file": "src/bsw/mcal/dio/Dio.c",
            "lines": [{"count": N, "branches": [{"count": N}, ...]}, ...],
            "functions": [{"execution_count": N, ...}, ...]
          }
        ]
      }
    """
    files = report.get("files", [])
    total_lines_found = 0
    total_lines_hit = 0
    total_branches_found = 0
    total_branches_hit = 0
    total_functions_found = 0
    total_functions_hit = 0

    for f in files:
        lines = f.get("lines", [])
        functions = f.get("functions", [])

        for line_data in lines:
            count = line_data.get("count", 0)
            total_lines_found += 1
            if count > 0:
                total_lines_hit += 1

            for branch in line_data.get("branches", []):
                total_branches_found += 1
                if branch.get("count", 0) > 0:
                    total_branches_hit += 1

        for func_data in functions:
            total_functions_found += 1
            if func_data.get("execution_count", 0) > 0:
                total_functions_hit += 1

    return {
        "lines": {"found": total_lines_found, "hit": total_lines_hit},
        "functions": {"found": total_functions_found, "hit": total_functions_hit},
        "branches": {"found": total_branches_found, "hit": total_branches_hit},
    }


def compute_totals_lcov(report):
    """
    Compute totals from lcov-based JSON (generate_c_coverage_json.py format).

    lcov-based JSON schema:
      {
        "files": [
          {
            "file": "src/bsw/mcal/dio/Dio.c",
            "lines": {"found": N, "hit": N},
            "functions": {"found": N, "hit": N},
            "branches": {"found": N, "hit": N}
          }
        ],
        "totals": {
          "lines": {"found": N, "hit": N},
          ...
        }
      }
    """
    files = report.get("files", [])
    totals_inline = report.get("totals", None)

    if totals_inline:
        # Use pre-computed totals if available (lcov-based format)
        return {
            "lines": totals_inline.get("lines", {"found": 0, "hit": 0}),
            "functions": totals_inline.get("functions", {"found": 0, "hit": 0}),
            "branches": totals_inline.get("branches", {"found": 0, "hit": 0}),
        }

    # Fallback: compute from per-file data
    total_lines_found = 0
    total_lines_hit = 0
    total_branches_found = 0
    total_branches_hit = 0
    total_functions_found = 0
    total_functions_hit = 0

    for f in files:
        lines = f.get("lines", {})
        if isinstance(lines, dict) and "found" in lines:
            total_lines_found += lines.get("found", 0)
            total_lines_hit += lines.get("hit", 0)
            functions = f.get("functions", {})
            if isinstance(functions, dict):
                total_functions_found += functions.get("found", 0)
                total_functions_hit += functions.get("hit", 0)
            branches = f.get("branches", {})
            if isinstance(branches, dict):
                total_branches_found += branches.get("found", 0)
                total_branches_hit += branches.get("hit", 0)

    return {
        "lines": {"found": total_lines_found, "hit": total_lines_hit},
        "functions": {"found": total_functions_found, "hit": total_functions_hit},
        "branches": {"found": total_branches_found, "hit": total_branches_hit},
    }


def detect_format(report):
    """
    Auto-detect whether the JSON file is gcovr or lcov format.
    Returns 'gcovr' or 'lcov'.
    """
    if "files" not in report:
        return "unknown"

    if "totals" in report:
        # lcov-based format has a 'totals' key at top level
        return "lcov"

    # Check first file's lines structure
    files = report.get("files", [])
    if not files:
        return "lcov"  # empty files, try lcov

    first_file = files[0]
    lines = first_file.get("lines", [])

    if isinstance(lines, list):
        return "gcovr"
    elif isinstance(lines, dict) and "found" in lines:
        return "lcov"

    # Fallback: check for gcovr-specific keys
    if "format_version" in report or "gcovr_version" in report:
        return "gcovr"

    return "lcov"  # default to lcov


def per_file_line_totals(report):
    """逐文件行数汇总 (同时支持 gcovr 的 list 与 lcov 的 dict 两种格式)。"""
    hit = found = 0
    for f in report.get("files", []):
        lines = f.get("lines", {})
        if isinstance(lines, dict):
            hit += lines.get("hit", 0)
            found += lines.get("found", 0)
        elif isinstance(lines, list):
            found += len(lines)
            hit += sum(1 for ln in lines if ln.get("count", 0) > 0)
    return hit, found


def validate_evidence(report, report_path, limits=None):
    """WP2: reject untrustworthy evidence before checking thresholds.

    Returns (ok, failures). Failures are non-recoverable and block the gate
    regardless of coverage numbers — empty data, stale commit, or absolute
    paths must never look like a pass.

    limits: {"min_files": N, "min_lines": N} — 2026-12-24 (第二轮验收 N4):
    没有最小测量规模时, "1 个文件 10 行 100%" 也是 PASS。
    """
    failures = []
    limits = limits or {}

    # 1) Provenance must exist and bind to HEAD
    prov = report.get("provenance")
    if not prov:
        failures.append("missing provenance block — report was not generated by the trusted pipeline")
    else:
        try:
            head = subprocess.check_output(["git", "rev-parse", "HEAD"],
                                           cwd=BASE_DIR, text=True).strip()
        except Exception:
            head = "unknown"
        if prov.get("git_sha") != head:
            failures.append(f"stale evidence: git_sha={prov.get('git_sha','')[:8]} != HEAD={head[:8]}")
        if prov.get("tool", {}).get("gcovr") == "unknown":
            failures.append("provenance missing gcovr version")
        if prov.get("git_dirty") is not False:
            failures.append(f"evidence produced from a dirty tree (git_dirty={prov.get('git_dirty')!r}) "
                            f"— commit first, then regenerate")

    # 2) No absolute paths — they prove the data came from another machine
    abs_files = [f.get("file", "") for f in report.get("files", [])
                 if os.path.isabs(f.get("file", ""))]
    if abs_files:
        failures.append(f"{len(abs_files)} file(s) use absolute paths "
                        f"(e.g. {abs_files[0][:80]}) — not reproducible from this repo")

    # 3) Data must be non-empty and large enough to be a real measurement
    if report.get("total_files", 0) == 0:
        failures.append("total_files=0 — coverage collection produced no data")
    totals = report.get("totals", {})
    if totals.get("lines", {}).get("found", 0) == 0:
        failures.append("lines.found=0 — no instrumented lines were measured")

    min_files = int(limits.get("min_files", 0) or 0)
    if min_files and report.get("total_files", 0) < min_files:
        failures.append(f"total_files={report.get('total_files', 0)} < min_files={min_files} "
                        f"— too few translation units measured to be trustworthy")
    min_lines = int(limits.get("min_lines", 0) or 0)
    found = totals.get("lines", {}).get("found", 0)
    if min_lines and found < min_lines:
        failures.append(f"lines.found={found} < min_lines={min_lines} "
                        f"— too few instrumented lines measured to be trustworthy")

    # 4) 内联 totals 必须与逐文件数据一致 (2026-12-24 第三轮验收 M1):
    # 此前 compute_totals_lcov 直接信任 totals, 只改 totals 就能让全局阈值失真,
    # 例如把 59 个文件的命中清零而 totals 保持 73.8% → 门禁 PASS。
    # 仅对"自带 totals 块"的报告做交叉校验 (gcovr 原始格式没有 totals)。
    inline = report.get("totals")
    if inline:
        hit_sum, found_sum = per_file_line_totals(report)
        tot_hit = inline.get("lines", {}).get("hit", 0)
        tot_found = inline.get("lines", {}).get("found", 0)
        if (hit_sum, found_sum) != (tot_hit, tot_found):
            failures.append(f"inconsistent evidence: per-file lines {hit_sum}/{found_sum} "
                            f"!= totals {tot_hit}/{tot_found}")
        # 2026-12-24 (终检建议 2): branches/functions 同样不能只信内联 totals ——
        # 只把 totals.branches.hit 改成 found 就能显示 100% 并 PASS。
        # 仅在逐文件确实带该指标时才比对 (部分产出器不写 per-file branches)。
        for key in ("branches", "functions"):
            pf_hit = pf_found = 0
            has_pf = False
            for f in report.get("files", []):
                d = f.get(key)
                if isinstance(d, dict) and "found" in d:
                    has_pf = True
                    pf_hit += d.get("hit", 0)
                    pf_found += d.get("found", 0)
            if has_pf:
                t_hit = inline.get(key, {}).get("hit", 0)
                t_found = inline.get(key, {}).get("found", 0)
                if (pf_hit, pf_found) != (t_hit, t_found):
                    failures.append(f"inconsistent evidence: per-file {key} {pf_hit}/{pf_found} "
                                    f"!= totals {t_hit}/{t_found}")

    return len(failures) == 0, failures


def check_coverage_gate(report_path=COVERAGE_JSON, thresholds=None, module_mins=None,
                        limits=None):
    if thresholds is None:
        # Phase 2 defaults from ci-config.yaml
        thresholds = {"line": 20.0, "branch": 10.0}

    try:
        with open(report_path, "r") as f:
            report = json.load(f)
    except FileNotFoundError:
        print(f"  ❌ Gate FAILED: coverage report not found: {report_path}")
        return False
    except json.JSONDecodeError as exc:
        print(f"  ❌ Gate FAILED: coverage report is not valid JSON: {exc}")
        return False

    # ── WP2 evidence validity first (blocks on bad data, not on low %) ──
    ok, fails = validate_evidence(report, report_path, limits)
    for fl in fails:
        print(f"  ❌ EVIDENCE FAIL: {fl}")
    if not ok:
        print(f"  ❌ Gate BLOCKED: coverage evidence is not trustworthy")
        return False

    # Auto-detect format
    fmt = detect_format(report)

    if fmt == "gcovr":
        totals = compute_totals_gcovr(report)
    elif fmt == "lcov":
        totals = compute_totals_lcov(report)
    else:
        print(f"  ⚠️  Unknown format — trying gcovr parser")
        totals = compute_totals_gcovr(report)

    total_files = len(report.get("files", []))

    line_found = totals["lines"]["found"]
    line_hit = totals["lines"]["hit"]
    branch_found = totals["branches"]["found"]
    branch_hit = totals["branches"]["hit"]
    func_found = totals["functions"]["found"]
    func_hit = totals["functions"]["hit"]

    line_rate = line_hit / max(line_found, 1) if line_found > 0 else 0.0
    branch_rate = branch_hit / max(branch_found, 1) if branch_found > 0 else 0.0
    func_rate = func_hit / max(func_found, 1) if func_found > 0 else 0.0

    print(f"Coverage Gate Check")
    print(f"  Format:   {fmt.upper()}")
    print(f"  Files:    {total_files}")
    print(f"  Lines:    {line_hit}/{line_found} ({line_rate:.1%})")
    print(f"  Functions:{func_hit}/{func_found} ({func_rate:.1%})")
    print(f"  Branches: {branch_hit}/{branch_found} ({branch_rate:.1%})")
    print(f"  Thresholds:")
    print(f"    Line:   {thresholds['line']}%")
    print(f"    Branch: {thresholds['branch']}%")
    if thresholds.get("hard"):
        print(f"    Hard:   {thresholds['hard']}% (c_fail_under — CI 硬阻断线)")

    if line_found == 0:
        print(f"  ❌ Gate FAILED: 0 lines measured — coverage collection is broken")
        print(f"     Check that test executables link against production libraries")
        print(f"     and that --coverage flags are applied during compilation.")
        return False

    # Filter to only src/ files for the source code check
    src_files = [f for f in report.get("files", [])
                 if f.get("file", "").startswith("src/")]
    if src_files:
        print(f"  Source files (src/): {len(src_files)}")
    else:
        print(f"  ⚠️  No src/ files in report — only test/tool files?")
        print(f"     Check that gcovr --filter src/.* is correct.")

    line_rate_pct = line_rate * 100
    branch_rate_pct = branch_rate * 100

    passed = True
    if line_rate_pct < thresholds["line"]:
        print(f"  ❌ Line rate {line_rate_pct:.1f}% < threshold {thresholds['line']}%")
        passed = False
    else:
        print(f"  ✅ Line rate {line_rate_pct:.1f}% >= threshold {thresholds['line']}%")

    if branch_rate_pct < thresholds["branch"]:
        print(f"  ❌ Branch rate {branch_rate_pct:.1f}% < threshold {thresholds['branch']}%")
        passed = False
    else:
        print(f"  ✅ Branch rate {branch_rate_pct:.1f}% >= threshold {thresholds['branch']}%")

    # 2026-12-24 (第二轮验收 E10): c_fail_under 曾被 ci.yml 只做 "YAML 值 vs 正则值"
    # 自比较, 从不与实测比较 —— 与修复前的 module_thresholds 同属死配置。现在真正参与判定。
    hard = thresholds.get("hard")
    if hard and line_rate_pct < float(hard):
        print(f"  ❌ Line rate {line_rate_pct:.1f}% < c_fail_under {hard}% (CI hard block)")
        passed = False

    # 2026-12-24 (T5.2): 模块级下限门禁 —— 防止"总量达标、单模块塌陷"被掩盖
    # (此前 ci-config 的 module_thresholds 从未被任何脚本消费，且前缀写成 src/ecual
    #  而真实路径是 src/bsw/ecual，属死配置)。
    for prefix, min_pct in (module_mins or {}).items():
        hit = found = 0
        for f in report.get("files", []):
            path = f.get("file", "")
            if not path.startswith(prefix.rstrip("/") + "/"):
                continue
            lines = f.get("lines", {})
            if isinstance(lines, dict):        # lcov 格式: {"found": N, "hit": N}
                hit += lines.get("hit", 0)
                found += lines.get("found", 0)
            elif isinstance(lines, list):      # gcovr 格式: [{"count": N, ...}, ...]
                found += len(lines)
                hit += sum(1 for ln in lines if ln.get("count", 0) > 0)
        if found == 0:
            # 2026-12-24 (第二轮验收 N4): 配置里声明了该前缀就必须测得数据。
            # 此前打印 skip 后继续 PASS —— 模块被移出报告/未插桩即免检 (fail-open)。
            print(f"  ❌ module {prefix}: no measured lines — declared floor cannot be verified")
            passed = False
            continue
        rate = 100.0 * hit / found
        if rate < min_pct:
            print(f"  ❌ module {prefix}: {rate:.1f}% < floor {min_pct}% ({hit}/{found})")
            passed = False
        else:
            print(f"  ✅ module {prefix}: {rate:.1f}% >= floor {min_pct}% ({hit}/{found})")

    if passed:
        print(f"  ✅ Gate PASSED")
    else:
        print(f"  ❌ Gate FAILED")

    return passed


if __name__ == "__main__":
    check_json = COVERAGE_JSON
    if len(sys.argv) > 1:
        check_json = sys.argv[1]

    # Defaults: Phase 2 line=20%, branch=10%
    # Overridden by ci-config.yaml if present
    thresholds = {"line": 20.0, "branch": 10.0}
    module_mins = {}
    limits = {}
    if os.path.isfile(CI_CONFIG):
        with open(CI_CONFIG) as f:
            text = f.read()
        # P0-5 (2026-10-07): anchor to real YAML keys at line start.
        # Unanchored re.search hits historical threshold values inside
        # comments (e.g. "# threshold_branch: 20.0%") and the comment value
        # would shadow the actual key value.
        # Read threshold_line (Phase 2 minimum target)
        m = re.search(r"^[ \t]*threshold_line:\s*([\d.]+)", text, re.MULTILINE)
        if m:
            thresholds["line"] = float(m.group(1))
        # Read threshold_branch (Phase 2 minimum target)
        m = re.search(r"^[ \t]*threshold_branch:\s*([\d.]+)", text, re.MULTILINE)
        if m:
            thresholds["branch"] = float(m.group(1))

        # 2026-12-24 (P0-5/T5.2): 模块级下限与证据规模下限来自 coverage 块。
        # 用 YAML 解析 (而非正则) 以避免命中 mcdc.module_thresholds 等同名块。
        try:
            import yaml
            cfg = yaml.safe_load(text) or {}
            cov = cfg.get("coverage") or {}
            module_mins = cov.get("module_thresholds") or {}
            limits = {k: cov[k] for k in ("min_files", "min_lines") if k in cov}
        except Exception as exc:  # 解析失败不得静默降级为"无模块门禁"
            print(f"  ❌ 无法解析模块级门禁配置 {CI_CONFIG}: {exc}")
            sys.exit(1)
        # c_fail_under: CI pipeline 硬阻断线, 必须真正参与判定 (此前是死配置)
        if cov.get("c_fail_under") is not None:
            thresholds["hard"] = float(cov["c_fail_under"])

        # 2026-12-24 (第三轮验收 M3): 三道防线不能靠"配置里恰好写了"才生效。
        # 删掉 min_files/min_lines/module_thresholds 就能静默退回 fail-open,
        # 因此这里强制要求这些键存在 (缺失即失败, 而不是降级)。
        missing = [k for k in ("module_thresholds", "min_files", "min_lines", "c_fail_under")
                   if not cov.get(k)]
        if missing:
            print(f"  ❌ coverage 门禁配置缺少必需键 {missing} — 不允许静默降级为弱门禁")
            sys.exit(1)

    result = check_coverage_gate(check_json, thresholds, module_mins, limits)
    sys.exit(0 if result else 1)
