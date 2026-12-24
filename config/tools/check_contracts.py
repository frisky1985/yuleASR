#!/usr/bin/env python3
"""模块配置契约校验器（M1）。

校验三件事：
  1. 每份 *.contract.json 符合 module-contract.schema.json（内置最小 JSON Schema 子集）。
  2. 契约内部一致：module 与文件名一致、参数 key 不重复。
  3. 默认值与手写配置头（defaultsSource）中的宏一致，防止契约与实现漂移。

用法：
  python3 config/tools/check_contracts.py [--contracts-dir DIR] [--root DIR] [--json]

退出码：0 通过（可含 warning）；1 存在 error；2 用法/环境错误。
"""

import argparse
import json
import re
import sys
from pathlib import Path

DEFINE_RE = re.compile(r"^\s*#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+(.+?)\s*$")
TRAILING_COMMENT_RE = re.compile(r"/\*.*?\*/|//.*$")
INT_RE = re.compile(r"^[+-]?(0[xX][0-9a-fA-F]+|\d+)$")
INT_SUFFIX_RE = re.compile(r"(?i)(u|l)+$")


class Issue:
    def __init__(self, severity, code, contract, path, message):
        self.severity = severity
        self.code = code
        self.contract = contract
        self.path = path
        self.message = message

    def as_dict(self):
        return {
            "severity": self.severity,
            "code": self.code,
            "contract": self.contract,
            "path": self.path,
            "message": self.message,
        }

    def render(self):
        prefix = "ERROR" if self.severity == "error" else "WARN "
        return f"[{prefix}] {self.contract}:{self.path or '<root>'}: {self.message} ({self.code})"


# ---------------------------------------------------------------------------
# 最小 JSON Schema 子集校验：type/required/additionalProperties/properties/
# enum/const/pattern/minItems/items/min/max/$ref
# ---------------------------------------------------------------------------

def resolve_ref(schema, ref):
    if not ref.startswith("#/"):
        raise ValueError(f"不支持的 $ref: {ref}")
    node = schema
    for part in ref[2:].split("/"):
        node = node[part]
    return node


def type_matches(value, expected):
    if expected == "object":
        return isinstance(value, dict)
    if expected == "array":
        return isinstance(value, list)
    if expected == "string":
        return isinstance(value, str)
    if expected == "number":
        return isinstance(value, (int, float)) and not isinstance(value, bool)
    if expected == "integer":
        return isinstance(value, int) and not isinstance(value, bool)
    if expected == "boolean":
        return isinstance(value, bool)
    if expected == "null":
        return value is None
    return True


def validate_node(value, spec, schema, path, add):
    if "$ref" in spec:
        validate_node(value, resolve_ref(schema, spec["$ref"]), schema, path, add)
        return

    expected = spec.get("type")
    if expected and not type_matches(value, expected):
        add("error", "E_TYPE", path, f"类型应为 {expected}，实际为 {type(value).__name__}")
        return

    if "const" in spec and value != spec["const"]:
        add("error", "E_CONST", path, f"值必须为 {spec['const']!r}，实际为 {value!r}")

    if "enum" in spec and value not in spec["enum"]:
        add("error", "E_ENUM", path, f"值 {value!r} 不在允许集合 {spec['enum']}")

    if "pattern" in spec and isinstance(value, str) and not re.search(spec["pattern"], value):
        add("error", "E_PATTERN", path, f"值 {value!r} 不匹配 {spec['pattern']}")

    if "min" in spec and isinstance(value, (int, float)) and value < spec["min"]:
        add("error", "E_RANGE", path, f"值 {value} 小于最小值 {spec['min']}")
    if "max" in spec and isinstance(value, (int, float)) and value > spec["max"]:
        add("error", "E_RANGE", path, f"值 {value} 大于最大值 {spec['max']}")

    if isinstance(value, dict):
        properties = spec.get("properties", {})
        for name in spec.get("required", []):
            if name not in value:
                add("error", "E_REQUIRED", path, f"缺少必填字段 {name}")
        if spec.get("additionalProperties") is False:
            for name in value:
                if name not in properties:
                    add("error", "E_UNKNOWN_FIELD", path, f"未知字段 {name}")
        for name, subspec in properties.items():
            if name in value:
                validate_node(value[name], subspec, schema, f"{path}.{name}" if path else name, add)

    if isinstance(value, list):
        if "minItems" in spec and len(value) < spec["minItems"]:
            add("error", "E_MIN_ITEMS", path, f"至少需要 {spec['minItems']} 项")
        item_spec = spec.get("items")
        if isinstance(item_spec, dict):
            for index, item in enumerate(value):
                validate_node(item, item_spec, schema, f"{path}[{index}]", add)


