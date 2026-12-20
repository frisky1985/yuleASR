#!/usr/bin/env python3
"""位掩码表分配唯一性校验（配置/交付头一致性证明）。

背景：`check_macro_conflicts.py` 只能证明"同一宏没有被两个文件写成两个值"，
不能证明"同一张位表里两个不同语义没有抢同一个 bit"。EcuM 唤醒源曾经用
1024 递推排位，正好压在 CAN3 的 0x400 上——宏名各不相同、取值互不相等，
任何"同名冲突"口径都发现不了。

本工具按 `config/mask_tables.json` 登记册逐表校验：

  1. 取值可解析，且在 `width` 范围内；
  2. 每个宏必须是单 bit（`zero` / `allOnes` 声明的例外）；
  3. 同一 bit 只允许被一个"语义"占用：共用该 bit 的全部名称必须是某个
     `aliases` 组的子集，否则判为分配冲突；
  4. `aliases` 组成员必须存在且取值完全相同（别名不能漂移）；
  5. 带 `contract` 的表做双向一致性校验：契约项 ↔ 宏名/取值一一对应，
     且契约内各掩码互不重叠。

退出码：0 全部通过；1 存在违规；2 登记册/文件读取错误。
"""

import json
import re
import sys
from pathlib import Path
from typing import Any, Dict, List, Tuple

ROOT = Path(__file__).resolve().parents[2]
REGISTRY = ROOT / "config" / "mask_tables.json"
DEFINE_RE = re.compile(
    r"^\s*#\s*define\s+([A-Za-z_]\w*)\s+\(?\s*(0[xX][0-9a-fA-F]+|\d+)[uUlL]*\s*\)?\s*$"
)
COMMENT_RE = re.compile(r"/\*.*?\*/|//.*$")


def load_json(path: Path) -> Any:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except OSError as e:
        raise SystemExit(f"[ENV-ERROR] 无法读取 {path}: {e}")
    except ValueError as e:
        raise SystemExit(f"[ENV-ERROR] {path} 不是合法 JSON: {e}")


def parse_defines(path: Path, prefix: str) -> Dict[str, int]:
    """提取文件中以 prefix 开头、取值为整数字面量的宏。"""
    if not path.is_file():
        raise SystemExit(f"[ENV-ERROR] 位表文件不存在: {path}")
    found: Dict[str, int] = {}
    for line in path.read_text(encoding="utf-8", errors="ignore").splitlines():
        match = DEFINE_RE.match(COMMENT_RE.sub("", line).rstrip())
        if not match or not match.group(1).startswith(prefix):
            continue
        found[match.group(1)] = int(match.group(2), 0)
    return found


def bits_of(value: int) -> List[int]:
    return [i for i in range(value.bit_length()) if value >> i & 1]


def check_table(table: Dict[str, Any]) -> Tuple[List[str], List[str], Dict[str, Any]]:
    """返回 (errors, warnings, summary)。"""
    errors: List[str] = []
    warnings: List[str] = []
    name = table.get("name", "<unnamed>")
    header = ROOT / table["file"]
    prefix = table["prefix"]
    width = int(table.get("width", 32))
    zero = set(table.get("zero", []))
    all_ones = set(table.get("allOnes", []))
    alias_groups: List[List[str]] = [list(g) for g in table.get("aliases", [])]

    values = parse_defines(header, prefix)
    if not values:
        errors.append(f"{name}: 在 {table['file']} 中未找到任何 `{prefix}*` 定义")
        return errors, warnings, {"count": 0, "used": 0}

    # 1. 宽度 + 2. 单 bit
    for macro, value in values.items():
        if value < 0 or value >= (1 << width):
            errors.append(f"{name}: `{macro}` = {value} 超出 {width} 位掩码范围")
            continue
        if macro in zero or macro in all_ones:
            continue
        if value == 0:
            errors.append(f"{name}: `{macro}` = 0 不是有效位，请在 zero 中声明")
        elif value & (value - 1):
            errors.append(
                f"{name}: `{macro}` = {hex(value)} 不是单 bit（0b{value:b}），"
                "该表要求一名称一 bit"
            )

    # 3. bit 唯一性（别名组豁免）
    bit_owners: Dict[int, List[str]] = {}
    for macro, value in values.items():
        if macro in zero or macro in all_ones:
            continue
        for bit in bits_of(value):
            bit_owners.setdefault(bit, []).append(macro)

    allowed_sets = [set(group) for group in alias_groups]
    for bit, owners in sorted(bit_owners.items()):
        if len(owners) < 2:
            continue
        owner_set = set(owners)
        if any(owner_set <= group for group in allowed_sets):
            continue
        errors.append(
            f"{name}: bit{bit} (0x{1 << bit:X}) 被 {len(owners)} 个名称占用: "
            + ", ".join(sorted(owners))
            + "——请改为独立 bit，或在 mask_tables.json 的 aliases 中声明为别名"
        )

    # 4. 别名组自洽
    for group in alias_groups:
        missing = [macro for macro in group if macro not in values]
        if missing:
            errors.append(f"{name}: 别名组成员不存在: {', '.join(missing)}")
            continue
        distinct = sorted({values[macro] for macro in group})
        if len(distinct) > 1:
            errors.append(
                f"{name}: 别名组 {'/'.join(group)} 取值不一致: "
                + ", ".join(f"{values[m]}" for m in group)
            )

    # 5. 契约双向一致
    contract_info = table.get("contract")
    if contract_info:
        errors.extend(_check_contract(name, contract_info, values, prefix))

    used_bits = sorted(bit_owners)
    summary = {
        "count": len(values),
        "used": len(used_bits),
        "free": width - len(used_bits),
        "top": hex(1 << used_bits[-1]) if used_bits else "-",
    }
    if used_bits and used_bits[-1] >= width - 8:
        warnings.append(f"{name}: 已用到 bit{used_bits[-1]}，剩余 {width - 1 - used_bits[-1]} 位空间偏紧")
    return errors, warnings, summary


