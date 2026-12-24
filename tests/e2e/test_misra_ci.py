"""
MISRA CI Validation Test (P0-2)

Verifies that MISRA evidence is trustworthy and that the hard gate actually blocks.

Tests:
  1. MISRA raw output exists and has violation entries
  2. misra-report.json has total_violations matching raw output
  3. gate config: obsolete fail_threshold removed, ratchet block valid
  4. count-bound waiver mechanism (pending / active / drift)
  5. CI layer reports reference correct MISRA numbers
  6. Audit copy consistency
  7. MISRA rule ID breakdown from raw output
"""

import json
import os
import re
import sys
import pytest

PROJECT_DIR = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

# 2026-12-24 (第二轮验收 E1/N6): 此前把 .yuleosh/evidence-bundle 当作"权威证据",
# 但那是另一台机器 (macOS 绝对路径) + cppcheck 2.17.1 + 2026-07-22 的旧扫描
# (3266 条 / 298 文件), 与当前基线 (1588 / 446 / cppcheck 2.13.0) 完全不同的两套数字。
# 现在: 基线以 ci-config.misra.baseline 为唯一真源; 本地扫描报告 (gitignored) 若存在,
# 必须与基线逐项一致。evidence-bundle 仅作历史归档, 不再参与断言。
_EVIDENCE_MISRA = os.path.join(PROJECT_DIR, ".yuleosh", "evidence-bundle", "misra-reports")
_LOCAL_REPORTS = os.path.join(PROJECT_DIR, ".yuleosh", "reports")


def _resolve(*candidates):
    """Return the first existing path among candidates."""
    for c in candidates:
        if os.path.isfile(c):
            return c
    return candidates[0]  # fall back to first (tests will report it missing)


BASE_PATHS = {
    "misra_json": _resolve(
        os.path.join(_EVIDENCE_MISRA, "misra-report.json"),
        os.path.join(_LOCAL_REPORTS, "misra-report.json"),
    ),
    "misra_raw": _resolve(
        os.path.join(_EVIDENCE_MISRA, "misra-raw-output.txt"),
        os.path.join(_LOCAL_REPORTS, "misra-raw-output.txt"),
    ),
    "misra_scan": os.path.join(_LOCAL_REPORTS, "misra-scan.json"),
    "ci_config": os.path.join(PROJECT_DIR, ".yuleosh", "ci-config.yaml"),
    "layer1": os.path.join(PROJECT_DIR, ".yuleosh", "reports", "layer1-report.json"),
    "layer2": os.path.join(PROJECT_DIR, ".yuleosh", "reports", "layer2-report.json"),
    "layer3": os.path.join(PROJECT_DIR, ".yuleosh", "reports", "layer3-report.json"),
    "audit_misra": os.path.join(PROJECT_DIR, ".yuleosh", "audit", "misra-report.json"),
}


def _ci_config():
    import yaml
    with open(BASE_PATHS["ci_config"]) as f:
        return yaml.safe_load(f) or {}


def test_misra_raw_output_exists():
    """本地全量扫描证据 (misra_full_scan.py --out=...) 必须结构完整、自洽。

    该文件按设计不入库 (gitignored), 因此未生成时跳过并提示命令; 生成后则逐项校验。
    历史 evidence-bundle 里的 raw output 来自另一台机器, 不作为断言依据。
    """
    path = BASE_PATHS["misra_scan"]
    if not os.path.isfile(path):
        pytest.skip("本地扫描证据不存在 — 先运行: python3 .yuleosh/tools/misra_full_scan.py "
                    "--out=.yuleosh/reports/misra-scan.json")
    with open(path) as f:
        scan = json.load(f)

    assert scan.get("total", 0) > 0, "total=0 — 扫描没有真正执行"
    files = scan.get("provenance", {}).get("scanned_files", 0)
    assert files >= 400, f"scanned_files={files} — 扫描面过小, 不是全量证据"
    detail = scan.get("detail") or {}
    assert detail, "缺少逐规则明细 — 报告被截断或伪造"
    assert sum(scan["by_rule"].values()) == scan["total"], "by_rule 合计与 total 不一致"
    print(f"  MISRA scan: total={scan['total']} files={files} rules={len(detail)}")


