"""Import tests for standard ECUC ARXML (reference / choice / multi-instance).

The fixtures are hand-written AUTOSAR 4.4.0 documents (namespace
``http://autosar.org/schema/r4.0``) that exercise the parts of the ECUC value
model the tool has to read back: reference values, choice containers and
multi-instance containers/parameters identified by ``INDEX``.
"""

import pytest

from yuleasr.core.arxml_handler import ArxmlExporter, ArxmlParser, EcucDefinitionExporter

ARXML_REFERENCE = """<?xml version="1.0" encoding="UTF-8"?>
<AUTOSAR xmlns="http://autosar.org/schema/r4.0">
  <AR-PACKAGES>
    <AR-PACKAGE>
      <SHORT-NAME>EcucValues</SHORT-NAME>
      <ELEMENTS>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>CanIf</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/CanIf</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>CanIfGeneral</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/CanIf/CanIfGeneral</DEFINITION-REF>
              <REFERENCE-VALUES>
                <ECUC-REFERENCE-VALUE>
                  <DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/CanIf/CanIfGeneral/CanIfHrhRef</DEFINITION-REF>
                  <VALUE-REF DEST="ECUC-CONTAINER-VALUE">/EcucValues/Can/CanHardwareObject_0</VALUE-REF>
                </ECUC-REFERENCE-VALUE>
              </REFERENCE-VALUES>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
      </ELEMENTS>
    </AR-PACKAGE>
  </AR-PACKAGES>
</AUTOSAR>
"""

ARXML_CHOICE_CONTAINER = """<?xml version="1.0" encoding="UTF-8"?>
<AUTOSAR xmlns="http://autosar.org/schema/r4.0">
  <AR-PACKAGES>
    <AR-PACKAGE>
      <SHORT-NAME>EcucValues</SHORT-NAME>
      <ELEMENTS>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>FrIf</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/FrIf</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>FrIfGeneral</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/FrIf/FrIfGeneral</DEFINITION-REF>
              <SUB-CONTAINERS>
                <ECUC-CONTAINER-VALUE>
                  <SHORT-NAME>FrIfController</SHORT-NAME>
                  <DEFINITION-REF DEST="ECUC-CHOICE-CONTAINER-DEF">/AUTOSAR/EcucDefs/FrIf/FrIfGeneral/FrIfController</DEFINITION-REF>
                  <PARAMETER-VALUES>
                    <ECUC-NUMERICAL-PARAM-VALUE>
                      <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/FrIf/FrIfController/FrIfControllerBaudrate</DEFINITION-REF>
                      <VALUE>10000000</VALUE>
                    </ECUC-NUMERICAL-PARAM-VALUE>
                  </PARAMETER-VALUES>
                </ECUC-CONTAINER-VALUE>
              </SUB-CONTAINERS>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
      </ELEMENTS>
    </AR-PACKAGE>
  </AR-PACKAGES>
</AUTOSAR>
"""

# Two container instances and three indexed parameter values, deliberately
# written in reverse order so the parser has to sort by INDEX.
ARXML_MULTI_INSTANCE = """<?xml version="1.0" encoding="UTF-8"?>
<AUTOSAR xmlns="http://autosar.org/schema/r4.0">
  <AR-PACKAGES>
    <AR-PACKAGE>
      <SHORT-NAME>EcucValues</SHORT-NAME>
      <ELEMENTS>
        <ECUC-MODULE-CONFIGURATION-VALUES>
          <SHORT-NAME>Can</SHORT-NAME>
          <DEFINITION-REF DEST="ECUC-MODULE-DEF">/AUTOSAR/EcucDefs/Can</DEFINITION-REF>
          <CONTAINERS>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>CanHardwareObject</SHORT-NAME>
              <INDEX>1</INDEX>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Can/CanHardwareObject</DEFINITION-REF>
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Can/CanHardwareObject/CanObjectId</DEFINITION-REF>
                  <VALUE>7</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
              </PARAMETER-VALUES>
            </ECUC-CONTAINER-VALUE>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>CanHardwareObject</SHORT-NAME>
              <INDEX>0</INDEX>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Can/CanHardwareObject</DEFINITION-REF>
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Can/CanHardwareObject/CanObjectId</DEFINITION-REF>
                  <VALUE>3</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
              </PARAMETER-VALUES>
            </ECUC-CONTAINER-VALUE>
            <ECUC-CONTAINER-VALUE>
              <SHORT-NAME>CanConfig</SHORT-NAME>
              <DEFINITION-REF DEST="ECUC-PARAM-CONF-CONTAINER-DEF">/AUTOSAR/EcucDefs/Can/CanConfig</DEFINITION-REF>
              <PARAMETER-VALUES>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <INDEX>2</INDEX>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Can/CanConfig/CanSupportedBaudrate</DEFINITION-REF>
                  <VALUE>1000000</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <INDEX>0</INDEX>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Can/CanConfig/CanSupportedBaudrate</DEFINITION-REF>
                  <VALUE>125000</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
                <ECUC-NUMERICAL-PARAM-VALUE>
                  <INDEX>1</INDEX>
                  <DEFINITION-REF DEST="ECUC-INTEGER-PARAM-DEF">/AUTOSAR/EcucDefs/Can/CanConfig/CanSupportedBaudrate</DEFINITION-REF>
                  <VALUE>500000</VALUE>
                </ECUC-NUMERICAL-PARAM-VALUE>
              </PARAMETER-VALUES>
            </ECUC-CONTAINER-VALUE>
          </CONTAINERS>
        </ECUC-MODULE-CONFIGURATION-VALUES>
      </ELEMENTS>
    </AR-PACKAGE>
  </AR-PACKAGES>
</AUTOSAR>
"""


