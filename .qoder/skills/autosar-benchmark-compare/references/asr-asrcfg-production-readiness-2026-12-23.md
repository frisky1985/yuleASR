# yuleASR / ASRCFG 量产就绪度对标评估（2026-12-23）

> **评估口径**
> - 对象：**ASR** = 本仓 BSW 全栈（`src/bsw`，AUTOSAR Classic 风格，C99）；**ASRCFG** = 仓内配置工具 `tools/yuleasr-configurator`（Python FastAPI + Vue3/Electron）。
> - 方法：桌面评审 + 仓内可复现证据（文件路径、行号、命令输出），逐条标注"现有产物 / 未验证 / 推断"。
> - 标杆依据公开资料与通用量产经验（Vector MICROSAR + DaVinci Configurator Pro、ETAS RTA/ISOLAR、EB tresos），**未在本次环境实测**。
> - 重要前提修正：此前对标报告引用的 `.asrcfg/yuleASR-Configurator`（TS/pnpm/vitest，41 模块生成 123 个 `.c`）**不在本仓库、也未纳入 git**（`git ls-files | grep -c '^\.asrcfg/'` = 0）。本文只评估**仓内可复现**的部分。

---

## 一、结论摘要

| 对象 | 成熟度（L0–L4） | 一句话判断 |
|:-----|:----------------|:-----------|
| **ASR（BSW）** | **L2.2 / L4**（工程可用，未达量产候选） | 功能面铺得很宽、配置治理与门禁是真实亮点；但**安全机制未闭环 + 质量证据不可信 + 无台架**，不具备装车条件。 |
| **ASRCFG** | **L1.4 / L4**（内部 MVP，未达工程可用） | 编辑/校验/渲染骨架成立，但**自带配置校验 198 错、ARXML 非标准 ECUC、无变体、只生成头文件**，无法作为量产配置工具对外交付。 |

等级定义：L0 无 → L1 原型 → L2 工程可用（可复现构建/测试/配置）→ L3 量产候选（标准一致性 + 安全证据 + 台架）→ L4 量产（认证 + 支持体系）。

**判断更精确的表述**：
- 作为**开源教学/预研/内部原型平台**：已明显超出同类开源项目（配置契约 + 12 步门禁 + 243 项测试）。
- 作为**量产交付物**：差距不在"功能多少"，而在**四类硬门槛**——工具鉴定、标准一致性、安全机制闭环、硬件在环验证。这四项不补齐，功能再多也不能装车。

---

## 二、标杆的量产门槛（7 条硬指标）

| # | 门槛 | 标杆做法 | 依据 |
|:--|:-----|:---------|:-----|
| 1 | 功能安全流程 | ISO 26262 全流程：安全计划、HARA、FSR/TSR、安全案例、确认措施 | 公开认证资料 |
| 2 | 工具置信度 | 代码生成器/配置工具做**工具鉴定（TCL/TQL）**，否则产物需 100% 人工复核 | ISO 26262-8 §11/§12 |
| 3 | 标准一致性 | AUTOSAR CTT/一致性测试 + 标准 ECUC 元模型互操作（ARXML 与 OEM 工具链交换） | AUTOSAR 规范与量产项目实践 |
| 4 | MCAL 认证 | 芯片厂商 MCAL 随芯片提供并带认证包（EB/Vector/半导体厂） | 量产项目通行做法 |
| 5 | 质量证据 | MISRA 全量受控、覆盖率阈值、静态分析清零、`-Werror` 全量 | 量产代码准入 |
| 6 | 硬件验证 | HIL/台架 + 硅片实测 + 总线/时序证据 | 量产验证 |
| 7 | 交付与支持 | 版本一致性、制品签名/SBOM、SLA、CVE 响应、生命周期维护 | 量产供应链要求 |

---

## 三、量化现状（本仓实测）

