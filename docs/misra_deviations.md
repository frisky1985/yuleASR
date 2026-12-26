# MISRA C:2012 Deviation Permits — yuleASR

## Document Information

| Property | Value |
|:---------|:------|
| Project | yuleASR — AUTOSAR BSW Platform |
| Standard | MISRA C:2012 Amendment 2 |
| Version | 2.0 |
| Date | 2026-07-26 |
| Config Source | `.yuleosh/ci-config.yaml` |

---

## 1. Overview

This document records all formal deviation permits for MISRA C:2012 rule violations
across the yuleASR BSW platform. Deviations are justified per AUTOSAR R21-11 conventions
and the MISRA deviation permit guidelines.

### Deviation Categories

| Category | Description |
|:---------|:------------|
| **Required (deviations)** | Required rule violations with formal deviation and technical justification |
| **Advisory (deviations)** | Advisory rule violations with documented pattern acceptance |
| **Exclude Paths** | Paths excluded from MISRA scanning entirely |

### Current Baseline

| Metric | Value | 来源 |
|:-------|:------|:-----|
| 扫描口径 | cppcheck 2.13.0 + `misra-addon-config.json` + `.cppcheck_suppressions` | 2026-12-26 实测 |
| 扫描文件数 | 455 | `misra_full_scan.py --print-baseline` |
| 违规总数 (total) | **1598** | 同上 |
| 已豁免 (deviated) | 1060 | 同上 |
| 未豁免 (required) | **538** | 同上，即门禁 `max_required` |
| 规则级全局抑制 | 64 条（上限锁定，只降不升） | `.cppcheck_suppressions`（只计生效前缀 `misra-c<年份>-`） |
| Active profile | `safety` | `ci-config.yaml` |

> **基线对齐评审（2026-12-26）**：total 1588 → **1598**、文件 446 → **455**、deviated 1050 → **1060**。
> `required` 精确保持 **538** 未变（无新增强制违规）；`Ecuc_*` 配置实例违规实测 **0**
> （其 8.4 问题已单独修复）。增量全部落在已批准 `deviated` 内，来自 P0-2/P0-3 的代码规模增长。
> 本次为**一次性对齐**，此后 `max_total` 只降不升，不得再以代码规模增长为由上调。
> 记录同时写入 `ci-config.yaml` 的 `gate.max_total` 注释与 `baseline.review_2026_12_26`。

> **口径变更（2026-12-24, P0-5/T5.1）**：旧文档的 `Advisory 66 / Fail threshold 13000` 已作废。
> 门禁阈值改为"实测基线 + 只降不升"；`required 58` 是旧口径数字，与任何真实扫描都未对齐。
> **`required 538` = 86（模块级偏差后残值）+ 452**：`DP-AUTOSAR-026`（`src/**` 的 11.9 豁免）
> 已降级为 `open-debt`，不再参与豁免 —— 通配偏差即使绑定 `occurrences`，也能一次性豁免整条规则
> （第三方验收实证：插入任意 `rule` + `src/**` + `occurrences` 即可 PASS），故一律禁止。
> **已知债务**：关闭规则级抑制后的原始扫描为 **55,731** 条（同一口径实测：cppcheck 2.13.0、
> 446 文件、空 `.cppcheck_suppressions`）。64 条生效的规则级全局抑制是 55,731 → 1,598 的主因，
> 该差异登记为 open debt，**不得**把"门禁绿"解读为"MISRA 合规"。
>
> **规则号标签（2026-12-24 第二轮验收 E6）**：cppcheck 2.13.0 的 misra addon 实际输出
> `misra-c2012-*` 编号；本仓库统一以 `misra-c2023-*` 作为对外标签（`misra_full_scan.py`
> 做一一对应的改写，C:2023 未新增规则号）。因此**抑制条目必须写成 `misra-c2012-*` 才生效**，
> `misra-c2023-*` 形同注释 —— 实测：抑制 `misra-c2023-8.4` 后 8.4 违规仍在，抑制
> `misra-c2012-8.4` 后消失。65 条惰性 c2023 条目已于 2026-12-24 删除。

---

