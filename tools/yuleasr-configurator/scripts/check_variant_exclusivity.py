#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""变体互斥性校验（T3.3）。

回答一个问题：**显式标注了变体的参数，是否真的只落在对应变体的产物里**。

T3.1 引入了模块级 `variant`（pre-compile / link-time / post-build）与参数级
`variant`（缺省继承模块级）。但"标了 variant"不等于"生成器照做"——如果
post-build 参数仍被 `*_Cfg.h.j2` 渲染成宏，或标注了 post-build 却没有任何
PBcfg 产物承接，变体元模型就只是一纸空文。

本工具做四条静态校验（全部基于契约 + 模板源码，确定性可判定）：

  R1 产物命名与模块变体匹配（仅约束 Ecuc_ 前缀的 ECUC 实例族，不追溯历史
     遗留的 `<Module>_Lcfg.c`）：PBcfg 产物只能属于 post-build 模块，
     Lcfg 产物只能属于 link-time / post-build 模块。
  R2 归宿齐备：含 post-build 参数的模块必须有 PBcfg 产物；含 link-time
     参数的模块必须有 Lcfg 产物。
  R3 互斥：post-build 参数不得出现在 `*_Cfg.h.j2` / `*_Lcfg.c.j2`；
     link-time 参数不得出现在 `*_Cfg.h.j2`（宏头只承载 pre-compile）。
  R4 防丢：显式标注的参数必须在对应变体的模板里被引用。

参数在模板里的出现形式：
  - 顶层参数：完整 key，如 `module.post_build.nvm_block_id_event_status`；
  - 容器参数：`<循环变量>.<参数末段>`，如 `block.block_size`（契约容器键
    不会出现在模板里，故用 `.` + 末段匹配）。

用法：
    python3 tools/yuleasr-configurator/scripts/check_variant_exclusivity.py
    python3 tools/yuleasr-configurator/scripts/check_variant_exclusivity.py --generated-dir /tmp/gen

退出码：0 通过；1 存在违规；2 环境错误。
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path
from typing import Dict, List, Tuple

ROOT = Path(__file__).resolve().parents[3]
CONTRACTS = ROOT / "config" / "contracts"
TEMPLATES = ROOT / "config" / "templates"


def module_name_from_template(path: Path) -> str:
    """与 config/tools/generate_bsw_config.py 保持同一套命名解析。"""
    stem = path.name.split(".")[0]
    if stem.startswith("Ecuc_") and stem.count("_") >= 2:
        return stem.split("_")[1]
    for suffix in ("_Lcfg", "_PBcfg", "_Cfg"):
        if stem.endswith(suffix):
            return stem[: -len(suffix)]
    return stem


def artifact_variant(path: Path) -> str:
    """模板对应的产物变体。"""
    name = path.name
    if "_PBcfg" in name:
        return "post-build"
    if "_Lcfg" in name:
        return "link-time"
    return "pre-compile"


def explicit_parameters(contract: dict) -> List[Tuple[str, str]]:
    """返回 [(匹配 pattern, variant)]，只含**显式**标注了 variant 的参数。

    继承模块级 variant 的参数不参与：模块标 post-build 时，general.* 这类
    带 macro 的参数事实归宿仍是 pre-compile 宏头，继承语义会把它们误判成
    post-build。显式标注才是作者的真实意图，也是本门禁要守的边界。
    """
    found: List[Tuple[str, str]] = []
    for parameter in contract.get("parameters", []):
        if "variant" in parameter:
            found.append((parameter["key"], parameter["variant"]))

    def walk(containers: List[dict]) -> None:
        for container in containers:
            for parameter in container.get("parameters", []):
                if "variant" in parameter:
                    found.append(("." + parameter["key"], parameter["variant"]))
            walk(container.get("containers", []))

    walk(contract.get("containers", []))
    return found