| 指标 | 数值 | 来源 |
|:-----|:-----|:-----|
| BSW 源码规模 | 444 个 `.c` + 491 个 `.h`，**334,188 行** | `find src -name '*.c'\|wc -l` + `wc -l` |
| 已配置模块 | **88** 个 | `config/bsw_config.json` |
| 契约数 | **91** 份 | `ls config/contracts/*.contract.json` |
| ctest 用例 | **243**（全绿） | `ctest -N` |
| 单元测试文件 | **298** 个 `.c` / 68 子目录 | `tests/unit` |
| 需求标记 | `@req` **3120** 处 / 1878 唯一 ID | `grep -rn "@req" src` |
| 桩/未实现标记 | **50** 处 | `grep -rn "Not implemented\|TODO\|stub" src/bsw` |
| MISRA 违规（2026-11-02 全量） | **25,136**（Required 5,534 / Advisory 15,997 / Mandatory 3,605），扫 556 文件 | `docs/reviews/misra-2026-11-02/summary.json` |
| MISRA 已修 | 14 条规则/用例 | `fix-ledger.md` |
| MISRA 偏差 | 92 条（多为 `**/src/**` 通配，审批人 Safety Manager） | `.yuleosh/ci-config.yaml` |
| 覆盖率（机器证据） | 行 **63.53%**（43,066/67,784）、分支 51.0%、函数 65.9% | `.yuleosh/reports/c-coverage.json` |
| 覆盖率证据状态 | **stale**（git_sha `e68bc95d` ≠ HEAD，门禁判 BLOCKED） | `tools/check_coverage_gate.py` 实跑 |
| `-Werror` 覆盖 | `src/` 49 个 CMakeLists 中仅 **4** 个 | grep |
| HIL | **无**（全部 `ubuntu-latest`，`self-hosted` 0 次；`tests/hil` 为常量比对） | `.github/workflows/hil-tests.yml` |
| MCAL 芯片变体 | **仅 S32K312** + mock | `src/bsw/mcal/*/hw/` |
| OS 底座 | FreeRTOS Kernel **V11.1.0**，`configENABLE_MPU=0`、`configENABLE_ARM_MPU=0` | `FreeRTOSConfig.h:66,68` |
| CI 交叉编译 | 有 `cmake/toolchain-arm-none-eabi.cmake` + `gcc-arm-none-eabi` | `ci.yml:225-238` |
| 发布制品 | 源码/二进制/库 tar + SPDX 2.3 SBOM + GHCR；**无签名、无 provenance** | `release.yml`（grep `cosign\|gpg` = 0） |
| ASRCFG 测试 | pytest **12** 个用例、**0** 前端测试；配置器测试**未进 CI** | `tools/yuleasr-configurator/tests` |

---

## 四、八维评估

### D1 功能覆盖：宽而不深（⚠️ L2）

- **宽度**：MCAL 20 类（Can/Spi/Adc/Eth/Lin/Crypto…）、ECUAL 28 个（CanIf/CanTp/DoIP/SoAd/FrIf/J1939Tp…）、Service 覆盖 Com/PduR/NvM/Dcm/Dem/SecOC/Csm/E2E/WdgM/SoAd/TcpIp/SomeIp/WdgM，模块名基本对齐 AUTOSAR Classic BSW 目录。
- **深度不足的实证**（按实现行数升序）：`ipdum` 115 行、`ethsm` 125 行、`ramtst` 183 行、`ldcom` 219 行、`tm` 262 行、`linsm` 299 行；对比量产栈的典型量级（CanIf/Com/Dcm 各自数千行）。
- **层间错位**：`src/bsw/services/doip` 目录无 `.c`（实现散在 ECUAL/Service 两处），说明模块边界仍在演进。
- 标杆：矢量/ETAS 的每个 BSW 模块都有完整 API 子集实现、错误路径、状态机与时序约束，并随 AUTOSAR 版本做一致性回归。

### D2 标准一致性：最大结构性差距（❌ L1）

- **配置元模型非标准**：`*.contract.json` 是自研 schema（0.1），不是 ECUC XSD 派生；ARXML 导出根为 `AUTOSAR/ECU-EXTRACTORS/ECUC-VALUE`，`DEFINITION-REF` 为拼造路径（`yuleasr/core/arxml_handler.py:237,274`），**不能与 EB tresos/DaVinci 交换**。
- **无 AUTOSAR CTT/一致性测试证据**：仓内无 CTT 报告、无标准测试套件接入。
- 标杆：配置工具的第一硬指标是"能读写标准 ECUC ARXML 且双向无损"，这决定能否进入 OEM 既有工具链。

