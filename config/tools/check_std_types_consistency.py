#!/usr/bin/env python3
"""Std_Types.h 多副本语义一致性门禁。

背景：仓库里同时存在多份同名同 guard（`STD_TYPES_H`）的 `Std_Types.h`：

  - include/autosar/Std_Types.h       （宿主/交叉共用的 stub 副本）
  - src/bsw/os/include/Std_Types.h    （OS 层副本，附带寄存器/位操作宏）
  - src/bsw/mcal/lin/include/Std_Types.h（裸机副本，显式不依赖 <stdint.h>）

因为是同一个 include guard，一个编译单元只会展开其中一份，具体是哪一份取决于
`-I` 顺序；这意味着"字段类型 / 宏取值 / 额外 API"任何一处漂移，都不会在编译期
报错，只会让不同模块看到不同的 AUTOSAR 标准类型语义。本工具把"哪些东西必须
逐字语义一致"固定下来做机器校验：

  1. `Std_ReturnType` 的底层类型（解析到 C 基本类型及其位宽）；
  2. `E_OK` / `E_NOT_OK` 的取值（去掉强转/括号/整型后缀后比较）；
  3. `Std_VersionInfoType` 的字段名、顺序与位宽；
  4. 6 个 `*_least` 整型（`uint8_least` … `sint32_least`）的底层类型与位宽；
  5. `STD_ON` / `STD_OFF` / `TRUE` / `FALSE` 的取值语义；
  6. `NULL_PTR` 的取值语义（必须是指向 void 的空指针常量）。

任一处缺失或取值不一致 → 打印差异并 exit 1；全部一致 → 打印"语义一致"并 exit 0。
校验对象按实际存在的副本自动收集（副本数减少到 2 份时同样适用）。

用法：
  python3 config/tools/check_std_types_consistency.py
  python3 config/tools/check_std_types_consistency.py --verbose   # 附带解析结果
"""

import argparse
import re
import sys
from pathlib import Path
from typing import Dict, List, Optional, Tuple

ROOT = Path(__file__).resolve().parents[2]

# 校验对象：保留的副本（按需增删；不存在的路径会被自动跳过）
CANDIDATES = [
    ROOT / "include" / "autosar" / "Std_Types.h",
    ROOT / "src" / "bsw" / "os" / "include" / "Std_Types.h",
    ROOT / "src" / "bsw" / "mcal" / "lin" / "include" / "Std_Types.h",
]

COMMENT_RE = re.compile(r"/\*.*?\*/|//.*$", re.DOTALL)
DEFINE_RE = re.compile(r"^\s*#\s*define\s+([A-Za-z_]\w*)\s+(.+?)\s*$")
TYPEDEF_RE = re.compile(r"^\s*typedef\s+([A-Za-z_][\w\s]*?)\s+([A-Za-z_]\w*)\s*;", re.MULTILINE)
STRUCT_RE = re.compile(
    r"typedef\s+struct\s*\w*\s*\{(.*?)\}\s*Std_VersionInfoType\s*;", re.DOTALL
)
FIELD_RE = re.compile(r"^\s*([A-Za-z_]\w*)\s+([A-Za-z_]\w*)\s*(\[[^\]]*\])?\s*;")
STD_RETURN_RE = re.compile(r"^\s*typedef\s+([A-Za-z_]\w*)\s+Std_ReturnType\s*;", re.MULTILINE)
CAST_RE = re.compile(r"\(\s*[A-Za-z_][\w\s\*]*\s*\)")
INT_SUFFIX_RE = re.compile(r"(?i)(?<=[0-9a-f])(u|l)+$")

# C 基本类型位宽（未登记的类型视为位宽未知）
TYPE_WIDTH = {
    "unsigned char": 8,
    "signed char": 8,
    "char": 8,
    "unsigned short": 16,
    "signed short": 16,
    "short": 16,
    "short int": 16,
    "unsigned int": 32,
    "signed int": 32,
    "int": 32,
    "unsigned long long": 64,
    "signed long long": 64,
    "long long": 64,
    "long long int": 64,
    "float": 32,
    "double": 64,
}