# ---------------------------------------------------------------------------
# 宏解析与值归一化
# ---------------------------------------------------------------------------

def parse_defines(header_path):
    """解析宏定义；同名宏出现多次时保留首个定义（对应 #if 的生效分支）。"""
    defines = {}
    duplicates = {}
    for line in header_path.read_text(encoding="utf-8").splitlines():
        line = TRAILING_COMMENT_RE.sub("", line)
        match = DEFINE_RE.match(line)
        if not match:
            continue
        name, raw = match.group(1), match.group(2).strip()
        if raw.startswith("(") or raw:
            if name in defines and defines[name] != raw:
                duplicates.setdefault(name, [defines[name]]).append(raw)
                continue
            defines.setdefault(name, raw)
    return defines, duplicates


def normalize_scalar(raw):
    text = raw.strip()
    while text.startswith("(") and text.endswith(")"):
        text = text[1:-1].strip()
    lowered = text.lower()
    if lowered in ("std_on", "true"):
        return True
    if lowered in ("std_off", "false"):
        return False
    # 仅对数字字面量剥离 U/L 后缀，避免误伤以 L 结尾的标识符
    if re.match(r"^[+-]?(0[xX][0-9a-fA-F]+|\d+)[uUlL]+$", text):
        text = INT_SUFFIX_RE.sub("", text).strip()
    if INT_RE.match(text):
        return int(text, 0)
    return text.strip('"')


def values_equal(expected, actual):
    if isinstance(expected, bool):
        return isinstance(actual, bool) and expected == actual
    if isinstance(expected, int) and not isinstance(expected, bool):
        return isinstance(actual, int) and not isinstance(actual, bool) and expected == actual
    if isinstance(expected, float):
        return isinstance(actual, (int, float)) and actual == expected
    return str(expected) == str(actual)


def check_parameter_list(parameters, field, add):
    seen = set()
    for index, parameter in enumerate(parameters):
        subfield = f"{field}[{index}]"
        key = parameter["key"]
        if key in seen:
            add("error", "E_DUPLICATE_KEY", subfield, f"参数 key 重复: {key}")
        seen.add(key)
        if parameter["type"] == "enum" and "values" not in parameter:
            add("error", "E_ENUM_VALUES", subfield, "type=enum 时必须提供 values")
        if parameter["type"] == "array" and "items" not in parameter:
            add("error", "E_ARRAY_ITEMS", subfield, "type=array 时必须提供 items")


def collect_container_names(containers, names):
    for container in containers:
        names.add(container["name"])
        collect_container_names(container.get("containers", []), names)


# ---------------------------------------------------------------------------
# 变体元模型（T3.1）：模块级 variant 必须在枚举内；参数级 variant 缺省继承
# 模块级，且不得比模块级更宽（pre-compile < link-time < post-build）。
# ---------------------------------------------------------------------------
VARIANT_ORDER = ("pre-compile", "link-time", "post-build")


