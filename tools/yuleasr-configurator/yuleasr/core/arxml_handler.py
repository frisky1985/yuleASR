"""ARXML (AUTOSAR XML) import/export for ECUC module configuration values.

Export produces a standard AUTOSAR 4.4.0 document, valid against the
official meta-model schema ``AUTOSAR_00046.xsd`` (vendored under
``schemas/ecuc/``)::

    AUTOSAR
    └── AR-PACKAGES / AR-PACKAGE / ELEMENTS
        └── ECUC-MODULE-CONFIGURATION-VALUES          one per BSW module
            └── CONTAINERS / ECUC-CONTAINER-VALUE     one per container
                ├── PARAMETER-VALUES / ECUC-NUMERICAL-PARAM-VALUE | ECUC-TEXTUAL-PARAM-VALUE
                ├── REFERENCE-VALUES / ECUC-REFERENCE-VALUE
                └── SUB-CONTAINERS / ECUC-CONTAINER-VALUE

Mapping between the tool-level config dict and ECUC values
----------------------------------------------------------
``modules.<Module>``                       → ``ECUC-MODULE-CONFIGURATION-VALUES`` (SHORT-NAME = module)
scalar entries of the module node          → parameters of container ``<Module>Config``
``modules.<Module>.<group>`` (mapping)     → ``ECUC-CONTAINER-VALUE`` named ``<Module><Group>``
``modules.<Module>.<list>`` (mapping list) → multi-instance containers, ordered by ``INDEX``
``modules.<Module>.<list>`` (scalar list)  → multi-instance parameter values, ordered by ``INDEX``
``{"$ref": "<target>"}``                   → ``ECUC-REFERENCE-VALUE`` / ``VALUE-REF``

Container and parameter names follow the AUTOSAR naming convention:
``<Module><PascalCase(config key)>`` (e.g. ``general.dev_error_detect`` →
``Com/ComGeneral/ComDevErrorDetect``).  Definition references are emitted
below ``/AUTOSAR/EcucDefs/`` with the ``DEST`` attribute required by the
meta-model instead of the former fabricated ``/{Module}/{Module}General/{PARAM}``
paths, and :class:`EcucDefinitionExporter` emits the matching
``ECUC-MODULE-DEF`` tree, so every definition reference resolves inside the
exported ECUC parameter definition document.
"""

from __future__ import annotations

import re
import xml.etree.ElementTree as ET
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

# AUTOSAR 4.4.0 namespace and the schema file it is defined by.
ARXML_NS = "http://autosar.org/schema/r4.0"
XSI_NS = "http://www.w3.org/2001/XMLSchema-instance"
CONFIG_SCHEMA_FILE = "AUTOSAR_00046.xsd"

# Root of the ECUC parameter definition tree all DEFINITION-REFs point into.
ECUC_DEF_ROOT = "/AUTOSAR/EcucDefs"

# Container holding the parameters declared directly on the module node
# (``modules.Can.baudrate``) instead of in a named sub-mapping.
MODULE_ROOT_CONTAINER = "config"

# ECUC definition kinds, used as the mandatory DEST attribute of DEFINITION-REF.
MODULE_DEF = "ECUC-MODULE-DEF"
CONTAINER_DEF = "ECUC-PARAM-CONF-CONTAINER-DEF"
BOOLEAN_PARAM_DEF = "ECUC-BOOLEAN-PARAM-DEF"
INTEGER_PARAM_DEF = "ECUC-INTEGER-PARAM-DEF"
FLOAT_PARAM_DEF = "ECUC-FLOAT-PARAM-DEF"
STRING_PARAM_DEF = "ECUC-STRING-PARAM-DEF"
REFERENCE_DEF = "ECUC-REFERENCE-DEF"
CONTAINER_VALUE_DEST = "ECUC-CONTAINER-VALUE"

