#!/usr/bin/env python3
"""Full-tree MISRA rescan replicating the CI review.py cppcheck invocation.

Usage: python3 misra_full_scan.py [--rules r1,r2] [--out /tmp/misra-scan.json]
Prints counts per rule for the whole src/ tree (plus scan_dirs from config).
"""
import json
import os
import re
import shutil
import subprocess
import sys
from collections import Counter
from datetime import datetime, timezone
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from ci_includes import detect_includes  # noqa: E402

# Repo root derived from this file's location (.yuleosh/tools/ -> repo root).
# YULEASR_ROOT allows CI / negative tests to point at another tree.
PROJECT = Path(os.environ.get("YULEASR_ROOT", Path(__file__).resolve().parents[2]))


def preflight(root: Path) -> None:
    """Fail loudly instead of silently scanning nothing (the root cause of stale evidence)."""
    if not (root / "src").is_dir():
        print(f"FATAL[2]: repo root not found or missing src/: {root}", file=sys.stderr)
        sys.exit(2)
    if shutil.which("cppcheck") is None:
        print("FATAL[3]: cppcheck not installed in this environment", file=sys.stderr)
        sys.exit(3)


def provenance(scanned: int) -> dict:
    """Every evidence file must be traceable to a commit + tool version + input size."""
    def _git(*args: str) -> str:
        try:
            return subprocess.check_output(
                ["git", *args], cwd=str(PROJECT), text=True, stderr=subprocess.DEVNULL
            ).strip()
        except Exception:
            return "unknown"

    version = "unknown"
    if shutil.which("cppcheck"):
        try:
            version = subprocess.check_output(["cppcheck", "--version"], text=True).strip()
        except Exception:
            pass
    sha = _git("rev-parse", "HEAD")
    # 2026-12-24 (终检建议 3): 只看已跟踪文件的改动会漏掉"新建未跟踪的 .c" ——
    # 新代码能参与扫描, 但证据却声称"与提交版本一致"。单独计数并阻断。
    untracked_c = 0
    if sha != "unknown":
        try:
            out = subprocess.check_output(
                ["git", "ls-files", "--others", "--exclude-standard",
                 "--", "src/**/*.c", "src/**/*.cpp"],
                cwd=str(PROJECT), text=True, stderr=subprocess.DEVNULL)
            untracked_c = len([ln for ln in out.splitlines() if ln.strip()])
        except Exception:
            untracked_c = 0
    return {
        "schema": 2,
        "generated_at": datetime.now(timezone.utc).isoformat(),
        "git_sha": sha,
        # 2026-12-24 (第三轮验收 H1): 只看**已跟踪文件**的改动。
        # 用 `git status --porcelain` 会把 CI 自己生成的未跟踪产物
        # (coverage-reports/*.html、.pytest_cache/、reports/*) 算成"脏",
        # 导致干净 runner 上证据被自己的门禁阻断。
        "git_dirty": bool(_git("status", "--porcelain", "--untracked-files=no"))
        if sha != "unknown" else None,
        "untracked_c_files": untracked_c,
        "root": str(PROJECT),
        "scanned_files": scanned,
        "tool": {"cppcheck": version},
    }


def find_c_sources():
    files = []
    for root, dirs, fs in os.walk(PROJECT / "src"):
        dirs[:] = [d for d in dirs if not d.startswith(".") and d != "__pycache__"]
        for f in fs:
            if f.endswith((".c", ".cpp")):
                files.append(os.path.relpath(os.path.join(root, f), PROJECT))
    return files


