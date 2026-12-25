#!/usr/bin/env python3
"""配置工程化对齐审计（对标 TRESOS / DaVinci 的能力差距矩阵）。

回答一个问题：**当前仓库还有多少处"配置链路没闭环"**。八个维度都可计数：

  1. 契约覆盖      —— 生成模板是否都有 *.contract.json；
  2. 参数声明      —— 模板读取的 module.<path> 是否都在契约 parameters 中声明；
  3. 死配置        —— bsw_config.json 里写了、但没有模板消费的键；
  4. 缺省兜底      —— 模板读取但配置里缺失的键（依赖 |default，配置实际不完整）；
  5. 值域约束      —— 契约数值参数有多少带 min/max/constraints；
  6. 容器唯一性    —— 容器有多少带 unique；
  7. 生成覆盖      —— 交付头里的 *_Cfg.h 有多少未被契约 artifacts 覆盖；
  8. 源级同源      —— 契约的 source artifact 有多少带 implementation。

用法：
  python3 config/tools/audit_alignment.py [--json] [--verbose]
  python3 config/tools/audit_alignment.py --write-baseline   # 收紧基线
  python3 config/tools/audit_alignment.py --check-baseline   # 趋势门禁

退出码：默认始终 0（审计工具）；--check-baseline 在任一维度差距上升时返回 1，
基线文件缺失返回 2。
"""

import argparse
import json
import sys
from pathlib import Path
from typing import Any, Dict, List, Optional, Set, Tuple

ROOT = Path(__file__).resolve().parents[2]
CONTRACTS = ROOT / "config" / "contracts"
TEMPLATES = ROOT / "config" / "templates"
CONFIG = ROOT / "config" / "bsw_config.json"
BASELINE = ROOT / "config" / "audit-baseline.json"
SRC = ROOT / "src" / "bsw"


def load_json(path: Path) -> Any:
    with open(path, "r", encoding="utf-8") as handle:
        return json.load(handle)


def module_name_from_template(path: Path) -> str:
    """BswM_Cfg.h.j2 -> BswM ; Ecuc_Dem_Lcfg.c.j2 -> Dem。

    ECUC 配置实例按 AUTOSAR 文件命名约定写成 Ecuc_<Module>_<Variant>.c.j2，
    模块名取第二段；模块 EcuC 自身模板 Ecuc_Cfg.h.j2 只有一个下划线，不受影响。
    """
    stem = path.name.split(".")[0]
    if stem.startswith("Ecuc_") and stem.count("_") >= 2:
        return stem.split("_")[1]
    for suffix in ("_Lcfg", "_PBcfg", "_Cfg"):
        if stem.endswith(suffix):
            return stem[: -len(suffix)]
    return stem


def config_leaves(node: Any, prefix: str = "", out: Optional[Set[str]] = None) -> Set[str]:
    """展开配置节点为点分叶子路径；列表视为叶子（容器实例）。"""
    out = set() if out is None else out
    if isinstance(node, dict):
        for key, value in node.items():
            config_leaves(value, f"{prefix}.{key}" if prefix else key, out)
    else:
        out.add(prefix)
    return out


# ---------------------------------------------------------------------------
# 模板静态分析：收集 module.<path> 读取点
# ---------------------------------------------------------------------------

def chain_of(node: Any) -> List[str]:
    """把 a.b.c 形式的 Jinja AST 还原成 ['a','b','c']；无法还原时返回 []。"""
    parts: List[str] = []
    while True:
        kind = type(node).__name__
        if kind == "Getattr":
            parts.append(node.attr)
            node = node.node
        elif kind == "Name":
            parts.append(node.name)
            break
        elif kind == "Getitem" and isinstance(getattr(node, "arg", None), str):
            parts.append(node.arg)
            node = node.node
        elif kind == "Filter":
            node = node.node
        else:
            return []
    return list(reversed(parts))


def target_names(target: Any) -> List[str]:
    if isinstance(target, str):
        return [target]
    kind = type(target).__name__
    if kind == "Name":
        return [target.name]
    if kind == "Tuple":
        names: List[str] = []
        for item in target.items:
            names.extend(target_names(item))
        return names
    return []