def test_misra_json_report():
    """基线自洽性: ci-config 的 baseline 与门禁阈值必须逐项一致 (唯一真源)。

    2026-12-24 (第二轮验收 E1): 旧测试只断言 total>0, 任何数字都能过;
    现在把 baseline 与 gate 绑在一起, 并（若本地有扫描报告）与实测对齐。
    """
    cfg = _ci_config()
    misra = cfg.get("misra", {})
    gate = misra.get("gate", {})
    base = misra.get("baseline", {})
    assert base, "ci-config.yaml 缺少 misra.baseline (基线溯源块)"
    assert base.get("total") == gate.get("max_total"), \
        f"baseline.total={base.get('total')} != gate.max_total={gate.get('max_total')}"
    assert base.get("required") == gate.get("max_required"), \
        f"baseline.required={base.get('required')} != gate.max_required={gate.get('max_required')}"
    assert base.get("scanned_files", 0) >= gate.get("min_files_scanned", 0), \
        "baseline.scanned_files 低于 min_files_scanned, 门禁必然误判"
    assert base.get("tool"), "baseline.tool 缺失 — 工具版本漂移无法被发现"

    scan_path = BASE_PATHS["misra_scan"]
    if os.path.isfile(scan_path):
        with open(scan_path) as f:
            scan = json.load(f)
        assert scan.get("total") == base["total"], \
            f"本地实测 total={scan.get('total')} 与基线 {base['total']} 不一致"
        assert scan["provenance"]["scanned_files"] == base["scanned_files"], \
            "本地实测扫描文件数与基线不一致"
        assert scan["provenance"]["tool"]["cppcheck"] == base["tool"], \
            "本地 cppcheck 版本与基线登记不一致"
    print(f"  baseline 自洽: total={base['total']} required={base['required']} "
          f"files={base['scanned_files']} tool={base['tool']}")


def test_fail_threshold_validation():
    """
    Verify the hard gate config (WP3): the old absolute fail_threshold is gone and
    the ratchet gate block is present and well-formed.
    """
    config_path = BASE_PATHS["ci_config"]
    assert os.path.isfile(config_path), f"Missing: {config_path}"

    with open(config_path, "r") as f:
        config_text = f.read()

    # 旧口径 "允许 37000 条违规" 已废除 — 回归会立刻被发现（仅检查生效配置，忽略注释）
    active_text = "\n".join(
        line for line in config_text.splitlines() if not line.strip().startswith("#")
    )
    assert not re.search(r"\bfail_threshold:", active_text), \
        "fail_threshold is obsolete; use misra.gate (ratchet) instead"

    import yaml
    config = yaml.safe_load(config_text)
    gate = config.get("misra", {}).get("gate", {})
    assert gate, "ci-config.yaml missing misra.gate block"

    for key in ("max_required", "min_files_scanned", "require_provenance"):
        assert key in gate, f"misra.gate missing '{key}'"

    assert int(gate["min_files_scanned"]) > 0, "min_files_scanned must be > 0"
    assert gate["require_provenance"] is True, "require_provenance must be true"
    assert int(gate["max_required"]) >= 0, "max_required must be >= 0"
    assert gate.get("wildcard_deviations") == "forbidden", \
        "catch-all deviations (e.g. **/src/**) must be rejected outright"

    print(f"  ✅ gate max_required={gate['max_required']}, "
          f"max_total={gate.get('max_total')}, min_files={gate['min_files_scanned']}")


