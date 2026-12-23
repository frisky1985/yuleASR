#!/usr/bin/env python3
"""配置实例唯一性 / 多重性 / 引用完整性校验。

契约声明了容器的 `unique`（实例标识字段）、`multiplicity`（实例数量）与
`references`（跨容器引用），实例数据在 `config/bsw_config.json`。此前只校验
顶层容器的 unique/multiplicity —— 嵌套容器（如 ComIPdu 下的 ComSignal）和
引用（如 IPDU 组引用 `ComIPdu.0`）都没有校验器。

本工具按契约递归校验：
  1. `unique` 字段存在且组合不重复；
  2. `multiplicity` 下界满足；
  3. 嵌套容器实例挂在父实例的容器键下，递归套用 1、2；
  4. `references` 的取值是 `"<目标容器名>.<索引>[.<子容器名>.<索引>...]"`，
     目标容器与索引必须真实存在（ECUC-REFERENCE 完整性）。

退出码：0 通过；1 存在违规；2 环境错误。
"""

import json
import re
import sys
from pathlib import Path
from typing import Any, Dict, List, Optional

ROOT = Path(__file__).resolve().parents[2]
CONTRACTS = ROOT / "config" / "contracts"
CONFIG = ROOT / "config" / "bsw_config.json"

INDEX_RE = re.compile(r"^\d+$")


def load_json(path: Path) -> Any:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except OSError as exc:
        raise SystemExit(f"[ENV-ERROR] 无法读取 {path}: {exc}")
    except ValueError as exc:
        raise SystemExit(f"[ENV-ERROR] {path} 不是合法 JSON: {exc}")


def min_instances(multiplicity: str) -> int:
    lower = multiplicity.split("..")[0].strip()
    return int(lower) if INDEX_RE.match(lower) else 0