def template_paths(path: Path) -> Tuple[Set[str], Set[str]]:
    """静态解析模板中被读取的 module.* 路径。

    返回 (全部路径, 无 default 兜底的路径)。后者是"必填读取"：配置缺键时
    生成物会渲染成空值，属于真实缺口；前者中还包含 `| default(...)` 兜底的
    可选读取（默认值托管）。
    """
    from jinja2 import Environment, FileSystemLoader, nodes

    env = Environment(loader=FileSystemLoader(str(TEMPLATES)))
    try:
        tree = env.parse(path.read_text(encoding="utf-8"))
    except Exception:
        return set(), set()

    defaulted = {
        id(node.node)
        for node in tree.find_all(nodes.Filter)
        if node.name == "default"
    }

    paths: Set[str] = set()
    hard: Set[str] = set()

    def resolve(node: Any, scope: Dict[str, str]) -> str:
        chain = chain_of(node)
        if chain and chain[0] in scope and scope[chain[0]]:
            return ".".join([scope[chain[0]]] + chain[1:])
        return ""

    def walk(node: Any, scope: Dict[str, str]) -> None:
        if isinstance(node, list):
            for item in node:
                walk(item, scope)
            return
        kind = type(node).__name__

        if kind in ("For", "Set"):
            expression = node.iter if kind == "For" else node.expr
            base = resolve(expression, scope)
            if base.startswith("module."):
                paths.add(base[len("module."):])
            inner = dict(scope)
            if base:
                for name in target_names(node.target):
                    inner[name] = base
            walk(node.body, inner)
            if kind == "For":
                walk(node.else_, scope)
            return

        if kind == "Getattr":
            chain = chain_of(node)
            if chain and chain[0] in scope and scope[chain[0]]:
                full = ".".join([scope[chain[0]]] + chain[1:])
                if full.startswith("module."):
                    paths.add(full[len("module."):])
                    if id(node) not in defaulted:
                        hard.add(full[len("module."):])

        for child in node.iter_child_nodes():
            walk(child, scope)

    walk(tree, {"module": "module"})
    return paths, hard


# ---------------------------------------------------------------------------
# 用配置树反查一条路径是否被满足
# ---------------------------------------------------------------------------

def lookup(node: Any, segments: List[str]) -> str:
    """返回 'ok' / 'container'（命中列表实例字段）/ 'missing'。"""
    if not segments:
        return "ok"
    if isinstance(node, list):
        # 容器实例字段允许按实例省略（如 OsTask.condition/note），
        # 是否必填由容器参数约束决定，不按首个实例推断配置缺失。
        return "container"
    if isinstance(node, dict):
        head = segments[0]
        if head in node:
            return lookup(node[head], segments[1:])
    return "missing"


# ---------------------------------------------------------------------------
# 审计主体
# ---------------------------------------------------------------------------

