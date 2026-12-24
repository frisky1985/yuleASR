#!/usr/bin/env python3
"""Validate the exported ECUC ARXML against the official AUTOSAR 4.4.0 schema.

The exporter is fed the repository configuration and the resulting document is
checked with ``lxml`` against ``schemas/ecuc/AUTOSAR_00046.xsd`` (vendored from
the AUTOSAR 4.4.0 release package, namespace ``http://autosar.org/schema/r4.0``,
sha256 b20df1833a9d3f98e621b56afb5596bc4241fc2133136cf9940ad58a1ad1fd51).

To prove the schema check is real and not a tautology the script also validates
three deliberately corrupted documents (negative controls); each of them must be
rejected.  A run passes only when the exported document is valid *and* every
control is rejected.

Usage:
    python3 tools/yuleasr-configurator/scripts/validate_arxml.py
    python3 tools/yuleasr-configurator/scripts/validate_arxml.py --input my.yaml --dump /tmp/out.arxml
"""

from __future__ import annotations

import argparse
import copy
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
TOOL = REPO / "tools" / "yuleasr-configurator"
sys.path.insert(0, str(TOOL))

from lxml import etree  # noqa: E402  (after sys.path setup)

from yuleasr.core.arxml_handler import ArxmlExporter  # noqa: E402
from yuleasr.core.config_loader import load_config  # noqa: E402

SCHEMA = TOOL / "schemas" / "ecuc" / "AUTOSAR_00046.xsd"
AR = "http://autosar.org/schema/r4.0"
XSI = "http://www.w3.org/2001/XMLSchema-instance"
ECUC_DEF_ROOT = "/AUTOSAR/EcucDefs"

EXPECTED_PARAM_DEST = {
    "ECUC-NUMERICAL-PARAM-VALUE": {"ECUC-INTEGER-PARAM-DEF", "ECUC-FLOAT-PARAM-DEF",
                                   "ECUC-BOOLEAN-PARAM-DEF", "ECUC-ENUMERATION-PARAM-DEF"},
    "ECUC-TEXTUAL-PARAM-VALUE": {"ECUC-STRING-PARAM-DEF", "ECUC-FUNCTION-NAME-DEF",
                                 "ECUC-MULTILINE-STRING-PARAM-DEF"},
}


def build_schema() -> etree.XMLSchema:
    if not SCHEMA.is_file():
        raise SystemExit(f"ERROR: schema not found: {SCHEMA}")
    return etree.XMLSchema(etree.parse(str(SCHEMA)))


def validate(schema: etree.XMLSchema, xml_text: str) -> tuple[bool, str]:
    doc = etree.fromstring(xml_text.encode("utf-8"))
    ok = schema.validate(doc)
    return ok, str(schema.error_log.last_error) if not ok else ""


def check_definition_refs(doc: etree._Element) -> list[str]:
    """Ensure every DEFINITION-REF is rooted in EcucDefs and typed consistently."""
    problems: list[str] = []
    module_short_names = {
        module.findtext(f"{{{AR}}}SHORT-NAME", "")
        for module in doc.iter(f"{{{AR}}}ECUC-MODULE-CONFIGURATION-VALUES")
    }
    for parent in doc.iter():
        for child in parent:
            if not isinstance(child.tag, str) or not child.tag.endswith("DEFINITION-REF"):
                continue
            path = (child.text or "").strip()
            dest = child.get("DEST", "")
            if not path.startswith(ECUC_DEF_ROOT + "/"):
                problems.append(f"DEFINITION-REF not rooted in {ECUC_DEF_ROOT}: {path}")
                continue
            module = path[len(ECUC_DEF_ROOT) + 1:].split("/")[0]
            if module not in module_short_names:
                problems.append(f"DEFINITION-REF module {module!r} has no module config: {path}")
            expected = EXPECTED_PARAM_DEST.get(parent.tag.split("}")[-1])
            if expected and dest not in expected:
                problems.append(f"{parent.tag.split('}')[-1]} uses DEST {dest!r}: {path}")
    return problems