### D3 功能安全 ISO 26262：文档齐、机制缺（❌ L1.5）

- **有**：`docs/safety/safety-case.md`（711 行，GSN 34 节点，自评"满足 ASIL B"）、`SAFETY_MANUAL.md`、`asil-decomposition-report.md`（B(B)+QM(B)）、HARA/FMEDA/DFA。
- **缺**：
  - 工具鉴定只有 **TCL 表**（gcc/cppcheck/lcov 均 TCL2），**无 TQL、无独立评估记录** → 不满足 ISO 26262-8 §12；代码生成器同理（且生成器不在仓内，无法鉴定）。
  - **FFI 未隔离**：`configENABLE_MPU=0`，安全案例自承 D-FFI-001"无 MPU 隔离"。
  - **MC/DC 不达标**：`nvm 49.4%`、`ramsafety 20.0%`（阈值本身也只有 20–100%）。
  - 自承"cppcheck 非商业工具，量产认证建议 QAC/Tessy"——即**当前静态分析证据链在认证场景不成立**。
- 标杆：ASIL B 项目要求 MC/DC 100%（或经论证的降级）、工具鉴定包、MPU/时序监控等 FFI 机制落地。

### D4 信息安全 ISO 21434：Case 完整、实现是桩（❌ L1.5）

- `docs/cybersecurity/cybersecurity-case.md`（646 行）含资产/攻击树/TARA 骨架，自报 **3 个 P0 GAP**。
- **HSM 全桩**：`Crypto_Hsm.c:130-166` 服务分支只剩注释；`Crypto_Hsm_SecureBootVerify` 参数 `(void)` 后 `return E_NOT_OK`；`Boot_Hsm.c` 同样 stub。
- **密钥管理**：`keym_core.c`（1371 行）算法真实（mbedtls），但密钥存普通静态数组 `s_keym_key_storage`，无 HSM 隔离。
- **SecOC**：`secoc_core.c` 自述"简化 AES，生产应使用硬件加密"；`secoc_optimized.c:143` 仍 `CRC32 as placeholder`；验证失败不报 Dem（`SecOC.c:364` 被注释）。
- 标杆：HSM 驱动 + 密钥生命周期 + 安全启动验签（RSA/ECC/国密）+ 渗透测试报告 + SBOM→CVE 闭环。

### D5 质量证据：门禁形态好、数据不可信（⚠️ L2）

- **真实优势**：12 步闭环门禁（契约/漂移/头同步/宏冲突/位表/容器实例/跨参数约束/编译/ctest/审计）、新增 Std_Types 副本一致性检查；`sanitizers` + `ubsan` CI 作业；覆盖率与 MC/DC 都有 fail-closed 脚本。
- **硬伤**：
  - MISRA 基线 25,136 vs 门禁 `max_total 1547`——**门禁阈值与实测差一个数量级**，等于"门禁绿但不代表合规"。
  - 覆盖率 63.53%（且 stale），与量产常见 80%+ 有距离；文档声称的 81.7% 无产物支撑。
  - 静态分析只有 cppcheck，无 clang-tidy/scan-build；`-Werror` 仅覆盖 4/49 个生产 CMakeLists。
- 标杆：MISRA 全量清零或逐条偏差审批、覆盖率 80–90% + 变更覆盖率、静态分析多工具交叉、`-Werror` 全量。

### D6 工具链与工程化：本仓最强项（✅ L2.5）

