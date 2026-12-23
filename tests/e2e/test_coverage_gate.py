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