def occurrences(template_text: str, pattern: str) -> int:
    # 容器参数的 pattern 形如 `.block_size`，在模板里以 `block.block_size`
    # 出现——`.` 之前必然紧跟循环变量名（字母），故不能再加左边界，否则永远
    # 匹配不到。右边界保留，避免 `.block_size_x` 之类误中。
    if pattern.startswith("."):
        regex = re.escape(pattern) + r"(?![A-Za-z0-9_])"
    else:
        regex = r"(?<![A-Za-z0-9_])" + re.escape(pattern) + r"(?![A-Za-z0-9_])"
    return len(re.findall(regex, template_text))


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--contracts-dir", default=str(CONTRACTS), help="契约目录（默认 config/contracts）")
    parser.add_argument("--templates-dir", default=str(TEMPLATES), help="模板目录（默认 config/templates）")
    parser.add_argument(
        "--generated-dir",
        default="",
        help="可选：生成物目录。给出时追加检查 Lcfg 产物中不得残留 postBuild/post_build 字样",
    )
    args = parser.parse_args(argv)

    contracts_dir = Path(args.contracts_dir)
    templates_dir = Path(args.templates_dir)
    if not contracts_dir.is_dir() or not templates_dir.is_dir():
        print(f"[ENV-ERROR] 缺少契约或模板目录: {contracts_dir} / {templates_dir}", file=sys.stderr)
        return 2

    contracts: Dict[str, dict] = {}
    for path in sorted(contracts_dir.glob("*.contract.json")):
        contracts[path.stem.split(".")[0]] = json.loads(path.read_text(encoding="utf-8"))

    templates = sorted(templates_dir.glob("*.j2"))
    texts = {path: path.read_text(encoding="utf-8") for path in templates}

    errors: List[str] = []
    checks = 0

    # 每个模块的 ECUC 实例产物（按变体分桶），用于 R1/R2/R4。
    ecuc_artifacts: Dict[str, Dict[str, List[Path]]] = {}
    for path in templates:
        if not path.name.startswith("Ecuc_"):
            continue
        module = module_name_from_template(path)
        ecuc_artifacts.setdefault(module, {}).setdefault(artifact_variant(path), []).append(path)

    # R1：Ecuc_ 产物的变体后缀必须与模块 variant 兼容。
    for module, by_variant in sorted(ecuc_artifacts.items()):
        module_variant = contracts.get(module, {}).get("variant")
        if module_variant is None:
            errors.append(f"R1 {module}: 有 Ecuc_ 产物但无契约")
            continue
        for variant, paths in sorted(by_variant.items()):
            checks += 1
            if variant == "post-build" and module_variant != "post-build":
                errors.append(
                    f"R1 {module}: 模块变体为 {module_variant}，却登记了 PBcfg 产物 "
                    f"{[p.name for p in paths]}"
                )
            if variant == "link-time" and module_variant == "pre-compile":
                errors.append(
                    f"R1 {module}: 模块变体为 pre-compile，却登记了 Lcfg 产物 "
                    f"{[p.name for p in paths]}"
                )

    for module, contract in sorted(contracts.items()):
        marked = explicit_parameters(contract)
        if not marked:
            continue
        module_templates = [p for p in templates if module_name_from_template(p) == module]
        post_build_params = [pat for pat, var in marked if var == "post-build"]
        link_time_params = [pat for pat, var in marked if var == "link-time"]

        # R2：归宿齐备。
        if post_build_params:
            checks += 1
            if not ecuc_artifacts.get(module, {}).get("post-build"):
                errors.append(
                    f"R2 {module}: {len(post_build_params)} 个 post-build 参数没有任何 PBcfg 产物承接"
                )
        if link_time_params:
            checks += 1
            if not ecuc_artifacts.get(module, {}).get("link-time"):
                errors.append(
                    f"R2 {module}: {len(link_time_params)} 个 link-time 参数没有任何 Lcfg 产物承接"
                )

        # R3：互斥——参数不得出现在比自身更窄变体的模板里。
        for path in module_templates:
            variant = artifact_variant(path)
            for pattern in post_build_params:
                if variant in ("pre-compile", "link-time"):
                    checks += 1
                    if occurrences(texts[path], pattern):
                        errors.append(
                            f"R3 {module}: post-build 参数 {pattern.strip('.')} 出现在 "
                            f"{variant} 模板 {path.name}"
                        )
            for pattern in link_time_params:
                if variant == "pre-compile":
                    checks += 1
                    if occurrences(texts[path], pattern):
                        errors.append(
                            f"R3 {module}: link-time 参数 {pattern.strip('.')} 出现在宏头模板 {path.name}"
                        )

        # R4：防丢——显式标注的参数必须被对应变体模板引用。
        for variant, patterns in (("post-build", post_build_params), ("link-time", link_time_params)):
            homes = ecuc_artifacts.get(module, {}).get(variant, [])
            if not homes:
                continue  # R2 已报告缺产物
            for pattern in patterns:
                checks += 1
                if not any(occurrences(texts[home], pattern) for home in homes):
                    errors.append(
                        f"R4 {module}: {variant} 参数 {pattern.strip('.')} 未被任何 "
                        f"{variant} 模板引用（{[h.name for h in homes]}）"
                    )

    # 可选：生成物级兜底，对应 §7.3 T3.2 的 grep 验收。
    if args.generated_dir:
        out = Path(args.generated_dir)
        if not out.is_dir():
            print(f"[ENV-ERROR] 生成物目录不存在: {out}", file=sys.stderr)
            return 2
        for path in sorted(out.glob("*_Lcfg.c")):
            checks += 1
            content = path.read_text(encoding="utf-8")
            for token in ("postBuild", "post_build"):
                if token in content:
                    errors.append(f"GEN {path.name}: Lcfg 产物中残留 {token} 字样")

    for error in errors:
        print(f"[FAIL] {error}")
    print(f"\n变体互斥校验：执行 {checks} 项检查，{len(errors)} 处违规")
    if not errors:
        print("结论：post-build 参数仅出现在 PBcfg，link-time 参数仅出现在 Lcfg，且无丢失")
        return 0
    return 1


if __name__ == "__main__":
    sys.exit(main())