def audit() -> Dict[str, Any]:
    config = load_json(CONFIG)
    modules = config.get("modules", {})

    contracts: Dict[str, Dict[str, Any]] = {}
    for path in sorted(CONTRACTS.glob("*.contract.json")):
        try:
            contracts[path.stem.split(".")[0]] = load_json(path)
        except ValueError:
            continue

    # 配置模板既包含宏头（*_Cfg.h.j2），也包含链接期表（*_Lcfg.c.j2）；
    # 两者都消费 module.* 路径，漏掉后者会把整段配置误判为死配置。
    templates = [
        p
        for p in sorted(TEMPLATES.glob("*.j2"))
        if "_Cfg" in p.name or "_Lcfg" in p.name or "_PBcfg" in p.name
    ]
    tpl_modules = sorted({module_name_from_template(p) for p in templates})
    no_contract = [m for m in tpl_modules if m not in contracts]

    referenced: Set[str] = set()
    hard_reads: Set[str] = set()
    for tpl in templates:
        mod = module_name_from_template(tpl)
        paths, hard = template_paths(tpl)
        for path in paths:
            referenced.add(f"{mod}.{path}")
        for path in hard:
            hard_reads.add(f"{mod}.{path}")

    def drop_prefixes(paths: Set[str]) -> Set[str]:
        """去掉中间节点：`module.a.b` 被读取时不把 `module.a` 也算一次读取。"""
        return {
            path
            for path in paths
            if not any(other != path and other.startswith(path + ".") for other in paths)
        }

    referenced = drop_prefixes(referenced)
    hard_reads = drop_prefixes(hard_reads)

    dead: List[str] = []
    metadata = {"name", "enabled", "version", "description", "$schema", "note"}
    for mod, node in modules.items():
        for leaf in config_leaves(node):
            if leaf.split(".")[0] in metadata:
                continue
            prefix = f"{mod}.{leaf}"
            if not any(ref == prefix or ref.startswith(prefix + ".") for ref in referenced):
                dead.append(prefix)

    missing: List[str] = []
    missing_hard: List[str] = []
    for path in sorted(referenced):
        mod, _, rest = path.partition(".")
        segments = rest.split(".") if rest else []
        if mod not in modules or lookup(modules[mod], segments) == "missing":
            missing.append(path)
            if path in hard_reads:
                missing_hard.append(path)

    numeric = constrained = 0
    containers = with_unique = 0
    declared: Set[str] = set()
    covered: Set[str] = set()
    source_artifacts = source_with_impl = header_artifacts = 0
    for mod, contract in contracts.items():
        for parameter in contract.get("parameters", []):
            declared.add(f"{mod}.{parameter['key']}")
            if parameter.get("type") == "integer":
                numeric += 1
                if any(key in parameter for key in ("min", "max", "constraints")):
                    constrained += 1
        def declare_container(container, prefix=""):
            nonlocal containers, with_unique
            containers += 1
            if container.get("unique"):
                with_unique += 1
            base = f"{prefix}{container['key']}"
            declared.add(f"{mod}.{base}")
            for parameter in container.get("parameters", []):
                declared.add(f"{mod}.{base}.{parameter['key']}")
            # 引用字段与参数同属容器可配置面：模板读取它们时不算"未声明"
            for reference in container.get("references", []):
                declared.add(f"{mod}.{base}.{reference['key']}")
            for child in container.get("containers", []):
                declare_container(child, f"{base}.")

        for container in contract.get("containers", []):
            declare_container(container)
        for artifact in contract.get("artifacts", []):
            if artifact.get("kind") in ("header", "manual-header"):
                header_artifacts += 1
                covered.add(Path(artifact.get("path", "")).name)
            elif artifact.get("kind") == "source":
                source_artifacts += 1
                if artifact.get("implementation"):
                    source_with_impl += 1

    undeclared = sorted(
        path
        for path in referenced
        if not (
            path in declared            or any(key.startswith(path + ".") for key in declared)
            or any(path.startswith(key + ".") for key in declared)
        )
    )
    # 死配置分级：契约已建模（数据结构合法，生成器待接线）vs 野键（三处真源不一致）
    dead_declared = [
        path
        for path in dead
        if path in declared or any(key.startswith(path + ".") for key in declared)
    ]
    dead_wild = [path for path in dead if path not in dead_declared]

    delivered = {p.name for p in SRC.rglob("include/*_Cfg.h")}

    return {
        "templates": len(templates),
        "contracts": len(contracts),
        "no_contract": no_contract,
        "referenced_paths": len(referenced),
        "undeclared": undeclared,
        "dead_config": sorted(dead),
        "dead_declared": sorted(dead_declared),
        "dead_wild": sorted(dead_wild),
        "missing_config": sorted(missing),
        "missing_hard": sorted(missing_hard),
        "numeric_params": numeric,
        "constrained_params": constrained,
        "containers": containers,
        "containers_with_unique": with_unique,
        "delivered_cfg_headers": len(delivered),
        "covered_by_contract": len(delivered & covered),
        "uncovered_headers": sorted(delivered - covered),
        "header_artifacts": header_artifacts,
        "source_artifacts": source_artifacts,
        "source_with_impl": source_with_impl,
    }


def current_gaps(data: Dict[str, Any]) -> Dict[str, int]:
    """与八维表同口径的差距数字，供趋势门禁比较。"""
    return {
        "no_contract": len(data["no_contract"]),
        "undeclared": len(data["undeclared"]),
        "dead_wild": len(data["dead_wild"]),
        "missing_hard": len(data["missing_hard"]),
        "unconstrained_numeric": data["numeric_params"] - data["constrained_params"],
        "containers_without_unique": data["containers"] - data["containers_with_unique"],
        "uncovered_headers": len(data["uncovered_headers"]),
        "source_without_impl": data["source_artifacts"] - data["source_with_impl"],
    }


GAP_LABELS = {
    "no_contract": "契约覆盖（无契约模板）",
    "undeclared": "参数声明（未声明路径）",
    "dead_wild": "死配置（野键）",
    "missing_hard": "必填缺失（无兜底）",
    "unconstrained_numeric": "值域约束（无 min/max）",
    "containers_without_unique": "容器唯一性（无 unique）",
    "uncovered_headers": "生成覆盖（未覆盖头）",
    "source_without_impl": "源级同源（缺 implementation）",
}