# Definition-reference kinds that denote a container on the value side.
_CONTAINER_DESTS = (CONTAINER_DEF, "ECUC-CHOICE-CONTAINER-DEF", "ECUC-CONTAINER-DEF")
_REFERENCE_KEY = "$ref"
_MODULE_META_KEYS = ("name", "enabled")

for _prefix, _uri in (("", ARXML_NS), ("xsi", XSI_NS)):
    ET.register_namespace(_prefix, _uri)


def _qualified(tag: str) -> str:
    return f"{{{ARXML_NS}}}{tag}"


def _local_name(tag: Any) -> str:
    return tag.split("}")[-1] if isinstance(tag, str) else ""


def pascal_case(key: str) -> str:
    """Convert a config key to an AUTOSAR symbolic-name fragment."""
    parts = [p for p in re.split(r"[^0-9A-Za-z]+", key) if p]
    return "".join(p[:1].upper() + p[1:] for p in parts)


def snake_case(name: str) -> str:
    """Convert an AUTOSAR symbolic name back to a config key."""
    partial = re.sub(r"([A-Z]+)([A-Z][a-z])", r"\1_\2", name)
    return re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", partial).lower()


def element_name(module: str, key: str) -> str:
    """ECUC name for a container or parameter of *module* derived from *key*."""
    return module + pascal_case(key)


def strip_module_prefix(name: str, module: str) -> str:
    """Undo :func:`element_name` (inverse mapping used by the parser)."""
    if name.startswith(module) and len(name) > len(module) and name[len(module)].isupper():
        return name[len(module):]
    return name


def is_reference(value: Any) -> bool:
    """True for the ``{"$ref": "<target>"}`` representation of ECUC references."""
    return isinstance(value, dict) and set(value) == {_REFERENCE_KEY} and isinstance(
        value[_REFERENCE_KEY], str
    )


def _is_container_list(value: Any) -> bool:
    return isinstance(value, list) and bool(value) and all(isinstance(v, dict) for v in value)


@dataclass
class ArxmlParseResult:
    """Result of parsing an ARXML file."""

    config: Dict[str, Any]
    modules: List[str]
    warnings: List[str] = field(default_factory=list)


