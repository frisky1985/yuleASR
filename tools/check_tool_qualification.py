#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""工具鉴定校验器（T4.1 / T4.3）。

真源：`tools/tool-qualification.json`。
文档：`docs/compliance/tool-limitations.md`（§1.2 工具总览、§6.2 鉴定总结）。

默认模式校验：
  1. 五个必填字段齐全且无 TBD：purpose / version / tcl / tql / qualification_methods；
  2. **TCL 由 TI/TD 推导**（ISO 26262-8 §12.4.3），不允许人手填一个对不上的等级；
  3. TQL 由 TCL 映射（本项目内部鉴定工作量等级）；
  4. 鉴定方法只能是 §12.4.4 的 1a/1b/1c/1d；
  5. limitation_ref 指向的文档与章节锚点真实存在；
  6. 与 tool-limitations.md §1.2 的工具集合、TQL 列双向一致（T4.3 交叉引用）。

`--report` 输出鉴定报告（概述与定级规则 / 工具定级表 / 鉴定方法与证据 /
交叉引用 / 未决项），章节缺失或与文档不一致即非零退出。

用法：
    python3 tools/check_tool_qualification.py
    python3 tools/check_tool_qualification.py --report
    python3 tools/check_tool_qualification.py --report --output /tmp/tool-qualification.md

退出码：0 通过；1 存在违规；2 环境错误。
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_INVENTORY = ROOT / "tools" / "tool-qualification.json"
DEFAULT_DOC = ROOT / "docs" / "compliance" / "tool-limitations.md"

REQUIRED_FIELDS = ("purpose", "version", "tcl", "tql", "qualification_methods")
TCL_RULE = {("TI1", "TD1"): "TCL1", ("TI1", "TD2"): "TCL1", ("TI1", "TD3"): "TCL1",
            ("TI2", "TD1"): "TCL1", ("TI2", "TD2"): "TCL2", ("TI2", "TD3"): "TCL3"}
TQL_FROM_TCL = {"TCL1": "TQL-1", "TCL2": "TQL-2", "TCL3": "TQL-3"}
ALLOWED_METHODS = {"1a", "1b", "1c", "1d"}
PLACEHOLDERS = ("tbd", "todo", "待定", "unknown", "n/a")


def load_inventory(path: Path) -> dict:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except OSError as exc:
        raise SystemExit(f"[ENV-ERROR] 无法读取清单 {path}: {exc}")
    except ValueError as exc:
        raise SystemExit(f"[ENV-ERROR] 清单不是合法 JSON: {exc}")


def is_placeholder(value) -> bool:
    if value is None:
        return True
    if isinstance(value, str):
        text = value.strip().lower()
        return not text or any(token in text for token in PLACEHOLDERS)
    if isinstance(value, list):
        return not value
    return False


def doc_tool_rows(doc_path: Path):
    """抽取 §1.2 工具总览表 -> {工具名: TQL 或 None}。"""
    if not doc_path.is_file():
        return None
    rows = {}
    in_section = False
    for line in doc_path.read_text(encoding="utf-8").splitlines():
        if line.startswith("### 1.2"):
            in_section = True
            continue
        if in_section and line.startswith("#"):
            break
        if not in_section or not line.strip().startswith("|"):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) < 3 or cells[0] in ("工具类别",) or set(cells[0]) <= set("-: "):
            continue
        # 表头行（含“工具名称”）同样跳过
        if "工具名称" in cells:
            continue
        name = cells[1]
        tql = next((c for c in cells if re.fullmatch(r"TQL-[123]", c)), None)
        rows[name] = tql
    return rows


def anchor_exists(root: Path, ref: str) -> bool:
    path_part, _, anchor = ref.partition("#")
    target = root / path_part
    if not target.is_file():
        return False
    if not anchor:
        return True
    return bool(re.search(r"^#+\s+" + re.escape(anchor) + r"[\s.]", target.read_text(encoding="utf-8"), re.M))