- 单一真源：`bsw_config.json` + 91 份契约 → Jinja2 模板 → 生成物 → 交付头/源，`check_config_drift.sh` 自愈；`--check` 逐字节确定性；6 个源级同源文件；95/95 交付头契约覆盖。
- CI 有 ARM 交叉编译、sanitizers、e2e/uds/ota/multi-ecu/performance/security 等 20+ 作业。
- **但**：ASRCFG 只生成 `_Cfg.h`（92 个模板全是头），不生成 `.c` 配置实例；**无变体管理**（pre/link/post-build 全缺，grep = 0）；ARXML 私有；配置器测试 12 个且未进 CI；无 eslint 配置、无锁文件、无 Node engines 约束。
- 标杆：DaVinci/tresos 的核心卖点恰是**变体 + 标准 ARXML + 生成 .c/.h + 工程级引用校验 + 增量生成**，这正是 ASRCFG 当前缺的四项。

### D7 硬件与平台：单点验证（❌ L1）

- 仅 S32K312 一套 HW 后端（外加 mock），无第二颗芯片/多核/多板；无真实 HIL（`hil-tests.yml` 全 `ubuntu-latest`，`hardware` 选项无 job 消费）；无硅片实测证据。
- 启动/OTA 有实现，但 HSM 验签是 stub（`Boot_Hsm.c:84`），安全启动链未闭环。

### D8 交付与支持：可发布、不可交付客户（⚠️ L1.5）

- 有：CHANGELOG、SPDX SBOM、GHCR 镜像、Doxygen、多工作流。
- 缺：制品签名/provenance；版本记录不一致（`CHANGELOG.md` 1.7.0 vs `docs/changelog.md` 1.1.0）；需求追溯"看起来完整实际未闭环"（3120 个 `@req`，但门禁只校验 127 条，且报告自相矛盾：`coverage_pct 100` vs `test_coverage_pct 0`）；无 SLA/支持体系/CVE 响应流程。

---

## 五、量产门槛判定

| # | 门槛 | ASR | ASRCFG | 依据 |
|:--|:-----|:---:|:------:|:-----|
| 1 | ISO 26262 安全流程 | ⚠️ 文档全、执行缺 | ❌ 无 | safety-case 自承 FFI/MC-DC 缺口 |
| 2 | 工具鉴定（TCL/TQL） | ❌ 仅 TCL | ❌ 无 | `tool-limitations.md §6.2` |
| 3 | AUTOSAR 标准一致性 | ❌ 无 CTT 证据 | ❌ ARXML 非标 | `arxml_handler.py` |
| 4 | MCAL 认证 | ❌ 自研单芯片 | — | `mcal/*/hw/s32k312` |
| 5 | MISRA / 覆盖率 / 静态分析 | ❌ 25,136 / 63.5% stale / 单工具 | ❌ 无门禁 | 见 D5 |
| 6 | HIL / 台架 / 硅片 | ❌ 无 | — | `hil-tests.yml` |
| 7 | 变体与量产配置能力 | ⚠️ 仅 pre-compile 宏 | ❌ 全缺 | ASRCFG grep = 0 |
| 8 | 交付签名 / 版本一致性 / 支持 | ⚠️ 有 SBOM、无签名 | ⚠️ | `release.yml` |

**结论：ASR 满足 1.5/8，ASRCFG 满足 0/8（部分项各占一半）→ 两者均不具备量产交付条件。**

---

## 六、差距路线图（按"能否装车"排序）

### P0（阻断装车，必须先做）

| # | 事项 | 验收标准 | 量级 |
|:--|:-----|:---------|:-----|
| 1 | **安全机制闭环**：HSM 真驱动、MPU/FFI、SecOC 失败→Dem、FvM 非桩 | 至少一颗芯片上密钥不出 HSM、篡改报文产生 DTC、FFI 隔离有测试证明 | L |
| 2 | **配置工具进标准**：ARXML 按 ECUC XSD 双向、引用/CHOICE/多实例齐全 | 用 OEM/EB 导出的 ARXML 回灌不丢信息 | L |
| 3 | **变体管理**：pre/link/post-build + 参数级 postBuild + 生成 `.c` 实例 | 一份配置派生两套变体并各自编译通过 | M |
| 4 | **工具鉴定**：代码生成器 + 配置器 TCL/TQL 材料与独立评估 | 鉴定报告 + 产物 100% 复核或工具认证 | L |
| 5 | **质量证据重建**：MISRA 基线对齐实测、覆盖率 ≥80% 且非 stale、`-Werror` 全量 | 门禁阈值 = 真实值；CI 一次跑出可审计报告 | M |

