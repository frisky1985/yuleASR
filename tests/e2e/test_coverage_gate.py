"""Coverage evidence trust tests (WP2).

Verifies that check_coverage_gate.validate_evidence rejects untrustworthy
coverage reports (missing provenance, stale commit, absolute paths, empty
data) before any threshold is checked.
"""
import os
import sys

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(REPO, "tools"))
import check_coverage_gate as cg  # noqa: E402


def _report(**kw):
    base = {
        "total_files": 1,
        "totals": {"lines": {"found": 10, "hit": 5},
                   "functions": {"found": 1, "hit": 1},
                   "branches": {"found": 2, "hit": 1}},
        "files": [{"file": "src/x.c", "lines": {"found": 10, "hit": 5}}],
    }
    base.update(kw)
    return base


def _head():
    import subprocess
    return subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=REPO, text=True).strip()


def _clean_prov(**kw):
    """可信 provenance: 绑定 HEAD + 干净工作树 + 工具版本 (2026-12-24 N4 起要求 git_dirty=False)."""
    prov = {"git_sha": _head(), "git_dirty": False, "tool": {"gcovr": "8.6"}}
    prov.update(kw)
    return prov


def test_provenance_required():
    ok, fails = cg.validate_evidence(_report(), "x")
    assert not ok and any("provenance" in f for f in fails), fails


def test_stale_commit_blocked():
    ok, fails = cg.validate_evidence(
        _report(provenance=_clean_prov(git_sha="deadbeef")), "x")
    assert not ok and any("stale" in f for f in fails), fails


def test_absolute_path_blocked():
    ok, fails = cg.validate_evidence(
        _report(provenance=_clean_prov(), files=[{"file": "/Users/elsewhere/src/x.c"}]), "x")
    assert not ok and any("absolute" in f for f in fails), fails


def test_empty_report_blocked():
    ok, fails = cg.validate_evidence(_report(total_files=0, files=[]), "x")
    assert not ok and any("total_files=0" in f for f in fails), fails


def test_dirty_tree_blocked():
    """脏工作树的证据不可复现: 代码与扫描可能不是同一版本 (2026-12-24 N4)。"""
    ok, fails = cg.validate_evidence(_report(provenance=_clean_prov(git_dirty=True)), "x")
    assert not ok and any("dirty" in f for f in fails), fails
    ok2, fails2 = cg.validate_evidence(_report(provenance=_clean_prov(git_dirty=None)), "x")
    assert not ok2 and any("dirty" in f for f in fails2), fails2


def test_min_measurement_scale_enforced():
    """没有最小规模时 "1 文件 10 行 100%" 也是 PASS (2026-12-24 N4)。"""
    rep = _report(provenance=_clean_prov())
    ok, fails = cg.validate_evidence(
        rep, "x", {"min_files": 250, "min_lines": 60000})
    assert not ok, "小样本报告必须被阻断"
    assert any("min_files" in f for f in fails), fails
    assert any("min_lines" in f for f in fails), fails
    # 满足规模时通过
    ok2, fails2 = cg.validate_evidence(
        rep, "x", {"min_files": 1, "min_lines": 10})
    assert ok2, fails2


def test_clean_report_passes_evidence():
    ok, fails = cg.validate_evidence(_report(provenance=_clean_prov()), "x")
    assert ok, fails
    print(f"  ✅ evidence validation passes on a clean, HEAD-bound report")