## 2. Global Deviations (ci-config)

> **2026-12-24 撤回记录（P0-5/T5.1）**：本节列出的 `src/**` 通配偏差**全部失效**。
> 原因：通配偏差在门禁中属于 `pending` 项，实际上不豁免任何违规，却制造"已豁免"的假象；
> 现已从 `ci-config.yaml` 的 `deviations` 删除（43 条 `**/src/**`），safety profile 中 13 条
> `scope: "src/**"` 的许可与 `DP-AUTOSAR-026` 均改为 `status: "open-debt"`，仅作债务登记、不参与豁免。
> 门禁已加硬约束：**任何**通配偏差直接判失败（`wildcard_deviations: forbidden`），
> 与是否写 `occurrences` 无关。判定是**数据驱动**的：用本次扫描命中的文件集计算该
> pattern 的豁免范围，只要跨了多个模块根（`src/<模块>` 或 `src/bsw/<模块>`）即判失败 ——
> 因此 `src/b*`、`src/bsw/*`、`src/*` 这类"写起来不像通配"的 pattern 同样被抓到
> （第二轮验收 N3 实证：`src/bsw/*` 曾可零计数豁免整个 BSW 层）。
> 模块级偏差（如 `*/src/bsw/mcal/**`、`*/src/bootloader/**`）只覆盖单一模块根，仍然有效。
> 需要广域豁免时，只能在 `deviations` 里按具体文件/模块前缀逐条声明。

| # | 规则 | 原范围 | 状态 | 说明 |
|:-:|:-----|:------|:-----|:-----|
| G1–G6, G8–G10 | 20.9 / 7.2 / 5.8 / 15.7 / 2.7 / 15.6 / 8.8 / 5.7 / 10.8 | `src/**` | **已撤回** | 违规计入 ratchet 基线，不再豁免 |
| G7 | 11.5 | `src/bsw/mcal/**` | 保留 | 模块级（非通配）范围，作用于硬件寄存器访问 |
| DP-AUTOSAR-026 | 11.9 | `src/**` | **已降级 open-debt** | 452 条余量计入 `required`；待按文件收窄或修代码后逐条撤销 |

### 2.1 规则级全局抑制清单（64 条）

`.cppcheck_suppressions` 中形如 `misra-c2012-11.9`（不含 `:` 与文件路径）的条目会**关掉整条规则**。
2026-12-24 起该数量受门禁 `max_rule_wide_suppressions: 64` 约束，新增即失败，只能逐条撤销。
计数规则（三轮收紧后的最终口径）：
1. 注释不计入（`#` 与 `//` 开头的行都跳过）—— 否则"删一行注释 + 加一条抑制"即可绕过上限；
2. 只统计 `misra-c<年份>-` 前缀 —— 工具级条目（`unusedFunction` 等）不会隐藏 MISRA 违规；
3. 只统计**生效前缀** `misra-c2012-` 形态的条目 —— `misra-c2023-*` 在 cppcheck 2.13 下永不命中，
  若计入额度，就能"删一条惰性 + 加一条生效"，在上限内换掉一条规则（第二轮验收 N1 实证）。

撤销优先级（按隐藏量）：17.7 → 10.4 → 12.1 → 11.9 → 8.4 → 20.1 → 17.3 → 14.4。

---

---

## 3. Safety Profile Deviations (detailed permits)

The safety profile defines 26 deviation permits (DP-AUTOSAR-001 … 026), each with scope,
justification, and expiry date. 其中 DP-AUTOSAR-001/003/005/010/011/012/013/014/015/017/
018/019/026 的 `scope` 为 `src/**`，已按 §2 的规则降级为 `status: "open-debt"`
（仅登记债务、不参与豁免）；下表保留原始理由供复核，生效性以 `ci-config.yaml` 的
`status` 字段为准。

### DP-AUTOSAR-001: Rule 15.5 — Multiple Return Points

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-15.5 (Advisory) |
| Scope | `src/**` |
| Reason | AUTOSAR BSW error handling uses multiple-return pattern for early exits on failure conditions |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-002: Rule 17.7 — Unused Return Value

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-17.7 (Required) |
| Scope | `src/**/det*` |
| Reason | DET/TRACE diagnostic call return value intentionally unused |
| Expiry | 2027-01-21 |