def run(rules_filter=None, out=None):
    preflight(PROJECT)
    files = find_c_sources()
    cmd = ["cppcheck", "--addon=" + str(PROJECT / ".yuleosh" / "misra-addon-config.json"),
           "--language=c", "--std=c11", "--enable=all",
           "--suppress=missingIncludeSystem", "--suppress=missingInclude",
           "--suppress=normalCheckLevelMaxBranches", "-q",
           "--suppress=misra-config", "--max-configs=1",
           ]
    for d in ["STD_ON", "STD_OFF", "STD_HIGH", "STD_LOW", "STD_ACTIVE", "STD_IDLE",
              "NULL_PTR", "TRUE", "FALSE", "E_OK", "E_NOT_OK", "NULL"]:
        cmd.append("-D" + d)
    inc = PROJECT / "tools/analysis/cppcheck-config.h"
    if inc.exists():
        cmd.append("--include=" + str(inc))
    for i in detect_includes():
        cmd.append("-I" + i)
    supp = PROJECT / ".cppcheck_suppressions"
    if supp.exists():
        cmd.append("--suppressions-list=" + str(supp))
    cmd += files
    print(f"scanning {len(files)} files ...", file=sys.stderr)
    # PYTHONWARNINGS=ignore: Python >=3.13 emits DeprecationWarning from codecs.open()
    # inside cppcheck's misra.py, which makes cppcheck bail out with internalError
    # and silently yield zero violations.
    env = dict(os.environ, PYTHONWARNINGS="ignore")
    r = subprocess.run(cmd, capture_output=True, text=True, cwd=str(PROJECT),
                       timeout=1800, env=env)
    out_text = (r.stderr or "") + "\n" + (r.stdout or "")
    if "Bailing out from analysis" in out_text or "internalError" in out_text:
        print("FATAL[4]: cppcheck addon failed — scan output is not valid evidence",
              file=sys.stderr)
        sys.exit(4)
    # 2026-12-24 (第三轮验收 H2): 非零退出码说明 cppcheck 本身出错/被截断,
    # 此前从不读取 returncode —— 部分扫描依然会被当成完整证据。
    if r.returncode != 0:
        print(f"FATAL[6]: cppcheck exited {r.returncode} — partial/failed scan, "
              f"not valid evidence", file=sys.stderr)
        sys.exit(6)
    counts = Counter()
    detail = {}
    for line in out_text.splitlines():
        m = re.search(r"\[misra-c20\d\d-([0-9.]+)\]", line)
        if m:
            rule = "misra-c2023-" + m.group(1)
            if rules_filter and rule not in rules_filter:
                continue
            counts[rule] += 1
            fm = re.match(r"([^:]+):(\d+):(\d+):", line)
            if fm:
                detail.setdefault(rule, []).append((fm.group(1), int(fm.group(2)), int(fm.group(3))))
    if not files:
        print("FATAL[2]: no C sources found — scan produced no input", file=sys.stderr)
        sys.exit(2)
    res = {"total": sum(counts.values()), "by_rule": dict(counts), "detail": detail,
           "provenance": dict(provenance(len(files)), cppcheck_returncode=r.returncode)}
    if out:
        with open(out, "w") as f:
            json.dump(res, f, indent=1)
    print(f"total={res['total']}")
    for rule, n in counts.most_common():
        print(f"  {rule}: {n}")
    return res


def _deviation_covers(pattern: str, path: str) -> bool:
    """Match a deviation glob against a repo-relative path.

    Handles the three forms used in ci-config.yaml: `**/src/**`, `*/src/...`, `src/...`.
    """
    import fnmatch
    cands = {pattern}
    if pattern.startswith("**/"):
        cands.add(pattern[3:])
    if pattern.startswith("*/"):
        cands.add(pattern[2:])
    return any(fnmatch.fnmatch(path, c) for c in cands)