class Checker:
    def __init__(self, config: Dict[str, Any], contracts: Dict[str, Dict[str, Any]]):
        self.config = config
        self.contracts = contracts
        self.errors: List[str] = []
        self.stats = {"containers": 0, "unique": 0, "references": 0, "constraints": 0}

    def run(self) -> None:
        for module, contract in sorted(self.contracts.items()):
            node = self.config.get(module, {})
            for container in contract.get("containers", []):
                instances = node.get(container["key"]) or []
                self.check_container(module, container, instances, f"{module}.{container['key']}")
        self.check_constraints()

    # -- 跨参数约束 -------------------------------------------------------
    def check_constraints(self) -> None:
        """校验契约声明的模块级跨参数约束（当前支持乘积关系）。

        约束形如：
            "constraints": [
              {"type": "product", "target": "hoh",
               "factors": ["hoh_per_controller", "controllers"],
               "message": "..."}
            ]
        取值优先读 bsw_config.json，缺失时回落到契约参数的 default。
        """
        for module, contract in sorted(self.contracts.items()):
            node = self.config.get(module, {})
            for rule in contract.get("constraints", []):
                if rule.get("type") != "product":
                    self.errors.append(f"{module}.constraints: 未知约束类型 {rule.get('type')}")
                    continue
                self.stats["constraints"] += 1
                target = rule["target"]
                factors = rule.get("factors", [])
                target_value = self.param_value(node, contract, target)
                factor_values = [self.param_value(node, contract, f) for f in factors]
                values = [target_value] + factor_values
                if any(v is None or isinstance(v, bool) or not isinstance(v, int) for v in values):
                    self.errors.append(
                        f"{module}.constraints: {target} = {' × '.join(factors)} 的取值不是整数（{values}）"
                    )
                    continue
                expected = 1
                for value in factor_values:
                    expected *= value
                if target_value != expected:
                    detail = " × ".join(f"{f}={v}" for f, v in zip(factors, factor_values))
                    self.errors.append(
                        f"{module}.constraints: {rule.get('message', '')}"
                        f"（{target}={target_value}，{detail}，期望 {target}={expected}）"
                    )

    @staticmethod
    def param_value(node: Dict[str, Any], contract: Dict[str, Any], key: str) -> Any:
        current: Any = node
        for part in key.split("."):
            if not isinstance(current, dict) or part not in current:
                current = None
                break
            current = current[part]
        if current is not None:
            return current
        for parameter in contract.get("parameters", []):
            if parameter.get("key") == key:
                return parameter.get("default")
        return None

    # -- 容器 -------------------------------------------------------------
    def check_container(
        self,
        module: str,
        container: Dict[str, Any],
        instances: Any,
        where: str,
        siblings: Optional[List[Dict[str, Any]]] = None,
    ) -> None:
        self.stats["containers"] += 1
        if not isinstance(instances, list):
            self.errors.append(f"{where}: 实例应为列表，实际是 {type(instances).__name__}")
            return

        lower = min_instances(str(container.get("multiplicity", "0..*")))
        if len(instances) < lower:
            self.errors.append(
                f"{where}: multiplicity={container.get('multiplicity')} 要求至少 {lower} 个实例，"
                f"实际 {len(instances)} 个"
            )

        unique = container.get("unique") or []
        if unique:
            self.stats["unique"] += 1
            seen: Dict[tuple, int] = {}
            for index, instance in enumerate(instances):
                if not isinstance(instance, dict):
                    self.errors.append(f"{where}[{index}]: 实例应为对象")
                    continue
                missing = [field for field in unique if field not in instance]
                if missing:
                    self.errors.append(f"{where}[{index}]: 缺少 unique 字段 {', '.join(missing)}")
                    continue
                ident = tuple(instance[field] for field in unique)
                label = "{" + ", ".join(f"{f}={instance[f]!r}" for f in unique) + "}"
                if ident in seen:
                    self.errors.append(
                        f"{where}: unique={'+'.join(unique)} 重复 —— {label} "
                        f"同时出现在实例 [{seen[ident]}] 与 [{index}]"
                    )
                else:
                    seen[ident] = index

        for instance in instances:
            if isinstance(instance, dict):
                self.check_references(module, container, instance, where, instances)

        for child in container.get("containers", []):
            child_instances: List[Any] = []
            for index, instance in enumerate(instances):
                if not isinstance(instance, dict):
                    continue
                value = instance.get(child["key"]) or []
                if not isinstance(value, list):
                    self.errors.append(
                        f"{where}[{index}].{child['key']}: 实例应为列表，"
                        f"实际是 {type(value).__name__}"
                    )
                    continue
                child_instances.append(value)
                self.check_container(
                    module, child, value, f"{where}[{index}].{child['key']}"
                )

    # -- 引用 -------------------------------------------------------------
    def check_references(
        self,
        module: str,
        container: Dict[str, Any],
        instance: Dict[str, Any],
        where: str,
        instances: List[Any],
    ) -> None:
        for reference in container.get("references", []):
            field = reference["key"]
            if field not in instance or instance[field] is None:
                continue
            value = instance[field]
            multiplicity = str(reference.get("multiplicity", "1"))
            self.stats["references"] += 1
            if multiplicity.endswith("*"):
                if not isinstance(value, list):
                    self.errors.append(f"{where}.{field}: multiplicity={multiplicity}，引用应为列表")
                    continue
                values = value
            else:
                if isinstance(value, list):
                    self.errors.append(f"{where}.{field}: multiplicity={multiplicity}，引用应为单值")
                    continue
                values = [value]
            for item in values:
                self.resolve_reference(module, reference, item, f"{where}.{field}")

    def resolve_reference(
        self,
        module: str,
        reference: Dict[str, Any],
        value: Any,
        where: str,
    ) -> None:
        """校验绝对引用 `<容器名>.<索引>[.<子容器名>.<索引>...]` 的每一段真实存在。

        末段容器名必须等于契约声明的 target（ECUC-REFERENCE 完整性）。
        """
        text = str(value)
        parts = text.split(".")
        contract = self.contracts.get(module, {})
        top = {c["name"]: c for c in contract.get("containers", [])}
        if len(parts) < 2 or not INDEX_RE.match(parts[1]):
            self.errors.append(f"{where}: 引用 {text} 格式应为 <容器名>.<索引>")
            return
        current = top.get(parts[0])
        if current is None:
            self.errors.append(f"{where}: 引用 {text} 的首段 {parts[0]} 不是已声明容器")
            return
        node: Any = self.config.get(module, {})
        position = 0
        while position + 1 < len(parts):
            name, index = parts[position], parts[position + 1]
            if name != current["name"]:
                self.errors.append(f"{where}: 引用 {text} 指向 {name}，应为 {current['name']}")
                return
            instances = node.get(current["key"]) or []
            if int(index) >= len(instances):
                self.errors.append(
                    f"{where}: 引用 {text} 的索引 {index} 超出 {current['name']} 的实例数 {len(instances)}"
                )
                return
            child_name = parts[position + 2] if position + 2 < len(parts) else None
            if child_name is None:
                break
            child = next((c for c in current.get("containers", []) if c["name"] == child_name), None)
            if child is None:
                self.errors.append(f"{where}: 引用 {text} 中的 {current['name']} 没有子容器 {child_name}")
                return
            instance = instances[int(index)]
            if not isinstance(instance, dict):
                self.errors.append(f"{where}: 引用 {text} 的目标实例不是对象")
                return
            node = instance
            current = child
            position += 2
        if current["name"] != reference["target"] and current.get("key") != reference["target"]:
            self.errors.append(
                f"{where}: 引用 {text} 末段为 {current['name']}，契约声明目标 {reference['target']}"
            )


def main() -> int:
    config = load_json(CONFIG).get("modules", {})
    contracts = {}
    for path in sorted(CONTRACTS.glob("*.contract.json")):
        contract = load_json(path)
        contracts[contract.get("module", path.stem.split(".")[0])] = contract

    checker = Checker(config, contracts)
    checker.run()

    print(f"契约容器              : {checker.stats['containers']}")
    print(f"带 unique 校验的容器  : {checker.stats['unique']}")
    print(f"引用字段校验          : {checker.stats['references']}")
    print(f"跨参数约束校验        : {checker.stats['constraints']}")
    if checker.errors:
        print(f"\n实例违规 {len(checker.errors)} 处：")
        for error in checker.errors:
            print(f"  - {error}")
        return 1
    print("\n结论：容器实例唯一性、多重性与引用完整性满足契约")
    return 0


if __name__ == "__main__":
    sys.exit(main())
