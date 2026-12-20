#!/usr/bin/env python3
"""生成头与源码头一致性门禁（Loop 23）。

背景：同一模块同时存在
  - src/bsw/**/include/<Mod>_Cfg.h（defaultsSource，编译真正使用的头）
  - config/generated/<mod>_Cfg.h（模板产物）
两者必须描述同一套宏，否则契约对齐的只是其中一份。

校验内容（逐模块）：
  1. 契约 artifacts[0].path 指向的生成头是否存在；
  2. 源码头中的宏在生成头中是否缺失（missing）；
  3. 同名宏取值是否一致（mismatch，按 check_contracts 的归一化规则）。

默认只报告（exit 0）；--strict 时存在 missing/mismatch 即 exit 1。
--modules A,B 只检查指定模块。
"""

import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from check_contracts import normalize_scalar, parse_defines  # noqa: E402


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", default=str(Path(__file__).resolve().parents[2]))
    parser.add_argument(
        "--generated-dir",
        default="",
        help="生成头目录（默认 <root>/config/generated；若不存在请先运行 generate_bsw_config.py --output <dir>）",
    )
    parser.add_argument("--modules", default="", help="逗号分隔的模块名，默认全部")
    parser.add_argument("--strict", action="store_true", help="存在分歧即返回 1")
    args = parser.parse_args()

    root = Path(args.root)
    contracts_dir = root / "config" / "contracts"
    wanted = {m for m in args.modules.split(",") if m}

    import json

    rows = []
    for path in sorted(contracts_dir.glob("*.contract.json")):
        contract = json.loads(path.read_text(encoding="utf-8"))
        module = contract["module"]
        if wanted and module not in wanted:
            continue
        source = contract.get("defaultsSource")
        artifacts = [a for a in contract.get("artifacts", []) if a.get("kind") == "header"]
        if not source or not artifacts:
            continue
        src_path = root / source
        gen_path = (
            Path(args.generated_dir) / Path(artifacts[0]["path"]).name
            if args.generated_dir
            else root / artifacts[0]["path"]
        )
        # 源级产物（如 Os_Cfg.c）：与 implementation 指向的编译输入逐字节比较
        for artifact in contract.get("artifacts", []):
            implementation = artifact.get("implementation")
            if not implementation:
                continue
            impl_path = root / implementation
            gen_source = (
                Path(args.generated_dir) / Path(artifact["path"]).name
                if args.generated_dir
                else root / artifact["path"]
            )
            if not gen_source.is_file():
                rows.append((module + ":" + gen_source.name, "no-generated", 0, 0, []))
            elif not impl_path.is_file():
                rows.append((module + ":" + gen_source.name, "no-source", 0, 0, []))
            elif gen_source.read_bytes() != impl_path.read_bytes():
                rows.append((module + ":" + gen_source.name, "diverged", 1, 0, ["源文件与生成物不一致"]))
            else:
                rows.append((module + ":" + gen_source.name, "synced", 0, 0, []))
        if not src_path.is_file():
            rows.append((module, "no-source", 0, 0, []))
            continue
        if not gen_path.is_file():
            rows.append((module, "no-generated", 0, 0, []))
            continue

        src_defines, _ = parse_defines(src_path)
        gen_defines, _ = parse_defines(gen_path)
        missing, mismatch = [], []
        for name, raw in src_defines.items():
            if name.endswith("_CFG_H") or name.endswith("_H"):
                continue
            if name not in gen_defines:
                missing.append(name)
                continue
            if normalize_scalar(raw) != normalize_scalar(gen_defines[name]):
                mismatch.append(f"{name}: src={normalize_scalar(raw)!r} gen={normalize_scalar(gen_defines[name])!r}")
        rows.append((module, "diverged" if (missing or mismatch) else "synced", len(missing), len(mismatch), (missing[:3] + mismatch[:3])))

    diverged = [r for r in rows if r[1] not in ("synced",)]
    for module, status, miss, diff, samples in rows:
        if status == "synced":
            continue
        print(f"[{status:12s}] {module:12s} missing={miss:3d} mismatch={diff:3d}  {'; '.join(samples)}")

    total_missing = sum(r[2] for r in rows)
    total_mismatch = sum(r[3] for r in rows)
    print(
        f"\n检查 {len(rows)} 份契约：{len(rows) - len(diverged)} 同源 / {len(diverged)} 分歧，"
        f"缺失宏 {total_missing}、取值不一致 {total_mismatch}"
    )
    if args.strict and diverged:
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