def _load_gate_config():
    """Read the gate thresholds + approved deviation entries (unclassified).

    Returns (gate, raw_devs, baseline); raw_devs is a list of dicts with
    id/rule/pattern/occurrences. Classification against observed counts happens
    in _classify_deviations().
    """
    import yaml
    cfg_path = PROJECT / ".yuleosh" / "ci-config.yaml"
    if not cfg_path.is_file():
        print("FATAL[5]: ci-config.yaml missing — gate cannot be evaluated", file=sys.stderr)
        sys.exit(5)
    cfg = yaml.safe_load(cfg_path.read_text()) or {}
    misra = cfg.get("misra", {}) or {}
    gate = misra.get("gate", {}) or {}
    baseline = misra.get("baseline", {}) or {}
    # 2026-12-24 (第三轮验收 M2): 偏差必须带"可审查的三件套"(理由/批准人/失效日)。
    # 否则可以给同一条规则按模块拆成多条裸偏差, 逐个模块根合规、合起来把整条规则抹掉。
    required_meta = ("reason", "approved_by", "expiry")

    def _missing(d):
        return [k for k in required_meta if not d.get(k)]

    raw = []
    for d in misra.get("deviations", []) or []:
        if d.get("status") == "approved":
            raw.append({"id": d.get("id", f"{d.get('rule')} @ {d.get('file')}"),
                        "rule": d.get("rule", ""), "pattern": d.get("file", ""),
                        "occurrences": d.get("occurrences"),
                        "missing_meta": _missing(d)})
    safety = (misra.get("profiles", {}) or {}).get("safety", {}) or {}
    for d in safety.get("deviations", []) or []:
        if d.get("status") == "approved":
            for scope in str(d.get("scope", "")).split(";"):
                if scope.strip():
                    raw.append({"id": d.get("id", f"{d.get('rule')} @ {scope.strip()}"),
                                "rule": d.get("rule", ""), "pattern": scope.strip(),
                                "occurrences": d.get("occurrences"),
                                "missing_meta": _missing(d)})
    return gate, raw, baseline


def _classify_deviations(gate, raw, detail):
    """Split deviations into active / pending / drifted.

    - file- or module-scoped        -> active
    - catch-all (any)              -> pending, i.e. gate failure

    2026-12-24 (P0-5/T5.1) 收紧: 通配偏差**一律**判失败, 不再允许用
    "catch-all + occurrences" 换取豁免。此前 `src/**` 绑定 occurrences 的偏差
    只要把计数写成该规则的净残值, 就能一次性豁免整条规则的全部违规
    (第三方验收实证: 插入 rule 10.5 / file `src/**` / occurrences 23 即 PASS)。
    广域债务今后只能以 open-debt 形式登记 (不参与豁免), 或以具体文件/模块
    前缀逐条声明。

    2026-12-24 (第二轮验收 N3): 样本判定漏掉子树通配。`src/bsw/*`、`src/bsw/**`
    这类 pattern 不命中三个固定样本, 却被判为 active 且不绑定计数 → 一行豁免整层
    (实证: 插入 `src/bsw/*` 后 GATE-PASS)。现改为**数据驱动**: 用本次扫描实际
    命中的文件集判断, 只要豁免范围跨了多个模块根 (src/<层>/<模块>), 即视为广域偏差。
    模块级 (如 `*/src/bsw/mcal/**`、`*/src/bootloader/**`) 只覆盖单一模块根, 仍然有效。

    Returns (active, pending, drift, sole) where sole maps deviation id -> residual.
    """
    scanned = {f for items in detail.values() for f, _l, _c in items}
    active, pending = [], []
    for d in raw:
        if _is_broad(d["pattern"], scanned):
            pending.append(d)
        else:
            active.append(d)

    # Coverage index over all active waivers: which waiver ids cover each violation.
    # Built per rule so unrelated rules never collide.
    by_rule_devs = {}
    for d in active:
        by_rule_devs.setdefault(d["rule"], []).append(d)

    sole, drift = Counter(), []
    for rule, devs in by_rule_devs.items():
        bound = [d for d in devs if d.get("occurrences") is not None]
        if not bound:
            continue
        counts = Counter()
        for fname, _line, _col in detail.get(rule, []):
            cover = {d["id"] for d in devs if _deviation_covers(d["pattern"], fname)}
            if len(cover) == 1:
                counts[next(iter(cover))] += 1
        for d in bound:
            sole[d["id"]] = counts[d["id"]]
            declared = int(d["occurrences"])
            if declared != counts[d["id"]]:
                drift.append(f"{d['id']}: {rule} declares occurrences={declared}, "
                             f"net residual={counts[d['id']]} "
                             f"(total for rule={len(detail.get(rule, []))})")
    return active, pending, drift, sole


# Synthetic paths used to decide whether a pattern exempts everything.
_CATCH_ALL_SAMPLES = (
    "src/bsw/services/com/src/Com.c",
    "src/dds/core/dds_core.c",
    "src/zzz/qqq/aaa.c",
)


