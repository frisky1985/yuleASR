#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Golden 基线（T4.2）：每份契约对应生成物的 sha256。

存在的理由：生成器是 TCL2 工具，"生成的 C 代码看起来没问题"不构成鉴定证据。
把每份契约的产物哈希固化成基线，任何未预期的输出变化（模板改动、配置改动、
生成器回归）都会在 CI 里变成一次明确的失败，而不是悄悄进入交付编译。

- 基线是**逐产物**的 sha256，而非整目录一个哈希：失败时能直接指出是哪个模块的
  哪个文件变了。
- 渲染复用 `config/tools/generate_bsw_config.py` 的真实实现，不写中间文件。

用法：
    python3 tools/yuleasr-configurator/scripts/golden_baseline.py --write   # 重建基线
    python3 tools/yuleasr-configurator/scripts/golden_baseline.py           # 校验并打印漂移
"""

from __future__ import annotations

import argparse
import hashlib
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "config" / "tools"))

import generate_bsw_config as gen  # noqa: E402

BASELINE = Path(__file__).resolve().parents[1] / "tests" / "golden" / "baseline.json"
DEFAULT_CONFIG = ROOT / "config" / "bsw_config.json"
DEFAULT_TEMPLATES = ROOT / "config" / "templates"


def compute_golden(templates_dir: Path = DEFAULT_TEMPLATES, config_path: Path = DEFAULT_CONFIG) -> dict:
    """返回 {模块小写名: {产物文件名: sha256}}。"""
    cfg = gen.load_json(config_path)
    env = gen.build_environment(templates_dir)
    golden: dict = {}
    for tpl in gen.discover_templates(templates_dir):
        module = gen.module_name_from_template(tpl).lower()
        content = gen.render_template(env, tpl, cfg)
        digest = hashlib.sha256(content.encode("utf-8")).hexdigest()
        golden.setdefault(module, {})[tpl.name.replace(".j2", "")] = digest
    return golden


def load_baseline(path: Path = BASELINE) -> dict:
    if not path.is_file():
        return {}
    return json.loads(path.read_text(encoding="utf-8"))


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--baseline", default=str(BASELINE))
    parser.add_argument("--templates-dir", default=str(DEFAULT_TEMPLATES), help="模板目录（变异测试用）")
    parser.add_argument("--write", action="store_true", help="把当前生成结果写成新基线")
    args = parser.parse_args(argv)

    baseline_path = Path(args.baseline)
    golden = compute_golden(templates_dir=Path(args.templates_dir))

    if args.write:
        baseline_path.parent.mkdir(parents=True, exist_ok=True)
        baseline_path.write_text(
            json.dumps(golden, ensure_ascii=False, indent=2, sort_keys=True) + "\n",
            encoding="utf-8",
        )
        total = sum(len(v) for v in golden.values())
        print(f"基线已写入 {baseline_path}：{len(golden)} 个模块 / {total} 个产物")
        return 0

    baseline = load_baseline(baseline_path)
    drifts = []
    for module, artifacts in sorted(golden.items()):
        for name, digest in sorted(artifacts.items()):
            expected = baseline.get(module, {}).get(name)
            if expected is None:
                drifts.append(f"{module}/{name}: 基线缺失（新产物需 --write 登记）")
            elif expected != digest:
                drifts.append(f"{module}/{name}: 哈希漂移")
    for module, artifacts in baseline.items():
        for name in artifacts:
            if name not in golden.get(module, {}):
                drifts.append(f"{module}/{name}: 基线存在但生成器已不再产出")

    for drift in drifts:
        print(f"[FAIL] {drift}")
    total = sum(len(v) for v in golden.values())
    print(f"golden 校验：{len(golden)} 个模块 / {total} 个产物，{len(drifts)} 处漂移")
    return 1 if drifts else 0


if __name__ == "__main__":
    sys.exit(main())
