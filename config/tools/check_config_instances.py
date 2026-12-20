#!/usr/bin/env python3
"""配置实例唯一性 / 多重性校验。

契约里的容器声明了 `unique`（哪些字段共同标识一个实例）与 `multiplicity`
（允许的实例个数），但实例数据在 `config/bsw_config.json` 中。此前这两半
没有校验器：`unique` 只是注释，重复 id 不会有人发现——而 ECUC 工具
（TRESOS / DaVinci）在编辑期就会拒绝重复的容器短名/id。

本工具把两半接起来：
  1. 契约声明了 `unique` 的容器，配置实例里这些字段必须存在；
  2. 同一容器内 `unique` 组合不得重复；
  3. `multiplicity` 下界（`1..*` 等）必须满足；
  4. 实例必须是列表（对象形式的容器树暂不支持，单独计数并提示）。

嵌套容器（父容器内再声明容器）在配置侧目前是 `*.containers` 树形表示，
与实例列表不同构，暂只统计不判定，避免误报。

退出码：0 通过；1 存在违规；2 环境错误。
"""

import json
import re
import sys
from pathlib import Path
from typing import Any, Dict, List

ROOT = Path(__file__).resolve().parents[2]
CONTRACTS = ROOT / "config" / "contracts"
CONFIG = ROOT / "config" / "bsw_config.json"


def load_json(path: Path) -> Any:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except OSError as exc:
        raise SystemExit(f"[ENV-ERROR] 无法读取 {path}: {exc}")
    except ValueError as exc:
        raise SystemExit(f"[ENV-ERROR] {path} 不是合法 JSON: {exc}")


def min_instances(multiplicity: str) -> int:
    """'0..*' → 0，'1..*' → 1，'0..1' → 0。"""
    lower = multiplicity.split("..")[0].strip()
    return int(lower) if re.fullmatch(r"\d+", lower) else 0


def main() -> int:
    config = load_json(CONFIG).get("modules", {})
    errors: List[str] = []
    checked = containers = nested_skipped = 0

    for path in sorted(CONTRACTS.glob("*.contract.json")):
        contract = load_json(path)
        module = contract.get("module", "")
        node = config.get(module, {})
        for container in contract.get("containers", []):
            if container.get("containers"):
                nested_skipped += 1
            key = container.get("key", "")
            unique = container.get("unique") or []
            instances = node.get(key)
            if instances is None:
                instances = []
            if not isinstance(instances, list):
                errors.append(f"{module}.{key}: 实例应为列表，实际是 {type(instances).__name__}")
                continue
            containers += 1
            lower = min_instances(str(container.get("multiplicity", "0..*")))
            if len(instances) < lower:
                errors.append(
                    f"{module}.{key}: multiplicity={container.get('multiplicity')} 要求至少 "
                    f"{lower} 个实例，配置只有 {len(instances)} 个"
                )
            if not unique:
                continue
            checked += 1
            seen: Dict[tuple, int] = {}
            for index, instance in enumerate(instances):
                if not isinstance(instance, dict):
                    errors.append(f"{module}.{key}[{index}]: 实例应为对象")
                    continue
                missing = [field for field in unique if field not in instance]
                if missing:
                    errors.append(
                        f"{module}.{key}[{index}]: 缺少 unique 字段 {', '.join(missing)}"
                    )
                    continue
                ident = tuple(instance[field] for field in unique)
                label = "{" + ", ".join(f"{f}={instance[f]!r}" for f in unique) + "}"
                if ident in seen:
                    errors.append(
                        f"{module}.{key}: unique={'+'.join(unique)} 重复 —— {label} "
                        f"同时出现在实例 [{seen[ident]}] 与 [{index}]"
                    )
                else:
                    seen[ident] = index

    print(f"契约容器              : {containers}")
    print(f"带 unique 校验的容器  : {checked}")
    print(f"嵌套容器（暂不判定）  : {nested_skipped}")
    if errors:
        print(f"\n实例违规 {len(errors)} 处：")
        for error in errors:
            print(f"  - {error}")
        return 1
    print("\n结论：容器实例唯一性与多重性满足契约")
    return 0


if __name__ == "__main__":
    sys.exit(main())
