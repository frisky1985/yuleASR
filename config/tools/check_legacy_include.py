#!/usr/bin/env python3
"""遗留输入目录渗透检查（report-only）。

`config/input/` 是重构前的手写头目录，与 `src/**/include/` 同名。
若测试的 include 路径把 `config/input/services` 排在源码头之前，
测试编译时命中的是遗留头而不是交付头——单测通过也不能代表交付物正确。

本脚本统计：
  1. 仍在 include 路径中引用 `config/input` 的测试构建文件数；
  2. 遗留目录中仍存在的 `*_Cfg.h` 数量；
  3. 两者按模块名的重叠（即真正可能被遮蔽的头）。

默认只报告（exit 0）；--strict 时存在重叠即 exit 1。
"""

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--strict", action="store_true")
    args = parser.parse_args()

    cmake_files = sorted((ROOT / "tests").rglob("CMakeLists.txt"))
    referencing = []
    for path in cmake_files:
        text = path.read_text(encoding="utf-8", errors="ignore")
        if "config/input" in text:
            referencing.append(path.relative_to(ROOT))

    legacy = sorted((ROOT / "config" / "input").rglob("*_Cfg.h")) if (ROOT / "config" / "input").is_dir() else []
    delivered = {path.name: path for path in (ROOT / "src").rglob("*_Cfg.h")}
    shadowed = [path for path in legacy if path.name in delivered]

    print(f"测试构建文件总数        : {len(cmake_files)}")
    print(f"仍在 include 路径中引用 : {len(referencing)}")
    print(f"config/input 下遗留头   : {len(legacy)}")
    print(f"与交付头同名的（可遮蔽） : {len(shadowed)}")
    if shadowed:
        print("可遮蔽头样例: " + ", ".join(p.name for p in shadowed[:8]))
    for path in referencing[:5]:
        print(f"  引用: {path}")

    if args.strict and shadowed:
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