def _check_contract(
    table_name: str, info: Dict[str, Any], values: Dict[str, int], prefix: str
) -> List[str]:
    errors: List[str] = []
    contract = load_json(ROOT / info["contractFile"])
    config = load_json(ROOT / info["configFile"])
    pattern = info.get("namePattern", "{prefix}{name}")
    container_key = info["container"]
    name_field = info.get("nameField", "name")
    value_field = info.get("valueField", "mask")

    declared = [c for c in contract.get("containers", []) if c.get("key") == container_key]
    if not declared:
        return [f"{table_name}: 契约 {info['contractFile']} 中找不到容器 `{container_key}`"]
    declared_fields = {p.get("key") for p in declared[0].get("parameters", [])}
    for field in (name_field, value_field):
        if field not in declared_fields:
            errors.append(f"{table_name}: 契约容器 `{container_key}` 未声明字段 `{field}`")

    module_node = config.get("modules", {}).get(info["module"], {})
    instances = module_node.get(container_key) or []
    if not instances:
        errors.append(f"{table_name}: {info['configFile']} 的 {info['module']}.{container_key} 为空")

    seen: Dict[str, int] = {}
    for entry in instances:
        entry_name = str(entry.get(name_field, ""))
        raw = entry.get(value_field)
        if raw is None:
            errors.append(f"{table_name}: 配置项 `{entry_name}` 缺少字段 `{value_field}`")
            continue
        value = int(raw)
        macro = pattern.format(prefix=prefix, name=entry_name.upper())
        seen[macro] = value
        if macro not in values:
            errors.append(f"{table_name}: 配置项 `{entry_name}` 应生成 `{macro}`，但交付头无此宏")
            continue
        if values[macro] != value:
            errors.append(f"{table_name}: `{macro}` 配置 {value} ≠ 交付头 {values[macro]}")
        if value and value & (value - 1):
            errors.append(f"{table_name}: 配置项 `{entry_name}` 掩码 {value} 不是单 bit")

    for macro in values:
        if macro not in seen:
            errors.append(f"{table_name}: 交付头 `{macro}` 未出现在配置 {info['module']}.{container_key} 中")

    for bit in range(32):
        owners = [macro for macro, value in seen.items() if value and value >> bit & 1]
        if len(owners) > 1:
            errors.append(
                f"{table_name}: 配置内 bit{bit} 被 {', '.join(sorted(owners))} 同时占用"
            )
    return errors


def main() -> int:
    registry = load_json(REGISTRY)
    tables = registry.get("tables", [])
    if not tables:
        raise SystemExit("[ENV-ERROR] config/mask_tables.json 未登记任何位表")

    total_errors: List[str] = []
    total_warnings: List[str] = []
    print(f"位表登记册            : {REGISTRY.relative_to(ROOT)}")
    print(f"待校验的位表          : {len(tables)}")
    for table in tables:
        errors, warnings, summary = check_table(table)
        total_errors.extend(errors)
        total_warnings.extend(warnings)
        status = "OK" if not errors else "FAIL"
        print(
            f"  [{status}] {table.get('name', '?'):<16} 宏 {summary['count']:>2} 个 / "
            f"已用 bit {summary['used']:>2} / 空闲 {summary['free']:>2} / 最高位 {summary['top']}"
        )

    for warning in total_warnings:
        print(f"  ! {warning}")
    if total_errors:
        print(f"\n分配冲突 {len(total_errors)} 处：")
        for error in total_errors:
            print(f"  - {error}")
        return 1
    print("\n结论：位分配唯一性证明通过（无重名冲突、无跨语义抢位）")
    return 0


if __name__ == "__main__":
    sys.exit(main())