def _is_catch_all(pattern: str) -> bool:
    """True when the glob would exempt arbitrary files under the whole source tree."""
    if not pattern:
        return True
    return all(_deviation_covers(pattern, p) for p in _CATCH_ALL_SAMPLES)


def _module_root(path: str) -> str:
    """模块根: src/bsw/<模块> 或 src/<模块>; 非 src/ 路径退化为前两段。"""
    parts = path.split("/")
    if not parts or parts[0] != "src":
        return "/".join(parts[:2])
    if len(parts) >= 3 and parts[1] == "bsw":
        return "/".join(parts[:3])
    return "/".join(parts[:2]) if len(parts) >= 2 else path


def _is_test_path(path: str) -> bool:
    """测试代码 (docs/misra_deviations.md §5 的 Excluded Paths 口径)。"""
    return "/tests/" in path or "/test/" in path or path.endswith(("_test.c", "_test.h"))


def _is_broad(pattern: str, scanned) -> bool:
    """数据驱动的广域判定: 豁免范围跨多个模块根即为通配 (见 _classify_deviations)。

    只用扫描实际命中的文件集判断, 因此 `src/b*`、`src/bsw/*`、`src/*` 这类
    "写起来不像通配"的 pattern 也会被抓到。
    测试代码不计入模块根: 只覆盖 tests/ 的偏差不会隐藏生产违规, 不属广域豁免。
    """
    if _is_catch_all(pattern):
        return True
    roots = {_module_root(f) for f in scanned
             if not _is_test_path(f) and _deviation_covers(pattern, f)}
    return len(roots) > 1


def _count_rule_wide_suppressions(supp_path):
    """Return the rule-wide MISRA entries of a cppcheck suppression list.

    规则级 = `misra-c<年份>-<规则号>`（不含文件路径）—— 这类条目会关掉整条规则。
    - 注释必须同时识别 `#` 与 `//` (本仓库用 `//`), 否则"删一行注释 + 加一条抑制"
      即可绕过 max_rule_wide_suppressions (第三方验收实证)。
    - 只统计 `misra-c<年份>-` 前缀: 工具级条目 (unusedFunction 等) 不会隐藏 MISRA
      违规, 计入会把预算稀释。
    - 只统计生效前缀 `misra-c2012-`: cppcheck 2.13 的 misra addon 只输出 c2012 编号,
      `misra-c2023-*` 形同注释 (实测: 抑制 `misra-c2023-8.4` 后 8.4 违规仍在)。
      若把惰性条目计入额度, "删一条惰性 + 加一条生效"即可在上限内换掉一条规则关闭
      (第二轮验收 N1 实证), 故只认 c2012 前缀; 惰性条目应直接删除。
    """
    path = Path(supp_path)
    if not path.is_file():
        return []
    out = []
    for ln in path.read_text(errors="replace").splitlines():
        t = ln.strip()
        if not t or t.startswith("#") or t.startswith("//"):
            continue
        if ":" in t or not t.startswith("misra-c2012-"):
            continue
        out.append(t)
    return out