class ArxmlParser:
    """Parse standard ECUC ARXML files into configuration dicts."""

    def __init__(self) -> None:
        self.warnings: List[str] = []

    def parse_file(self, path: Path) -> ArxmlParseResult:
        """Parse an ARXML file and return the configuration it contains."""
        self.warnings = []
        return self._parse_root(ET.parse(path).getroot())

    def parse_string(self, xml_string: str) -> ArxmlParseResult:
        """Parse ARXML from a string."""
        self.warnings = []
        return self._parse_root(ET.fromstring(xml_string))

    def _parse_root(self, root: ET.Element) -> ArxmlParseResult:
        config: Dict[str, Any] = {
            "version": "1.0",
            "project": {"name": "Imported from ARXML"},
            "modules": {},
        }
        for module_elem in self._iter_named(root, "ECUC-MODULE-CONFIGURATION-VALUES"):
            module = self._child_text(module_elem, "SHORT-NAME")
            if not module:
                self.warnings.append("ECUC-MODULE-CONFIGURATION-VALUES without SHORT-NAME")
                continue
            config["modules"][module] = self._parse_module(module, module_elem)

        return ArxmlParseResult(
            config=config,
            modules=list(config["modules"].keys()),
            warnings=self.warnings,
        )

    def _parse_module(self, module: str, module_elem: ET.Element) -> Dict[str, Any]:
        module_config: Dict[str, Any] = {"name": module, "enabled": True}
        containers = self._child(module_elem, "CONTAINERS")
        if containers is None:
            return module_config

        for container_elem in self._children_named(containers, "ECUC-CONTAINER-VALUE"):
            key, index, value = self._parse_container(module, container_elem)
            if key is None:
                continue
            if key == MODULE_ROOT_CONTAINER:
                module_config.update(value)
            else:
                _store(module_config, key, value, index)
        return module_config

    def _parse_container(
        self, module: str, container_elem: ET.Element
    ) -> Tuple[Optional[str], Optional[int], Dict[str, Any]]:
        definition = self._child_text(container_elem, "DEFINITION-REF")
        short_name = self._child_text(container_elem, "SHORT-NAME") or ""
        source_name = (definition or "").rstrip("/").rsplit("/", 1)[-1] or short_name
        if not source_name:
            self.warnings.append("container value without DEFINITION-REF/SHORT-NAME")
            return None, None, {}
        key = snake_case(strip_module_prefix(source_name, module))
        index = self._child_index(container_elem)

        value: Dict[str, Any] = {}
        for param_elem in self._children(container_elem, "PARAMETER-VALUES"):
            tag = _local_name(param_elem.tag)
            if tag not in ("ECUC-NUMERICAL-PARAM-VALUE", "ECUC-TEXTUAL-PARAM-VALUE"):
                self.warnings.append(f"unsupported parameter value element: {tag}")
                continue
            param_key, param_index, param_value = self._parse_param_value(module, param_elem)
            if param_key is not None:
                _store(value, param_key, param_value, param_index)

        for reference_elem in self._children(container_elem, "REFERENCE-VALUES"):
            if _local_name(reference_elem.tag) != "ECUC-REFERENCE-VALUE":
                self.warnings.append(
                    f"unsupported reference value element: {_local_name(reference_elem.tag)}"
                )
                continue
            ref_key, ref_index, target = self._parse_reference_value(module, reference_elem)
            if ref_key is not None:
                _store(value, ref_key, {_REFERENCE_KEY: target}, ref_index)

        for sub_elem in self._children(container_elem, "SUB-CONTAINERS"):
            if _local_name(sub_elem.tag) not in ("ECUC-CONTAINER-VALUE",):
                self.warnings.append(
                    f"unsupported sub-container element: {_local_name(sub_elem.tag)}"
                )
                continue
            sub_key, sub_index, sub_value = self._parse_container(module, sub_elem)
            if sub_key is not None:
                _store(value, sub_key, sub_value, sub_index)

        return key, index, value

    def _parse_param_value(
        self, module: str, param_elem: ET.Element
    ) -> Tuple[Optional[str], Optional[int], Any]:
        definition_elem = self._child(param_elem, "DEFINITION-REF")
        if definition_elem is None or not definition_elem.text:
            self.warnings.append("parameter value without DEFINITION-REF")
            return None, None, None
        name = definition_elem.text.rstrip("/").rsplit("/", 1)[-1]
        key = snake_case(strip_module_prefix(name, module))
        dest = definition_elem.get("DEST")
        value_elem = self._child(param_elem, "VALUE")
        if value_elem is None:
            self.warnings.append(f"parameter value without VALUE: {name}")
            return None, None, None
        # An empty <VALUE/> is a valid empty string, not a missing value.
        text = value_elem.text or ""
        return key, self._child_index(param_elem), _convert_value(text.strip(), dest)

    def _parse_reference_value(
        self, module: str, reference_elem: ET.Element
    ) -> Tuple[Optional[str], Optional[int], str]:
        definition_elem = self._child(reference_elem, "DEFINITION-REF")
        if definition_elem is None or not definition_elem.text:
            self.warnings.append("reference value without DEFINITION-REF")
            return None, None, ""
        name = definition_elem.text.rstrip("/").rsplit("/", 1)[-1]
        key = snake_case(strip_module_prefix(name, module))
        target = self._child_text(reference_elem, "VALUE-REF") or ""
        return key, self._child_index(reference_elem), target.strip()

    def _child_index(self, elem: ET.Element) -> Optional[int]:
        text = self._child_text(elem, "INDEX")
        if text is None:
            return None
        try:
            return int(text.strip())
        except ValueError:
            self.warnings.append(f"invalid INDEX value: {text!r}")
            return None

    def _child(self, parent: ET.Element, name: str) -> Optional[ET.Element]:
        for child in parent:
            if _local_name(child.tag) == name:
                return child
        return None

    def _child_text(self, parent: ET.Element, name: str) -> Optional[str]:
        child = self._child(parent, name)
        return child.text if child is not None else None

    def _children(self, parent: ET.Element, name: str) -> List[ET.Element]:
        group = self._child(parent, name)
        if group is None:
            return []
        return [c for c in group if isinstance(c.tag, str)]

    def _children_named(self, parent: ET.Element, name: str) -> List[ET.Element]:
        return [c for c in parent if _local_name(c.tag) == name]

    def _iter_named(self, parent: ET.Element, name: str):
        for elem in parent.iter():
            if _local_name(elem.tag) == name:
                yield elem


