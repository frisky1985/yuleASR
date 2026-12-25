#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""变异检出套件（T4.2）：证明门禁真的会红。

一组全绿的校验脚本什么也证明不了——它们可能根本没有在校验。本工具对契约、
模板施加 10 种受控变异，逐一运行对应门禁，要求每一种都被检出（非零退出且
报出预期错误码）。任何"变异后仍然通过"的情况都意味着门禁存在盲区。

所有变异都发生在临时目录的副本上，不触碰仓库真源。

用法：
    python3 tools/yuleasr-configurator/scripts/mutation_check.py
    python3 tools/yuleasr-configurator/scripts/mutation_check.py --list

退出码：0 = 10/10 变异被检出；1 = 有变异逃逸；2 = 环境错误。
"""

from __future__ import annotations

import argparse
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
CONTRACTS = ROOT / "config" / "contracts"
TEMPLATES = ROOT / "config" / "templates"
CHECK_CONTRACTS = ROOT / "config" / "tools" / "check_contracts.py"
CHECK_VARIANTS = Path(__file__).resolve().parent / "check_variant_exclusivity.py"
GOLDEN = Path(__file__).resolve().parent / "golden_baseline.py"
BASELINE = Path(__file__).resolve().parents[1] / "tests" / "golden" / "baseline.json"


def run(script: Path, *args: str):
    proc = subprocess.run(
        [sys.executable, str(script), *args],
        capture_output=True, text=True, cwd=str(ROOT),
    )
    return proc.returncode, proc.stdout + proc.stderr


def prepare_contract(tmp: Path, module: str, mutate) -> Path:
    """只复制元模型与目标契约，再施加变异——校验范围最小化，结果可归因。"""
    target = tmp / "contracts"
    target.mkdir(parents=True, exist_ok=True)
    shutil.copy(CONTRACTS / "module-contract.schema.json", target / "module-contract.schema.json")
    contract = json.loads((CONTRACTS / f"{module}.contract.json").read_text(encoding="utf-8"))
    mutate(contract)
    (target / f"{module}.contract.json").write_text(json.dumps(contract), encoding="utf-8")
    return target


def contracts_mutations():
    """针对 check_contracts 的 7 种变异。"""
    cases = []

    def default_drift(c):
        parameter = next(p for p in c["parameters"] if p.get("macro") and p["type"] == "integer")
        parameter["default"] = parameter["default"] + 1
    cases.append(("default-drift", "Can", default_drift, "E_DEFAULT_DRIFT"))

    def macro_missing(c):
        parameter = next(p for p in c["parameters"] if p.get("macro"))
        parameter["macro"] = parameter["macro"] + "_NOT_PRESENT"
    cases.append(("macro-missing", "Can", macro_missing, "E_MACRO_MISSING"))

    def variant_wider(c):
        c["variant"] = "pre-compile"
        c["parameters"][0]["variant"] = "post-build"
    cases.append(("variant-wider", "Can", variant_wider, "E_VARIANT_WIDER"))

    def variant_unknown(c):
        c["variant"] = "not-a-variant"
    cases.append(("variant-unknown", "Can", variant_unknown, "E_ENUM"))

    def duplicate_key(c):
        c["parameters"].append(dict(c["parameters"][0]))
    cases.append(("duplicate-key", "Can", duplicate_key, "E_DUPLICATE_KEY"))

    def constraint_ref_missing(c):
        c["parameters"][0]["constraints"] = [{"op": "gt", "ref": "no.such.parameter"}]
    cases.append(("constraint-ref-missing", "Can", constraint_ref_missing, "E_CONSTRAINT_REF"))

    def reference_target_missing(c):
        container = c["containers"][0]
        container.setdefault("references", []).append(
            {"key": "ghost_ref", "target": "NoSuchContainer", "multiplicity": "0..1"}
        )
    cases.append(("reference-target-missing", "Dem", reference_target_missing, "E_REFERENCE_TARGET"))
    return cases


def variant_mutations(tmp: Path):
    """针对 check_variant_exclusivity 的 2 种变异。"""
    cases = []
    for name, leak in (("variant-leak-lcfg", True), ("variant-dropped", False)):
        case_dir = tmp / name
        contracts = case_dir / "contracts"
        templates = case_dir / "templates"
        contracts.mkdir(parents=True)
        templates.mkdir(parents=True)
        parameter = {"key": "post_build.nvm_storage_enabled", "type": "boolean",
                     "default": True, "variant": "post-build"}
        (contracts / "Dem.contract.json").write_text(json.dumps({
            "module": "Dem", "variant": "post-build", "artifacts": [], "parameters": [parameter],
        }), encoding="utf-8")
        lcfg_text = "{{ module.post_build.nvm_storage_enabled }}" if leak else "/* 干净的 Lcfg */"
        pbcfg_text = "/* 空的 PBcfg */" if leak else "{{ module.post_build.nvm_storage_enabled }}"
        # variant-dropped：有 PBcfg 但不引用参数；variant-leak-lcfg：Lcfg 引用了 PB 参数
        if not leak:
            pbcfg_text = "/* 参数被丢弃 */"
        (templates / "Ecuc_Dem_Lcfg.c.j2").write_text(lcfg_text, encoding="utf-8")
        (templates / "Ecuc_Dem_PBcfg.c.j2").write_text(pbcfg_text, encoding="utf-8")
        cases.append((name, contracts, templates, "R3" if leak else "R4"))
    return cases


def golden_mutation(tmp: Path):
    """模板内容变异必须导致 golden 哈希漂移。"""
    templates = tmp / "golden-templates"
    shutil.copytree(TEMPLATES, templates)
    target = templates / "Dem_Cfg.h.j2"
    target.write_text(target.read_text(encoding="utf-8") + "\n/* 受控变异 */\n", encoding="utf-8")
    return templates


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--list", action="store_true", help="只列出变异名称")
    args = parser.parse_args(argv)

    names = [name for name, *_ in contracts_mutations()]
    names += ["variant-leak-lcfg", "variant-dropped", "golden-drift"]
    if args.list:
        print("\n".join(names))
        return 0

    if not BASELINE.is_file():
        print(f"[ENV-ERROR] golden 基线缺失: {BASELINE}", file=sys.stderr)
        return 2

    detected = []
    escaped = []
    with tempfile.TemporaryDirectory(prefix="mutation_check_") as tmp_name:
        tmp = Path(tmp_name)

        for name, module, mutate, token in contracts_mutations():
            contracts = prepare_contract(tmp / name, module, mutate)
            code, output = run(CHECK_CONTRACTS, "--contracts-dir", str(contracts), "--root", str(ROOT))
            if code != 0 and token in output:
                detected.append(name)
            else:
                escaped.append(f"{name}: 退出码 {code}，未报出 {token}")

        for name, contracts, templates, token in variant_mutations(tmp):
            code, output = run(CHECK_VARIANTS, "--contracts-dir", str(contracts),
                               "--templates-dir", str(templates))
            if code != 0 and token in output:
                detected.append(name)
            else:
                escaped.append(f"{name}: 退出码 {code}，未报出 {token}")

        templates = golden_mutation(tmp)
        code, output = run(GOLDEN, "--templates-dir", str(templates), "--baseline", str(BASELINE))
        if code != 0 and "dem" in output:
            detected.append("golden-drift")
        else:
            escaped.append("golden-drift: 模板变异未被 golden 基线检出")

    for name in detected:
        print(f"[OK]   {name}: 被检出")
    for reason in escaped:
        print(f"[FAIL] {reason}")
    print(f"\n变异检出：{len(detected)}/{len(names)} 被检出")
    return 0 if not escaped and len(detected) == len(names) else 1


if __name__ == "__main__":
    sys.exit(main())