### P1（进入量产候选）

6. HIL/台架：真实 DUT + CAN/LIN/Eth 收发 + 结果归档（`hil-tests.yml` 接 self-hosted）。
7. 第二颗芯片/多核支持（S32K3 之外的 MCAL 后端）。
8. MC/DC 补齐到 ASIL B 要求（NvM 49.4% → 目标值），或用论证降级。
9. 需求追溯闭环：`@req` ↔ 测试 ↔ 结果机器校验，覆盖 1878 个 ID。
10. 发布工程：制品签名（cosign/SLSA）、版本一致性、CVE 响应流程。

### P2（生态与效率）

11. ASRCFG 工程化：配置器测试进 CI、eslint/ruff/mypy、锁文件、增量生成、大工程基准。
12. 多人协作：Git 集成、编辑锁、审计日志。
13. 文档与代码对齐（`ENGINEERING_ASSESSMENT.md` 已过期；两份 changelog 合并）。

---

## 七、如果目标是"装车"，建议的最小可信路径

1. **阶段 1（预研→工程样件）**：锁定单芯片 + 单一功能子集（如车身 CAN 通信 + UDS 诊断），只承诺 L2 能力；把 P0-1/2/5 做到"可审计"，不追求模块数量。
2. **阶段 2（台架→量产候选）**：补 HIL 与工具鉴定；配置工具改为标准 ECUC；建立偏差审批与覆盖率趋势。
3. **阶段 3（量产）**：认证包（安全案例 + 鉴定 + 测试证据）+ 支持体系 + 供应链要求（SBOM/CVE/签名）。

**不要做的事**：不要再扩模块数量、不要再堆文档篇幅、不要用"文档声称的覆盖率"替代机器证据——这三件事对装车没有加分。

---

## 八、复现命令（评审者可直接跑）

```bash
cd /workspace
# 规模与模块
find src -name '*.c' | wc -l; find src -name '*.h' | wc -l
python3 -c "import json;print(len(json.load(open('config/bsw_config.json'))['modules']))"
ls config/contracts/*.contract.json | wc -l

# 质量证据
python3 -c "import json;d=json.load(open('.yuleosh/reports/c-coverage.json'));print(d['summary'] if 'summary' in d else d)"
python3 tools/check_coverage_gate.py .yuleosh/reports/c-coverage.json   # 预期 BLOCKED(stale)
grep -c "max_required\|max_total" .yuleosh/ci-config.yaml
grep -rn "Not implemented\|TODO\|stub" src/bsw --include='*.c' | wc -l

# 安全实现深度
grep -n "Not implemented" src/bsw/mcal/crypto/src/Crypto_Hsm.c src/bsw/boot/src/Boot_Hsm.c
grep -n "configENABLE_MPU" src/bsw/os/include/FreeRTOSConfig.h

# 配置器（Python 版，仓内唯一可复现）
cd tools/yuleasr-configurator && python3 - <<'PY'
import sys; sys.path.insert(0,'.')
from pathlib import Path
from yuleasr.core.code_generator import CodeGenerator
g=CodeGenerator(Path('/workspace/config/bsw_config.json'),Path('templates'),Path('/tmp/o'),schema_dir=Path('schemas'))
r=g.run(write=False); print('ok=',r.ok,'errors=',len(r.errors),'rendered=',len(r.rendered))
PY
```

---

## 九、未验证事项（诚实边界）

1. 未实际安装/运行 EB tresos、DaVinci、ISOLAR，标杆能力来自公开资料与通用经验。
2. 未重跑覆盖率构建；63.53% 来自 2026-11-01 产物（已 stale）。
3. 文档声称的 81.7% 覆盖率、209 项全绿、硬件实测 v1.5.0 均无仓内产物。
4. ASRCFG 的 pytest 未实际执行（依赖未装全）；"198 校验错误"来自只读调用 `CodeGenerator.run(validate=True)`。
5. HIL `hardware` 模式仅有配置项，无 job 消费。