def parse(xml: str):
    result = ArxmlParser().parse_string(xml)
    assert result.warnings == []
    return result


def test_import_reference_value():
    """ECUC-REFERENCE-VALUE becomes a ``$ref`` entry and survives re-export."""
    config = parse(ARXML_REFERENCE).config
    canif = config["modules"]["CanIf"]
    assert canif["general"]["hrh_ref"] == {"$ref": "/EcucValues/Can/CanHardwareObject_0"}
    assert canif["name"] == "CanIf"

    reimported = ArxmlParser().parse_string(ArxmlExporter().export_string(config)).config
    assert reimported["modules"]["CanIf"] == canif


def test_import_choice_container():
    """Containers defined by an ECUC-CHOICE-CONTAINER-DEF are parsed as nested dicts."""
    config = parse(ARXML_CHOICE_CONTAINER).config
    frif = config["modules"]["FrIf"]
    assert frif["general"]["controller"]["controller_baudrate"] == 10000000

    reimported = ArxmlParser().parse_string(ArxmlExporter().export_string(config)).config
    assert reimported["modules"]["FrIf"] == frif


def test_import_multi_instance_index_paths():
    """INDEX on containers orders the list; INDEX on parameters orders the values."""
    config = parse(ARXML_MULTI_INSTANCE).config
    can = config["modules"]["Can"]
    assert [instance["object_id"] for instance in can["hardware_object"]] == [3, 7]
    assert can["supported_baudrate"] == [125000, 500000, 1000000]

    reimported = ArxmlParser().parse_string(ArxmlExporter().export_string(config)).config
    assert reimported["modules"]["Can"] == can
    assert [instance["object_id"] for instance in reimported["modules"]["Can"]["hardware_object"]] == [3, 7]


def test_parameter_without_definition_ref_is_reported():
    """Malformed parameter values are skipped with a warning instead of crashing."""
    xml = ARXML_REFERENCE.replace(
        '<DEFINITION-REF DEST="ECUC-REFERENCE-DEF">/AUTOSAR/EcucDefs/CanIf/CanIfGeneral/CanIfHrhRef</DEFINITION-REF>',
        "",
    )
    result = ArxmlParser().parse_string(xml)
    assert result.warnings
    assert "reference value without DEFINITION-REF" in result.warnings[0]


@pytest.mark.parametrize("xml_text", [ARXML_REFERENCE, ARXML_CHOICE_CONTAINER, ARXML_MULTI_INSTANCE])
def test_roundtrip_is_stable(xml_text):
    """export → import → export must be byte-identical (no information drift)."""
    first = ArxmlParser().parse_string(xml_text)
    exported_once = ArxmlExporter().export_string(first.config)
    exported_twice = ArxmlExporter().export_string(
        ArxmlParser().parse_string(exported_once).config
    )
    assert exported_once == exported_twice


def test_empty_string_value_survives_roundtrip():
    """A configured empty string must not be dropped as a missing VALUE."""
    config = {"version": "1.0", "project": {"name": "t"},
              "modules": {"Demo": {"name": "Demo", "enabled": True, "empty_text": ""}}}
    exported = ArxmlExporter().export_string(config)
    assert "<VALUE />" in exported
    result = ArxmlParser().parse_string(exported)
    assert result.warnings == []
    assert result.config["modules"]["Demo"]["empty_text"] == ""


def test_reference_has_matching_definition():
    """Every reference value the exporter emits has an ECUC-REFERENCE-DEF."""
    config = {"version": "1.0", "project": {"name": "t"},
              "modules": {"Demo": {"name": "Demo", "enabled": True,
                                   "general": {"hrh_ref": {"$ref": "/EcucValues/Can/Ho0"}}}}}
    values = ArxmlParser().parse_string(ArxmlExporter().export_string(config))
    assert values.config["modules"]["Demo"]["general"]["hrh_ref"] == {"$ref": "/EcucValues/Can/Ho0"}

    definitions = EcucDefinitionExporter().export_string(config)
    assert "ECUC-REFERENCE-DEF" in definitions
    assert "DemoHrhRef" in definitions
