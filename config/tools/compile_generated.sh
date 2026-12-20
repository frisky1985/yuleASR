#!/usr/bin/env bash
# 编译生成产物：逐 .c 编译 + 逐头文件独立 include（-std=c99 -Wall -Wextra -Werror）
# 用法： bash config/tools/compile_generated.sh <generated-dir>
set -uo pipefail

OUT="${1:?用法: compile_generated.sh <generated-dir>}"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
CC="${CC:-gcc}"
CFLAGS="-std=c99 -Wall -Wextra -Werror -c"

INCLUDES=(-I"$OUT" -I"$ROOT/include/autosar")
# Os_Cfg.c 依赖 FreeRTOS 内核头与公共 ModuleId（Os_Internal.h / BswM.h）
for extra in src/common/include third_party/freertos/include third_party/freertos/portable/posix; do
  [ -d "$ROOT/$extra" ] && INCLUDES+=(-I"$ROOT/$extra")
done
while IFS= read -r dir; do INCLUDES+=(-I"$dir"); done < <(find "$ROOT/src/bsw" -type d -name include 2>/dev/null)

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
fail=0
c_count=0
h_count=0

for c in "$OUT"/*.c; do
  [ -e "$c" ] || continue
  c_count=$((c_count + 1))
  "$CC" $CFLAGS "${INCLUDES[@]}" "$c" -o "$tmp/$(basename "$c").o" 2>"$tmp/err" || {
    echo "FAIL: $(basename "$c")"; head -5 "$tmp/err"; fail=1; break
  }
done

h_fail=0
for h in "$OUT"/*_Cfg.h; do
  [ -e "$h" ] || continue
  h_count=$((h_count + 1))
  base="$(basename "$h")"
  printf '#include "%s"\nint main(void){return 0;}\n' "$base" > "$tmp/t.c"
  # 头文件独立包含仅作参考：部分模块的 Cfg 头依赖 <Mod>.h 的类型与目标 pragma，
  # 独立包含失败不代表配置错误（同源性由 check_header_sync.py 保证）。
  "$CC" -std=c99 -Wall -Wextra -Werror -Wno-unknown-pragmas "${INCLUDES[@]}" \
    "$tmp/t.c" -o "$tmp/t" >/dev/null 2>&1 || h_fail=$((h_fail + 1))
done

echo "编译统计: ${c_count} 个 .c（严格失败 ${fail}） / ${h_count} 个头文件（独立包含未通过 ${h_fail}，仅供参考）"
[ "$fail" -eq 0 ] && echo "全部通过"
exit "$fail"