def test_totals_must_match_per_file_data():
    """内联 totals 与逐文件数据必须一致 (第三轮验收 M1)。

    此前 compute_totals_lcov 直接信任 totals —— 只改 totals 就能让全局阈值失真
    (把文件命中清零、totals 保持 73.8% → PASS)。
    """
    rep = _report(provenance=_clean_prov(),
                  totals={"lines": {"found": 10, "hit": 5},
                          "functions": {"found": 1, "hit": 1},
                          "branches": {"found": 2, "hit": 1}})
    ok, fails = cg.validate_evidence(rep, "x")
    assert ok, fails

    rep_bad = _report(provenance=_clean_prov(),
                      totals={"lines": {"found": 10, "hit": 9},   # 逐文件只有 5
                              "functions": {"found": 1, "hit": 1},
                              "branches": {"found": 2, "hit": 1}})
    ok2, fails2 = cg.validate_evidence(rep_bad, "x")
    assert not ok2 and any("inconsistent" in f for f in fails2), fails2


def test_branch_totals_must_match_per_file_data():
    """branches/functions 也不能只信内联 totals (终检建议 2)。

    只把 totals.branches.hit 改成 found 就能显示 100% 并 PASS。
    """
    def rep(branch_hit):
        files = [{"file": "src/x.c", "lines": {"found": 100, "hit": 70},
                  "branches": {"found": 10, "hit": 4},
                  "functions": {"found": 1, "hit": 1}}]
        return _report(total_files=1, files=files,
                       totals={"lines": {"found": 100, "hit": 70},
                               "functions": {"found": 1, "hit": 1},
                               "branches": {"found": 10, "hit": branch_hit}},
                       provenance=_clean_prov())

    ok, fails = cg.validate_evidence(rep(4), "x")
    assert ok, fails
    ok2, fails2 = cg.validate_evidence(rep(10), "x")
    assert not ok2 and any("branches" in f for f in fails2), fails2


def _module_report(prefix_missing=True):
    """两个模块的报告: 只给 ecual 数据, platform 配置了却 0 行。"""
    files = [{"file": "src/bsw/ecual/x.c", "lines": {"found": 100, "hit": 80}}]
    if not prefix_missing:
        files.append({"file": "src/platform/y.c", "lines": {"found": 100, "hit": 50}})
    return _report(total_files=len(files), files=files,
                   totals={"lines": {"found": 200 if not prefix_missing else 100,
                                     "hit": 130 if not prefix_missing else 80},
                           "functions": {"found": 2, "hit": 1},
                           "branches": {"found": 2, "hit": 1}},
                   provenance=_clean_prov())


def test_module_floor_fails_when_no_data():
    """声明了模块下限但报告里 0 行 → 必须失败, 不能 skip (第三轮验收 N4)。"""
    import tempfile
    rep = _module_report()
    with tempfile.NamedTemporaryFile("w", suffix=".json", delete=False) as fh:
        import json as _json
        _json.dump(rep, fh)
        path = fh.name
    try:
        ok = cg.check_coverage_gate(path, {"line": 10.0, "branch": 10.0},
                                    {"src/bsw/ecual": 50.0, "src/platform": 20.0},
                                    {"min_files": 1, "min_lines": 10})
    finally:
        os.unlink(path)
    assert ok is False, "模块 0 行必须判失败, 否则模块被移出报告即免检"


def test_hard_floor_c_fail_under_enforced():
    """c_fail_under 必须真正参与判定 (E10: 此前是死配置)。"""
    import tempfile
    from collections import Counter  # noqa: F401
    import json as _json
    files = [{"file": "src/x.c", "lines": {"found": 100, "hit": 70}}]
    rep = _report(total_files=1, files=files,
                  totals={"lines": {"found": 100, "hit": 70},
                          "functions": {"found": 1, "hit": 1},
                          "branches": {"found": 2, "hit": 1}},
                  provenance=_clean_prov())
    with tempfile.NamedTemporaryFile("w", suffix=".json", delete=False) as fh:
        _json.dump(rep, fh)
        path = fh.name
    try:
        # 软阈值 60 通过, 但硬线 73 必须拦
        ok = cg.check_coverage_gate(path, {"line": 60.0, "branch": 10.0, "hard": 73.0})
    finally:
        os.unlink(path)
    assert ok is False, "line 70% 低于 c_fail_under 73% 时必须失败"
