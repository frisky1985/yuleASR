#!/usr/bin/env python3
"""Generate JSON Schema files for each AUTOSAR BSW module.

Analyzes the existing bsw_config.json and generates per-module schemas
based on the actual configuration structure.
"""

import json
from pathlib import Path
from typing import Any, Dict

REPO = Path(__file__).resolve().parents[3]
CONFIG_FILE = REPO / "config" / "bsw_config.yaml"
SCHEMA_DIR = REPO / "tools" / "yuleasr-configurator" / "schemas"


def infer_json_schema(value: Any, key: str = "") -> Dict[str, Any]:
    """Infer JSON Schema from a Python value."""
    if isinstance(value, bool):
        return {"type": "boolean"}
    elif isinstance(value, int):
        return {"type": "integer"}
    elif isinstance(value, float):
        return {"type": "number"}
    elif isinstance(value, str):
        return {"type": "string"}
    elif isinstance(value, list):
        if not value:
            return {"type": "array", "items": {}}
        # Infer item type from first element
        item_schema = infer_json_schema(value[0], key)
        return {"type": "array", "items": item_schema}
    elif isinstance(value, dict):
        properties = {}
        required = []
        for k, v in value.items():
            properties[k] = infer_json_schema(v, k)
            # All fields are required by default
            required.append(k)
        return {
            "type": "object",
            "properties": properties,
            "required": required,
        }
    else:
        return {}


VARIANT_VALUES = ("pre-compile", "link-time", "post-build")


def contract_variants() -> Dict[str, str]:
    """Map lower-case module names to the ``variant`` declared by their contract.

    ``config/contracts/<Module>.contract.json`` is the authoritative source of
    the AUTOSAR variant (T3.1); modules without a contract fall back to
    ``pre-compile`` so the generated schema still exposes the enum.
    """
    variants: Dict[str, str] = {}
    for path in sorted((REPO / "config" / "contracts").glob("*.contract.json")):
        try:
            contract = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            continue
        module = contract.get("module")
        variant = contract.get("variant")
        if isinstance(module, str) and variant in VARIANT_VALUES:
            variants[module.lower()] = variant
    return variants


def generate_module_schema(
    module_name: str,
    module_config: Dict[str, Any],
    variant: str = "pre-compile",
) -> Dict[str, Any]:
    """Generate JSON Schema for a single module."""
    schema = {
        "$schema": "http://json-schema.org/draft-07/schema#",
        "$id": f"https://yuletech.com/schemas/{module_name.lower()}.json",
        "title": f"{module_name} Configuration Schema",
        "description": f"Configuration schema for AUTOSAR {module_name} module",
        "type": "object",
        "properties": {
            "variant": {
                "type": "string",
                "enum": list(VARIANT_VALUES),
                "default": variant,
                "description": "AUTOSAR variant (T3.1): pre-compile -> macros; "
                "link-time -> config objects; post-build -> runtime changeable",
            },
        },
        "required": ["enabled"],
    }

    # Add properties from module config
    for key, value in module_config.items():
        if key == "name":
            # Name is a constant
            schema["properties"][key] = {
                "type": "string",
                "const": module_name,
                "description": "Module name",
            }
        elif key == "enabled":
            schema["properties"][key] = {
                "type": "boolean",
                "default": True,
                "description": "Enable/disable module",
            }
        elif key == "version":
            schema["properties"][key] = {
                "type": "string",
                "pattern": r"^\d+\.\d+\.\d+$",
                "description": "Module version (semver)",
            }
        else:
            prop_schema = infer_json_schema(value, key)
            prop_schema["description"] = f"{key.replace('_', ' ').title()}"
            schema["properties"][key] = prop_schema

    return schema


def canonical_module_names() -> Dict[str, str]:
    """Map lower-case module keys to the canonical AUTOSAR short names.

    ``config/bsw_config.yaml`` is the authoritative source of module keys; the
    JSON snapshot the schemas are derived from still carries stale lower-case
    aliases (``adc``, ``comM``), which must not leak into ``name.const``.
    """
    yaml_config = REPO / "config" / "bsw_config.yaml"
    if not yaml_config.is_file():
        return {}
    try:
        import yaml
    except ImportError:
        return {}
    with open(yaml_config, encoding="utf-8") as handle:
        data = yaml.safe_load(handle) or {}
    return {name.lower(): name for name in data.get("modules", {})}