def _convert_value(text: str, dest: Optional[str]) -> Any:
    """Convert an ECUC value string using the referenced definition kind."""
    if dest == BOOLEAN_PARAM_DEF:
        return text.upper() in ("1", "TRUE")
    if dest == FLOAT_PARAM_DEF:
        try:
            return float(text)
        except ValueError:
            return text
    if dest == INTEGER_PARAM_DEF:
        try:
            return int(text, 0)
        except ValueError:
            return text
    if dest in ("ECUC-ENUMERATION-PARAM-DEF", "ECUC-FUNCTION-NAME-DEF",
                "ECUC-MULTILINE-STRING-PARAM-DEF", STRING_PARAM_DEF):
        return text
    if text.upper() == "TRUE":
        return True
    if text.upper() == "FALSE":
        return False
    for caster in (int, float):
        try:
            return caster(text)
        except ValueError:
            continue
    return text


def _store(target: Dict[str, Any], key: str, value: Any, index: Optional[int]) -> None:
    """Store *value* under *key*, turning indexed entries into ordered lists."""
    if index is None:
        target[key] = value
        return
    series = target.get(key)
    if not isinstance(series, list):
        series = []
        target[key] = series
    while len(series) <= index:
        series.append(None)
    series[index] = value


class ArxmlExporter:
    """Export configuration dicts as standard ECUC ARXML documents."""

    def __init__(self, package_name: Optional[str] = None) -> None:
        self._package_name = package_name

    def export_file(self, config: Dict[str, Any], path: Path) -> None:
        """Export configuration to an ARXML file."""
        tree = ET.ElementTree(self._build_root(config))
        ET.indent(tree, space="  ")
        tree.write(path, encoding="utf-8", xml_declaration=True)

    def export_string(self, config: Dict[str, Any]) -> str:
        """Export configuration to an ARXML string."""
        root = self._build_root(config)
        ET.indent(root, space="  ")
        return ET.tostring(root, encoding="unicode")

    def _build_root(self, config: Dict[str, Any]) -> ET.Element:
        root = ET.Element(_qualified("AUTOSAR"))
        root.set(f"{{{XSI_NS}}}schemaLocation", f"{ARXML_NS} {CONFIG_SCHEMA_FILE}")

        packages = ET.SubElement(root, _qualified("AR-PACKAGES"))
        package = ET.SubElement(packages, _qualified("AR-PACKAGE"))
        ET.SubElement(package, _qualified("SHORT-NAME")).text = self._package_name_of(config)
        elements = ET.SubElement(package, _qualified("ELEMENTS"))

        for module_name, module_config in config.get("modules", {}).items():
            if not isinstance(module_config, dict) or not module_config.get("enabled", True):
                continue
            elements.append(self._build_module(module_name, module_config))
        return root

    def _package_name_of(self, config: Dict[str, Any]) -> str:
        if self._package_name:
            return self._package_name
        project = config.get("project", {}).get("name", "")
        candidate = pascal_case(str(project)) or "EcucModuleConfigurationValues"
        return candidate if candidate[0].isalpha() else "EcucModuleConfigurationValues"

    def _build_module(self, module: str, module_config: Dict[str, Any]) -> ET.Element:
        module_elem = ET.Element(_qualified("ECUC-MODULE-CONFIGURATION-VALUES"))
        ET.SubElement(module_elem, _qualified("SHORT-NAME")).text = module
        _add_definition_ref(module_elem, f"{ECUC_DEF_ROOT}/{module}", MODULE_DEF)

        root_params = {
            key: value
            for key, value in module_config.items()
            if key not in _MODULE_META_KEYS and not _is_structured(value)
        }
        groups = [
            (key, value)
            for key, value in module_config.items()
            if key not in _MODULE_META_KEYS and _is_structured(value)
        ]
        if not root_params and not groups:
            return module_elem

        containers = ET.SubElement(module_elem, _qualified("CONTAINERS"))
        module_path = f"{ECUC_DEF_ROOT}/{module}"
        if root_params:
            containers.append(
                self._build_container(module, MODULE_ROOT_CONTAINER, root_params, None, module_path)
            )
        for key, value in groups:
            instances = value if isinstance(value, list) else [value]
            for index, instance in enumerate(instances):
                containers.append(
                    self._build_container(
                        module, key, instance,
                        index if isinstance(value, list) else None, module_path,
                    )
                )
        return module_elem

    def _build_container(
        self,
        module: str,
        key: str,
        values: Dict[str, Any],
        index: Optional[int],
        parent_path: str,
    ) -> ET.Element:
        name = element_name(module, key)
        container_path = f"{parent_path}/{name}"
        container = ET.Element(_qualified("ECUC-CONTAINER-VALUE"))
        ET.SubElement(container, _qualified("SHORT-NAME")).text = name
        if index is not None:
            ET.SubElement(container, _qualified("INDEX")).text = str(index)
        _add_definition_ref(container, container_path, CONTAINER_DEF)

        params: List[ET.Element] = []
        references: List[ET.Element] = []
        sub_containers: List[ET.Element] = []
        for child_key, child_value in values.items():
            if is_reference(child_value):
                references.append(
                    self._build_reference(module, container_path, child_key, child_value)
                )
            elif _is_structured(child_value):
                instances = child_value if isinstance(child_value, list) else [child_value]
                for sub_index, instance in enumerate(instances):
                    sub_containers.append(
                        self._build_container(
                            module,
                            child_key,
                            instance,
                            sub_index if isinstance(child_value, list) else None,
                            container_path,
                        )
                    )
            elif isinstance(child_value, list):
                for item_index, item in enumerate(child_value):
                    params.append(
                        self._build_param(module, container_path, child_key, item, item_index)
                    )
            else:
                params.append(
                    self._build_param(module, container_path, child_key, child_value, None)
                )

        if params:
            group = ET.SubElement(container, _qualified("PARAMETER-VALUES"))
            group.extend(params)
        if references:
            group = ET.SubElement(container, _qualified("REFERENCE-VALUES"))
            group.extend(references)
        if sub_containers:
            group = ET.SubElement(container, _qualified("SUB-CONTAINERS"))
            group.extend(sub_containers)
        return container

    def _build_param(
        self,
        module: str,
        container_path: str,
        key: str,
        value: Any,
        index: Optional[int],
    ) -> ET.Element:
        name = element_name(module, key)
        definition = f"{container_path}/{name}"
        if isinstance(value, bool):
            param = ET.Element(_qualified("ECUC-NUMERICAL-PARAM-VALUE"))
            if index is not None:
                ET.SubElement(param, _qualified("INDEX")).text = str(index)
            _add_definition_ref(param, definition, BOOLEAN_PARAM_DEF)
            ET.SubElement(param, _qualified("VALUE")).text = "1" if value else "0"
            return param

        if isinstance(value, int):
            param = ET.Element(_qualified("ECUC-NUMERICAL-PARAM-VALUE"))
            if index is not None:
                ET.SubElement(param, _qualified("INDEX")).text = str(index)
            _add_definition_ref(param, definition, INTEGER_PARAM_DEF)
            ET.SubElement(param, _qualified("VALUE")).text = str(value)
            return param

        if isinstance(value, float):
            param = ET.Element(_qualified("ECUC-NUMERICAL-PARAM-VALUE"))
            if index is not None:
                ET.SubElement(param, _qualified("INDEX")).text = str(index)
            _add_definition_ref(param, definition, FLOAT_PARAM_DEF)
            ET.SubElement(param, _qualified("VALUE")).text = repr(value)
            return param

        param = ET.Element(_qualified("ECUC-TEXTUAL-PARAM-VALUE"))
        if index is not None:
            ET.SubElement(param, _qualified("INDEX")).text = str(index)
        _add_definition_ref(param, definition, STRING_PARAM_DEF)
        ET.SubElement(param, _qualified("VALUE")).text = str(value)
        return param

    def _build_reference(
        self, module: str, container_path: str, key: str, value: Dict[str, Any]
    ) -> ET.Element:
        name = element_name(module, key)
        reference = ET.Element(_qualified("ECUC-REFERENCE-VALUE"))
        _add_definition_ref(reference, f"{container_path}/{name}", REFERENCE_DEF)
        value_ref = ET.SubElement(reference, _qualified("VALUE-REF"))
        value_ref.set("DEST", CONTAINER_VALUE_DEST)
        value_ref.text = value[_REFERENCE_KEY]
        return reference