def test_count_bound_deviation_mechanism():
    """Catch-all waivers are forbidden outright; scoped waivers still net-residual checked.

    Behavioural test of the gate logic (single source of truth: misra_full_scan.py):
      - catch-all (with or without `occurrences`) -> pending (i.e. gate failure)
      - file/module-scoped                         -> active
      - scoped deviation bound to `occurrences`    -> must equal its net residual

    2026-12-24: 此前允许 "catch-all + occurrences" 生效, 第三方验收实证可绕过 —
    插入任意规则 + `src/**` + occurrences 即 PASS; 现改为无条件拒绝。
    """
    repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    sys.path.insert(0, os.path.join(repo, ".yuleosh", "tools"))
    import misra_full_scan as m

    gate = {"wildcard_deviations": "forbidden"}
    raw = [
        {"id": "DP-NONE", "rule": "misra-c2023-11.9", "pattern": "**/src/**", "occurrences": None},
        {"id": "DP-CATCH", "rule": "misra-c2023-11.9", "pattern": "src/**", "occurrences": 3},
        {"id": "DP-SCOPED", "rule": "misra-c2023-11.9", "pattern": "*/src/x/**",
         "occurrences": None},
    ]
    # 3 条仅被 DP-CATCH 覆盖 + 2 条同时被 DP-CATCH/DP-SCOPED 覆盖
    detail = {"misra-c2023-11.9": [("src/y/a.c", 1, 1)] * 3 + [("src/x/b.c", 1, 1)] * 2}

    active, pending, drift, sole = m._classify_deviations(gate, raw, detail)
    assert sorted(d["id"] for d in pending) == ["DP-CATCH", "DP-NONE"], \
        "every catch-all waiver must be pending (even count-bound ones)"
    assert [d["id"] for d in active] == ["DP-SCOPED"], "only scoped waivers may be active"
    assert not drift, f"scoped waivers without occurrences never drift: {drift}"

    # 模块级偏差若绑定 occurrences, 仍按净残值校验 (不能写规则总量)
    raw_scoped = [
        {"id": "DP-SCOPED", "rule": "misra-c2023-11.9", "pattern": "*/src/x/**",
         "occurrences": 5},
    ]
    _, _, drift, sole = m._classify_deviations(gate, raw_scoped, detail)
    assert drift and "net residual=2" in drift[0], f"expected residual drift, got {drift}"
    assert sole["DP-SCOPED"] == 2

    print("  ✅ catch-all waivers rejected; scoped net-residual check verified")


def test_subtree_wildcard_deviation_is_rejected():
    """子树通配也必须判失败 (2026-12-24 第二轮验收 N3)。

    旧实现用三个硬编码样本判 catch-all, `src/bsw/*`、`src/bsw/**`、`src/b*` 全部漏网,
    且不绑定 occurrences 就进不了 drift 检查 → 一行即可豁免整层 (实证 GATE-PASS)。
    现在按"豁免范围是否跨多个模块根"的数据驱动方式判定。
    """
    repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    sys.path.insert(0, os.path.join(repo, ".yuleosh", "tools"))
    import misra_full_scan as m

    detail = {
        "misra-c2023-11.9": [
            ("src/bsw/mcal/can/src/Can.c", 1, 1),
            ("src/bsw/services/com/src/Com.c", 1, 1),
            ("src/bootloader/src/Boot.c", 1, 1),
            ("src/bsw/mcal/can/tests/test_can.c", 1, 1),
        ]
    }
    scanned = {f for items in detail.values() for f, _l, _c in items}

    # 跨层/跨子树 → 广域偏差
    for pat in ("src/b*", "src/bsw/*", "src/bsw/**", "src/*", "**/src/**"):
        assert m._is_broad(pat, scanned), f"{pat} 必须判为广域偏差"
    # 单一模块根 → 仍是有效的模块级偏差
    for pat in ("src/bsw/mcal/**", "*/src/bootloader/**"):
        assert not m._is_broad(pat, scanned), f"{pat} 属模块级偏差, 不应判失败"
    # 只覆盖测试代码的偏差不隐藏生产违规
    assert not m._is_broad("**/tests/**", scanned)

    raw = [{"id": "DP-SUBTREE", "rule": "misra-c2023-11.9",
            "pattern": "src/bsw/*", "occurrences": None}]
    _, pending, _, _ = m._classify_deviations({}, raw, detail)
    assert [d["id"] for d in pending] == ["DP-SUBTREE"], \
        "子树通配偏差必须进 pending (门禁失败), 不得静默豁免整层"

    print("  ✅ subtree wildcards rejected; module-scoped waivers still valid")


def test_rule_wide_suppression_count_ignores_comments():
    """规则级抑制计数不得把注释算进去 (否则可用"删注释 + 加抑制"绕过上限)。

    2026-12-24 第三方验收实证: 计数只跳过 `#`, 而 .cppcheck_suppressions 用 `//`,
    导致 177 条里 38 条是注释 —— 上限可被一行注释换一条规则抑制。
    第二轮验收 N1 补充: 只统计 `misra-c<年份>-` 生效前缀, 惰性 c2023 条目不得计入额度。
    """
    import tempfile
    repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    sys.path.insert(0, os.path.join(repo, ".yuleosh", "tools"))
    import misra_full_scan as m

    body = "\n".join([
        "# hash comment",
        "// slash comment",
        "   // indented slash comment",
        "",
        "misra-c2012-11.9",
        "misra-c2012-10.4",
        "misra-c2023-13.4",                              # 惰性: cppcheck 2.13 只输出 c2012
        "misra-c2012-11.9:src/bsw/mcal/can/src/Can.c",   # file-scoped, not rule-wide
    ])
    with tempfile.NamedTemporaryFile("w", suffix=".txt", delete=False) as fh:
        fh.write(body)
        tmp = fh.name
    try:
        rule_wide = m._count_rule_wide_suppressions(tmp)
    finally:
        os.unlink(tmp)

    assert rule_wide == ["misra-c2012-11.9", "misra-c2012-10.4"], \
        f"注释/文件级/惰性 c2023 条目都必须排除, got {rule_wide}"
    print("  ✅ rule-wide suppression counting ignores // and # comments")