def main() -> int:
    parser = argparse.ArgumentParser(description="配置链路对齐审计")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--verbose", action="store_true", help="打印明细列表")
    parser.add_argument("--write-baseline", action="store_true", help="把当前八维差距写入 config/audit-baseline.json")
    parser.add_argument("--check-baseline", action="store_true", help="与基线比较，任一维度差距上升即返回 1")
    args = parser.parse_args()

    data = audit()
    gaps = current_gaps(data)
    if args.json:
        data["gaps"] = gaps
        print(json.dumps(data, ensure_ascii=False, indent=2))
        return 0

    rows: List[Tuple[str, str, int]] = [
        ("契约覆盖", f"模板 {data['templates']} / 契约 {data['contracts']}", len(data["no_contract"])),
        ("参数声明", f"模板读取 {data['referenced_paths']} 条 module 路径", len(data["undeclared"])),
        ("死配置", f"野键 {len(data['dead_wild'])} / 契约已建模待接线 {len(data['dead_declared'])}", len(data["dead_wild"])),
        (
            "必填缺失",
            f"读取无 default 兜底、配置无此键 {len(data['missing_hard'])} / 可选缺失 {len(data['missing_config'])}",
            len(data["missing_hard"]),
        ),
        (
            "值域约束",
            f"数值参数 {data['numeric_params']} 个",
            data["numeric_params"] - data["constrained_params"],
        ),
        ("容器唯一性", f"容器 {data['containers']} 个", data["containers"] - data["containers_with_unique"]),
        (
            "生成覆盖",
            f"交付头 {data['delivered_cfg_headers']} / 契约覆盖 {data['covered_by_contract']}",
            len(data["uncovered_headers"]),
        ),
        ("源级同源", f"source artifact {data['source_artifacts']} 个", data["source_artifacts"] - data["source_with_impl"]),
    ]
    print(f"{'维度':<10}{'口径':<44}{'差距':>6}")
    print("-" * 62)
    total = 0
    for name, scope, gap in rows:
        total += gap
        print(f"{name:<10}{scope:<44}{gap:>6}")
    print("-" * 62)
    print(f"{'合计':<10}{'处未对齐':<44}{total:>6}")

    if args.verbose:
        for label, items in (
            ("无契约的模板", data["no_contract"]),
            ("模板已读但契约未声明", data["undeclared"]),
            ("死配置：野键（配置有、契约无、生成不用）", data["dead_wild"]),
            ("死配置：契约已建模、生成器待接线", data["dead_declared"]),
            ("模板读取但配置缺失", data["missing_config"]),
            ("未被契约覆盖的 *_Cfg.h", data["uncovered_headers"]),
        ):
            if not items:
                continue
            print(f"\n{label}（{len(items)}）:")
            for item in items[:40]:
                print(f"  - {item}")
            if len(items) > 40:
                print(f"  ... 其余 {len(items) - 40} 项")

    if args.write_baseline:
        payload = {
            "note": "对齐差距基线：任一维度不得高于这里的数字；改善后用 --write-baseline 收紧",
            "metrics": gaps,
            "dead_wild_keys": data["dead_wild"],
        }
        BASELINE.write_text(json.dumps(payload, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        print(f"\n[OK] 基线已写入 {BASELINE.relative_to(ROOT)}")
        return 0

    if args.check_baseline:
        if not BASELINE.is_file():
            print(f"[FAIL] 缺少基线文件 {BASELINE}，先运行 --write-baseline", file=sys.stderr)
            return 2
        baseline = json.loads(BASELINE.read_text(encoding="utf-8")).get("metrics", {})
        regressions: List[str] = []
        improvements: List[str] = []
        for key, value in gaps.items():
            label = GAP_LABELS.get(key, key)
            before = baseline.get(key)
            if before is None:
                regressions.append(f"{label}: 基线缺少该维度")
            elif value > before:
                regressions.append(f"{label}: {before} -> {value}")
            elif value < before:
                improvements.append(f"{label}: {before} -> {value}")
        for item in improvements:
            print(f"[INFO] 优于基线 {item}（可用 --write-baseline 收紧）")
        if regressions:
            print("")
            for item in regressions:
                print(f"[FAIL] 差距上升 {item}", file=sys.stderr)
            return 1
        print("[OK] 趋势门禁通过：八维差距均未高于基线")
    return 0


if __name__ == "__main__":
    sys.exit(main())
