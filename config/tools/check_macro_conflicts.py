#!/usr/bin/env python3
"""交付头内部宏重复定义检查（report-only）。

同一模块的 `include/` 目录里若有多份头对同一宏给出不同定义（典型是
`<Mod>.h` 与 `<Mod>_Cfg.h` 各写一遍协议常量或错误码），编译单元按包含顺序
取值，行为取决于 include 顺序——这是 AUTO-定制的隐性风险。

统计口径：按"模块目录"分组，只比较同一模块内跨文件的同名宏；
值相同视为无害的单一定义，不计入。

默认只报告（exit 0）；--strict 时存在冲突即 exit 1。
"""

import argparse
import re
import sys
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEFINE_RE = re.compile(r"^\s*#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+(.+?)\s*$")
COMMENT_RE = re.compile(r"/\*.*?\*/|//.*$")
NUMERIC_RE = re.compile(r"^[+-]?(0[xX][0-9a-fA-F]+|\d+)[uUlL]*$")


def normalize(value: str) -> str:
    """去掉括号、类型强转与整型后缀，把 0x01/1/1U/(1U)/STD_ON 归一，避免误报。"""
    text = value.strip()
    while text.startswith("(") and text.endswith(")") and len(text) > 2:
        text = text[1:-1].strip()
    text = re.sub(r"\(\s*[A-Za-z_][A-Za-z0-9_]*\s*\)", "", text).strip()
    if text in ("STD_ON", "TRUE"):
        return "1"
    if text in ("STD_OFF", "FALSE"):
        return "0"
    text = re.sub(r"(?i)(?<=[0-9a-f])(u|l)+$", "", text)
    match = NUMERIC_RE.match(text)
    if match:
        return str(int(match.group(1), 0))
    return text


def collect(header: Path, table: dict, conflicts: list):
    for line in header.read_text(encoding="utf-8", errors="ignore").splitlines():
        match = DEFINE_RE.match(COMMENT_RE.sub("", line))
        if not match:
            continue
        name, value = match.group(1), match.group(2).strip()
        if value.startswith("(") and value.endswith(")") and len(value) == 2:
            continue
        previous = table.get(name)
        # 同一文件内的重复定义来自 #if/#else 分支，不属于跨文件冲突
        if previous and previous[1] == header:
            continue
        if previous and normalize(previous[0]) != normalize(value):
            conflicts.append((name, previous[0], previous[1], value, header))
        table.setdefault(name, (value, header))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--strict", action="store_true")
    args = parser.parse_args()

    modules = 0
    total_conflicts = 0
    offenders = []
    for include_dir in sorted((ROOT / "src" / "bsw").rglob("include")):
        headers = sorted(include_dir.glob("*.h"))
        if not headers:
            continue
        modules += 1
        table = {}
        conflicts = []
        for header in headers:
            collect(header, table, conflicts)
        if conflicts:
            total_conflicts += len(conflicts)
            offenders.append((include_dir, conflicts))

    print(f"扫描模块头目录        : {modules}")
    print(f"存在宏冲突的模块      : {len(offenders)}")
    print(f"冲突的宏定义          : {total_conflicts}")
    for include_dir, conflicts in offenders[:10]:
        sample = conflicts[0]
        rel = include_dir.relative_to(ROOT)
        print(
            f"  {rel}: {sample[0]} = {sample[1]!r}({sample[2].name}) vs {sample[3]!r}({sample[4].name})"
            f"{' 等 ' + str(len(conflicts)) + ' 处' if len(conflicts) > 1 else ''}"
        )
    if args.strict and offenders:
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