def load_modules() -> Dict[str, Any]:
    """Load module definitions from the authoritative YAML source.

    ``config/bsw_config.yaml`` is the single source of truth. The JSON snapshot
    (``config/bsw_config.json``) drifted badly (88 vs 92 modules, 26 modules
    with different content), so deriving schemas from it silently reverts
    modules such as BswM to an older shape and breaks ``self_check.py``.
    """
    try:
        import yaml
    except ImportError as exc:  # pragma: no cover - PyYAML ships with the tool
        raise SystemExit("PyYAML is required to read config/bsw_config.yaml") from exc

    with open(CONFIG_FILE, encoding="utf-8") as handle:
        config = yaml.safe_load(handle) or {}
    return config.get("modules", {})


def main():
    """Generate schemas for all modules."""
    print(f"Loading configuration ({CONFIG_FILE.relative_to(REPO)})...")
    modules = load_modules()
    print(f"Found {len(modules)} modules")

    # Deduplicate modules (case-insensitive)
    canonical = canonical_module_names()
    seen = set()
    unique_modules = {}
    for name, cfg in modules.items():
        lower_name = name.lower()
        if lower_name not in seen:
            seen.add(lower_name)
            unique_modules[canonical.get(lower_name, name)] = cfg

    print(f"Unique modules (case-insensitive): {len(unique_modules)}")

    # Generate schemas
    variants = contract_variants()
    generated = 0
    written = set()
    for module_name, module_config in sorted(unique_modules.items()):
        if not isinstance(module_config, dict):
            continue

        schema = generate_module_schema(module_name, module_config,
                                        variants.get(module_name.lower(), "pre-compile"))

        # Determine layer based on module name
        layer = determine_layer(module_name)
        layer_dir = SCHEMA_DIR / layer
        layer_dir.mkdir(parents=True, exist_ok=True)

        schema_file = layer_dir / f"{module_name.lower()}_schema.json"
        with open(schema_file, "w", encoding="utf-8") as f:
            json.dump(schema, f, indent=2)
            f.write("\n")

        generated += 1
        written.add(schema_file)
        print(f"  ✓ {module_name:12s} -> {layer}/{module_name.lower()}_schema.json")

    # 清理本次未生成的历史 schema（模块被删除或改名），保证重复生成结果一致
    for stale in sorted(SCHEMA_DIR.rglob("*_schema.json")):
        if stale not in written:
            stale.unlink()
            print(f"  - removed stale schema {stale.relative_to(SCHEMA_DIR)}")

    print(f"\nGenerated {generated} schema files")


def determine_layer(module_name: str) -> str:
    """Determine AUTOSAR layer for a module."""
    mcal = {"Mcu", "Port", "Dio", "Can", "Spi", "Adc", "Pwm", "gpt", "Wdg", "Icu", "Lin",
            "Eep", "Flash", "Fls", "FlStSt", "I2c", "Uart", "Ocu", "RamSafety", "RamTst"}
    ecual = {"CanIf", "CanTp", "CanM", "CanSM", "CanNm", "CanTrcv", "CanTSyn",
             "LinIf", "LinM", "LinNm", "LinSM", "LinTp", "LinTrcv", "LntM",
             "EthIf", "EthSM", "EthSwt", "EthTrcv", "EthTSyn", "Eth",
             "FrIf", "FrTp", "IoHwAb", "MemIf", "Fee", "Ea",
             "Nm", "UdpNm", "J1939Nm", "J1939Tp", "IpduM", "TcpIp"}
    os_set = {"Os"}
    integration = {"BswM", "EcuM", "EcuC"}

    # 集合内混用大小写（Can/Mcu/xcp...），统一按小写比较，否则 MCAL/ECUAL
    # 模块会被错误地写进 services/（生成器与已提交目录不一致）。
    lower = module_name.lower()
    if lower in {name.lower() for name in mcal}:
        return "mcal"
    elif lower in {name.lower() for name in ecual}:
        return "ecual"
    elif lower in {name.lower() for name in os_set}:
        return "os"
    elif lower in {name.lower() for name in integration}:
        return "integration"
    else:
        return "services"


if __name__ == "__main__":
    main()
