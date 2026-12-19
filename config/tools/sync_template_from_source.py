#!/usr/bin/env python3
"""按"源码头 = 生成头"目标自动补全 Jinja 模板（Loop 25）。

做法：以契约 defaultsSource（编译真正使用的头）为蓝本生成模板，
只对契约声明过的宏做 Jinja 替换，其余内容逐字保留。

替换规则：
  - 布尔宏（STD_ON/STD_OFF）→ {% if module.<key> | default(...) %}STD_ON{% else %}STD_OFF{% endif %}
  - 十进制整型宏（含 U/L 后缀与括号）→ {{ module.<key> | default(<值>) }}
  - 字符串宏 → {{ module.<key> | default('<值>') }}
  - 工程配置中的取值与源码头不一致时，该宏保持静态（保证产物逐字节相同），并记录到 --report

用法：
  python3 config/tools/sync_template_from_source.py --modules CanIf,PduR
  python3 config/tools/sync_template_from_source.py --all --report /tmp/sync-report.txt
"""

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEFINE_TMPL = re.compile(r"^(\s*#\s*define\s+{name}\s+)(.+?)\s*$")
TRAILING_COMMENT_RE = re.compile(r"/\*.*?\*/|//.*$")
INT_RE = re.compile(r"^(\()?([0-9]+)([uUlL]*)(\))?$")


def module_section(config, module):
    for key, section in config.get("modules", {}).items():
        if isinstance(section, dict) and section.get("name") == module:
            return section
    section = config.get("modules", {}).get(module)
    return section if isinstance(section, dict) else {}


def resolve(section, dotted):
    node = section
    for part in dotted.split("."):
        if not isinstance(node, dict) or part not in node:
            return None
        node = node[part]
    return node


def render_replacement(raw, key, project_value, notes, macro):
    text = raw.strip()
    if text.upper() in ("STD_ON", "STD_OFF"):
        default = text.upper() == "STD_ON"
        if project_value is not None and not isinstance(project_value, bool):
            notes.append(f"{macro}: 工程取值非布尔，保持静态")
            return None
        if isinstance(project_value, bool) and project_value != default:
            notes.append(f"{macro}: 工程取值 {project_value} 与源码头 {default} 不一致，保持静态")
            return None
        flag = "true" if default else "false"
        return (
            "{% if module." + key + " | default(" + flag + ") %}STD_ON{% else %}STD_OFF{% endif %}"
        )

    match = INT_RE.match(text)
    if match:
        value = int(match.group(2))
        if project_value is not None:
            if not isinstance(project_value, int) or isinstance(project_value, bool):
                notes.append(f"{macro}: 工程取值非整型，保持静态")
                return None
            if project_value != value:
                notes.append(f"{macro}: 工程取值 {project_value} 与源码头 {value} 不一致，保持静态")
                return None
        prefix = "(" if match.group(1) else ""
        suffix = match.group(3) + (")" if match.group(4) else "")
        return prefix + "{{ module." + key + " | default(" + str(value) + ") }}" + suffix

    if text.startswith('"') and text.endswith('"') and len(text) >= 2:
        literal = text[1:-1]
        if project_value is not None and project_value != literal:
            notes.append(f"{macro}: 工程取值 {project_value!r} 与源码头 {literal!r} 不一致，保持静态")
            return None
        return "{{ module." + key + " | default('" + literal + "') }}"

    return None


def sync_contract(contract, config, notes):
    source = contract.get("defaultsSource")
    artifacts = [a for a in contract.get("artifacts", []) if a.get("kind") == "header"]
    if not source or not artifacts:
        return None
    src_path = ROOT / source
    if not src_path.is_file():
        return None
    section = module_section(config, contract["module"])

    macros = {}
    for parameter in contract.get("parameters", []):
        macro = parameter.get("macro")
        if macro:
            macros[macro] = parameter["key"]

    lines = src_path.read_text(encoding="utf-8").splitlines(keepends=True)
    replaced = 0
    out = []
    for line in lines:
        stripped = TRAILING_COMMENT_RE.sub("", line).rstrip("\n")
        matched = False
        if stripped.lstrip().startswith("#"):
            for macro, key in macros.items():
                match = re.match(
                    r"^(\s*#\s*define\s+" + re.escape(macro) + r"\s+)(.+?)\s*$", stripped
                )
                if not match:
                    continue
                replacement = render_replacement(
                    match.group(2), key, resolve(section, key), notes, macro
                )
                if replacement is None:
                    continue
                newline = match.group(1) + replacement + "\n"
                # 保留原行尾注释
                comment_match = TRAILING_COMMENT_RE.search(line)
                if comment_match:
                    newline = match.group(1) + replacement + " " + comment_match.group(0).strip() + "\n"
                out.append(newline)
                replaced += 1
                matched = True
                break
        if not matched:
            out.append(line)

    artifact = Path(artifacts[0]["path"]).name
    template_path = ROOT / "config" / "templates" / (artifact + ".j2")
    template_path.write_text("".join(out), encoding="utf-8")
    return contract["module"], str(template_path.relative_to(ROOT)), replaced


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--modules", default="")
    parser.add_argument("--all", action="store_true")
    parser.add_argument("--skip", default="Os,J1939Nm", help="已手工对齐的模块，默认跳过")
    parser.add_argument("--report", default="")
    args = parser.parse_args()

    config = json.loads((ROOT / "config" / "bsw_config.json").read_text(encoding="utf-8"))
    wanted = {m for m in args.modules.split(",") if m}
    skip = {m for m in args.skip.split(",") if m}
    notes = []
    done = []
    for path in sorted((ROOT / "config" / "contracts").glob("*.contract.json")):
        contract = json.loads(path.read_text(encoding="utf-8"))
        module = contract["module"]
        if module in skip:
            continue
        if wanted and module not in wanted:
            continue
        if not wanted and not args.all:
            continue
        result = sync_contract(contract, config, notes)
        if result:
            done.append(result)

    for module, template, replaced in done:
        print(f"{module:12s} -> {template}  替换宏 {replaced}")
    print(f"\n共同步 {len(done)} 个模块；保持静态的宏 {len(notes)} 处")
    if args.report:
        Path(args.report).write_text("\n".join(notes) + "\n", encoding="utf-8")
        print(f"静态保持清单：{args.report}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
