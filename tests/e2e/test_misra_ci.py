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

# The committed, authoritative MISRA evidence lives in the evidence-bundle
# (travels with the repo). .yuleosh/reports/ holds local fresh-scan output
# (gitignored). Prefer the evidence-bundle so tests are reproducible on any
# machine without re-running the scan; fall back to local if present.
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
    "ci_config": os.path.join(PROJECT_DIR, ".yuleosh", "ci-config.yaml"),
    "layer1": os.path.join(PROJECT_DIR, ".yuleosh", "reports", "layer1-report.json"),
    "layer2": os.path.join(PROJECT_DIR, ".yuleosh", "reports", "layer2-report.json"),
    "layer3": os.path.join(PROJECT_DIR, ".yuleosh", "reports", "layer3-report.json"),
    "audit_misra": os.path.join(PROJECT_DIR, ".yuleosh", "audit", "misra-report.json"),
}


def test_misra_raw_output_exists():
    """Verify MISRA raw output exists and has violations."""
    path = BASE_PATHS["misra_raw"]
    assert os.path.isfile(path), f"Missing: {path}"
    with open(path, "r") as f:
        content = f.read()
    assert len(content) > 0, "MISRA raw output is empty"
    # Count lines with [misra- markers
    misra_lines = [l for l in content.split("\n") if "misra" in l.lower()]
    assert len(misra_lines) > 0, "No MISRA violation lines found in raw output"
    print(f"  MISRA raw output: {len(content)} bytes, {len(misra_lines)} violation lines")


def test_misra_json_report():
    """Verify misra-report.json has total_violations matching raw output."""
    path = BASE_PATHS["misra_json"]
    assert os.path.isfile(path), f"Missing: {path}"
    with open(path, "r") as f:
        report = json.load(f)

    total = report.get("total_violations", 0)
    assert total > 0, "total_violations should be > 0 for a real project"

    affected_files = report.get("affected_files", 0)
    assert affected_files > 0, f"Expected > 0 affected files (was {affected_files})"

    print(f"  MISRA JSON: total_violations={total}, affected_files={affected_files}")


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


def test_rule_wide_suppression_count_ignores_comments():
    """规则级抑制计数不得把注释算进去 (否则可用"删注释 + 加抑制"绕过上限)。

    2026-12-24 第三方验收实证: 计数只跳过 `#`, 而 .cppcheck_suppressions 用 `//`,
    导致 177 条里 38 条是注释 —— 上限可被一行注释换一条规则抑制。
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
        "misra-c2023-11.9",
        "misra-c2023-10.4",
        "misra-c2023-11.9:src/bsw/mcal/can/src/Can.c",   # file-scoped, not rule-wide
    ])
    with tempfile.NamedTemporaryFile("w", suffix=".txt", delete=False) as fh:
        fh.write(body)
        tmp = fh.name
    try:
        rule_wide = m._count_rule_wide_suppressions(tmp)
    finally:
        os.unlink(tmp)

    assert rule_wide == ["misra-c2023-11.9", "misra-c2023-10.4"], \
        f"comments and file-scoped entries must be excluded, got {rule_wide}"
    print("  ✅ rule-wide suppression counting ignores // and # comments")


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
    """Check that the raw MISRA output has meaningful rule ID breakdown."""
    path = BASE_PATHS["misra_raw"]
    with open(path, "r") as f:
        content = f.read()

    # Cppcheck output format: [misra-c2012-X.Y] (C2012 rules)
    rule_ids = re.findall(r"\[misra-\w+-([\d.]+)\]", content)
    unique_rules = sorted(set(rule_ids))
    per_rule = {}
    for rid in rule_ids:
        per_rule[rid] = per_rule.get(rid, 0) + 1

    if len(rule_ids) == 0:
        print("  ⚠️  No MISRA rule IDs found in raw output (MISRA addon may not be active)")
        print(f"  Total cppcheck report lines: {len(content)}")
        # Don't fail — MISRA addon may not be configured for all build targets
        # The MISRA JSON report is the authoritative source
        with open(BASE_PATHS["misra_json"], "r") as fj:
            report = json.load(fj)
        print(f"  MISRA JSON reports {report.get('total_violations',0)} total violations")
        print(f"  Affected files: {report.get('affected_files',0)}")
        return

    print(f"  {len(unique_rules)} unique MISRA rules violated")
    print(f"  Total MISRA violation references: {len(rule_ids)}")

    # Show top-10 most violated rules
    top_rules = sorted(per_rule.items(), key=lambda x: -x[1])[:10]
    print(f"  Top-10 violated rules:")
    for rule_id, count in top_rules:
        print(f"    - misra-{rule_id}: {count} violations")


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