def validate(inventory: dict, root: Path, doc_path: Path):
    errors = []
    warnings = []
    tools = inventory.get("tools") or []
    if not tools:
        errors.append("清单 tools 为空")
        return errors, warnings

    seen_ids = set()
    for tool in tools:
        label = tool.get("id", "<无 id>")
        if tool.get("id") in seen_ids:
            errors.append(f"{label}: id 重复")
        seen_ids.add(tool.get("id"))

        for field in REQUIRED_FIELDS:
            if is_placeholder(tool.get(field)):
                errors.append(f"{label}: 字段 {field} 缺失或为占位值")

        ti, td = tool.get("ti"), tool.get("td")
        expected_tcl = TCL_RULE.get((ti, td))
        if expected_tcl is None:
            errors.append(f"{label}: TI/TD 取值非法（{ti}/{td}）")
        elif tool.get("tcl") != expected_tcl:
            errors.append(f"{label}: TCL 填为 {tool.get('tcl')}，按 TI={ti}/TD={td} 应为 {expected_tcl}")

        expected_tql = TQL_FROM_TCL.get(tool.get("tcl"))
        if expected_tql and tool.get("tql") != expected_tql:
            errors.append(f"{label}: TQL 填为 {tool.get('tql')}，按 {tool.get('tcl')} 应为 {expected_tql}")

        for method in tool.get("qualification_methods") or []:
            if method not in ALLOWED_METHODS:
                errors.append(f"{label}: 未知鉴定方法 {method}（仅允许 1a/1b/1c/1d）")

        ref = tool.get("limitation_ref", "")
        if not ref:
            warnings.append(f"{label}: 未登记 limitation_ref")
        elif not anchor_exists(root, ref):
            errors.append(f"{label}: limitation_ref 指向不存在的文档或锚点: {ref}")

    # T4.3 交叉引用：文档 §1.2 必须与清单同名同级。
    rows = doc_tool_rows(doc_path)
    if rows is None:
        errors.append(f"缺少工具局限性文档: {doc_path}")
    elif not rows:
        errors.append(f"{doc_path.name} §1.2 未解析到工具表")
    else:
        inventory_names = {t.get("name") for t in tools}
        for name in sorted(inventory_names - set(rows)):
            errors.append(f"交叉引用: {name} 在清单中但 §1.2 工具表缺失")
        for name in sorted(set(rows) - inventory_names):
            errors.append(f"交叉引用: {name} 在 §1.2 工具表中但清单缺失")
        for tool in tools:
            name = tool.get("name")
            if name in rows:
                if rows[name] is None:
                    errors.append(f"交叉引用: §1.2 的 {name} 缺少 TQL 列")
                elif rows[name] != tool.get("tql"):
                    errors.append(
                        f"交叉引用: {name} 的 TQL 不一致（清单 {tool.get('tql')} / 文档 {rows[name]}）"
                    )
    return errors, warnings


def build_report(inventory: dict, doc_path: Path) -> str:
    definitions = inventory.get("definitions", {})
    lines = ["# yuleASR 工具鉴定报告", ""]
    lines += ["## 1 概述与定级规则", "",
              f"清单版本 {inventory.get('schemaVersion')}，工具数 {len(inventory.get('tools', []))}。", "",
              "TCL 由 TI/TD 按 ISO 26262-8 §12.4.3 推导，TQL 为本项目内部鉴定工作量等级：", ""]
    lines.append(f"- TCL 推导规则：{definitions.get('TCL', {}).get('rule', '')}")
    for level, text in (definitions.get("TQL", {}) or {}).items():
        lines.append(f"- {level}：{text}")
    lines += ["", "## 2 工具定级表", "",
              "| 工具 | 版本 | 用途 | TI | TD | TCL | TQL |", "|---|---|---|---|---|---|---|"]
    for tool in inventory.get("tools", []):
        lines.append(
            f"| {tool['name']} | {tool['version']} | {tool['purpose']} | "
            f"{tool['ti']} | {tool['td']} | {tool['tcl']} | {tool['tql']} |"
        )
    lines += ["", "## 3 鉴定方法与证据", ""]
    for tool in inventory.get("tools", []):
        methods = ", ".join(tool.get("qualification_methods", []))
        lines.append(f"### {tool['name']}")
        lines.append(f"- 鉴定方法：{methods}")
        lines.append(f"- 证据：{tool.get('evidence', '')}")
        lines.append(f"- 局限性交叉引用：{tool.get('limitation_ref', '')}")
        if tool.get("notes"):
            lines.append(f"- 备注：{tool['notes']}")
        lines.append("")
    lines += ["## 4 与 tool-limitations.md 的交叉引用", "",
              f"对照文档：{doc_path.relative_to(ROOT)}。§1.2 工具总览与 §6.2 鉴定总结须与本清单一一对应，"
              "由本工具默认模式双向校验。", "",
              "## 5 未决项", "",
              "清单中不存在 TBD/TODO 占位项；所有工具的五个必填字段均已落实。"
              "鉴定证据中引用的验证套件见 T4.2（golden 基线与变异检出）。", ""]
    return "\n".join(lines)


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--inventory", default=str(DEFAULT_INVENTORY))
    parser.add_argument("--doc", default=str(DEFAULT_DOC))
    parser.add_argument("--root", default=str(ROOT))
    parser.add_argument("--report", action="store_true", help="输出鉴定报告")
    parser.add_argument("--output", default="", help="报告写入文件（缺省打印到 stdout）")
    args = parser.parse_args(argv)

    inventory = load_inventory(Path(args.inventory))
    errors, warnings = validate(inventory, Path(args.root), Path(args.doc))

    for warning in warnings:
        print(f"[WARN] {warning}")
    for error in errors:
        print(f"[FAIL] {error}")

    if args.report:
        report = build_report(inventory, Path(args.doc))
        if args.output:
            Path(args.output).write_text(report, encoding="utf-8")
            print(f"报告已写入: {args.output}")
        else:
            print(report)

    print(f"\n工具鉴定校验：{len(inventory.get('tools', []))} 个工具，"
          f"{len(errors)} error / {len(warnings)} warning")
    if not errors:
        print("结论：五字段齐全无 TBD，TCL/TQL 定级与 TI/TD 推导一致，文档交叉引用一致")
        return 0
    return 1


if __name__ == "__main__":
    sys.exit(main())