def gate_check(res, enforce=True):
    """Block on invalid or stale evidence first, then on real violation counts.

    Exit 5 = gate failure. Never returns silently: empty input must never look like a pass.
    enforce=False 时只评估不退出 (供 --print-baseline 复核用)。
    """
    gate, raw, baseline = _load_gate_config()
    # 缺 provenance 的报告不得当成有效证据 (伪造/截断): 用空壳走完全部判定
    prov = res.get("provenance") or {
        "scanned_files": 0, "git_sha": "", "git_dirty": None,
        "tool": {"cppcheck": "unknown"},
    }
    fails = []

    min_files = int(gate.get("min_files_scanned", 1))
    if prov["scanned_files"] < min_files:
        fails.append(f"scanned_files={prov['scanned_files']} < min={min_files} (scan did not run)")
    if gate.get("require_provenance", True):
        try:
            head = subprocess.check_output(["git", "rev-parse", "HEAD"],
                                           cwd=str(PROJECT), text=True).strip()
        except Exception:
            head = "unknown"
        if prov["git_sha"] != head:
            fails.append(f"evidence commit {prov['git_sha'][:8]} != HEAD {head[:8]} (stale evidence)")
        if prov["tool"]["cppcheck"] == "unknown":
            fails.append("missing cppcheck version in provenance")
        # 2026-12-24 (第二轮验收 N4): 脏工作树产出的证据不可复现 (代码与扫描可能不是同一版本)
        if prov.get("git_dirty") is not False:
            fails.append(f"evidence produced from a dirty tree (git_dirty={prov.get('git_dirty')!r}) "
                         f"— commit first, then rescan")
        # 工具版本必须与登记基线一致, 否则内部计数随版本漂移, 阈值失去意义
        expected_tool = baseline.get("tool")
        if expected_tool and prov["tool"]["cppcheck"] != expected_tool:
            fails.append(f"cppcheck {prov['tool']['cppcheck']!r} != baseline tool {expected_tool!r} "
                         f"(tool drift invalidates the ratchet baseline)")
        # 新建的未跟踪 .c 能参与扫描, 但证据无法声称"等于提交版本"
        if prov.get("untracked_c_files"):
            fails.append(f"{prov['untracked_c_files']} untracked .c/.cpp under src/ "
                         f"(new code was scanned but is not committed)")
    if res["total"] == 0:
        fails.append("0 violations reported — empty data is not a pass")

    # 报告被截断/伪造时先给出可读失败, 而不是抛 KeyError 栈
    if not isinstance(res.get("detail"), dict) or not res["detail"]:
        fails.append("evidence has no per-rule detail — forged or truncated report")
        res = dict(res, detail={})
    if "total" not in res:
        fails.append("evidence missing 'total' — forged or truncated report")
        res = dict(res, total=0)

    devs, pending, drift, sole = _classify_deviations(gate, raw, res["detail"])
    # 2026-12-24 (终检建议 1): total 必须等于逐条明细之和 —— 否则只改 total 或只裁
    # detail 就能让 required 归零/腰斩 (实测: total=1588 + detail 留 1 条 → required=0)。
    detail_total = sum(len(v) for v in res["detail"].values())
    if detail_total != res["total"]:
        fails.append(f"evidence inconsistent: detail has {detail_total} violations "
                     f"but total={res['total']}")
    fails.extend("deviation drift — " + d for d in drift)
    if pending:
        fails.append("catch-all deviation (always forbidden): " +
                     "; ".join(sorted({f"{d['id']}: {d['rule']} @ {d['pattern']}" for d in pending})))
    # 偏差缺少理由/批准人/失效日 → 不可审查, 一律阻断 (M2: 防止按模块拆分洗白整条规则)
    bare = sorted({f"{d['id']}: {d['rule']} missing {','.join(d['missing_meta'])}"
                   for d in devs if d.get("missing_meta")})
    if bare:
        fails.append("deviation permits missing justification metadata: " + "; ".join(bare))

    required, deviated = Counter(), Counter()
    for rule, items in res["detail"].items():
        for fname, _line, _col in items:
            if any(d["rule"] == rule and _deviation_covers(d["pattern"], fname) for d in devs):
                deviated[rule] += 1
            else:
                required[rule] += 1
    req_total = sum(required.values())

    max_req = int(gate.get("max_required", 0))
    if req_total > max_req:
        fails.append(f"required violations {req_total} > gate max_required {max_req}")
    # required 只有上限时, "只裁 detail" 可以让它腰斩甚至归零; 棘轮指标必须有下界
    min_req = int(gate.get("min_required", 0))
    if min_req and req_total < min_req:
        fails.append(f"required violations {req_total} < min_required {min_req} "
                     f"— evidence looks trimmed (confirm and lower the ratchet explicitly)")
    max_total = int(gate.get("max_total", 0))
    if max_total and res["total"] > max_total:
        fails.append(f"total violations {res['total']} > ratchet baseline {max_total}")
    # 2026-12-24 (第三轮验收 H2): 只堵 total==0 不够 —— 截断/部分扫描只要吐出 1 条就绿。
    # 违规总数是棘轮指标, 出现数量级下跌同样需要人工确认后下调基线。
    min_total = int(gate.get("min_total_violations", 0))
    if min_total and res["total"] < min_total:
        fails.append(f"total violations {res['total']} < min_total_violations {min_total} "
                     f"— scan looks truncated (confirm and lower the ratchet explicitly)")

    # 2026-12-24 (P0-5/T5.1): 规则级全局抑制会整体隐藏规则违规，必须受上限约束，
    # 否则"门禁绿"可能只是"规则被关掉"。只允许下降 (ratchet)。
    rule_wide = _count_rule_wide_suppressions(PROJECT / ".cppcheck_suppressions")
    max_supp = int(gate.get("max_rule_wide_suppressions", 10 ** 9))
    if len(rule_wide) > max_supp:
        fails.append(f"rule-wide suppressions {len(rule_wide)} > gate "
                     f"max_rule_wide_suppressions {max_supp} (new global suppression hides a rule)")

    result = {
        "passed": not fails,
        "required": req_total,
        "deviated": sum(deviated.values()),
        "total": res["total"],
        "scanned_files": prov["scanned_files"],
        "git_sha": prov["git_sha"],
        "tool": prov["tool"],
        "gates": {"max_required": max_req, "min_required": min_req,
                  "max_total": max_total, "min_total_violations": min_total,
                  "min_files_scanned": min_files,
                  "max_rule_wide_suppressions": max_supp},
        "rule_wide_suppressions": len(rule_wide),
        "failures": fails,
        "top_required": required.most_common(10),
        "pending_wildcard_deviations": sorted({f"{d['id']}: {d['rule']} @ {d['pattern']}"
                                               for d in pending}),
        "count_bound_deviations": sorted({f"{d['id']}: {d['rule']}="
                                          f"{d['occurrences']} (net residual {sole.get(d['id'], 0)})"
                                          for d in devs if d.get("occurrences") is not None}),
        "deviation_drift": drift,
    }
    out = PROJECT / ".yuleosh" / "reports" / "misra-gate.json"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, indent=1))
    for f in fails:
        print("GATE-FAIL: " + f, file=sys.stderr)
    print(f"GATE-{'PASS' if not fails else 'FAIL'}: required={req_total} "
          f"deviated={result['deviated']} total={res['total']} files={prov['scanned_files']} "
          f"rule_wide_suppressions={len(rule_wide)}")
    if fails and enforce:
        sys.exit(5)
    return result