def negative_controls(xml_text: str) -> list[tuple[str, str]]:
    """Corrupted variants of the exported document that the schema must reject."""
    root = etree.fromstring(xml_text.encode("utf-8"))
    controls: list[tuple[str, str]] = []

    # 1. Unknown element inside a container value (schema forbids extra content).
    broken = copy.deepcopy(root)
    container = broken.find(f".//{{{AR}}}ECUC-CONTAINER-VALUE")
    etree.SubElement(container, f"{{{AR}}}NOT-AN-ECUC-ELEMENT").text = "x"
    controls.append(("unknown element", etree.tostring(broken, encoding="unicode")))

    # 2. Missing mandatory SHORT-NAME on a module configuration.
    broken = copy.deepcopy(root)
    module = broken.find(f".//{{{AR}}}ECUC-MODULE-CONFIGURATION-VALUES")
    short_name = module.find(f"{{{AR}}}SHORT-NAME")
    module.remove(short_name)
    controls.append(("missing SHORT-NAME", etree.tostring(broken, encoding="unicode")))

    # 3. Container children out of sequence (SUB-CONTAINERS before PARAMETER-VALUES).
    broken = copy.deepcopy(root)
    container = broken.find(f".//{{{AR}}}ECUC-CONTAINER-VALUE")
    params = container.find(f"{{{AR}}}PARAMETER-VALUES")
    subs = container.find(f"{{{AR}}}SUB-CONTAINERS")
    if params is not None and subs is not None:
        container.remove(params)
        container.append(params)
        controls.append(("child order", etree.tostring(broken, encoding="unicode")))
    else:
        # Fall back to an out-of-order pair that always exists: VALUE before DEFINITION-REF.
        broken = copy.deepcopy(root)
        param = broken.find(f".//{{{AR}}}ECUC-TEXTUAL-PARAM-VALUE")
        value = param.find(f"{{{AR}}}VALUE")
        param.remove(value)
        param.insert(0, value)
        controls.append(("child order", etree.tostring(broken, encoding="unicode")))

    return controls


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, default=REPO / "config" / "bsw_config.yaml")
    parser.add_argument("--dump", type=Path, help="write the exported ARXML to this path")
    parser.add_argument("--no-definition-check", action="store_true",
                        help="skip the DEFINITION-REF consistency assertions")
    args = parser.parse_args()

    config = load_config(args.input)
    xml_text = ArxmlExporter().export_string(config)
    if args.dump:
        args.dump.write_text(xml_text, encoding="utf-8")

    doc = etree.fromstring(xml_text.encode("utf-8"))
    modules = doc.findall(f".//{{{AR}}}ECUC-MODULE-CONFIGURATION-VALUES")
    containers = doc.findall(f".//{{{AR}}}ECUC-CONTAINER-VALUE")
    params = (doc.findall(f".//{{{AR}}}ECUC-NUMERICAL-PARAM-VALUE")
              + doc.findall(f".//{{{AR}}}ECUC-TEXTUAL-PARAM-VALUE"))
    refs = doc.findall(f".//{{{AR}}}ECUC-REFERENCE-VALUE")
    print(f"exported: {len(modules)} modules, {len(containers)} containers, "
          f"{len(params)} parameter values, {len(refs)} references "
          f"({len(xml_text)} bytes)")

    schema = build_schema()
    ok, message = validate(schema, xml_text)
    print(f"schema validation: {'PASS' if ok else 'FAIL'} {message if not ok else ''}".rstrip())

    definition_problems: list[str] = []
    if not args.no_definition_check:
        definition_problems = check_definition_refs(doc)
        print(f"definition refs: {'PASS' if not definition_problems else 'FAIL'} "
              f"({len(definition_problems)} problem(s))")
        for problem in definition_problems[:10]:
            print(f"  - {problem}")

    control_failures = 0
    for name, corrupted in negative_controls(xml_text):
        accepted, _ = validate(schema, corrupted)
        status = "REJECTED" if not accepted else "ACCEPTED (validator too weak!)"
        print(f"negative control [{name}]: {status}")
        if accepted:
            control_failures += 1

    if args.dump:
        print(f"written: {args.dump}")

    if ok and not definition_problems and not control_failures:
        print("RESULT: PASS")
        return 0
    print("RESULT: FAIL")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
