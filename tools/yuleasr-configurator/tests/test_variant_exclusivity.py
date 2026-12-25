"""check_variant_exclusivity.py 的变异测试。

门禁若永远不会变红就毫无价值。这里对 R1–R4 各构造一个必然违规的场景，
断言校验器真的报出来；再用真实仓库证明当前状态全绿。
"""

from __future__ import annotations

import importlib.util
import json
from pathlib import Path

import pytest

SCRIPT = (
    Path(__file__).resolve().parents[1]
    / "scripts"
    / "check_variant_exclusivity.py"
)


def _load():
    spec = importlib.util.spec_from_file_location("check_variant_exclusivity", SCRIPT)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


@pytest.fixture()
def checker():
    return _load()


def _case(tmp_path, module="Dem", variant="post-build", parameters=(), templates=()):
    """构造最小契约 + 模板目录，返回 main() 的退出码。"""
    contracts = tmp_path / "contracts"
    templates_dir = tmp_path / "templates"
    contracts.mkdir()
    templates_dir.mkdir()
    (contracts / f"{module}.contract.json").write_text(
        json.dumps(
            {
                "module": module,
                "variant": variant,
                "artifacts": [],
                "parameters": list(parameters),
            }
        ),
        encoding="utf-8",
    )
    for name, text in templates:
        (templates_dir / name).write_text(text, encoding="utf-8")
    return str(contracts), str(templates_dir)


def test_repository_is_clean(checker):
    """真实仓库：五条变体实例全部就位，应零违规。"""
    assert checker.main([]) == 0


def test_r1_pbcfg_on_link_time_module(checker, tmp_path, capsys):
    """link-time 模块不得出现 PBcfg 产物。"""
    contracts, templates = _case(
        tmp_path,
        module="NvM",
        variant="link-time",
        templates=[("Ecuc_NvM_PBcfg.c.j2", "/* x */")],
    )
    assert checker.main(["--contracts-dir", contracts, "--templates-dir", templates]) == 1
    assert "R1 NvM" in capsys.readouterr().out


def test_r2_post_build_param_without_pbcfg(checker, tmp_path, capsys):
    """标了 post-build 却没有任何 PBcfg 产物承接。"""
    contracts, templates = _case(
        tmp_path,
        parameters=[{"key": "post_build.nvm_storage_enabled", "variant": "post-build"}],
        templates=[("Ecuc_Dem_Lcfg.c.j2", "/* x */")],
    )
    assert checker.main(["--contracts-dir", contracts, "--templates-dir", templates]) == 1
    assert "R2 Dem" in capsys.readouterr().out


def test_r3_post_build_param_leaks_into_lcfg(checker, tmp_path, capsys):
    """post-build 参数漏进 Lcfg 模板。"""
    contracts, templates = _case(
        tmp_path,
        parameters=[{"key": "post_build.nvm_storage_enabled", "variant": "post-build"}],
        templates=[
            ("Ecuc_Dem_Lcfg.c.j2", "{{ module.post_build.nvm_storage_enabled }}"),
            ("Ecuc_Dem_PBcfg.c.j2", "{{ module.post_build.nvm_storage_enabled }}"),
        ],
    )
    assert checker.main(["--contracts-dir", contracts, "--templates-dir", templates]) == 1
    assert "R3 Dem" in capsys.readouterr().out


def test_r4_post_build_param_dropped(checker, tmp_path, capsys):
    """有 PBcfg 产物，但参数没被引用（生成时丢失）。"""
    contracts, templates = _case(
        tmp_path,
        parameters=[{"key": "post_build.nvm_storage_enabled", "variant": "post-build"}],
        templates=[("Ecuc_Dem_PBcfg.c.j2", "/* 空的 PBcfg，什么都没引用 */")],
    )
    assert checker.main(["--contracts-dir", contracts, "--templates-dir", templates]) == 1
    assert "R4 Dem" in capsys.readouterr().out


def test_container_param_uses_attribute_pattern(checker, tmp_path, capsys):
    """容器参数以 `block.block_size` 形式出现，必须能被识别为已引用。"""
    contracts, templates = _case(
        tmp_path,
        module="NvM",
        variant="link-time",
        templates=[
            ("Ecuc_NvM_Lcfg.c.j2", "{{ block.block_size | default(64) }}"),
        ],
    )
    # 容器参数通过 references 之外的路径声明，这里直接补一份带容器的契约。
    contract_path = Path(contracts) / "NvM.contract.json"
    contract = json.loads(contract_path.read_text(encoding="utf-8"))
    contract["containers"] = [
        {
            "key": "nvm_block",
            "parameters": [{"key": "block_size", "variant": "link-time"}],
        }
    ]
    contract_path.write_text(json.dumps(contract), encoding="utf-8")
    assert checker.main(["--contracts-dir", contracts, "--templates-dir", templates]) == 0
    assert "0 处违规" in capsys.readouterr().out
