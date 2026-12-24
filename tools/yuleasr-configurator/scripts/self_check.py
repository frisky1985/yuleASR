#!/usr/bin/env python3
"""Self-check of the configurator: schema validation + full template render.

Steps:
1. load the repository configuration,
2. validate every module against its JSON schema (``schemas/``),
3. assert the naming invariant ``schema.properties.name.const == module key``
   (the schema must describe the canonical AUTOSAR short name, not a stale
   lower-case alias),
4. render every template through ``CodeGenerator`` (validation enabled).

The command fails unless the configuration is valid, every schema agrees on
the module name, and all templates render.

Usage:
    python3 tools/yuleasr-configurator/scripts/self_check.py
    python3 tools/yuleasr-configurator/scripts/self_check.py --write /tmp/generated
"""

from __future__ import annotations

import argparse
import json
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
TOOL = REPO / "tools" / "yuleasr-configurator"
sys.path.insert(0, str(TOOL))

from yuleasr.core.code_generator import CodeGenerator  # noqa: E402
from yuleasr.core.config_loader import load_config  # noqa: E402
from yuleasr.core.schema_engine import SchemaRegistry  # noqa: E402
from yuleasr.core.template_engine import TemplateEngine  # noqa: E402


def check_schema_names(modules: dict, schema_dir: Path) -> list[str]:
    """Schema ``name.const`` must equal the module key it validates."""
    problems: list[str] = []
    for path in sorted(schema_dir.rglob("*_schema.json")):
        schema = json.loads(path.read_text(encoding="utf-8"))
        const = schema.get("properties", {}).get("name", {}).get("const")
        stem = path.name[: -len("_schema.json")]
        module = next((key for key in modules if key.lower() == stem), None)
        if module is None:
            problems.append(f"{path.name}: no module matches schema stem {stem!r}")
        elif const != module:
            problems.append(f"{path.name}: name.const {const!r} != module {module!r}")
    return problems


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, default=REPO / "config" / "bsw_config.yaml")
    parser.add_argument("--write", type=Path, help="write the rendered files instead of a temp dir")
    args = parser.parse_args()

    config = load_config(args.input)
    modules = config.get("modules", {})
    schema_dir = TOOL / "schemas"

    try:
        import jsonschema  # noqa: F401
    except ImportError:
        print("ERROR: jsonschema is required for a meaningful self-check "
              "(without it schema validation silently degrades to a warning)")
        return 1

    registry = SchemaRegistry(schema_dir)
    validation = registry.validate_all(config)
    name_problems = check_schema_names(modules, schema_dir)
    print(f"config modules: {len(modules)}")
    print(f"validation errors: {validation.error_count}")
    for error in validation.errors[:10]:
        print(f"  - {error}")
    print(f"schema name checks: {'PASS' if not name_problems else 'FAIL'}")
    for problem in name_problems[:10]:
        print(f"  - {problem}")

    template_count = len(TemplateEngine(TOOL / "templates").discover_templates())
    output_dir = args.write or Path(tempfile.mkdtemp(prefix="yuleasr_self_check_"))
    report = CodeGenerator(args.input, TOOL / "templates", output_dir, schema_dir).run(
        validate=True, write=True
    )

    print(f"templates: {template_count}")
    print(f"ok={report.ok} errors={len(report.errors)} rendered={len(report.rendered)}")
    for error in report.errors[:10]:
        print(f"  - {error}")

    ok = (
        report.ok
        and not report.errors
        and not validation.error_count
        and not name_problems
        and len(report.rendered) == template_count
    )
    if args.write and ok:
        print(f"written: {output_dir}")
    print("RESULT: PASS" if ok else "RESULT: FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