# AUTOSAR "least" 类型：必须是"至少 N 位且访问最快"的整型；本仓统一为 32 位 int。
# 历史漂移：LIN 副本曾用 unsigned char/short，与 OS/中央副本的 unsigned int 不一致。
LEAST_TYPES = [
    "uint8_least",
    "uint16_least",
    "uint32_least",
    "sint8_least",
    "sint16_least",
    "sint32_least",
]

# 参与比对的校验项（顺序即打印顺序）
ITEM_LABELS = [
    ("Std_ReturnType", "Std_ReturnType 底层类型"),
    ("E_OK", "E_OK 取值"),
    ("E_NOT_OK", "E_NOT_OK 取值"),
    ("Std_VersionInfoType", "Std_VersionInfoType 字段名/顺序/位宽"),
    ("LEAST_TYPES", "least 整型位宽（uint8_least 等 6 项）"),
    ("STD_ON", "STD_ON 取值"),
    ("STD_OFF", "STD_OFF 取值"),
    ("TRUE", "TRUE 取值"),
    ("FALSE", "FALSE 取值"),
    ("NULL_PTR", "NULL_PTR 取值"),
]


def strip_comments(text: str) -> str:
    """去掉 C 注释，避免注释里的示例代码被当成定义。"""
    return COMMENT_RE.sub("", text)


def normalize_value(expr: str) -> str:
    """把宏取值归一成可比较的语义串（去括号/强转/整型后缀）。"""
    text = expr.strip().rstrip("\\").strip()
    while text.startswith("(") and text.endswith(")") and len(text) > 2:
        inner = text[1:-1].strip()
        # 仅当最外层括号成对包住整个表达式时才剥
        if inner.count("(") == inner.count(")"):
            text = inner
        else:
            break
    if re.fullmatch(r"void\s*\*\s*0[uUlL]*", text):
        return "void*:0"
    text = CAST_RE.sub("", text).strip()
    if text in ("STD_ON", "TRUE"):
        return "1"
    if text in ("STD_OFF", "FALSE"):
        return "0"
    text = INT_SUFFIX_RE.sub("", text)
    if re.fullmatch(r"[+-]?(0[xX][0-9a-fA-F]+|\d+)", text):
        return str(int(text, 0))
    return text


def resolve_base(name: str, typedefs: Dict[str, str], depth: int = 0) -> str:
    """把 typedef 名字解析到最底层的 C 基本类型写法。"""
    base = typedefs.get(name)
    if base is None or depth > 8:
        return name
    base = re.sub(r"\s+", " ", base.strip())
    base = re.sub(r"\bconst\b|\bvolatile\b", "", base).strip()
    base = re.sub(r"\s+", " ", base)
    if base in TYPE_WIDTH or base.endswith("*"):
        return base
    return resolve_base(base, typedefs, depth + 1)


def collect_defines(code: str) -> Dict[str, List[str]]:
    """收集 `#define NAME value`（同名可能在 #if/#else 分支里出现多次）。"""
    found: Dict[str, List[str]] = {}
    for line in code.splitlines():
        match = DEFINE_RE.match(line)
        if not match:
            continue
        found.setdefault(match.group(1), []).append(match.group(2).strip())
    return found


