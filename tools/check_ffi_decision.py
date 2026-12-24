#!/usr/bin/env python3
"""FFI / MPU 偏差门禁（production-readiness-plan §7.1 T1.4）。

规则（fail-closed，二选一必须成立）：

A. `src/bsw/os/include/FreeRTOSConfig.h` 中 `configENABLE_MPU` 或
   `configENABLE_ARM_MPU` 为 1 —— 硬件隔离已启用，直接通过；
B. MPU 关闭 —— 必须存在有效的偏差登记 `docs/safety/ffi-decision.md`：
   - 字段齐全且非占位：编号 / 理由 / 审批人 / 到期日
   - 编号形如 D-FFI-00N
   - 到期日未过期（ISO 日期）
   - 含 `## 论证` 小节，且论证至少 200 字并覆盖"任务""共享"两个约束词

退出码：0 = 通过；1 = 不满足（缺登记 / 字段占位 / 已过期 / 论证不足）。

用法：
    python3 tools/check_ffi_decision.py [--today YYYY-MM-DD]
"""

from __future__ import annotations

import argparse
import datetime
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CONFIG_H = ROOT / "src/bsw/os/include/FreeRTOSConfig.h"
DECISION_MD = ROOT / "docs/safety/ffi-decision.md"

MPU_MACROS = ("configENABLE_MPU", "configENABLE_ARM_MPU")
REQUIRED_FIELDS = ("编号", "理由", "审批人", "到期日")
PLACEHOLDERS = {"", "tbd", "待定", "todo", "n/a", "无", "-", "??"}
MIN_ARGUMENT_CHARS = 200


def read_int_macro(text: str, name: str) -> int | None:
    """返回 `#define <name> <int>` 的整数值；未定义返回 None。"""
    match = re.search(
        r"^\s*#\s*define\s+%s\s+(\()?\s*(\d+)[uU]?\s*(\))?\s*(?:/\*.*\*/)?\s*$" % re.escape(name),
        text,
        re.MULTILINE,
    )
    if match is None:
        return None
    return int(match.group(2))


def parse_fields(text: str) -> dict[str, str]:
    """解析 `- 字段: 值` 形式的登记字段。"""
    fields: dict[str, str] = {}
    for key in REQUIRED_FIELDS:
        match = re.search(
            r"^\s*[-*]?\s*%s\s*[:：]\s*(.+?)\s*$" % re.escape(key),
            text,
            re.MULTILINE,
        )
        if match is not None:
            fields[key] = match.group(1).strip().strip("`")
    return fields


def argument_section(text: str) -> str:
    """返回 `## ...论证` 小节正文（到下一个同级标题为止）。"""
    match = re.search(r"^##[^\n]*论证[^\n]*$", text, re.MULTILINE)
    if match is None:
        return ""
    rest = text[match.end():]
    nxt = re.search(r"^##\s", rest, re.MULTILINE)
    return rest[: nxt.start()] if nxt is not None else rest


def fail(message: str) -> int:
    print(f"FAIL: {message}")
    return 1


def main() -> int:
    parser = argparse.ArgumentParser(description="FFI/MPU 偏差门禁")
    parser.add_argument("--today", default=None, help="覆盖当前日期（YYYY-MM-DD），用于回归测试")
    args = parser.parse_args()

    if not CONFIG_H.is_file():
        return fail(f"找不到 {CONFIG_H.relative_to(ROOT)}")
    config_text = CONFIG_H.read_text(encoding="utf-8", errors="replace")

    values = {name: read_int_macro(config_text, name) for name in MPU_MACROS}
    missing = [name for name, value in values.items() if value is None]
    if missing:
        return fail(f"FreeRTOSConfig.h 缺少宏定义: {', '.join(missing)}")

    if any(value == 1 for value in values.values()):
        enabled = ", ".join(f"{name}={value}" for name, value in values.items())
        print(f"PASS: MPU 已启用（{enabled}），无需偏差登记")
        return 0

    disabled = ", ".join(f"{name}={value}" for name, value in values.items())
    if not DECISION_MD.is_file():
        return fail(f"MPU 未启用（{disabled}）且缺少偏差登记 {DECISION_MD.relative_to(ROOT)}")

    text = DECISION_MD.read_text(encoding="utf-8", errors="replace")
    fields = parse_fields(text)
    absent = [key for key in REQUIRED_FIELDS if key not in fields]
    if absent:
        return fail(f"偏差登记缺少字段: {', '.join(absent)}")

    placeholders = [f"{key}={value}" for key, value in fields.items()
                    if value.strip().lower() in PLACEHOLDERS]
    if placeholders:
        return fail(f"偏差登记字段仍为占位值: {', '.join(placeholders)}")

    if re.fullmatch(r"D-FFI-\d{3}", fields["编号"]) is None:
        return fail(f"偏差编号格式非法: {fields['编号']}（期望 D-FFI-00N）")

    try:
        expiry = datetime.date.fromisoformat(fields["到期日"])
    except ValueError:
        return fail(f"到期日不是 ISO 日期（YYYY-MM-DD）: {fields['到期日']}")

    today = datetime.date.fromisoformat(args.today) if args.today else datetime.date.today()
    if expiry < today:
        return fail(f"偏差已过期（到期日 {expiry.isoformat()} < 今天 {today.isoformat()}），"
                    "请复审或启用 MPU")

    argument = argument_section(text)
    compact = re.sub(r"\s+", "", argument)
    if len(compact) < MIN_ARGUMENT_CHARS:
        return fail(f"论证不足：{len(compact)} 字 < {MIN_ARGUMENT_CHARS} 字")
    for keyword in ("任务", "共享"):
        if keyword not in argument:
            return fail(f"论证缺少关键约束词 '{keyword}'（需说明任务间共享写约束）")

    print(f"PASS: MPU 未启用（{disabled}），偏差 {fields['编号']} 登记有效"
          f"（到期日 {expiry.isoformat()}，审批人 {fields['审批人']}）")
    return 0


if __name__ == "__main__":
    sys.exit(main())
