"""Golden 基线测试（T4.2）：每份契约一个用例。

生成器属 TCL2 工具，需要可重复的输出证据。本测试把每份契约对应生成物的
sha256 与基线逐一比对：模板、配置或生成器的任何未预期改动都会变成具体失败。

无模板的契约（NO_TEMPLATE 缺口）不做静默 skip——它们登记在 KNOWN_NO_TEMPLATE，
用例断言"确实仍无产物"。缺口只能减少：一旦补上模板，这里会失败并提示登记基线，
从而保证缺口清单与仓库事实同步。

重建基线：
    python3 tools/yuleasr-configurator/scripts/golden_baseline.py --write
"""

from __future__ import annotations

import importlib.util
import json
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[3]
SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "golden_baseline.py"
CONTRACTS = ROOT / "config" / "contracts"

# 已登记的无模板契约（F6 / L4-3 缺口）。补齐模板后必须从此处移除并登记基线。
KNOWN_NO_TEMPLATE = {"boot", "cdd", "uartsx"}


def _load():
    spec = importlib.util.spec_from_file_location("golden_baseline", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


@pytest.fixture(scope="module")
def golden():
    return _load()


@pytest.fixture(scope="module")
def rendered(golden):
    return golden.compute_golden()


@pytest.fixture(scope="module")
def baseline(golden):
    data = golden.load_baseline()
    assert data, "golden 基线为空，请先运行 golden_baseline.py --write"
    return data


CONTRACT_MODULES = sorted(p.stem.split(".")[0] for p in CONTRACTS.glob("*.contract.json"))


def test_every_contract_has_a_case():
    """契约数必须与用例数一致，防止参数化漏掉某份契约。"""
    assert len(CONTRACT_MODULES) == len(list(CONTRACTS.glob("*.contract.json")))
    assert len(CONTRACT_MODULES) >= 91


@pytest.mark.parametrize("module", CONTRACT_MODULES)
def test_golden(module, rendered, baseline):
    key = module.lower()
    artifacts = rendered.get(key, {})
    if key in KNOWN_NO_TEMPLATE:
        assert not artifacts, (
            f"{module} 已能产生产物 {sorted(artifacts)}，请从 KNOWN_NO_TEMPLATE 移除并登记基线"
        )
        return
    assert artifacts, f"{module} 没有任何生成物；若属无模板缺口，需登记进 KNOWN_NO_TEMPLATE"
    expected = baseline.get(key, {})
    assert expected, f"{module} 不在基线中，请运行 golden_baseline.py --write 登记"
    missing = sorted(set(artifacts) - set(expected))
    stale = sorted(set(expected) - set(artifacts))
    assert not missing, f"{module} 新增产物未登记基线: {missing}"
    assert not stale, f"{module} 基线中的产物已不再生成: {stale}"
    drifted = [name for name in artifacts if artifacts[name] != expected[name]]
    assert not drifted, f"{module} 生成物哈希漂移: {drifted}（改动需随基线一起提交）"