def parse_file(path: Path) -> Dict[str, object]:
    """解析一份 Std_Types.h，返回各校验项的归一结果。"""
    code = strip_comments(path.read_text(encoding="utf-8", errors="ignore"))
    typedefs: Dict[str, str] = {}
    for match in TYPEDEF_RE.finditer(code):
        typedefs[match.group(2)] = match.group(1)

    items: Dict[str, object] = {}

    # ── Std_ReturnType 底层类型 ──
    ret_match = STD_RETURN_RE.search(code)
    if ret_match:
        base = resolve_base(ret_match.group(1), typedefs)
        items["Std_ReturnType"] = (base, TYPE_WIDTH.get(base))

    # ── 宏取值 ──
    defines = collect_defines(code)
    for name in ("E_OK", "E_NOT_OK", "STD_ON", "STD_OFF", "TRUE", "FALSE", "NULL_PTR"):
        if name not in defines:
            continue
        norms = sorted({normalize_value(raw) for raw in defines[name]})
        # 同一文件内多个分支给出不同语义时，用 "a|b" 标记自身不一致
        items[name] = norms[0] if len(norms) == 1 else "|".join(norms)

    # ── Std_VersionInfoType 字段名/顺序/位宽 ──
    struct_match = STRUCT_RE.search(code)
    if struct_match:
        fields: List[Tuple[str, str, Optional[int]]] = []
        for line in struct_match.group(1).splitlines():
            field = FIELD_RE.match(line)
            if not field:
                continue
            base = resolve_base(field.group(1), typedefs)
            fields.append((field.group(2), base, TYPE_WIDTH.get(base)))
        items["Std_VersionInfoType"] = tuple(fields)

    # ── least 整型位宽 ──
    least: List[Tuple[str, str, Optional[int]]] = []
    for name in LEAST_TYPES:
        if name not in typedefs:
            continue
        base = resolve_base(name, typedefs)
        least.append((name, base, TYPE_WIDTH.get(base)))
    if least:
        items["LEAST_TYPES"] = tuple(least)

    return items


def describe(item_key: str, value: object) -> str:
    """把一个校验项的解析结果渲染成单行文本，便于差异对照。"""
    if item_key == "Std_VersionInfoType":
        return " ".join(f"{n}:{b}({w}bit)" for n, b, w in value)  # type: ignore[misc]
    if item_key == "LEAST_TYPES":
        return " ".join(f"{n}:{b}({w}bit)" for n, b, w in value)  # type: ignore[misc]
    if item_key == "Std_ReturnType":
        base, width = value  # type: ignore[misc]
        return f"{base} ({width}bit)"
    return str(value)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verbose", action="store_true", help="打印逐项解析结果")
    args = parser.parse_args()

    files = [path for path in CANDIDATES if path.is_file()]
    if len(files) < 2:
        print("[ENV-ERROR] 有效副本不足 2 份，无法做一致性比对：")
        for path in CANDIDATES:
            mark = "存在" if path.is_file() else "缺失"
            print(f"  - {path.relative_to(ROOT)} : {mark}")
        return 2

    parsed = {path: parse_file(path) for path in files}

    if args.verbose:
        for path, items in parsed.items():
            print(f"--- {path.relative_to(ROOT)} ---")
            for key, label in ITEM_LABELS:
                if key in items:
                    print(f"  {label}: {describe(key, items[key])}")
        print()

    failures = 0
    for key, label in ITEM_LABELS:
        present = {path: items[key] for path, items in parsed.items() if key in items}
        missing = [path for path in files if path not in present]
        if missing:
            failures += 1
            print(f"[缺失] {label}")
            for path in missing:
                print(f"  - {path.relative_to(ROOT)} 未定义")
            for path, value in present.items():
                print(f"  * {path.relative_to(ROOT)}: {describe(key, value)}")
            continue
        distinct = {describe(key, value) for value in present.values()}
        if len(distinct) > 1:
            failures += 1
            print(f"[不一致] {label}")
            for path, value in present.items():
                print(f"  - {path.relative_to(ROOT)}: {describe(key, value)}")

    total_items = len(ITEM_LABELS)
    if failures:
        print(f"\nStd_Types.h 副本语义漂移：{failures}/{total_items} 项不通过"
              f"（比对 {len(files)} 份副本）")
        return 1

    print(f"{len(files)} 份副本语义一致（{total_items} 项）：")
    for path in files:
        print(f"  - {path.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