### DP-AUTOSAR-003: Rule 2.5 — Include Guard

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-2.5 (Required) |
| Scope | `src/**` |
| Reason | AUTOSAR R21-11 §7.2 include guard naming (`_MODULE_H_` convention) |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-004: Rule 10.1 — Config Macro Boolean

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-10.1 (Required) |
| Scope | `src/**/cfg/*` |
| Reason | AUTOSAR config macro boolean flag pattern (STD_ON/STD_OFF) |
| Expiry | 2027-01-21 |

### DP-AUTOSAR-005: Rule 14.4 — Config Enum Coverage

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-14.4 (Required) |
| Scope | `src/**` |
| Reason | AUTOSAR config enum switch-case complete coverage, no default needed |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-006: Rule 8.13 — Pointer Const Qualification

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-8.13 (Advisory) |
| Scope | `src/bsw/services/pdur/**` |
| Reason | PduR API signature compatibility (non-const pointer interface) |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-007: Rule 11.4 — Convert to/from Pointer

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-11.4 (Required) |
| Scope | `src/bsw/services/ramsafety/**;src/bsw/mcal/**` |
| Reason | Hardware register access and RamSafety address mapping |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-008: Rule 15.1 — goto Statement

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-15.1 (Required) |
| Scope | `src/bsw/mcal/crypto/src/Crypto_MbedTLS.c;src/bsw/boot/src/Boot_Loader.c;src/bsw/services/mqtt/src/Mqtt_Tls.c` |
| Reason | `goto cleanup/fail` for error handling in crypto/bootloader/TLS contexts |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-009: Rule 19.2 — Union Use

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-19.2 (Required) |
| Scope | `src/bsw/mcal/wdg/include/Wdg_Hw.h;src/bsw/services/dem/legacy/**;src/bsw/services/dcm/legacy/**;src/bsw/services/wdgm/include/WdgM.h;src/micro-dds/src/serialization/cdr.c` |
| Reason | Union for hardware register mapping, legacy type polymorphism, and serialization |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-010: Rule 20.9 — Preprocessor Directive

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-20.9 (Required) |
| Scope | `src/**` |
| Reason | AUTOSAR R21-11 §8.4 requires `#if defined()` for config switches; intentional deviation |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-011: Rule 7.2 — Unsigned/Signed Mixing

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-7.2 (Required) |
| Scope | `src/**` |
| Reason | AUTOSAR embedded code mixes unsigned counters with signed Std_ReturnType; per AUTOSAR_SWS_PlatformTypes.pdf |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-012: Rule 5.8 — Tag Name Overlap

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-5.8 (Required) |
| Scope | `src/**` |
| Reason | AUTOSAR BSW config struct naming convention overlaps across modules; unique per module scope |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-013: Rule 15.7 — Empty Else

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-15.7 (Required) |
| Scope | `src/**` |
| Reason | AUTOSAR switch-case complete coverage pattern; no else needed as all cases handled |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-014: Rule 2.7 — Unused Parameter

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-2.7 (Required) |
| Scope | `src/**` |
| Reason | AUTOSAR BSW function signature compatibility requires unused params for API uniformity |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-015: Rule 15.6 — If/Else Depth

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-15.6 (Required) |
| Scope | `src/**` |
| Reason | AUTOSAR error-handling nested if/else pattern; any depth required for DET traceability |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-016: Rule 11.5 — Void Pointer Conversion

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-11.5 (Required) |
| Scope | `src/bsw/mcal/**;src/bsw/services/ramsafety/**;src/platform/**` |
| Reason | AUTOSAR hardware register and memory-mapped I/O requires void pointer conversion |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-017: Rule 8.8 — External Linkage

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-8.8 (Required) |
| Scope | `src/**` |
| Reason | AUTOSAR BSW inter-module API requires external linkage for service functions |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-018: Rule 5.7 — Tag Uniqueness

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-5.7 (Required) |
| Scope | `src/**` |
| Reason | AUTOSAR config type tag naming per module; tags unique within translation unit |
| Expiry | 2027-07-21 |