def test_gate_config_has_trust_guards():
    """门禁的可信度开关必须在配置里显式存在 (第三轮验收 M3/L1)。

    删掉这些键就能静默退回弱门禁: 覆盖率侧的 min_files/min_lines/module_thresholds/
    c_fail_under 缺失时脚本会直接失败; 这里再从配置侧加一道断言, 防止有人"顺手"删掉。
    """
    cfg = _ci_config()
    gate = cfg.get("misra", {}).get("gate", {})
    for key in ("max_required", "max_total", "min_total_violations", "min_required",
                "min_files_scanned", "max_rule_wide_suppressions"):
        assert key in gate, f"misra.gate 缺少 {key}"
    assert int(gate["min_total_violations"]) > 0, "min_total_violations 必须 > 0 (防截断扫描)"
    assert int(gate["min_required"]) > 0, "min_required 必须 > 0 (防只裁 detail)"
    assert gate.get("wildcard_deviations") == "forbidden"

    cov = cfg.get("coverage", {})
    for key in ("module_thresholds", "min_files", "min_lines", "c_fail_under"):
        assert cov.get(key), f"coverage.{key} 缺失 — 会静默退化为弱门禁"
    assert len(cov["module_thresholds"]) >= 13, \
        f"模块下限只剩 {len(cov['module_thresholds'])} 个 (<13), 塌陷模块会失去保护"
    print(f"  ✅ gate 信任开关齐全 (模块下限 {len(cov['module_thresholds'])} 个)")


def test_ci_layer1_misra_check():
    """Verify CI L1 report has misra-check stage with violation count."""
    path = BASE_PATHS["layer1"]
    assert os.path.isfile(path), f"Missing: {path}"
    with open(path, "r") as f:
        report = json.load(f)

    found = False
    for layer in report.get("layers", []):
        for stage in layer.get("stages", []):
            if stage.get("name") == "misra-check":
                found = True
                detail = stage.get("detail", "")
                status = stage.get("status", "")
                print(f"  L1 misra-check [{status}]: {detail}")
                if status == "skipped":
                    # Delta 模式: 最近 commit 无生产 C 文件改动（如纯文档 commit）
                    # → 合法跳过（exclude_paths 排除全部 delta 文件）。
                    assert "excluded" in detail.lower() or "no c/c++" in detail.lower(), \
                        f"unexpected skip reason: {detail}"
                    break
                # yuleosh 3.4.4 writes block_reasons (failed) or
                # "N MISRA violation(s) (X required, Y advisory)" (passed/warning).
                # Accept either, but require a real violation count somewhere.
                assert "violation" in detail.lower(), "misra-check detail missing violation count"
                assert (
                    "required" in detail.lower() or "business-code" in detail.lower()
                ), "misra-check should mention required violations"
                break
    assert found, "L1 report missing misra-check stage"


def test_ci_layer23_no_misra_check():
    """L2/L3 don't *gate* on MISRA; L1 is the authoritative scan.

    yuleOSH autosar 模板在 L2/L3 可能附带 misra-check 阶段（复用 L1 配置），
    但不得以 failed 阻断 —— 硬门禁只在 L1。
    """
    for layer_key, label in [("layer2", "L2"), ("layer3", "L3")]:
        path = BASE_PATHS[layer_key]
        assert os.path.isfile(path), f"Missing: {path}"
        with open(path, "r") as f:
            report = json.load(f)

        for layer in report.get("layers", []):
            for stage in layer.get("stages", []):
                if stage.get("name") == "misra-check":
                    assert stage.get("status") != "failed", \
                        f"{label} misra-check must not gate (L1 only)"
        print(f"  {label}: no misra-check hard gate (expected)")