def _param_def_kind(value: Any) -> str:
    """ECUC parameter definition element for a configured value."""
    if isinstance(value, bool):
        return BOOLEAN_PARAM_DEF
    if isinstance(value, int):
        return INTEGER_PARAM_DEF
    if isinstance(value, float):
        return FLOAT_PARAM_DEF
    return STRING_PARAM_DEF


class EcucDefinitionExporter:
    """Export the ECUC parameter definitions referenced by a configuration.

    The document contains one ``ECUC-MODULE-DEF`` per module below the
    ``/AUTOSAR/EcucDefs`` package path, mirroring exactly the containers and
    parameters :class:`ArxmlExporter` writes on the value side, so every
    ``DEFINITION-REF`` of the value document resolves here.
    """

    def export_file(self, config: Dict[str, Any], path: Path) -> None:
        tree = ET.ElementTree(self._build_root(config))
        ET.indent(tree, space="  ")
        tree.write(path, encoding="utf-8", xml_declaration=True)

    def export_string(self, config: Dict[str, Any]) -> str:
        root = self._build_root(config)
        ET.indent(root, space="  ")
        return ET.tostring(root, encoding="unicode")

    def _build_root(self, config: Dict[str, Any]) -> ET.Element:
        root = ET.Element(_qualified("AUTOSAR"))
        root.set(f"{{{XSI_NS}}}schemaLocation", f"{ARXML_NS} {CONFIG_SCHEMA_FILE}")
        outer = ET.SubElement(root, _qualified("AR-PACKAGES"))
        autosar_package = ET.SubElement(outer, _qualified("AR-PACKAGE"))
        ET.SubElement(autosar_package, _qualified("SHORT-NAME")).text = "AUTOSAR"
        inner = ET.SubElement(autosar_package, _qualified("AR-PACKAGES"))
        ecuc_package = ET.SubElement(inner, _qualified("AR-PACKAGE"))
        ET.SubElement(ecuc_package, _qualified("SHORT-NAME")).text = "EcucDefs"
        elements = ET.SubElement(ecuc_package, _qualified("ELEMENTS"))

        for module, module_config in config.get("modules", {}).items():
            if not isinstance(module_config, dict) or not module_config.get("enabled", True):
                continue
            elements.append(self._build_module_def(module, module_config))
        return root

    def _build_module_def(self, module: str, module_config: Dict[str, Any]) -> ET.Element:
        module_def = ET.Element(_qualified("ECUC-MODULE-DEF"))
        ET.SubElement(module_def, _qualified("SHORT-NAME")).text = module
        containers = ET.SubElement(module_def, _qualified("CONTAINERS"))

        root_params = {
            key: value
            for key, value in module_config.items()
            if key not in _MODULE_META_KEYS and not _is_structured(value)
        }
        if root_params:
            containers.append(
                self._build_container_def(module, MODULE_ROOT_CONTAINER, root_params, False)
            )
        for key, value in module_config.items():
            if key in _MODULE_META_KEYS or not _is_structured(value):
                continue
            # Multi-instance groups are defined once, with REQUIRES-INDEX.
            containers.append(
                self._build_container_def(
                    module, key, value[0] if isinstance(value, list) else value,
                    isinstance(value, list),
                )
            )
        return module_def

    def _build_container_def(
        self, module: str, key: str, values: Dict[str, Any], multiple: bool
    ) -> ET.Element:
        name = element_name(module, key)
        container_def = ET.Element(_qualified("ECUC-PARAM-CONF-CONTAINER-DEF"))
        ET.SubElement(container_def, _qualified("SHORT-NAME")).text = name
        if multiple:
            ET.SubElement(container_def, _qualified("REQUIRES-INDEX")).text = "true"
        ET.SubElement(container_def, _qualified("MULTIPLE-CONFIGURATION-CONTAINER")).text = (
            "true" if multiple else "false"
        )

        parameters: List[ET.Element] = []
        references: List[ET.Element] = []
        sub_containers: List[ET.Element] = []
        for child_key, child_value in values.items():
            if is_reference(child_value):
                references.append(self._build_param_def(module, child_key, child_value, REFERENCE_DEF))
            elif _is_structured(child_value):
                instances = child_value if isinstance(child_value, list) else [child_value]
                if instances:
                    sub_containers.append(
                        self._build_container_def(
                            module, child_key, instances[0], isinstance(child_value, list)
                        )
                    )
            elif isinstance(child_value, list):
                if child_value:
                    parameters.append(
                        self._build_param_def(module, child_key, child_value[0],
                                              _param_def_kind(child_value[0]), multiple=True)
                    )
                else:
                    parameters.append(self._build_param_def(module, child_key, "", STRING_PARAM_DEF))
            else:
                parameters.append(self._build_param_def(module, child_key, child_value,
                                                        _param_def_kind(child_value)))

        if parameters:
            group = ET.SubElement(container_def, _qualified("PARAMETERS"))
            group.extend(parameters)
        if references:
            group = ET.SubElement(container_def, _qualified("REFERENCES"))
            group.extend(references)
        if sub_containers:
            group = ET.SubElement(container_def, _qualified("SUB-CONTAINERS"))
            group.extend(sub_containers)
        return container_def

    def _build_param_def(
        self, module: str, key: str, value: Any, kind: str, multiple: bool = False
    ) -> ET.Element:
        param_def = ET.Element(_qualified(kind))
        ET.SubElement(param_def, _qualified("SHORT-NAME")).text = element_name(module, key)
        if multiple:
            ET.SubElement(param_def, _qualified("UPPER-MULTIPLICITY-INFINITE")).text = "true"
            ET.SubElement(param_def, _qualified("REQUIRES-INDEX")).text = "true"
        return param_def


def _is_structured(value: Any) -> bool:
    """True when *value* maps to ECUC containers rather than parameter values."""
    if is_reference(value):
        return False
    return isinstance(value, dict) or _is_container_list(value)


def _add_definition_ref(parent: ET.Element, path: str, dest: str) -> ET.Element:
    ref = ET.SubElement(parent, _qualified("DEFINITION-REF"))
    ref.set("DEST", dest)
    ref.text = path
    return ref