def check_variants(contract, add):
    """校验模块级/参数级 variant 的取值与单调性。"""
    module_variant = contract.get("variant")
    if module_variant not in VARIANT_ORDER:
        add("error", "E_VARIANT_MODULE", "variant", f"未知模块变体: {module_variant!r}")
        return

    module_rank = VARIANT_ORDER.index(module_variant)

    def check_parameter_list_variant(parameters, field):
        for index, parameter in enumerate(parameters):
            parameter_variant = parameter.get("variant")
            if parameter_variant is None:
                continue
            subfield = f"{field}[{index}].variant"
            if parameter_variant not in VARIANT_ORDER:
                add("error", "E_VARIANT_PARAM", subfield, f"未知参数变体: {parameter_variant!r}")
                continue
            if VARIANT_ORDER.index(parameter_variant) > module_rank:
                add(
                    "error",
                    "E_VARIANT_WIDER",
                    subfield,
                    f"参数变体 {parameter_variant} 比模块变体 {module_variant} 更宽",
                )

    def walk_containers(containers, field):
        for index, container in enumerate(containers):
            subfield = f"{field}[{index}].parameters"
            check_parameter_list_variant(container.get("parameters", []), subfield)
            walk_containers(container.get("containers", []), f"{field}[{index}].containers")

    check_parameter_list_variant(contract.get("parameters", []), "parameters")
    walk_containers(contract.get("containers", []), "containers")


def check_container_tree(containers, field, add, all_names=None):
    """容器树校验：同级 key/name 唯一；容器内参数只做结构校验。

    容器不产生宏（对应 ECUC 配置对象），因此容器参数不参与 defaultsSource 的
    默认值漂移比对——手写配置头里没有容器实例。
    """
    seen_keys = set()
    seen_names = set()
    for index, container in enumerate(containers):
        subfield = f"{field}[{index}]"
        key = container["key"]
        name = container["name"]
        if key in seen_keys:
            add("error", "E_DUPLICATE_CONTAINER", subfield, f"同级容器 key 重复: {key}")
        if name in seen_names:
            add("error", "E_DUPLICATE_CONTAINER", subfield, f"同级容器 name 重复: {name}")
        seen_keys.add(key)
        seen_names.add(name)

        for parameter_index, parameter in enumerate(container["parameters"]):
            if "macro" in parameter:
                add(
                    "warning",
                    "W_CONTAINER_MACRO_IGNORED",
                    f"{subfield}.parameters[{parameter_index}].macro",
                    f"容器参数 {parameter['key']} 的 macro 不参与生成",
                )
        if "choice" in container and not isinstance(container["choice"], bool):
            add("error", "E_CHOICE_TYPE", f"{subfield}.choice", "choice 必须是布尔值")

        parameter_keys = {parameter["key"] for parameter in container["parameters"]}
        for unique_index, unique_key in enumerate(container.get("unique", [])):
            if unique_key not in parameter_keys:
                add(
                    "error",
                    "E_UNIQUE_REF",
                    f"{subfield}.unique[{unique_index}]",
                    f"unique 引用了容器内不存在的参数 {unique_key}",
                )

        seen_refs = set()
        for ref_index, reference in enumerate(container.get("references", [])):
            ref_field = f"{subfield}.references[{ref_index}]"
            key = reference["key"]
            if key in seen_refs:
                add("error", "E_DUPLICATE_REFERENCE", ref_field, f"引用 key 重复: {key}")
            seen_refs.add(key)
            if all_names is not None and reference["target"] not in all_names:
                add(
                    "error",
                    "E_REFERENCE_TARGET",
                    f"{ref_field}.target",
                    f"引用了未声明的容器 {reference['target']}",
                )

        check_parameter_list(container["parameters"], f"{subfield}.parameters", add)
        check_container_tree(container.get("containers", []), f"{subfield}.containers", add, all_names)