def test_misra_violations_breakdown():
    """逐规则分布: 用自己的扫描报告校验, 不依赖外机 evidence-bundle 的 raw output。"""
    path = BASE_PATHS["misra_scan"]
    if not os.path.isfile(path):
        pytest.skip("本地扫描证据不存在 — 先运行 misra_full_scan.py --out=...")
    with open(path) as f:
        scan = json.load(f)
    by_rule = scan.get("by_rule") or {}
    assert by_rule, "by_rule 为空 — 扫描未产生逐规则统计"

    unique_rules = sorted(by_rule)
    print(f"  {len(unique_rules)} unique MISRA rules violated")
    print(f"  Total MISRA violation references: {scan['total']}")
    top_rules = sorted(by_rule.items(), key=lambda x: -x[1])[:10]
    print("  Top-10 violated rules:")
    for rule_id, count in top_rules:
        print(f"    - {rule_id}: {count} violations")

    # 规则号是项目统一标签 (misra-c2023-*): cppcheck 2.13 的 addon 只输出
    # misra-c2012-* 编号, 规则号与 C:2023 一一对应, 由 misra_full_scan.py 统一改写。
    assert all(r.startswith("misra-c2023-") for r in unique_rules), \
        f"规则号未统一为项目标签: {[r for r in unique_rules if not r.startswith('misra-c2023-')][:3]}"


def test_misra_deviation_config_consistency():
    """Verify that deviations in ci-config.yaml are consistent with MISRA report.

    Checks that each deviated rule in the config exists in the MISRA report's
    violation list (if report is available) and that the exclude_paths don't
    shadow all violations.
    """
    import yaml
    config_path = BASE_PATHS["ci_config"]
    assert os.path.isfile(config_path), f"Missing: {config_path}"

    with open(config_path, "r") as f:
        config = yaml.safe_load(f)

    deviations = config.get("misra", {}).get("deviations", [])
    assert len(deviations) > 0, "Expected at least one deviation in ci-config.yaml"

    # Check each deviation has required fields
    for i, d in enumerate(deviations):
        assert "rule" in d, f"Deviation #{i} missing 'rule' field"
        assert "file" in d, f"Deviation #{i} ({d.get('rule')}) missing 'file' field"
        assert "reason" in d, f"Deviation #{i} ({d.get('rule')}) missing 'reason' field"
        assert d["rule"].startswith("misra-"), \
            f"Deviation #{i} rule '{d['rule']}' should start with 'misra-'"

    print(f"  ✅ {len(deviations)} deviations validated in ci-config.yaml")

    # Check safety profile deviations
    profiles = config.get("misra", {}).get("profiles", {})
    safety_profile = profiles.get("safety", {})
    if safety_profile:
        profile_deviations = safety_profile.get("deviations", [])
        for i, d in enumerate(profile_deviations):
            assert "rule" in d, f"Safety profile deviation #{i} missing 'rule'"
            assert "scope" in d, f"Safety profile deviation #{i} ({d.get('rule')}) missing 'scope'"
            assert "reason" in d, f"Safety profile deviation #{i} ({d.get('rule')}) missing 'reason'"
            assert "expiry" in d, f"Safety profile deviation #{i} ({d.get('rule')}) missing 'expiry'"
        print(f"  ✅ {len(profile_deviations)} safety-profile deviations validated")

    # Check exclude_paths
    exclude_paths = config.get("misra", {}).get("exclude_paths", [])
    assert len(exclude_paths) > 0, "Expected at least one exclude_path in ci-config.yaml"
    print(f"  ✅ {len(exclude_paths)} exclude_paths configured")


def test_run_misra_check_script_exists():
    """Verify tools/run_misra_check.sh is present and parseable."""
    script_path = os.path.join(PROJECT_DIR, "tools", "run_misra_check.sh")
    assert os.path.isfile(script_path), f"Missing: {script_path}"

    with open(script_path, "r") as f:
        content = f.read()

    assert "#!/bin/bash" in content, "run_misra_check.sh must be a bash script"
    assert "cppcheck" in content, "Script should invoke cppcheck"
    assert "MISRA" in content, "Script should reference MISRA"
    assert len(content) > 100, "Script seems too short"
    print(f"  ✅ run_misra_check.sh exists ({len(content)} bytes)")

    # Check that key MISRA rules are defined
    assert "8.2" in content, "Script should check MISRA rule 8.2"
    assert "15.5" in content, "Script should check MISRA rule 15.5"
    print(f"  ✅ Script contains key MISRA rule definitions")
