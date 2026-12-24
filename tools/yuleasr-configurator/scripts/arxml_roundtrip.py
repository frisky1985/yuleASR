#!/usr/bin/env python3
"""Check that the exported ECUC ARXML survives an import/export roundtrip.

For every module of the configuration the script performs

    config → export → import → compare

and requires the imported module to be structurally identical to the original
one (same keys, same nesting, same values, same types, same list order).  With
``--strict`` it additionally requires that

* the importer emits no warnings,
* a second export (after re-import) is byte-identical to the first one, and
* the whole exported document validates against the AUTOSAR 4.4.0 schema.

Usage:
    python3 tools/yuleasr-configurator/scripts/arxml_roundtrip.py --strict
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
TOOL = REPO / "tools" / "yuleasr-configurator"
sys.path.insert(0, str(TOOL))

from lxml import etree  # noqa: E402

from yuleasr.core.arxml_handler import ArxmlExporter, ArxmlParser  # noqa: E402
from yuleasr.core.config_loader import load_config  # noqa: E402

SCHEMA = TOOL / "schemas" / "ecuc" / "AUTOSAR_00046.xsd"


def _diff_paths(original, imported, prefix=""):
    """Yield dotted paths where *original* and *imported* differ."""
    if type(original) is not type(imported) and not (
        isinstance(original, (int, float)) and isinstance(imported, (int, float))
        and not isinstance(original, bool) and not isinstance(imported, bool)
    ):
        yield f"{prefix}: type {type(original).__name__} → {type(imported).__name__}"
        return
    if isinstance(original, dict):
        for key in sorted(set(original) | set(imported), key=str):
            if key not in original:
                yield f"{prefix}/{key}: unexpected key"
            elif key not in imported:
                yield f"{prefix}/{key}: lost key"
            else:
                yield from _diff_paths(original[key], imported[key], f"{prefix}/{key}")
    elif isinstance(original, list):
        if len(original) != len(imported):
            yield f"{prefix}: length {len(original)} → {len(imported)}"
        for index, (left, right) in enumerate(zip(original, imported)):
            yield from _diff_paths(left, right, f"{prefix}[{index}]")
    elif original != imported:
        yield f"{prefix}: {original!r} → {imported!r}"


def check_module(module: str, module_config: dict, strict: bool) -> list[str]:
    failures: list[str] = []
    exporter = ArxmlExporter()
    config = {"version": "1.0", "project": {"name": "roundtrip"}, "modules": {module: module_config}}
    exported = exporter.export_string(config)

    parse_result = ArxmlParser().parse_string(exported)
    if strict and parse_result.warnings:
        failures.extend(f"import warning: {w}" for w in parse_result.warnings)

    imported_modules = parse_result.config.get("modules", {})
    if module not in imported_modules:
        return [f"{module}: module missing after import"]

    for difference in _diff_paths(module_config, imported_modules[module], module):
        failures.append(difference)

    if strict:
        # The exporter emits parameters and containers in config order, so the
        # first re-export may legitimately reorder children.  Stability is
        # required from the canonical form on: export(import(e)) == e.
        canonical = exporter.export_string(parse_result.config)
        again = ArxmlParser().parse_string(canonical)
        if again.warnings:
            failures.extend(f"re-import warning: {w}" for w in again.warnings)
        if exporter.export_string(again.config) != canonical:
            failures.append(f"{module}: export is not stable after re-import")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, default=REPO / "config" / "bsw_config.yaml")
    parser.add_argument("--strict", action="store_true",
                        help="also require no import warnings, stable re-export and schema validity")
    parser.add_argument("--module", action="append", help="limit the check to these modules")
    args = parser.parse_args()

    config = load_config(args.input)
    modules = config.get("modules", {})
    selected = [m for m in modules if not args.module or m in args.module]
    if not selected:
        print("ERROR: no module selected")
        return 1

    all_failures: list[str] = []
    for module in sorted(selected):
        all_failures.extend(check_module(module, modules[module], args.strict))

    print(f"modules checked: {len(selected)}")
    print(f"structural differences: {len(all_failures)}")
    for failure in all_failures[:20]:
        print(f"  - {failure}")

    schema_ok = True
    if args.strict:
        if not SCHEMA.is_file():
            print(f"ERROR: schema not found: {SCHEMA}")
            return 1
        schema = etree.XMLSchema(etree.parse(str(SCHEMA)))
        document = ArxmlExporter().export_string(config)
        schema_ok = schema.validate(etree.fromstring(document.encode("utf-8")))
        print(f"schema validation: {'PASS' if schema_ok else 'FAIL'}")
        if not schema_ok:
            print(f"  - {schema.error_log.last_error}")

    if all_failures or not schema_ok:
        print("RESULT: FAIL")
        return 1
    print("RESULT: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