if __name__ == "__main__":
    args = sys.argv[1:]
    rules = None
    out = None
    gate_report = None
    do_gate = False
    do_baseline = False
    for a in args:
        if a.startswith("--rules="):
            rules = a.split("=", 1)[1].split(",")
        elif a.startswith("--out="):
            out = a.split("=", 1)[1]
        elif a.startswith("--gate-report="):
            gate_report = a.split("=", 1)[1]
        elif a == "--gate":
            do_gate = True
        elif a == "--print-baseline":
            do_baseline = True
    if do_baseline:
        # 对照实测与 ci-config 阈值：不一致即 exit 6（阈值必须来自实测，不得手填）。
        res = json.loads(Path(gate_report).read_text()) if gate_report else run(rules, out)
        r = gate_check(res, enforce=False)
        cfg = _load_gate_config()[0]
        print(f"BASELINE total={r['total']} required={r['required']} deviated={r['deviated']} "
              f"files={r['scanned_files']} tool={res['provenance']['tool']['cppcheck']} "
              f"sha={r['git_sha'][:8]}")
        print(f"CONFIG   max_total={cfg.get('max_total')} max_required={cfg.get('max_required')} "
              f"min_files_scanned={cfg.get('min_files_scanned')}")
        match = (r["total"] == int(cfg.get("max_total", -1))
                 and r["required"] == int(cfg.get("max_required", -1)))
        print(f"MATCH: {'yes' if match else 'no'}")
        sys.exit(0 if match else 6)
    if gate_report:
        # Validate an archived report instead of the live run — catches stale evidence.
        gate_check(json.loads(Path(gate_report).read_text()))
    else:
        res = run(rules, out)
        if do_gate:
            gate_check(res)
