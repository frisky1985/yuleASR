"""T3.1 变体元模型回归用例。

覆盖三件事：
  1. 契约校验器对参数级 ``variant`` 的不变量（缺省继承、不得比模块更宽）；
  2. 仓库内 91 份契约的模块级/参数级 variant 取值合法；
  3. 生成器与已提交 schema 都暴露 ``variant`` 枚举（模块级）。
"""

import importlib.util
import json
from pathlib import Path

import pytest

REPO = Path(__file__).resolve().parents[3]
CONTRACTS_DIR = REPO / "config" / "contracts"
SCHEMAS_DIR = REPO / "tools" / "yuleasr-configurator" / "schemas"
VARIANT_VALUES = ["pre-compile", "link-time", "post-build"]


def _load(module_name: str, path: Path):
    spec = importlib.util.spec_from_file_location(module_name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


@pytest.fixture(scope="module")
def checker():
    return _load("check_contracts_t31", REPO / "config" / "tools" / "check_contracts.py")


@pytest.fixture(scope="module")
def generator():
    return _load(
        "generate_schemas_t31",
        REPO / "tools" / "yuleasr-configurator" / "scripts" / "generate_schemas.py",
    )


def _collect_issues(checker, contract):
    issues = []

    def add(severity, code, field, message):
        issues.append((severity, code, field, message))

    checker.check_variants(contract, add)
    return issues


def test_parameter_variant_cannot_be_wider_than_module(checker):
    contract = {
        "variant": "pre-compile",
        "parameters": [{"key": "general.x", "variant": "post-build"}],
    }
    issues = _collect_issues(checker, contract)
    assert [code for _, code, _, _ in issues] == ["E_VARIANT_WIDER"]


def test_parameter_variant_defaults_to_module_variant(checker):
    contract = {"variant": "link-time", "parameters": [{"key": "general.y"}]}
    assert _collect_issues(checker, contract) == []


def test_container_parameter_variant_is_checked(checker):
    contract = {
        "variant": "link-time",
        "parameters": [],
        "containers": [
            {
                "key": "blk",
                "name": "Blk",
                "multiplicity": "0..*",
                "parameters": [{"key": "size", "variant": "post-build"}],
            }
        ],
    }
    codes = [code for _, code, _, _ in _collect_issues(checker, contract)]
    assert codes == ["E_VARIANT_WIDER"]


def test_unknown_variant_value_is_rejected(checker):
    contract = {"variant": "runtime", "parameters": []}
    codes = [code for _, code, _, _ in _collect_issues(checker, contract)]
    assert codes == ["E_VARIANT_MODULE"]


def test_every_contract_declares_valid_variant():
    contracts = sorted(CONTRACTS_DIR.glob("*.contract.json"))
    assert contracts, "未找到契约文件"
    for path in contracts:
        data = json.loads(path.read_text(encoding="utf-8"))
        assert data.get("variant") in VARIANT_VALUES, path.name


def test_every_schema_exposes_variant_enum():
    schemas = sorted(SCHEMAS_DIR.rglob("*_schema.json"))
    assert schemas, "未找到模块 schema"
    for path in schemas:
        data = json.loads(path.read_text(encoding="utf-8"))
        prop = data.get("properties", {}).get("variant")
        assert prop is not None, f"{path} 缺少 variant"
        assert prop.get("enum") == VARIANT_VALUES, path.name
        assert prop.get("default") in VARIANT_VALUES, path.name


def test_generator_takes_variant_from_contract(generator):
    variants = generator.contract_variants()
    assert variants["can"] == "pre-compile"
    # Dem 有 Dem_Pbcfg.h/.c，契约声明 post-build
    assert variants["dem"] == "post-build"

    schema = generator.generate_module_schema("Can", {"enabled": True}, "link-time")
    assert schema["properties"]["variant"]["default"] == "link-time"
    assert schema["properties"]["variant"]["enum"] == VARIANT_VALUES