### DP-AUTOSAR-019: Rule 10.8 — Integer Casting

| Field | Value |
|:------|:-------|
| Rule | misra-c2012-10.8 (Required) |
| Scope | `src/**` |
| Reason | AUTOSAR integer type safe casting for Std_ReturnType and module IDs |
| Expiry | 2027-07-21 |

---

## 4. Advisory Accepted Patterns

The following advisory rules are accepted as project patterns (refer to corresponding
DP for justification):

| Advisory Rule | Linked DP |
|:--------------|:----------|
| misra-c2012-15.5 | DP-AUTOSAR-001 |
| misra-c2012-17.7 | DP-AUTOSAR-002 |
| misra-c2012-8.13 | DP-AUTOSAR-006 |
| misra-c2012-15.1 | DP-AUTOSAR-008 |
| misra-c2012-19.2 | DP-AUTOSAR-009 |
| misra-c2012-20.9 | DP-AUTOSAR-010 |
| misra-c2012-5.8 | DP-AUTOSAR-012 |
| misra-c2012-2.7 | DP-AUTOSAR-014 |
| misra-c2012-15.6 | DP-AUTOSAR-015 |
| misra-c2012-11.5 | DP-AUTOSAR-016 |
| misra-c2012-8.8 | DP-AUTOSAR-017 |
| misra-c2012-5.7 | DP-AUTOSAR-018 |
| misra-c2012-10.8 | DP-AUTOSAR-019 |

---

## 5. Excluded Paths

The following paths are excluded from MISRA scanning entirely:

| Path | Reason |
|:-----|:-------|
| `tests/**` | Test code — not production |
| `src/**/*_test.c` | Unit test files |
| `src/**/*_test.h` | Unit test headers |
| `src/**/legacy/**` | Legacy code scheduled for rework |
| `third_party/**` | Third-party dependencies |
| `build/**` | Build artifacts |
| `Drivers/**` | Vendor drivers |
| `Middlewares/**` | Vendor Middleware |
| `CMSIS/**` | CMSIS headers |

---

## 6. Code Categories

| Category | Paths | Action | Blocks CI |
|:---------|:------|:-------|:----------|
| Template | `src/yuleosh/templates/**` | Exclude | No |
| Third-party | `third_party/**`, `Drivers/**`, `Middlewares/**`, `CMSIS/**`, `vendor/**` | Alert | No |
| Business | `src/**` | Enforce | No |

---

## 7. Compliance Verification

### Verification Methods

| Method | Status | Evidence |
|:-------|:-------|:---------|
| Static Analysis (cppcheck) | ✅ Active | `.yuleosh/reports/misra-report.json` |
| Raw Output | ✅ Active | `.yuleosh/reports/misra-raw-output.txt` |
| CI L1 Gate | ✅ Active | `fail_threshold=13000` |
| Deviation Config | ✅ Active | `.yuleosh/ci-config.yaml` |

### Review Sign-off

| Role | Status |
|:-----|:-------|
| Safety Manager | Baseline accepted Phase 1 |
| Software Architect | Baseline accepted Phase 1 |
| Compliance Officer | Baseline accepted Phase 1 |

---

## 8. Change History

| Version | Date | Author | Changes |
|:--------|:-----|:-------|:--------|
| 2.0 | 2026-07-26 | CI Team | Full rewrite: reflect `.yuleosh/ci-config.yaml` deviations with 19 safety-profile DPs |
| 1.0 | 2026-04-29 | Compliance Team | Initial deviation permits for COM module |

---

## 9. References

1. MISRA C:2012 Guidelines for the Use of the C Language in Critical Systems
2. MISRA C:2012 Amendment 2
3. AUTOSAR R21-11 — Classic Platform
4. ISO 26262-6:2018 Road vehicles — Functional safety
5. `.yuleosh/ci-config.yaml` — Live deviation configuration
6. `tools/run_misra_check.sh` — MISRA check script
7. `tools/misra/fix_from_report.py` — Automated fix tool