def _is_number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def check_constraints(parameters, add):
    """参数间约束：引用必须存在，且默认值必须满足关系式。

    只对默认值求解（契约是静态声明），因此能拦下"默认配置本身自相矛盾"。
    """
    defaults = {parameter["key"]: parameter.get("default") for parameter in parameters}
    for index, parameter in enumerate(parameters):
        for constraint_index, constraint in enumerate(parameter.get("constraints", [])):
            field = f"parameters[{index}].constraints[{constraint_index}]"
            op = constraint["op"]
            own = parameter.get("default")
            if op == "sum_equals":
                refs = constraint.get("refs", [])
                missing = [ref for ref in refs if ref not in defaults]
                for ref in missing:
                    add("error", "E_CONSTRAINT_REF", field, f"引用了不存在的参数 {ref}")
                if missing:
                    continue
                if not all(_is_number(defaults[ref]) for ref in refs) or not _is_number(own):
                    add("error", "E_CONSTRAINT_TYPE", field, "sum_equals 只支持数值参数")
                    continue
                total = sum(defaults[ref] for ref in refs)
                if own != total:
                    add(
                        "error",
                        "E_CONSTRAINT_VIOLATED",
                        field,
                        f"{parameter['key']}={own} 应等于 {'+'.join(refs)}={total}",
                    )
                continue

            if "ref" in constraint:
                ref = constraint["ref"]
                if ref not in defaults:
                    add("error", "E_CONSTRAINT_REF", field, f"引用了不存在的参数 {ref}")
                    continue
                right = defaults[ref]
                label = ref
            elif "value" in constraint:
                right = constraint["value"]
                label = repr(right)
            else:
                add("error", "E_CONSTRAINT_ARG", field, f"{op} 需要 ref 或 value")
                continue

            if op == "multiple_of":
                if not (_is_number(own) and _is_number(right)):
                    add("error", "E_CONSTRAINT_TYPE", field, "multiple_of 只支持数值参数")
                    continue
                if right == 0:
                    add("error", "E_CONSTRAINT_ARG", field, "multiple_of 的右值不能为 0")
                    continue
                if own % right != 0:
                    add(
                        "error",
                        "E_CONSTRAINT_VIOLATED",
                        field,
                        f"{parameter['key']}={own} 不是 {label}={right} 的整数倍",
                    )
                continue

            if not (_is_number(own) and _is_number(right)):
                add("error", "E_CONSTRAINT_TYPE", field, f"{op} 只支持数值参数")
                continue
            satisfied = {
                "lt": own < right,
                "le": own <= right,
                "gt": own > right,
                "ge": own >= right,
                "ne": own != right,
                "eq": own == right,
            }[op]
            if not satisfied:
                add(
                    "error",
                    "E_CONSTRAINT_VIOLATED",
                    field,
                    f"{parameter['key']}={own} 不满足 {op} {label}={right}",
                )


def check_bitfields(parameters, add):
    """位域聚合：单个位段不得越界，同组位段不得重叠，组内应连续覆盖。"""
    groups = {}
    for index, parameter in enumerate(parameters):
        bitfield = parameter.get("bitfield")
        if not bitfield:
            continue
        field = f"parameters[{index}].bitfield"
        own = parameter.get("default")
        width = bitfield["width"]
        if not isinstance(own, int) or isinstance(own, bool):
            add("error", "E_BITFIELD_TYPE", field, f"{parameter['key']} 的默认值必须是整数")
            continue
        if own < 0 or own >= (1 << width):
            add(
                "error",
                "E_BITFIELD_RANGE",
                field,
                f"{parameter['key']}={own} 超出 {width} 位表示范围 0..{(1 << width) - 1}",
            )
        groups.setdefault(bitfield["group"], []).append((parameter, bitfield, field))

    for group, members in groups.items():
        occupied = {}
        for parameter, bitfield, field in members:
            start, width = bitfield["offset"], bitfield["width"]
            for bit in range(start, start + width):
                if bit in occupied:
                    add(
                        "error",
                        "E_BITFIELD_OVERLAP",
                        field,
                        f"位 {bit} 与 {occupied[bit]} 重叠（组 {group}）",
                    )
                occupied[bit] = parameter["key"]
        if occupied:
            top = max(occupied)
            gaps = [bit for bit in range(top + 1) if bit not in occupied]
            if gaps:
                add(
                    "warning",
                    "W_BITFIELD_GAP",
                    f"bitfield:{group}",
                    f"位段未连续覆盖：缺失位 {gaps[:8]}{'...' if len(gaps) > 8 else ''}",
                )


def check_contract(path, schema, root, issues):
    name = path.name

    def add(severity, code, field, message):
        issues.append(Issue(severity, code, name, field, message))

    try:
        contract = json.loads(path.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        add("error", "E_JSON", "", f"JSON 解析失败: {exc}")
        return

    validate_node(contract, schema, schema, "", add)
    if any(issue.severity == "error" for issue in issues if issue.contract == name):
        return

    if contract["module"] != path.name.split(".")[0]:
        add("error", "E_MODULE_NAME", "module", f"module={contract['module']} 与文件名不一致")

    check_parameter_list(contract["parameters"], "parameters", add)
    check_variants(contract, add)
    check_constraints(contract["parameters"], add)
    check_bitfields(contract["parameters"], add)
    container_names = set()
    collect_container_names(contract.get("containers", []), container_names)
    check_container_tree(contract.get("containers", []), "containers", add, container_names)

    source = contract.get("defaultsSource")
    if not source:
        return
    header_path = root / source
    if not header_path.is_file():
        add("error", "E_SOURCE_MISSING", "defaultsSource", f"找不到手写配置头: {source}")
        return

    defines, duplicates = parse_defines(header_path)
    for name, values in sorted(duplicates.items()):
        add(
            "warning",
            "W_MULTIDEF_MACRO",
            "defaultsSource",
            f"{name} 在 {source} 中有多个定义 {values}，仅比对首个定义",
        )
    for index, parameter in enumerate(contract["parameters"]):
        macro = parameter.get("macro")
        if not macro:
            continue
        field = f"parameters[{index}].macro"
        if macro not in defines:
            add("error", "E_MACRO_MISSING", field, f"{source} 中缺少宏 {macro}")
            continue
        if parameter["type"] == "array":
            continue
        actual = normalize_scalar(defines[macro])
        if not values_equal(parameter["default"], actual):
            add(
                "error",
                "E_DEFAULT_DRIFT",
                field,
                f"{macro} 默认值漂移：契约={parameter['default']!r}，{source}={actual!r}",
            )


def main():
    parser = argparse.ArgumentParser(description="校验 yuleASR 模块配置契约")
    parser.add_argument(
        "--contracts-dir",
        default=str(Path(__file__).resolve().parents[1] / "contracts"),
        help="契约目录（缺省 config/contracts）",
    )
    parser.add_argument(
        "--root",
        default=str(Path(__file__).resolve().parents[2]),
        help="仓库根目录（用于解析 defaultsSource）",
    )
    parser.add_argument("--json", action="store_true", help="以 JSON 输出结果")
    args = parser.parse_args()

    contracts_dir = Path(args.contracts_dir)
    root = Path(args.root)
    schema_path = contracts_dir / "module-contract.schema.json"
    if not schema_path.is_file():
        print(f"找不到元模型: {schema_path}", file=sys.stderr)
        return 2

    schema = json.loads(schema_path.read_text(encoding="utf-8"))
    contract_files = sorted(p for p in contracts_dir.glob("*.contract.json"))
    if not contract_files:
        print(f"{contracts_dir} 下没有 *.contract.json", file=sys.stderr)
        return 2

    issues = []
    for path in contract_files:
        check_contract(path, schema, root, issues)

    errors = [issue for issue in issues if issue.severity == "error"]
    warnings = [issue for issue in issues if issue.severity != "error"]

    if args.json:
        print(
            json.dumps(
                {
                    "contracts": [p.name for p in contract_files],
                    "checked": len(contract_files),
                    "errors": [i.as_dict() for i in errors],
                    "warnings": [i.as_dict() for i in warnings],
                    "ok": not errors,
                },
                ensure_ascii=False,
                indent=2,
            )
        )
    else:
        for issue in issues:
            print(issue.render())
        print(f"\n检查 {len(contract_files)} 份契约：{len(errors)} error / {len(warnings)} warning")
        if not errors:
            print("契约一致")

    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
