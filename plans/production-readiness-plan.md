# yuleASR 量产准备计划 (Production Readiness Plan)

> 版本: v0.2 (PR-0.1 基线重建后)
> 生成日期: 2026-11-01
> 目标: 基于第一性原理的量产就绪评估 + 分层任务拆解 + 反幻觉纪律

---

## 0. 反幻觉纪律 (Anti-Hallucination Rules)

1. **所有数字必须来自脚本输出** — `reports/baseline/summary.json`、`module-matrix-summary.json`、`misra-gate.json`。禁止凭记忆或估计填写。
2. **未验证的事实标记为 `[PENDING]`** — 不允许用"大约""可能"等模糊词替代真实数据。
3. **决策必须有记录** — 每个 D-n 决策记录选项、选择、理由、遗留风险。
4. **风险必须显式登记** — 不可静默接受 (如 FreeRTOS 无 ISO 26262 认证)。
5. **门禁阈值来自 `.yuleosh/ci-config.yaml`** — 不重复定义，不硬编码。

---

## 1. 事实基线 (Facts Baseline)

> 数据来源: `tools/capture_baseline.sh` → `reports/baseline/summary.json` + `module-matrix-summary.json`
> 捕获日期: 2026-10-31, git_sha: 26ac7e6d (dirty)

| ID | 事实 | 值 | 来源 |
|:---|:-----|:---|:-----|
| F1 | 模块实现总数 (src/bsw 下) | 103 | module-matrix-summary.json total_rows |
| F2 | 唯一模块名数 (大小写不敏感) | 94 | module-matrix-summary.json unique_modules |
| F3 | 精确重复实现组数 | 6 (ramtst, fim, ipdum, j1939tp, memif, xcp) | duplicate_groups |
| F4 | 大小写冲突组数 | 3 (doIP/doip, ethSm/ethsm, linSM/linsm) | name_collision_groups |
| F5 | 配置模板总数 | 92 (mcal 20 / ecual 25 / services 46 / os 1) | templates 目录计数 |
| F6 | 无模板模块数 (NO_TEMPLATE) | 2 (Boot, Cdd) | status_counts |
| F7 | 模板层级不匹配数 (TEMPLATE_LAYER_MISMATCH) | 9 (重复模块, 延迟至 PR-1.3) | status_counts |
| F8 | 无测试模块数 (NO_TEST) | 18 | status_counts |
| F9 | 覆盖率为 0 的模块数 (COVERAGE_ZERO) | 12 | status_counts |
| F10 | 低覆盖率模块数 (COVERAGE_LOW, <60%) | 17 | status_counts |
| F11 | MISRA required 违规总数 | 58 | summary.json misra.required |
| F12 | MISRA total 违规总数 | 1546 (deviated 1488) | summary.json misra.total |
| F13 | 单元测试总数 / 失败数 | 192 / 2-3 (Safety_Stack_UnitTest, test_dds1_tbf, Safety_Manager_UnitTest; 后两者偶发) | summary.json ctest |
| F14 | 行覆盖率 / 分支覆盖率 | 63.54% / 50.99% (295 文件) | summary.json coverage |
| F15 | 无需求模块数 (NO_REQUIREMENT) | 87 | status_counts |

---

## 2. 决策寄存器 (Decision Register)

| ID | 决策 | 选项 | 选择 | 理由 | 遗留风险 |
|:---|:-----|:-----|:-----|:-----|:---------|
| D1 | 安全目标等级 | ASIL-A/B/C/D | **ASIL-D** | BSW 含制动/转向/动力相关服务 (Dem/Dcm/WdgM/E2E/SecOC)，按最高等级统一要求 | — |
| D2 | OS 路线 | FreeRTOS / 自研 / 商用 RTOS | **FreeRTOS** | 现有实现基于 FreeRTOS V10.6.x/V11.x，迁移成本最低 | **RISK-01**: FreeRTOS 无 ISO 26262 认证，需在安全案例中声明使用条件或改用认证版 |
| D3 | 模块集合 (裁剪 vs 全量) | 全量 97 模块 / 核心子集 | **[PENDING]** | 待 PR-1.3 定主后决定：9 个重复模块 (doIP/FiM/Xcp/EthSM/IpduM/J1939Tp/LinSM/MemIf/RamTst) 需选 canonical 实现 | RISK-02: 重复实现可能导致链接冲突 / 维护混乱 |

### 风险登记

- **RISK-01**: FreeRTOS 缺少 ISO 26262 功能安全认证。
  - 缓解: 安全案例中声明 FreeRTOS 仅用于非安全相关调度，或采购 SafeRTOS 认证版。
  - 状态: 开放，需安全经理批准。
- **RISK-02**: 9 个模块存在 ecual/services 双份实现。
  - 缓解: PR-1.3 选定 canonical，删除另一份。
  - 状态: 开放，PR-1.3 处理。

---

## 3. 分层任务拆解 (8 Layers)

### L0 — 基础设施 (Infrastructure)

| 任务 | 命令级验收门禁 | 优先级 |
|:-----|:---------------|:-------|
| L0-1 基线捕获脚本 | `bash tools/capture_baseline.sh --record-only` 退出码 0，产出 summary.json | P0 |
| L0-2 可复现性校验 | 两次运行 summary.json 除时间戳/git_sha 外完全一致 | P0 |
| L0-3 模块关联矩阵 | `python3 tools/generate_module_matrix.py` 产出 CSV + summary JSON | P0 |

### L1 — 构建与测试 (Build & Test)

| 任务 | 命令级验收门禁 | 优先级 |
|:-----|:---------------|:-------|
| L1-1 修复失败用例 | ctest fail=0 (当前 3 个失败: Safety_Stack_UnitTest, test_dds1_tbf, Safety_Manager_UnitTest) | P0 |
| L1-2 覆盖率门禁硬化 | `coverage.enabled=true`，line≥60% / branch≥50% 阻断 CI | P0 |
| L1-3 覆盖率提升 | line≥80% / branch≥60% (量产目标) | P1 |

### L2 — 静态分析 (MISRA)

| 任务 | 命令级验收门禁 | 优先级 |
|:-----|:---------------|:-------|
| L2-1 MISRA required 清零 | `misra.gate.required=0` (当前 58)；**2026-11-09：compile_commands 权威口径下 src/ 生产 17.7 = 0、10.4 = 0（整改前 633 / 165 个唯一位置）**；yuleOSH 门禁因 include 路径不全对这两条呈 false-negative，58 为其余规则/口径差 | P0 |
| L2-2 通配偏差逐条复核 | `wildcard_deviations` 从 pending 转为逐条批准 | P1 |
| L2-3 MISRA total ratchet | total ≤ 1547 (只降不升) | P0 |

### L3 — 需求可追溯性 (Traceability)

| 任务 | 命令级验收门禁 | 优先级 |
|:-----|:---------------|:-------|
| L3-1 需求覆盖率 | 所有模块 requirement_count > 0 (当前 NO_REQUIREMENT 模块清零) | P0 |
| L3-2 人工审查 | human_reviewed_requirements == requirement_count | P1 |
| L3-3 导出 required MISRA 违规 CSV | `reports/misra-required-violations.csv` 含 rule/file/line/reason | P1 |

### L4 — 模块治理 (Module Governance)

| 任务 | 命令级验收门禁 | 优先级 |
|:-----|:---------------|:-------|
| L4-1 重复模块定主 | 9 个重复模块选定 canonical，删除另一份 | P0 |
| L4-2 模板层级对齐 | TEMPLATE_LAYER_MISMATCH=0 | P0 |
| L4-3 无模板补齐 | NO_TEMPLATE=0 | P1 |

### L5 — 安全机制 (Safety Mechanisms)

| 任务 | 命令级验收门禁 | 优先级 |
|:-----|:---------------|:-------|
| L5-1 E2E 保护覆盖 | Com 信号 E2E 保护率 100% (安全相关) | P1 |
| L5-2 SecOC 集成 | SecOC 与 PduR/Com 集成测试通过 | P1 |
| L5-3 WdgM 监控 | WdgM 监督实体覆盖率 ≥ 90% | P1 |

### L6 — 集成与发布 (Integration & Release)

| 任务 | 命令级验收门禁 | 优先级 |
|:-----|:---------------|:-------|
| L6-1 系统集成测试 | tests/integration/ 全部通过 | P1 |
| L6-2 发布包构建 | `release/` 产物完整，签名校验通过 | P2 |
| L6-3 文档完整性 | API 文档 + 安全案例 + 集成指南齐全 | P2 |

### L7 — CI/CD 门禁 (CI Gates)

| 任务 | 命令级验收门禁 | 优先级 |
|:-----|:---------------|:-------|
| L7-1 三门禁接入 CI | coverage + misra + traceability 全部 fail-closed | P0 |
| L7-2 可复现性 CI | 每次 PR 运行 capture_baseline 并 diff 摘要 | P1 |

---

## 4. 优先级总览

### P0 (量产阻断)
- L0-1/2/3: 基线基础设施
- L1-1/2: 测试修复 + 覆盖率门禁硬化
- L2-1/3: MISRA required 清零 + ratchet
- L3-1: 需求覆盖
- L4-1/2: 重复模块定主 + 模板对齐
- L7-1: CI 门禁接入

### P1 (量产成熟度)
- L1-3: 覆盖率提升至 80/60
- L2-2: 通配偏差复核
- L3-2/3: 人工审查 + MISRA 导出
- L4-3: 无模板补齐
- L5-1/2/3: 安全机制
- L6-1: 系统集成测试
- L7-2: 可复现性 CI

### P2 (发布完善)
- L6-2/3: 发布包 + 文档

---

## 5. PR 路线图

| PR | 名称 | 内容 | 依赖 |
|:---|:-----|:-----|:-----|
| PR-0.1 | 基线捕获 | capture_baseline.sh + summary.json | — |
| PR-0.2 | 模块矩阵 | generate_module_matrix.py + CSV | — |
| PR-0.3 | CI 三门禁 | coverage.enabled=true + misra/trace fail-closed | PR-0.1, PR-0.2 |
| PR-1.3 | 重复模块定主 | 9 个模块选 canonical | PR-0.2 |
| PR-3.1 | MISRA required 导出 | CSV 导出 58 条 required 违规 | PR-0.1 |
| PR-4.1 | 失败用例修复 | 3 个 ctest 失败修复 | PR-0.1 |

---

## 6. 复杂度整改排期（2026-11-08 立项）

> 依据：`reports/quality/production-readiness-2026-11-08.md` §3.4 / §5.9。
> 文件规模（170 个 >500 行）已按项目决策记为偏差豁免，**不在本排期范围**。

### 6.1 基线与目标

| 指标 | 基线（lizard，2026-11-08） | 目标 | 门禁 |
|:-----|:--------------------------|:-----|:-----|
| CCN > 30 | 13 | **0** | 阻断 |
| CCN > 20 | 47 | ≤ 10（其余转偏差） | 阻断 |
| CCN > 10 | 355 | 只降不升（棘轮） | 偏差 |
| 函数 > 100 行 | 63 | **0** | 阻断 |
| 函数 > 50 行 | 587 | 只降不升（棘轮） | 偏差 |
| 新增函数 | — | 主逻辑函数 CCN ≤ 10；分支拆分产生的取值/比较助手 ≤ 15 | 硬门禁 |

### 6.2 批次划分（按风险，非单纯按 CCN 排序）

| 批次 | 范围 | 函数数 | 风险 | 认证/测试依赖 |
|:-----|:-----|-----:|:-----|:--------------|
| **B1** | 解析/判断类低风险：`TcpIp_LocalIsValidTransition`(33)、`evaluate_predicate`(32)、`lexer_read_token`(31)、`SomeIpXf_Detransform`(36)、`SomeIpXf_Transform`(31) | 5 | 低 | 现有单测即可 |
| **B2** | 核心状态机：`NvM_MainFunction`(60, 451 行)、`CanTp_ProcessRxFrame`(52, 244 行) | 2 | 高 | 需先补状态迁移单测 |
| **B3** | 加密栈：`Csm_KeyDerive`(51)、`Csm_KeyExchangeCalcSecret`(40)、`Csm_KeyExchangeCalcPubVal`(39)、`csm_execute_crypto_op`(48)、`Crypto_AesProcessDecrypt`(39)、`Crypto_AesProcessEncrypt`(36) | 6 | 高 | 需加密向量回归 |
| **B4** | CCN 21–30：34 个（含 `content_filtered_topic`、`TcpIp`、`RamTst`、`EthTrcv`、`bl_secure_boot`、`isotp_core`、`Mqtt_Tls`、`LinSlave`、`e2e_dds_integration` 等） | 34 | 中 | 按模块单测 |
| **B5** | 函数 > 100 行：63 个（与 B1–B4 有重叠，去重后按文件拆函数） | 63 | 低 | 机械拆分 |

**执行顺序**：B1 → B2 → B3 → B4 → B5。理由：B1 见效快、风险低，可先建立重构与验证范式；B2/B3 是安全相关核心栈，必须在单测补强后再动；B5 在复杂度收敛后做机械拆分，避免重复改动。

### 6.3 每批验收（缺一不可）

1. `lizard src --csv` 复测：目标函数 CCN 达标，全仓 >10 / >50 行计数**不上升**（棘轮）
2. `ctest --test-dir build-native`：**209/209 全绿**
3. ASan/UBSan 构建无新增报错
4. `git diff` 仅含目标函数及其调用点，无行为变更（纯等价重构）
5. 报告 §3.4 / §5.9 数据同步更新

### 6.4 状态跟踪

| 批次 | 状态 | 完成函数 | 剩余 |
|:-----|:-----|:---------|:-----|
| B1 | ✅ 完成 | **5/5**：`TcpIp_LocalIsValidTransition` 33→4、`evaluate_predicate` 32→6、`lexer_read_token` 31→6、`SomeIpXf_Transform` 31→10、`SomeIpXf_Detransform` 36→9 | — |
| B2 | ✅ 完成 | **2/2**：`NvM_MainFunction` 60→3（拆 13 个助手）、`CanTp_ProcessRxFrame` 52→7（按帧类型拆 4 个助手 + MetaData 助手） | — |
| B3 | ✅ 完成 | **6/6**：`Crypto_AesProcessEncrypt` 36→11、`Crypto_AesProcessDecrypt` 39→11（提取 9 个共用助手）、`csm_execute_crypto_op` 48→7（按作业类型拆 6 个分支助手 + AES 公共入口）、`Csm_KeyDerive` 51→7、`Csm_KeyExchangeCalcPubVal` 39→9、`Csm_KeyExchangeCalcSecret` 40→8（共享 KDF 助手：用途权限检查/输入拼接/硬件哈希+XOR 回退 + 每函数 HW/SW 助手） | — |
| B4 | ✅ 完成 | **34/34**（7 组提交 6faef8e/18b3ffa/7525e3a/d5c7680/696335c/c7fbe42/23be86b）：组1 bootloader `bl_secure_boot_verify_cert_chain` 29→9、`scan_slots` 23→9；组2 E2E/DDS `E2E_SM_GetNextState` 24→8、`E2E_DDS_Check` 28→7、`E2E_DDS_Subscribe` 23→5、`dds_access_parse_permissions_xml` 24→9、`dds_crypto_encrypt_aes_gcm` 23→9；组3 Lin `LinSlave_HandleRxData` 28→8、`LinMaster_StateMachineHandler` 27→7、`LinNm_StateMachine` 27→8；组4 IsoTp `IsoTp_ProcessRxFrame` 28→10、`IsoTp_TxStateMachine` 23→8；组5 Crypto/HSM `S32K312_Hsm_AesGcmEncrypt` 26→4、`S32K312_Hsm_SelfTest` 23→6、`Crypto_MbedTLS_ProcessJob` 25→10、`Csm_KeyGenerate` 24→7、`Csm_Cfg_Aes128Cbc` 23→5；组6 网络 `EthTrcv_UpdateLinkState` 29→3、`UdpNm_ProcessStateMachine` 22→8、`EthSwt_ForwardFrameVlan` 22→6、`tcpip_socket_setopt` 22→3、`CanTp_MainFunction` 22→5、`Can_Write` 21→8、`Mqtt_ProcessStateMachine` 21→9、`Mqtt_Tls_CreateContext` 28→5；组7 `RamTst_ExecuteMarchC` 29→5、`BswM_EvaluateExpression` 25→10、`Xcp_ProcessCommand` 25→10、`RamSafety_RunMarchC` 25→7、`RamSafety_TriggerTest` 23→6、`Icu_ProcessInterrupt` 23→10、`Tel_Diag_ReadData` 21→4、`Dcm_ProcessReadDTCInformation` 21→2、`Boot_Update_Finalize` 21→6 | — |
| B5 | ✅ 完成 | **29/29**（6 组提交 d96a2f6/d3a89e7/a8c1ff2/4b656b8/2784abf/a93f1cd）：组1 Dcm 传输 `Dcm_TransferProcessRequestDownload` 191→65、`Dcm_TransferProcessRequestUpload` 191→65、`Dcm_TransferProcessTransferData` 117→60、`Dcm_ProcessRoutineControl` 110→65；组2 HSM/Boot `S32K312_Hsm_AesEcbEncrypt` 111→36、`S32K312_Hsm_AesEcbDecrypt` 108→36、`S32K312_Hsm_EccVerify` 102→34、`Boot_Loader_Main` 126→49、`sbl_main_boot` 102→28（同文件顺带拆 `EccSign` CCN 19→4、`sbl_main_init` CCN 16→8）；组3 Init `Dem_Init` 122→45、`Icu_Init` 121→27、`WdgM_Init` 116→63、`RamSafety_RunStartupTest` 106→56；组4 网络 `tcpip_dhcp_main_function` 117→19、`DoIP_ProcessDiagnosticMessage` 108→70、`DoIP_SendVehicleAnnouncement` 106→28、`DoIP_SoAdIfRxIndication` 106→64、`Mqtt_EncodeConnect` 108→25；组5 `BswM_CollectRulePorts` 111→44、`SecOC_ProcessRxPdu` 111→34、`FlStSt_LocalRunMarchCStep` 110→36、`NvM_EccHandler_HandleReadError` 109→60、`HeapProtection_Malloc` 105→33、`Fee_ProcessWriteJob` 101→48；组6 测试 `test_antrollback_health_gate` 128→23、`test_secure_boot_cert_chain` 116→94、`test_secure_boot_strict_verify` 112→99、`test_sm_interface_requests` 119→16、`test_function_group_basic` 108→88（断言与执行顺序逐字保留） | — |

### 6.5 进度快照（2026-11-09，B5 完成后，全部批次收官）

| 指标 | 基线 | 当前 | 变化 |
|:-----|-----:|-----:|:-----|
| CCN > 30 | 13 | **0** | −13 ✅ 达标 |
| CCN > 20 | 47 | **0** | −47 ✅ 达标（目标 ≤10，超额完成） |
| CCN > 10 | 355 | **313** | −42 |
| 函数 > 50 行 | 587 | **568** | −19 |
| 函数 > 100 行 | 63 | **0** | −63 ✅ 达标 |
| ctest | 209/209 | **209/209** | 保持全绿 |

> **说明**：① `content_filtered_topic.c` 拆分出的 `cft_read_predicate_field`(CCN 13) 与 `cft_compare_numeric_field`(CCN 15) 属 switch 分支助手，落在 ≤15 的偏差带内，未突破"助手 ≤15"约定；主逻辑函数 `evaluate_predicate` 32→6、`lexer_read_token` 31→6。② `SomeIpXf.c` 拆分出 8 个助手函数，其中 `SerializeScalar`/`DeserializeScalar`(CCN 14、len 57/58) 同为分支助手，落在 ≤15 偏差带内；两个主函数降至 ≤10。全仓 CCN>10 净降有限即因拆分助手从原大函数中独立计数所致，属预期现象；函数 >50 行 +2 亦为此原因（但 >100 行 −2，收益真实）。③ 修复了一处命名冲突：静态助手原名 `SomeIpXf_DeserializeString` 与公共 API 同名，改为 `SomeIpXf_DeserializeStrElem`。④ **B2 行为修正记录**：`NvM_MainFunction` 原实现中 READ 冗余副本 CRC 不匹配路径的 `jobComplete = FALSE;` 处于注释状态（标记 `[MISRA Advisory] Redundant`），即原行为是该路径当周期完结作业；重构严格保留此语义（`Nvm_ValidateReadCrc` 冗余路径返回 TRUE），差异曾导致 3 个 nvm_test 用例失败，修正后 209/209 全绿。⑤ `CanTp_ProcessRxFrame` 拆分出 `CanTp_StoreRxMetaData` 与 `CanTp_ProcessRxSF/FF/CF/FC` 共 5 个助手，`CanTp_ProcessRxCF`(CCN 15) 落在 ≤15 偏差带。⑥ **B3 加密栈语义保留记录**：`Csm_KeyDerive` 软件 KDF 成功路径中 `hashOutLen` 截断赋值被注释（`[MISRA Advisory] Redundant`），即原语义为成功路径恒按 `CSM_MAX_HASH_LENGTH` 拷贝——重构以 `Csm_KdfHash(clampHwLen=FALSE)` 严格保留；PubVal/Secret 两函数该赋值有效，走 `clampHwLen=TRUE`。三处 XOR 回退系数各异（KeyDerive `counter+j`、PubVal `j*0x37`、Secret `j*0x53`），统一由 `Csm_KdfXorFallback(mul, add)` 参数化保留。⑦ B3 拆分助手 `Csm_KeyDeriveTryHw`(14)、`Csm_KeyExchangePubValTryHw`(13)、`Csm_KeyExchangeSecretTryHw`(13) 落在 ≤15 偏差带；三个主函数均降至 ≤10。⑧ 函数 >50 行较 B2 快照 +5（588→593）为拆分助手独立计数所致，>100 行 −6（59→53）收益真实。⑨ **B4 语义保留记录**：`Xcp_ProcessCommand` 保留原死代码路由（`cmd >= 0xC0` 先行短路使 DAQ/PGM 分支不可达）；`RamSafety_TriggerTest` QUICK 路径保留原实现"末尾 `result = E_OK;` 覆盖校验结果"的行为并加注释；`Csm_KeyGenerate` 保留"异步入队失败不做软件回退"语义；`S32K312_Hsm_SelfTest` 保留 Test1 未启用=整体失败、Test2/3 未启用=中性跳过的门控差异；`RamTst_ExecuteMarchC` 以函数指针表保留 M0–M5 各相位校验模式/方向切换/降序地址三元式；`tcpip_socket_setopt` 与 `Tel_Diag_ReadData` 首批拆分助手（CCN 20/18）超出 ≤15 偏差带，均已返工二次拆分达标。⑩ 全仓 CCN 16–20 带现存 63 个，属 ≤20 目标带内的棘轮观察项。⑪ 行数口径沿用量产报告权威命令（`lizard src --csv`，col2=CCN、col5=函数跨行 length，含空行与注释），与 6.1 基线一致；>100 行 63→29 中 B1–B3 贡献 −10、B4 贡献 −24。⑫ **B5 语义保留记录**：`DoIP_SendVehicleAnnouncement` 保留"声明头部 payload=32 但 syncStatus 非零会写第 33 字节"的原实现越界疑点（加注释，未修复）；`HeapProtection_Malloc` 保留冗余 `free_size` 检查；`Boot_Loader_Main`/`sbl_main_boot` 保留 goto fail 失败路径转换顺序；测试函数拆分将 `TEST_ASSERT` 宏内 `return -1` 的失败传播改为助手返回值逐级透传，断言文本与执行顺序逐字保留。⑬ 组2 验收时同文件顺带拆分 `EccSign`(CCN 19→4) 与 `sbl_main_init`(CCN 16→8)，超出 B5 行数范围但消除 CCN>15 残留，属低风险附加收益。⑭ **B5 完成后全仓**：CCN 峰值 20（`dds_security_error_string`、`CanSM_MainFunction`），CCN 16–20 带剩 49 个，平均 CCN 3.92（7,410 函数）；6.1 三项阻断门禁（CCN>30=0、CCN>20≤10、>100 行=0）全部达标，CCN>10/>50 行两项棘轮持续下降。

---

## 7. P0 可执行任务清单（2026-12-24 对标评估后重建）

> **替代关系**：本节替代 §1 的 F11/F12/F14（旧基线）与 §4 的 P0 列表。旧数字 `MISRA required 58 / total 1546` 已被 2026-11-02 全量扫描（`docs/reviews/misra-2026-11-02/summary.json`：Required 5,534 / Total 25,136）推翻；覆盖率 63.53% 的产物已 stale（`git_sha e68bc95d ≠ HEAD`）。
> **来源**：`.qoder/skills/autosar-benchmark-compare/references/asr-asrcfg-production-readiness-2026-12-23.md`
> **统一规则**：分支 `feat/p0-<n>-<slug>`；先写失败验收再实现；**不得**用 `|| true`、放宽阈值、删除测试来变绿；每任务完成 = `verify_all.sh` 全绿 + `ctest` 全绿 + 审计八维 0 + 报告追加一节 + commit/push。
> **总验收**：`bash config/tools/verify_all.sh && bash scripts/p0_gate.sh`

### 7.1 P0-1 安全机制闭环（工作量 L，硬件依赖最高）

**T1.1 HSM 信任根后端注入**
- 现状：`src/bsw/mcal/crypto/src/Crypto_Hsm.c:130-166` 服务分支仅存注释；`Crypto_Hsm_SecureBootVerify`（L235-255）参数 `(void)` 后固定 `return E_NOT_OK`；`src/bsw/boot/src/Boot_Hsm.c:84` 固定返回 `BOOT_E_HSM_VERIFY`。
- 改动：定义 `Crypto_Hsm_BackendType` 函数指针表（AesGcm / MacVerify / Random / KeyImport）；host 后端接 mbedtls（`src/crypto_stack` 已有），target 后端保留 S32K3 HSM 驱动；未注入后端时 **fail-closed**（拒绝服务 + Det），不再静默成功。
- 验收：
```bash
grep -c "Not implemented" src/bsw/mcal/crypto/src/Crypto_Hsm.c src/bsw/boot/src/Boot_Hsm.c   # 期望 0 0
grep -n "return E_NOT_OK" src/bsw/mcal/crypto/src/Crypto_Hsm.c | grep -c "void"             # 期望 0（无条件失败路径清零）
ctest -R crypto_hsm --output-on-failure                                                     # 新增 ≥3 用例（成功/失败/篡改），全绿
```

**T1.2 SecOC 验证失败上报 Dem**
- 现状：`src/bsw/services/secoc/src/SecOC.c:364` 的 `Dem_ReportErrorStatus` 被注释；`secoc_optimized.c:143` 仍以 CRC32 占位。
- 改动：恢复 Dem 上报（事件 ID 走契约参数 `SecOC.general.dem_event_id`）；用弱符号避免 SecOC→Dem 反向依赖；删除 CRC32 占位或标注为仅测试后端。
- 验收：
```bash
grep -c "Dem_ReportErrorStatus" src/bsw/services/secoc/src/SecOC.c    # 期望 ≥1
grep -c "CRC32 as placeholder" src/bsw/services/secoc/src/secoc_optimized.c  # 期望 0
ctest -R secoc --output-on-failure                                     # 全绿，含 mock 断言"MAC 失败 → Dem 计数 +1"
```

**T1.3 密钥句柄化（明文不出后端）**
- 现状：`src/bsw/services/keym/src/keym_core.c` 用普通静态数组 `s_keym_key_storage` 存密钥。
- 改动：KeyM 只持有 `Crypto_Hsm_KeyHandleType`；明文仅存在于 HSM 后端内部（host 后端用后立即零化）；导出 API 不返回明文指针。
- 验收：
```bash
grep -rln "s_keym_key_storage" src/bsw/services/keym/src          # 期望仅后端实现 1 个文件
ctest -R "keym|hsm" --output-on-failure                           # 全绿，且含"API 无明文导出"断言
```

**T1.4 FFI/MPU 决策落地（实现或登记偏差，二选一）**
- 现状：`src/bsw/os/include/FreeRTOSConfig.h:66,68` 均为 `0`；安全案例 D-FFI-001 自承"无 MPU 隔离"。
- 改动：A) 启用 Cortex-M MPU + 任务区域隔离测试；或 B) 在 `docs/safety/ffi-decision.md` 登记偏差（编号/理由/审批人/到期日）+ 单任务无共享写论证。
- 验收：
```bash
python3 tools/check_ffi_decision.py            # 新脚本：配置=0 时必须存在有效偏差登记，否则 exit 1
bash config/tools/verify_all.sh                # 13/13（新增该检查为第 13 步）
```

### 7.2 P0-2 配置工具进入标准 ECUC（工作量 L，可独立开工）

**T2.1 导出符合标准 ECUC 元模型**
- 现状：`tools/yuleasr-configurator/yuleasr/core/arxml_handler.py:237,274` 根为 `AUTOSAR/ECU-EXTRACTORS/ECUC-VALUE`，`DEFINITION-REF` 为拼造路径。
- 改动：vendor AUTOSAR 4.4.0 ECUC XSD（`schemas/ecuc/`）；导出改为 `AR-PACKAGES → ECUC-MODULE-CONFIGURATION-VALUES`，`DEFINITION-REF` 指向真实容器定义路径。
- 验收：
```bash
grep -c "ECU-EXTRACTORS" tools/yuleasr-configurator/yuleasr/core/arxml_handler.py   # 期望 0
python3 tools/yuleasr-configurator/scripts/validate_arxml.py                        # lxml XSD 校验，exit 0
```

**T2.2 导入 reference / CHOICE / 多实例**
- 现状：仅解析 3 类参数值，多实例被拍平（`arxml_handler.py:109-150`）。
- 改动：解析 `ECUC-REFERENCE-VALUE`、`ECUC-CHOICE-CONTAINER`、多实例 `DEFINITION-REF` 索引路径。
- 验收：
```bash
pytest tools/yuleasr-configurator/tests/test_arxml_import.py -q    # 引用/CHOICE/多实例 各 1 用例
```

**T2.3 往返无损门禁**
- 验收：
```bash
python3 tools/yuleasr-configurator/scripts/arxml_roundtrip.py --strict   # 88 模块 import→export→import 结构 diff=0
```

**T2.4 修复自带配置校验 198 错**
- 现状：`CodeGenerator.run(validate=True)` → `ok=False errors=198 rendered=0`（schema `name.const` 小写 vs 配置 `LinTp` 大写；`Mcu.clock` 缺 `default_setting`）。
- 验收：
```bash
python3 tools/yuleasr-configurator/scripts/self_check.py     # 期望 ok=True errors=0 rendered=92
```

### 7.3 P0-3 变体管理与 .c 生成（工作量 M）

**T3.1 变体元模型**
- 改动：schema 增加 `variant: preCompile|linkTime|postBuild`（模块级 + 参数级）；契约同步字段。
- 验收：
```bash
grep -rl '"variant"' tools/yuleasr-configurator/schemas | wc -l     # 期望 >0
python3 config/tools/check_contracts.py                              # 0 error
```

**T3.2 生成 `.c` 配置实例（先 Dem + Pwm）**
- 改动：新增 `*_Lcfg.c.j2` / `*_PBcfg.c.j2`，复用 `config/templates` 现有 artifact 机制（`kind=source`）。
- 验收：
```bash
ls /tmp/gen/Ecuc_Dem_Lcfg.c /tmp/gen/Ecuc_Pwm_PBcfg.c                # 均存在
gcc -std=c99 -Wall -Wextra -Werror -c /tmp/gen/Ecuc_Pwm_PBcfg.c -o /tmp/x.o   # 0 error
grep -c "postBuild" /tmp/gen/Ecuc_Dem_Lcfg.c                         # 期望 0（postBuild 参数不入 Lcfg）
```

**T3.3 变体互斥性测试**
- 验收：
```bash
python3 tools/yuleasr-configurator/scripts/check_variant_exclusivity.py   # exit 0：postBuild 参数仅出现在 PBcfg
```

### 7.4 P0-4 工具鉴定（工作量 L，依赖 P0-2/P0-3 产物）

**T4.1 工具清单 + TCL/TQL 定级**
- 现状：`docs/compliance/tool-limitations.md §6.2` 仅有 TCL 表，无 TQL、无鉴定套件。
- 验收：
```bash
python3 tools/check_tool_qualification.py          # 每个工具 5 字段（用途/版本/TCL/TQL/鉴定方法）齐全，无 TBD
```

**T4.2 生成器验证套件（golden + 变异）**
- 验收：
```bash
pytest tools/yuleasr-configurator/tests/test_golden.py -q    # ≥91 用例（每契约 1 个 golden sha256）
python3 tools/yuleasr-configurator/scripts/mutation_check.py # 10/10 变异被检出
```

**T4.3 鉴定报告与限制声明**
- 验收：
```bash
python3 tools/check_tool_qualification.py --report          # 报告章节齐全，且与 tool-limitations 交叉引用一致
```

### 7.5 P0-5 质量证据重建（工作量 M，最高性价比，建议先做）

**T5.1 MISRA 基线与门禁对齐**
- 原状：实测 25,136（Required 5,534，**2026-11-02 评审口径**：含 `.h` 重复扫描后再去重，与本次 cppcheck 2.13.0 全量口径不同源），`ci-config.yaml` 为 `max_total 1547 / max_required 58`；92 条偏差中大量 `**/src/**` 通配。
- 改动：HEAD 全量重扫 → 阈值改为实测基线并登记棘轮计划；通配偏差拆到文件级；**所有通配豁免一律禁止**（含绑定 `occurrences` 的形式，`DP-AUTOSAR-026` 降级 `open-debt`）；规则级抑制上限 64 条（只计生效前缀 `misra-c2012-`，注释/惰性 c2023 条目不计数）；新增 `min_total_violations` 防截断、偏差必须带理由/批准人/失效日。
- 验收：
```bash
python3 .yuleosh/tools/misra_full_scan.py --print-baseline     # 输出的 total/required 与 ci-config 完全一致
python3 .yuleosh/tools/misra_full_scan.py --gate               # exit 0
grep -c '\*\*/src/\*\*' .yuleosh/ci-config.yaml                # 期望 0
```

**T5.2 覆盖率证据非 stale**
- 改动：HEAD 重建 gcovr → 覆盖 `.yuleosh/reports/c-coverage.json`；`git_sha` 与 HEAD 一致、`git_dirty=false`；阈值取实测向下取整留 ~0.3pt 余量；分母剔除 `src/**/tests`（48 个测试源文件、自身 97.96%，曾把行覆盖率抬高 3.4pt）；新增模块级下限（13 个前缀）防"总量达标、单模块塌陷"。
- 验收：
```bash
python3 tools/check_coverage_gate.py .yuleosh/reports/c-coverage.json    # PASS（不再 EVIDENCE FAIL）
```

**T5.3 `-Werror` 全量**
- 现状（整改前）：`src/` 49 个 CMakeLists 仅 4 个带 `-Werror`。
- 结论（2026-12-24 完成）：**49/49 全部注入 `-Werror`，全量构建 `error:` = 0**。见 §7.10 的实测与豁免清单。
- 验收：
```bash
find src -name CMakeLists.txt | wc -l                                        # 49
grep -rl "Werror" $(find src -name CMakeLists.txt) | wc -l                    # 期望 49
cmake --build build-native -j"$(nproc)" 2>&1 | grep -c "error:"               # 期望 0
```

**T5.4 五项统一门禁**
- 改动：新增 `scripts/p0_gate.sh`（G1 MISRA / G2 覆盖率 / G3 -Werror / G4 配置门禁 / G5 门禁回归用例），
  任一 FAIL 即 exit 1；`.github/workflows/ci.yml` 新增 `p0-gate` job 引用该脚本。
- 验收：
```bash
bash scripts/p0_gate.sh        # 退出码 0，矩阵 5/5 PASS
```

### 7.6 执行顺序与依赖

| 顺序 | 任务组 | 依赖 | 可并行 |
|:--|:--|:--|:--|
| 1 | P0-5（T5.1→T5.2→T5.3→T5.4） | 无 | 与其他组并行 |
| 2 | P0-2（T2.1→T2.4） | 无 | 与 P0-5 并行 |
| 3 | P0-1（T1.1→T1.3→T1.2→T1.4） | 硬件后端（host 可先做） | 与 P0-2 并行 |
| 4 | P0-3（T3.1→T3.3） | P0-2 的元数据（可先行占位） | 否 |
| 5 | P0-4（T4.1→T4.3） | P0-2 + P0-3 产物 | 否 |

**禁止事项**：为过门禁放宽 `.yuleosh/ci-config.yaml` 阈值（T5.1 的基线对齐须留评审记录）；用 `|| true` 包裹新增检查；删除或跳过失败用例；把 `Not implemented` 改成注释而非实现。

**回滚策略**：每组独立分支 + 独立提交；P0-1 涉及安全机制，若后端注入导致既有 247 用例回归，整组回滚而不做局部降级。

### 7.7 实测基线记录（2026-12-24，T5.1/T5.2）

| 指标 | 旧值 | 实测（2026-12-24, HEAD 现场复测） | 备注 |
|:-----|:-----|:-----------------------------------|:-----|
| MISRA total | 1547（门禁值，从未对齐） | **1588** | cppcheck 2.13.0，446 文件 |
| MISRA required | 58（旧口径） | **538** | = 86（模块级豁免后残值）+ 452（DP-AUTOSAR-026 降级 open-debt） |
| 通配偏差 | 43 + 13 条 `src/**` | **0** | 通配豁免一律禁止（含绑定 `occurrences` 的形式） |
| 规则级全局抑制 | 177（无约束） | **64（锁定上限）** | 只统计生效前缀 `misra-c2012-*`；注释与惰性 c2023 条目不计数，新增即失败 |
| 行覆盖率 | 63.53%（stale） | **73.83%**（47580/64445） | 247 用例全跑（ctest），gcovr 8.6；已剔除 `src/**/tests` |
| 分支覆盖率 | 51.0%（stale） | **63.94%**（22212/34739） | 同上 |
| 覆盖文件数 | 295 | **308** | 同上（剔除测试源码后） |
| 最低模块行覆盖 | 未度量 | **src/platform 11.90%**（69/580） | 13 个模块前缀设有下限（只降不升），CAN 63.29% 亦在内 |

### 7.8 第二轮第三方验收后仍未关闭的事项（有据可查的债务）

> 2026-12-24 第二轮独立验收（对抗式，含 /tmp 篡改实验）结论：A/B/C 三门禁 PASS，
> D/E/F 共提出 10 项新发现，其中 6 项已在本轮关闭（子树通配 N3、惰性抑制额度 N1、
> 模块下限覆盖面 N2、覆盖率 fail-open N4、c_fail_under 死配置 E10、文档数字 E4/E7/E9、
> workflow 解析失败与触发面 N5、回归用例未入 CI N8）。以下为**明确保留**的债务：

| 编号 | 事项 | 为什么保留 | 关闭条件 |
|:--|:--|:--|:--|
| E1/E2/E3 | 仓库内仍有多套历史证据：`.yuleosh/evidence-bundle/misra-reports/*`（3266 条 / 298 文件 / cppcheck 2.17.1 / macOS 绝对路径）、`.yuleosh/reports/misra-report.md`（74 条 / 2.21.0）、`.yuleosh/reports/layer1-report.json`（`line 91.6% / misra-check skipped`） | 均为历史归档，重新生成需要跑完整 yuleosh L1（含全树扫描），本轮不重跑；但**测试已不再引用**它们（改为断言 `ci-config.misra.baseline` + 本地扫描报告），因此不会误导门禁 | 重跑 yuleosh L1 后原地覆盖，或在文件头标注 `status: stale` |
| E5 | `.github/workflows/misra-check.yml` 旧增量预检的 `C2023_REQUIRED_RULES` 表缺 10.5 / 21.16 / 21.5 / 21.7 / 21.9 / 22.8 / 22.9 | 本地无 MISRA C:2023 官方严重度表（`.yuleosh/misra_c2023_texts.txt` 仅 53 条），凭印象补会把 Advisory 误判为 Required；权威判定已由 `yuleosh-ci` job 的 `misra_full_scan.py --gate` 承担 | 引入 MISRA C:2023 官方规则表后再补齐该清单，或删除旧增量 job |
| F4 | `tools/misra/cppcheck_suppressions.xml`（旧增量 job 用）与 `.cppcheck_suppressions`（权威门禁用）并存 | 两套清单作用域不同（前者只作用于改动的单文件预检）；合并需先确认 XML 清单里没有授权项在新口径下非法 | 统一到 `.cppcheck_suppressions` 并删掉 XML 清单 |
| L1 | `misra.gate.wildcard_deviations: "forbidden"` 只是装饰性键（行为已硬编码），偏差过期（`deviation_expiry_days: 180`）无消费方 | 行为方向安全（更严）；实现过期自动失效需要引入"当前日期 vs expiry"判定与宽限期设计，属独立变更 | 在 `gate_check` 中消费该键并加到期告警 |
| L3 | `DP-AUTOSAR-002 (src/**/det*)`、`DP-AUTOSAR-004 (src/**/cfg/*)` 目前"不广域"靠的是违规恰好只落在一个模块根 | 方向安全（一旦扩散会变红而不是放行），属脆弱接线而非漏洞 | 改为显式模块前缀，或按"每规则豁免占比"设上限（当前 6 条规则 100% 被豁免，直接设上限会误伤） |

### 7.9 第三轮验收（HEAD `5d8f9fc`）新发现与处置

| 编号 | 问题 | 处置 |
|:--|:--|:--|
| H1 | `git_dirty` 用 `git status --porcelain` 判定，CI 在 gate 之前生成的 `coverage-reports/*.html`、`.pytest_cache/` 属未跟踪文件 → 干净 runner 被判"脏"，覆盖率门禁必然自我阻断 | 两处 provenance 改为 `--untracked-files=no`（只看已跟踪文件），并补 `.gitignore` |
| H2 | 扫描截断仍可全绿：`total` 无下界、cppcheck 返回码从不读取 | 新增 `min_total_violations: 800`；`run()` 校验 `returncode == 0` 并写入 provenance |
| M1 | lcov 内联 `totals` 与逐文件数据不交叉校验，只改 totals 即可让阈值失真 | `validate_evidence` 增加逐文件汇总与 totals 的一致性断言 |
| M2 | 同一规则按模块拆成多条裸偏差可整体洗白 | 偏差必须带 `reason/approved_by/expiry`，缺失即失败（现有 70 条全部齐全） |
| M3 | 删掉 `min_files/min_lines/module_thresholds` 即可静默退回弱门禁 | `__main__` 强制要求这 4 个键存在；新增配置侧断言（模块下限 ≥13 个） |
| N5 残留 | `yuleosh-ci` job 带 `if: c_files != ''`，改配置/门禁脚本时权威门禁被整段跳过 | 改为 `if: needs.detect-changes.result == 'success'`，一律执行 |
| L2 | 文档/注释与实现不符（"只统计生效前缀" vs 实际两者都计；§7.5 残留 139） | 实现收敛为只认 `misra-c2012-`，文档与测试同步修正 |

### 7.10 T5.3 `-Werror` 落地记录（2026-12-24）

**覆盖范围**（`grep -rl Werror` 命中 49/49）

| 目录类型 | 数量 | 注入方式 | 说明 |
|:--|--:|:--|:--|
| 生产模块目录 | 29 | `add_compile_options(-Werror)` | 目录级，覆盖其后 `add_subdirectory` 的全部生产目标 |
| `src/**/tests|test` | 20 | `add_compile_options(-Werror ...)` + 3 类窄豁免 | 见下表 |
| `third_party/**`（mbedtls / FreeRTOS） | — | 不注入 | 上游代码；`Os` 目标内的 FreeRTOS 源码改用**源码级** `-Werror`，只约束 `Os` 自身源码 |

**测试目录的 3 类窄豁免**（仅作用于该目录测试目标，生产代码不适用）

| 类别 | 原因 |
|:--|:--|
| `-Wno-error=format-truncation` | 仓库内 vendored 测试框架 `unity.h` 的断言格式化（`%s` 写满固定缓冲） |
| `-Wno-error=deprecated-declarations` | 上游 OpenSSL 3 已弃用 API（测试桩用它生成密钥） |
| `-Wno-error=conversion` | 共享测试框架 `tests/unit/framework/unity.h` 的 `TEST_ASSERT_EQUAL` / `NOT_EQUAL` / `GREATER_THAN` 宏把操作数收敛成 `const int`，64 位句柄与 `uint64_t` 在调用点被隐式截断——属框架限制 |

> `-Wno-error=sign-compare` **已移除**：原先 2 处（`test_bootloader.c` / `test_e2e_antrollback.c`）
> 属测试自身缺陷，已改为 `uint32_t` 循环变量与 `> 0` 比较，现由 `-Werror` 直接阻断。

**生产代码告警治理（语义不变）**

| 类别 | 处理 |
|:--|:--|
| AUTOSAR MemMap `#pragma section`（Cdd/WdgM/Mem/MemIf/Crypto/Csm/SecOC） | 在 MemMap 头内加 `#pragma GCC diagnostic ignored "-Wunknown-pragmas"`（与既有 clang 分支对称），不外溢 |
| `-Wconversion` / `-Wtype-limits`（Dcm/Com/telemetry/eth_dma/Fee/E2E_P06/P07 等） | 显式转换；计数器回卷判定由 `>` 改为 `<` 等价写法 |
| `-Wredundant-decls` / `-Wnested-externs`（Fee/PduR/LinNm/SomeIpTp/isotp_canif/LinTrcv_Cfg） | 删除与公共头重复的声明；函数内 `extern` 提升到文件作用域 |
| 宏重定义（CanTSyn 等） | 同值重复定义删除或 `#undef` + 注释 |
| `unused-but-set-variable`（SomeIp 三个发送函数） | `(void)message;` 显式消费（发送待网络栈集成） |
| `-Wcomment`（Eth_Private.h） | 修复损坏的注释块 |
| FreeRTOS `portMAX_DELAY`（Os.c `GetAlarmBase`） | 显式 `(TickType)` 转换（主机 64 位 `long` → 目标 32 位语义） |

**新登记债务**

| 编号 | 事项 | 关闭条件 |
|:--|:--|:--|
| D-DOIP-TIMEOUT | `DOIP_GENERAL_INACTIVITY_TIMEOUT=300000ms` 超出其 16 位字段（历史按 37856 截断生效）；本轮显式 `(uint16)` 保持行为不变 | 字段位宽改为 32 位或修正配置值（P0-1 范畴） |
| D-MACRO | 同一宏在公共头与模块 `.c` 中取值不同（NvM/CanTSyn/MemIf/Srp/Fls/Csm 等），GCC 无对应 `-W` 开关，只能 `#undef` + 注释逐个保语义 | 统一宏来源（配置化）后删除 `#undef` |
| T-DEBT-TESTS | 仓库顶层 `tests/`（非 `src/` 内）未纳入 `-Werror`，其告警仍可见但不阻断；T5.3 验收口径为 `src/` 49 个目录 | 清理 `tests/` 告警后对其注入 `-Werror` |

### 7.11 覆盖率证据可复现性缺陷（2026-12-24 发现并修复）

**发现**：把覆盖率证据放到"只跑 `ctest`"的干净构建目录复测，行覆盖率只有 **71.36%~71.67%**
（`build-cov` 45987/64445、`build-coverage` 45980/64152），低于 73.5% 阈值 →
`p0_gate.sh` 的 G2 在"干净复现"下必红，而 committed 证据显示 73.83%。

**根因**：`tests/unit/ddstrans/CMakeLists.txt` 只写了 `add_executable`，**没有 `add_test`**。
4 个用例（`test_ddstrans_eth_transport` / `eth_discovery` / `tsn` / `soad`，直接编译
`src/middleware/dds/transport/**` 共约 1600 行产品代码）因此从不被 `ctest` 执行；
其 `.gcda` 只在有人手工运行可执行文件时产生。此前记录的 73.83% 依赖这种手工执行，
属于**不可复现证据**。

**修复**：

| 项 | 改动 | 验证 |
|:--|:--|:--|
| 测试注册 | `add_ddstrans_test()` 内新增 `add_test`（非交叉编译时） | `ctest -N` 243 → **247**；4 个用例通过 |
| 证据复测 | 干净目录 `-DENABLE_COVERAGE=ON` 构建 + `ctest` + `gcovr` | 行 **73.83%**（47580/64445）、分支 **63.94%**（22212/34739）、308 文件、247 用例 |
| G3 硬化 | `-Werror` 覆盖改用 `^[^#]*Werror`（注释里写 `-Werror` 不再计数）；构建判定改为 **退出码 0 且 `error:` 计数 0** 双条件（此前只看日志 grep，`cmake` 用法错误/`No rule to make target` 之类失败会被漏判） | 见 `scripts/p0_gate.sh` G3 |

**教训（纳入验收口径）**：覆盖率证据必须可由 `ctest` 单独复现；任何"手工跑一下才有的
覆盖率"都视为无效证据。后续核对方式：干净构建目录 → `ctest` → `gcovr`，
结果须与 `.yuleosh/reports/c-coverage.json` 一致。

### 7.12 验收中发现并修复的产品缺陷与测试质量问题（2026-12-24）

| 编号 | 问题 | 证据 | 处置 |
|:--|:--|:--|:--|
| **B-FEE-READ** | `Fee_ProcessReadJob()` 把 `Fee_FindBlockAddress()`（已返回**数据首地址** = 块头地址 + 头长）又减了一次块头长度，导致 `Fee_Read` 读出的是块头（首字节是 magic `"FEEV"` 的 `'V'` = 0x56），块数据完全读不到 | 在测试里补 `TEST_ASSERT_EQUAL_UINT8_ARRAY` 后：写 0x5A 读回 0x56（改为读头前是 0x00，因为异步作业未驱动） | 删除多余的 `- headerSize`，并删除因此不再使用的 `headerSize` 变量；`Fee_test_fee_read` 读回内容断言通过 |
| **T-FEE-STUB** | Fee 单测的 Fls 桩 `Fls_Read` 永远返回填充字节、`Fls_Write` 丢弃数据，因此"写什么读什么"无法验证（此前用例只断言 `E_OK`，掩盖了 B-FEE-READ） | 同上 | `fee_test_support.c` 改为 RAM 伪闪存（数据 + 有效位）：`Fls_Erase` 置未写、`Fls_Write` 保存、`Fls_Read` 优先返回已写数据，未写区域仍返回 `FeeTest_FlsReadFillByte`（既有用例预期不变） |
| **T-PERF-FLAKY** | `os_benchmark` 在 `ctest -j2` 下偶发失败（断言 p99 调度抖动 < 5 ms），单跑必过——并行争抢 CPU 使绝对时延断言失真 | 247 用例并行跑出现 1 例失败，`ctest -R os_benchmark` 通过 | `tests/performance/CMakeLists.txt` 给 5 个基准用例加 `RUN_SERIAL TRUE`：不跳过、不改阈值，只保证测量时无并发 |
| **W-TESTS** | `src/**/tests` 原先对 `sign-compare`/`conversion` 做了宽豁免 | 重编测试目标后：`src/` 生产代码 **0 条**告警；`src/**/tests` 仅剩 `unity.h` 宏的 `conversion`/`format-truncation` 与 OpenSSL 3 `deprecated-declarations` | 修掉测试自身的 8 条（`size_t→uint32_t`、`uint64→uint32`、指针比较、`int` 循环变量），移除 `-Wno-error=sign-compare` 豁免；仅保留 3 类确有外部原因的豁免（见 §7.10） |
| **G3-NINJA** | `p0_gate.sh` G3 用 `cmake --build … -- -k`；CI 的 `p0-gate` job 用 `-G Ninja` 配置，Ninja 的 `-k` 需要参数，会以 `option requires an argument` 直接失败 → **CI 上 G3 恒红** | 本地 Makefiles 构建通过、Ninja 下 `ninja -k` 返回 rc=1 | 按 `CMAKE_GENERATOR` 判定：Ninja 传 `-k 0`，Make 传 `-k`（见脚本 G3 注释） |
| **CI-CPPCHECK** | `p0-gate` job 的 `apt-packages` 未安装 `cppcheck`，G1 依赖 runner 镜像自带（版本不确定，偏离 2.13.0 会让 MISRA 计数漂移） | `ci.yml` p0-gate 步骤清单 | `apt-packages` 增加 `cppcheck`，并新增 `cppcheck --version` 步骤把实际版本打进日志；版本与 baseline 口径不一致时由 `misra_full_scan.py` 比对失败阻断（方向安全） |

**告警分布实测（干净构建 `build-werror`，1177 个编译单元，`BUILD_EXIT=0` / `ERR=0`）**：
`src/` 生产代码 **0 条**告警；`src/**/tests` 共 **7 条**，全部来自非本次可修改的框架/
上游代码——`src/middleware/microdds/tests/unity/unity.h` 的 `%s` 断言格式化（4 条
`format-truncation`）与测试桩使用的 OpenSSL 3 弃用 API（3 条 `deprecated-declarations`）；
在 `ENABLE_COVERAGE=ON` 配置下还会出现共享 `tests/unit/framework/unity.h` 的
`TEST_ASSERT_*` 宏把 64 位操作数收敛成 `int` 的 `conversion` 告警（同属框架）。
**我们自己的测试代码 0 条**。其余为 `tests/` 顶层（见债务 `T-DEBT-TESTS`）与
`third_party/`（mbedtls / FreeRTOS 上游代码）。

### 7.13 P0-2 落地记录（2026-12-24，T2.1→T2.4）

**T2.1 标准 ECUC 导出**

| 项 | 改动 | 证据（脚本实测） |
|:--|:--|:--|
| 文档结构 | `AUTOSAR/ECU-EXTRACTORS/ECUC-VALUE/{CONTAINER}` → `AR-PACKAGES/AR-PACKAGE/ELEMENTS/ECUC-MODULE-CONFIGURATION-VALUES/CONTAINERS/ECUC-CONTAINER-VALUE`（含 `PARAMETER-VALUES` / `REFERENCE-VALUES` / `SUB-CONTAINERS`） | `grep -c "ECU-EXTRACTORS" …/arxml_handler.py` = **0** |
| 定义引用 | `DEFINITION-REF` 由 `/{Module}/{Module}General/{PARAM}` 改为 `/AUTOSAR/EcucDefs/<Module>[/<Container>[/<Param>]]`，并按元模型补 `DEST`（`ECUC-MODULE-DEF` / `ECUC-PARAM-CONF-CONTAINER-DEF` / `ECUC-{BOOLEAN,INTEGER,FLOAT,STRING}-PARAM-DEF` / `ECUC-REFERENCE-DEF`） | `validate_arxml.py`：92 模块 / 328 容器 / 871 参数 / 0 引用，**XSD PASS**，定义引用一致性 PASS |
| 类型映射 | 布尔改为 `ECUC-NUMERICAL-PARAM-VALUE` + `VALUE 0/1`（AUTOSAR 4 无 `ECUC-BOOLEAN-PARAM-VALUE`）；列表 → `INDEX` 多实例容器/参数 | 同上 |
| 元模型 XSD | vendor 官方 `AUTOSAR_00046.xsd`（AUTOSAR 4.4.0，7 178 542 B，sha256 `b20df183…1fd51`）与 `xml.xsd` 到 `tools/yuleasr-configurator/schemas/ecuc/` | `validate_arxml.py` exit 0 |
| 校验真实性 | 3 个反例控制（未知元素 / 缺 `SHORT-NAME` / 子元素乱序）必须被 XSD 拒绝，否则判 FAIL | 3/3 **REJECTED** |

**T2.2 导入扩展**：`ECUC-REFERENCE-VALUE` → `{"$ref": <target>}`、`ECUC-CHOICE-CONTAINER-DEF` 容器、`INDEX` 多实例（容器与参数均按索引还原顺序）。
证据：`pytest tools/yuleasr-configurator/tests/test_arxml_import.py -q` → **7 passed**（引用/CHOICE/多实例各 1 用例 + 缺 `DEFINITION-REF` 告警 + 3 组导出稳定性）。

**T2.3 往返无损**：`arxml_roundtrip.py --strict` → 92 模块、**结构差异 0**、二次导出稳定、整文档 XSD PASS。过程中发现并修掉唯一非无损项：`name` 字段（见 T2.4）。

**T2.4 自带配置校验**：实测基线不是 198 而是 **24 错**（同一类：`name.const` 小写别名）+ 51 个模块 `name` 与模块键不一致。

| 处置 | 数量 | 说明 |
|:--|--:|:--|
| schema `name.const` 改为规范短名 | 75 份 | 由 `config/bsw_config.yaml` 的模块键推导，非放宽 `const` |
| `bsw_config.yaml` 模块 `name` 对齐模块键 | 51 处 | 消除"键大写、name 小写"的双真相；`check_contracts.py` 仍 0 error，`verify_all.sh --fast` 11/11 |
| `generate_schemas.py` 从 YAML 取规范名 | 1 处 | 防止用陈旧 JSON 快照重生成时回退 |
| 新增 `self_check.py` | 1 个 | 校验 0 错 + 92 模板渲染，并断言 `schema.name.const == 模块键` |

证据：`self_check.py` → `ok=True errors=0 rendered=92`（`validation errors: 0`、`schema name checks: PASS`）。

**门禁接入**：CI 新增 `ecuc-gate` job（pytest + `validate_arxml.py` + `arxml_roundtrip.py --strict` + `self_check.py`），避免"脚本无人执行"的空门禁。

**登记债务**：
- **D-ECUC-BSWMD**（open-debt）：仓库未携带厂商 ECUC 参数定义文件（BSWMD），`DEFINITION-REF` 只能按 AUTOSAR 命名约定生成并由 `validate_arxml.py` 做前缀/`DEST` 一致性校验，**未被厂商定义文件解析验证**；待 P0-4（工具鉴定）/ P0-3（变体元模型）一并补齐。
- **D-ECUC-LEGACY-IMPORT**（closed）：旧的非标准布局（`ECUC-VALUES/ECUC-VALUE/CONTAINER`、`ECUC-BOOLEAN-PARAM-VALUE`）不再支持导入，API 冒烟夹具已改为标准 ECUC。

**第三方对抗验收（第 1 轮）与修复**

| 验收发现 | 严重度 | 处置（本轮已修） | 复验证据 |
|:--|:--|:--|:--|
| `DEFINITION-REF` 指向的定义不存在（自造 `<Module>Config`、仓内无 BSWMD），只能算"外观标准" | high | 新增 `EcucDefinitionExporter`：导出配套 `ECUC-MODULE-DEF` 定义文档（`/AUTOSAR/EcucDefs/**`，972 个定义），值文档的每个 `DEFINITION-REF` 都可在定义文档中解析 | `validate_arxml.py` → `definition refs: PASS (972 definitions, 0 problem(s))`；定义文档 XSD PASS |
| 校验器只查前缀，伪造路径/错误 `DEST` 仍全绿 | medium | `check_definition_refs` 改为**真解析**：路径必须命中定义文档、`DEST` 必须与定义元素类型严格一致、`INDEX` 必须与定义的 `REQUIRES-INDEX` 一致、数值与定义类型必须可解析 | 注入 `/AUTOSAR/EcucDefs/Com/ComGeneral/MadeUpParam` → unresolved；容器 `DEST` 改 `ECUC-CHOICE-CONTAINER-DEF` → DEST 不匹配；删 `INDEX` → INDEX 不匹配 |
| 嵌套子容器/参数的 `DEFINITION-REF` 只有两层（`.../BswM/BswMActions`），与定义树嵌套路径不一致（BswM 12 处） | high（本轮自查发现） | 导出改为逐层传递 `container_path`，子容器/参数引用带完整父路径 | 定义解析 0 problem；`BswMActions` 路径变为 `.../BswMActionLists/BswMActions` |
| 空字符串参数导出为 `<VALUE />` 后被导入器当成"缺 VALUE"丢弃 | medium | 导入按元素存在性判空，`text or ""` | 新增用例 `test_empty_string_value_survives_roundtrip` |
| 模块级 `$ref` 被当作容器导出（引用丢失、往返变成嵌套 `ref.ref`） | medium（本轮自查发现） | `_is_structured()` 排除 `$ref` 字典，引用统一落到 `REFERENCE-VALUES` | 新增用例 `test_reference_has_matching_definition` |
| `jsonschema` 缺失时校验降级为 warning，`error_count=0` 可能假绿 | medium | `self_check.py` 缺 `jsonschema` 直接 exit 1 | 见脚本 `try: import jsonschema` 分支 |
| 导入器读不了仓内既有样例 ARXML（`config/input/arxml/bsw_config_sample.arxml` 等） | low | 这些样例是 ECU 提取/系统描述，不含 `ECUC-MODULE-CONFIGURATION-VALUES`，属 RTE 工具输入，不在本任务范围 | 已登记为范围说明 |
| 导出文档 0 条 `ECUC-REFERENCE-VALUE`、0 个 CHOICE 容器，T2.2 仅单测覆盖 | low | 仓内配置本身无引用/CHOICE；以单测 + 定义文档解析覆盖，集成覆盖待 P0-3 变体/引用接入 | `pytest` 21 passed |

复验口径：`pytest tools/yuleasr-configurator/tests -q`（21 passed）、
`python3 tools/yuleasr-configurator/scripts/validate_arxml.py`（值/定义双文档 XSD PASS + 4 个反例全拒绝）、
`python3 tools/yuleasr-configurator/scripts/arxml_roundtrip.py --strict`（92 模块差异 0）、
`python3 tools/yuleasr-configurator/scripts/self_check.py`（errors=0 rendered=92）。

**第三方对抗验收（第 2 轮复验）**

结论：上一轮 6 条攻击点 **6/6 PASS**（独立脚本自建路径索引复核：1291 条 `DEFINITION-REF` / 972 个定义，未解析 0、`DEST` 不符 0）。新增 2 项残余缺陷，本轮已修：

| 验收发现 | 严重度 | 处置 | 复验 |
|:--|:--|:--|:--|
| 参数级 `INDEX` 既不校验、剥掉后静默丢数据（`CanSupportedBaudrates` 4 值变 1 值） | medium | `check_definition_refs` 把 `INDEX` 与 `REQUIRES-INDEX` 的一致性校验从容器扩展到参数值 | 注入删除 4 个参数 `INDEX` → 4 条 `INDEX present=False but definition requires=True` |
| 同级实例 `INDEX` 重复不校验（导入产生 `null` 条目） | low | 新增 `check_index_uniqueness()` | 把 `BswMModes` 两实例 `INDEX` 都改成 0 → `duplicated INDEX 0` |

**T2.1 判级口径（避免误读）**：定义文档与值文档由同一份配置同源生成，因此
`DEFINITION-REF` 的"100% 可解析"是**结构自洽 + 标准路径形态**，**不等于**符合厂商 BSWMD
（参数类型由值推断，改一个配置值会让定义类型跟着变）。语义合规依赖 `D-ECUC-BSWMD`，
仍为 open-debt，与 P0-4 工具鉴定一并关闭。

### 7.14 P0-1 落地记录（2026-12-24，T1.1 / T1.2 / T1.4 完成，T1.3 未开始）

> 口径：本节数字全部来自本轮实际命令输出；未完成项显式标注，不折算成"已完成"。

**T1.1 HSM 信任根后端注入 — 完成（commit `ae96ed2ee`）**

| 项 | 落地内容 |
|:---|:---------|
| 后端契约 | 新增 `Crypto_Hsm_BackendType`（Init/DeInit/LoadKey/KeyImport/KeyRelease/AesGcmEncrypt/AesGcmDecrypt/MacVerify/Random/SelfTest）+ `Crypto_Hsm_InstallBackend/GetBackend` |
| host 后端 | `Crypto_Hsm_MbedTLS.c`：AES-GCM、HMAC-SHA256（常量时间比较）、CTR_DRBG；密钥仅存后端槽位，释放/反初始化即零化；`SelfTest` 用 NIST GCM KAT |
| target 后端 | `Crypto_Hsm_S32K3.c`：密钥落 HSM 密钥槽，`KeyExport` 到栈缓冲仅用于单次原语并立即零化；HMAC 基于 HSM SHA-256 引擎 |
| fail-closed | 未注入后端 → `Crypto_Hsm_Init` 返回 `E_NOT_OK` + DET；所有服务拒绝；删除全部 "Not implemented" 与固定 `E_NOT_OK` 桩 |
| Boot | `Boot_Hsm_InstallVerifyBackend()` 注入校验器；未注册返回 `BOOT_E_HSM_INIT`，不再伪造 `BOOT_E_HSM_VERIFY` |
| 用例 | `crypto_hsm_unit_test`（8 例，假后端驱动状态机/DET）、`crypto_hsm_backend_test`（6 例：成功往返/fail-closed/密文篡改/MAC 篡改/句柄释放/随机源）、`test_boot_hsm` |

复验：`grep -c "Not implemented"` 两文件 = `0 / 0`；`ctest -R crypto_hsm` 3/3；全量 ctest 249/249。

**T1.2 SecOC 失败上报 Dem — 完成（commit `fedaa7658`）**

- `SecOC.c` 以弱符号 `Dem_ReportErrorStatus` 上报鉴权失败（未链接 Dem 的构建自动跳过），
  事件 ID 走契约新增参数 `SecOC.general.dem_event_id`（默认 1；契约/模板/生成头/默认头 4 处同步）。
- 新增用例 `test_SecOC_VerifyFailure_ShouldReportDemEvent`：失败达重试阈值 → Dem 计数 +1 且事件 ID 正确（`secoc_test` 49/49）。
- 删除 `src/crypto_stack/secoc/secoc_optimized.c`：**未被任何 CMake 目标编译、无调用方**，且用 CRC32 冒充 MAC（无密钥，伪验证）。

**T1.4 FFI/MPU 决策落地 — 完成（commit `83067429d`）**

- `tools/check_ffi_decision.py`：MPU=0 时必须存在有效偏差登记（编号/理由/审批人/到期日齐全、未过期、论证 ≥200 字且覆盖"任务""共享"），否则 exit 1。
- `docs/safety/ffi-decision.md`（D-FFI-001）：登记现状证据（`FreeRTOSConfig.h:66,68` 为 0、9 个任务、静态分配、栈溢出检测关闭）与残余风险。
- `verify_all.sh` 新增第 12 步（`--fast` 12/12）。

**T1.4 论证前提纠正（反幻觉）**：计划原拟"单任务无共享写"论证**与事实不符** —— `Os_Cfg.c:61`
登记 9 个任务且 `configUSE_PREEMPTION=1`。登记文档已改为"任务间无共享写 + 软件级 E2E/WdgM 保护"，
并显式把"无法拦截野指针写"列为接受的风险。

**T1.3 密钥句柄化 — 未开始（下轮首项）**

现状：明文存储 `s_keym_key_storage` 在 `src/crypto_stack/keym/keym_core.c:29`（**不是**计划所写的
`src/bsw/services/keym/src`，该目录只有 AUTOSAR `KeyM.c` 适配层，无明文数组）。实际改造需要把
`keym_crc32` / `keym_sp800_108_counter` / `keym_hkdf_sha256` 及两个派生函数一并迁入后端文件，
否则父密钥明文仍会出现在 KeyM 栈上；受影响的既有测试有 4 套
（`src/crypto_stack/tests/test_keym.c`、`tests/unit/keym`、`tests/bsw/services/keym`、`tests/unit/autosar/services/test_keym.c`）。
本轮未动，避免在无回归窗口时做半成品安全重构。计划验收命令中的路径需同步更正。

**路径更正（避免下轮照抄失效命令）**

| 计划原文 | 实际路径 |
|:---|:---|
| `src/bsw/services/keym/src/keym_core.c` | `src/crypto_stack/keym/keym_core.c` |
| `src/bsw/services/secoc/src/secoc_optimized.c` | `src/crypto_stack/secoc/secoc_optimized.c`（已删除） |
| `ctest -R secoc` 期望 "MAC 失败 → Dem 计数 +1" | 已落在 `secoc_test`（`tests/bsw/services/secoc/test_secoc.c`） |

**本轮门禁复验**：全量 ctest **249/249**；`check_contracts.py` 0 error / 1 warning；
`verify_all.sh --fast` **12/12**；`self_check.py` errors=0 rendered=92。
MISRA（G1）与覆盖率（G2）需 `cppcheck 2.13.0`，本轮环境重置后 `apt` 无该包，**未重跑**（不得据此声称通过）。

### 7.15 P0-1 T1.3 密钥句柄化落地记录（2026-12-24，T1.3 完成，本节取代 §7.14 中"T1.3 未开始"的状态）

> 口径：本节数字全部来自本轮实际命令输出；未覆盖项显式标注。

**改动结构**

| 位置 | 改动 |
|:---|:---|
| `src/crypto_stack/keym/keym_key_store.c/.h`（新增） | 后端密钥池：**全仓唯一**明文存储 `s_keym_key_storage`（64 槽 × 512B）；句柄 = 下标+1，`KEYM_KEY_HANDLE_INVALID`=0；提供 import / generate / length / crc32 / copy_out / derive_sp800_108 / derive_hkdf / release / reset；零化用 volatile 写 |
| `keym_core.h` | `keym_key_material_t` 由 `{key_data, key_data_len, iv[16], crc32}` 收敛为 `{keym_key_handle_t handle}`；新增 `keym_key_handle_t` = `Crypto_Hsm_KeyHandleType`；新增 `keym_key_get_handle()`（只出句柄，不出明文） |
| `keym_core.c` | 删除 `s_keym_key_storage`；`keym_key_import/generate` 改走后端；`keym_key_export` 先过 `is_exportable` 策略再 `keym_key_store_copy_out`；`keym_sp800_108_derive` / `keym_hkdf_derive` 在**后端内部**完成 KDF（父密钥明文不出后端）；`keym_slot_free` 释放句柄；`keym_deinit` 追加 `keym_key_store_reset()` 零化全池 |
| `src/crypto_stack/CMakeLists.txt` | 新增 `keym/keym_key_store.c`；PUBLIC 增加 `src/bsw/mcal/crypto/include` + `include/autosar`（承载 `Crypto_Hsm_KeyHandleType`） |

**验收实测（命令输出）**

```text
grep -rln "s_keym_key_storage" src/bsw/services/keym/src      -> 0 个文件（计划原路径，只有 KeyM.c 适配层）
grep -rln "s_keym_key_storage" src/crypto_stack/keym          -> 1 个文件（src/crypto_stack/keym/keym_key_store.c）
./build-native/bin/test_keym                                  -> Results: 16/16 tests passed
ctest -R "keym|hsm"                                           -> 6/6 passed（crypto_hsm_unit_test / crypto_hsm_backend_test / test_boot_hsm / test_keym / keym_test / ethsm_test）
ctest（全量）                                                  -> 249/249 passed
python3 config/tools/check_contracts.py                       -> 0 error / 1 warning
bash config/tools/verify_all.sh --fast                        -> 12/12 通过
```

**"API 无明文导出"断言**：新增用例 `test_keym_api_no_plaintext_export`（`src/crypto_stack/tests/test_keym.c`），
四点断言：① 默认 `is_exportable=false` 时 `keym_key_export` 返回 `KEYM_ERROR_PERMISSION_DENIED` 且不写调用方缓冲区；
② `keym_key_get_handle` 只返回不透明句柄，`sizeof(keym_key_material_t) == sizeof(keym_key_handle_t)`；
③ 长度/CRC 元数据可读、内容不可读；④ 显式置可导出后才复制明文且与导入字节一致。

**与计划/上节口径的三处纠正**

1. **路径**：目标文件是 `src/crypto_stack/keym/keym_core.c`（计划写的 `src/bsw/services/keym/src` 只有 AUTOSAR 适配层 `KeyM.c`）。
2. **受影响测试不是 4 套而是 1 套**：`tests/unit/keym`、`tests/bsw/services/keym`、`tests/unit/autosar/services/test_keym.c`
   测的是 BSW 适配层 `KeyM.c`（`KeyM.h` 接口），不触碰 `keym_core` 内部结构；实际只需改 `src/crypto_stack/tests/test_keym.c`
   （原第 515 行 `ctx->materials[].crc32` 改经 `keym_key_store_crc32(handle, &crc)` 读取），并新增上述用例。
3. **KDF 未迁入后端文件**：`keym_sp800_108_counter` / `keym_hkdf_sha256` / `keym_crc32` 属无状态纯函数且已被
   `keym_core.h` 公开声明、被单测直接调用，保留在 `keym_core.c`；真正承载明文的**存储与派生入口**已下沉到
   `keym_key_store.c`，父密钥明文不再在 KeyM 层落地。

**残余项（未做，不得声称完成）**

- `keym_key_store_generate()` 仍是确定性伪随机（`(i*7 + slot*13)`，与改造前行为一致），host 参考实现；目标板需替换为
  HSM RNG（`Crypto_Hsm_BackendType.Random`）。
- `Crypto_Hsm_BackendType` 目前只有 AES-GCM / MAC / Random / KeyImport，**没有 KDF 与密钥导出原语**；
  因此 `keym_key_store` 是 KeyM 自己的 host 后端，尚未与 `Crypto_Hsm` 后端共享密钥槽。目标板落地时需在
  `Crypto_Hsm_BackendType` 增补 `KeyDerive`（并让 `keym_key_store` 直接映射到 HSM 句柄）。
- MISRA（G1）/ 覆盖率（G2）本轮同样**未重跑**（环境无 `cppcheck 2.13.0`）。

### 7.16 P0-1 补充：HSM 后端 KeyDerive 原语（2026-12-24）

> 动机：§7.15 残余项指出 `Crypto_Hsm_BackendType` 只有 AES-GCM / MAC / Random / KeyImport，
> 没有 KDF 原语，目标板无法在"明文不出信任根"的前提下派生密钥。

**契约扩展（`Crypto_Hsm_Backend.h`）**

| 项 | 内容 |
|:---|:-----|
| `Crypto_Hsm_KdfType` | `CRYPTO_HSM_KDF_SP800_108_COUNTER`（NIST counter mode）、`CRYPTO_HSM_KDF_HKDF_SHA256`（RFC 5869），PRF 统一 HMAC-SHA256 |
| `Crypto_Hsm_KeyDeriveParamsType` | `kdf` / `Label`+`LabelLength` / `Context`+`ContextLength` / `OutputLength`；字段映射显式写在头注释：SP 800-108 用 Label+Context 原义，HKDF 用 Label=info、Context=salt（ContextLength=0 → 32 字节零盐） |
| vtable 成员 `KeyDerive(parent, params, derivedHandle)` | 派生结果由后端创建为新槽并回写句柄；父密钥明文不出后端；不支持即 `E_NOT_OK` |

**服务层（`Crypto_Hsm.c` / `Crypto.h`）**

- `Hsm_BackendComplete()` 增加 `KeyDerive != NULL` 校验（后端起手即强制实现，不允许半实现后端）。
- 新增 `Crypto_Hsm_KeyDerive()`：状态检查（`E_UNINIT`）、指针检查（`E_PARAM_POINTER`）、
  `OutputLength` 范围/label-context 空指针（`E_PARAM_HANDLE`）、KDF 白名单（`E_NOT_SUPPORTED`）；
  后端返回失败时把 `*derivedHandle` 强制清成 `CRYPTO_HSM_KEY_HANDLE_INVALID` 并报 DET（不留脏句柄）。

**后端实现**

| 后端 | 实现 |
|:---|:---|
| `Crypto_Hsm_MbedTLS.c`（host 参考） | 新增 `Hsm_HmacSha256` / `Hsm_Sp800_108Counter`（多块 counter 拼接，`[i]_32‖Label‖0x00‖Context‖[L]_32`）/ `Hsm_HkdfSha256`（Extract+Expand，T(i-1) 串联）；OKM 直接 `Hsm_MbedTLS_KeyImport` 成新槽；okm/PRK/中间块/消息缓冲用后 `Hsm_Zeroize` |
| `Crypto_Hsm_S32K3.c` | **fail-closed**：`Crypto_S32K312_Hsm.h` 无 KDF 原语，若在驱动外派生须先把父密钥 `KeyExport` 到 CPU 内存，违背"明文不出信任根"，故返回 `E_NOT_OK` 并注释原因 |

**测试实测**

```text
crypto_hsm_backend_test (Crypto_Hsm_MbedTLS_UnitTest)  -> Total 8 / Passed 8（6→8）
  新增 test_derive_sp800_108_matches_known_vector : 与 KeyM 单测同一 SP 800-108 向量逐字节一致，
       派生槽 length=32，且父密钥槽内容未被改动
  新增 test_derive_hkdf_matches_rfc5869_tc1       : RFC 5869 A.1 TC1（L=42）逐字节一致
crypto_hsm_unit_test (Crypto_Hsm_UnitTest)             -> Total 9 / Passed 9（8→9）
  新增 test_key_derive : 未初始化 DET=E_UNINIT；5 类参数非法全部 E_NOT_OK；
       未知 KDF 报 E_NOT_SUPPORTED；后端拒绝时句柄清零；正常委派句柄透传且调用计数 +1
ctest（全量）                                          -> 249/249 passed
python3 config/tools/check_contracts.py                -> 0 error / 1 warning
bash config/tools/verify_all.sh --fast                 -> 12/12 通过
```

**明确未做（不得声称完成）**

1. `keym_key_store` **尚未**映射到 `Crypto_Hsm` 句柄：仍需 ① vtable 增加 `KeyExport`（`keym_key_export`
   的可导出策略与 CRC-32 元数据都依赖读回明文，`keym_key_store_crc32` 目前只能在后端内部算）；
   ② 决定 `crypto_stack` 与 `bsw/mcal/crypto` 的链接/注入方式（直接链接会让 bootloader 等同时链接
   `Crypto_Hsm.c` 的目标出现重复符号，注入 `const Crypto_Hsm_BackendType*` 更稳）。两项都需单独立项。
2. S32K3 目标板派生能力仍为 0，需 HSM 固件提供 KDF 服务后替换 `Hsm_S32K3_KeyDerive`。
3. MISRA（G1）/ 覆盖率（G2）未重跑（环境无 `cppcheck 2.13.0`）。

### 7.17 P0-3 T3.1 变体元模型落地记录（2026-12-24）

> 口径：数字均来自本轮命令输出。

**现状纠正（与 §7.3 T3.1 描述不一致的地方）**

- 契约层**已有**模块级 `variant`（`module-contract.schema.json` 必填，枚举 `pre-compile` / `link-time` / `post-build`，kebab-case，
  不是 §7.3 写的 camelCase）：91 份契约实际分布 `pre-compile 86 / link-time 3 / post-build 2`。
- 参数级只有布尔 `postBuild`（`Dem` 6 处 + `NvM` 4 处），语义窄于变体；`tools/yuleasr-configurator/schemas/*` 里**完全没有** variant。

**改动**

| 位置 | 改动 |
|:---|:---|
| `config/contracts/module-contract.schema.json` | 参数定义用 `variant` 枚举替换 `postBuild` 布尔（同一组三值；缺省继承模块级） |
| 10 处参数迁移 | `Dem` 6 处 → `variant: post-build`；`NvM` 4 处容器块参数 → `variant: link-time` |
| `Dem.contract.json` | 模块变体 `link-time → post-build`（证据：`src/bsw/services/dem/include/Dem_Pbcfg.h` 与 `src/.../Dem_Pbcfg.c` 存在，`DEM_NVM_BLOCK_ID_*` 宏由 PB 头提供），并补 `manual-header` 产物登记该手写头 |
| `NvM.contract.json` | 4 个容器块参数 `post-build → link-time`（证据：仓内无 NvM PB 配置产物，容器描述本身即"link-time 生成 ECUC 配置对象"），避免参数比模块更宽的矛盾 |
| `config/tools/check_contracts.py` | 新增 `check_variants()`：模块/参数变体枚举校验 + 单调性（参数不得比模块更宽，`pre-compile < link-time < post-build`），容器参数递归校验 |
| `tools/yuleasr-configurator/scripts/generate_schemas.py` | 每份生成 schema 增加 `variant` 属性（枚举 + 默认值取自契约，缺契约回落 `pre-compile`）；顺带修复 `determine_layer()` 大小写缺陷（原逻辑把 `Can`/`Mcu` 等误判进 `services/`、`Os` 写成 `Os/`，生成引擎完全不可复现） |
| 92 份已提交 schema | 定向插入 `variant` 属性（默认值取对应契约值；CanM/LdCom/LntM/Tm 无契约且不在 JSON 快照内，回落 `pre-compile`） |
| `tools/yuleasr-configurator/tests/test_variant_model.py`（新增） | 7 例：参数不得更宽、缺省继承、容器递归、未知枚举拒绝、91 份契约枚举合法、92 份 schema 枚举一致、生成器按契约取默认值 |

**验收实测**

```text
python3 config/tools/check_contracts.py                     -> 检查 91 份契约：0 error / 1 warning
python3 tools/yuleasr-configurator/scripts/self_check.py    -> ok=True errors=0 rendered=92
python3 -m pytest tools/yuleasr-configurator/tests -q       -> 28 passed（含新增 7 例）
ctest（全量）                                                -> 249/249 passed
bash config/tools/verify_all.sh --fast                      -> 12/12 通过
grep -rl '"variant"' tools/yuleasr-configurator/schemas | wc -l  -> 92
```

**本轮发现但未修（不得声称已完成）**

- **生成器数据源已过期**：`generate_schemas.py` 读 `config/bsw_config.json`（88 模块），而权威源 `config/bsw_config.yaml` 有 92 模块，
  且 26 个同名模块内容不同。本轮曾整批重跑生成器，结果 `services/bswm_schema.json` 等回退到旧快照并令
  `self_check.py` 报 BswM `expressions` 缺字段（FAIL），已回滚改为"定向插入 variant"。**结论：切换数据源（yaml）前不得整批重跑**；
  仓库当前也无门禁调用该脚本，故不影响 CI。
- 4 份孤儿 schema（`ecual/canm`、`ecual/lntm`、`services/ldcom`、`services/tm`）既无契约也不在 JSON 快照内，`variant` 默认值只能回落 `pre-compile`，
  需随数据源切换一并纳入生成。
- 参数级 variant 目前仅 10 处（Dem/NvM）；其余模块参数默认继承模块级，逐参数分类待 T3.2 生成 `.c` 时按实际产物核对。
- MISRA（G1）/ 覆盖率（G2）未重跑（环境无 `cppcheck 2.13.0`）。

### 7.18 P0-3 生成器数据源修复（2026-12-24，取代 §7.17 "不得整批重跑"的结论）

**根因**

`tools/yuleasr-configurator/scripts/generate_schemas.py` 读的是 `config/bsw_config.json`（**88** 个模块的旧快照），
而权威源 `config/bsw_config.yaml` 有 **92** 个模块、且 26 个同名模块内容不同。于是：整批重跑会把
`BswM` 等模块回退成旧形状（`self_check.py` 报 BswM `expressions` 缺字段），4 个模块（CanM/LdCom/LntM/Tm）则永远无法再生成。

**改动**

| 位置 | 改动 |
|:---|:---|
| `generate_schemas.py` | `CONFIG_FILE` 指向 `config/bsw_config.yaml`；新增 `load_modules()`（PyYAML 读取，缺失即 `SystemExit`，不回退 JSON） |
| 同上 | 写文件补尾换行（原先 `json.dump` 无换行，导致每次生成都产生全量 `\ No newline at end of file` 噪声 diff） |
| 同上 | 生成后清理本次未产出的 `*_schema.json`（模块删除/改名时不再留孤儿），使生成结果可重复 |

**复现与实测**

```text
python3 tools/yuleasr-configurator/scripts/generate_schemas.py
  -> Generated 92 schema files；git status 无 untracked，孤儿 canm/lntm/ldcom/tm 已由生成覆盖
  连续两次生成 -> 差异不再增加（幂等）
  与已提交内容相比：75 份 schema 各 2 行差异，全部是 title/description 的大小写规范化
     （canm -> CanM，即 canonical 名；name.const 未被改动），无结构性漂移
python3 tools/yuleasr-configurator/scripts/self_check.py  -> ok=True errors=0 rendered=92（PASS）
python3 config/tools/check_contracts.py                   -> 0 error / 1 warning
python3 -m pytest tools/yuleasr-configurator/tests -q     -> 28 passed
bash config/tools/verify_all.sh --fast                    -> 12/12 通过
```

**结论**：数据源已统一到 YAML，生成器现在可整批重跑且结果幂等；§7.17 中"切换数据源前不得整批重跑"的限制**已解除**。

### 7.19 P0-3 T3.2 `.c` 配置实例生成（2026-12-25，Dem + Pwm 首批）

> 口径：数字均来自本轮命令输出。

**改动**

| 位置 | 改动 |
|:---|:---|
| `config/templates/Ecuc_Dem_Lcfg.c.j2`（新增） | Dem link-time 配置实例：事件/DTC/冻结帧/指示器/操作循环容器实例 + 聚合结构；变量位参数（`post_build.*`）不进入本文件 |
| `config/templates/Ecuc_Pwm_PBcfg.c.j2`（新增） | Pwm PB 配置实例：`pwm_channel` 通道表 + 模块级 PB 开关（Pwm 模块变体即 `post-build`，故全部落在 PBcfg） |
| `config/tools/generate_bsw_config.py` | `module_name_from_template()` 支持 `Ecuc_<Module>_<Variant>.c.j2` → `<Module>`；模块 EcuC 自身模板 `Ecuc_Cfg.h.j2`（仅一个下划线）不受影响 |
| `config/tools/audit_alignment.py` | 同一命名解析；模板扫描纳入 `_PBcfg`（原只扫 `_Cfg`/`_Lcfg`，PB 实例的读取点会漏审） |
| `config/contracts/Dem.contract.json` / `Pwm.contract.json` | 各新增 `kind: source` 产物（`config/generated/Ecuc_*`）并绑定 `implementation`（`src/bsw/**/src/Ecuc_*`），沿用 BswM/Com 等 6 个先例的"生成物 ↔ 编译输入"同源机制 |
| `src/bsw/services/dem/src/Ecuc_Dem_Lcfg.c`、`src/bsw/mcal/pwm/src/Ecuc_Pwm_PBcfg.c`（新增） | 生成物的编译输入副本（由模板产出后原样落盘，`check_header_sync --strict` 逐字节比对） |

**设计取舍（与 §7.3 描述的差异）**

- §7.3 的验收命令 `gcc -std=c99 -Wall -Wextra -Werror -c /tmp/gen/Ecuc_Pwm_PBcfg.c` **不带任何 `-I`**，因此生成的
  `.c` 刻意只依赖 `<stdint.h>`：结构体成员用 `uintN_t/int8_t` 定宽类型，不引用 `Std_Types.h`/`Pwm.h` 的别名。
  这样配置实例可脱离目标 include 路径独立编译，作为"实例自洽性"门禁；字段顺序与契约 `parameters` 一致。
- 首批不加"类型镜像"校验：`Ecuc_*` 类型与驱动类型（`Pwm_ChannelConfigType` / `Dem_ConfigType`）的一致性属 T4.2
  golden 套件范围，本轮不宣称已覆盖。
- 产物尚未接入驱动：`Pwm_Lcfg.c` 仍定义占位 `Pwm_Config`，`Dem_Cfg.c` 仍自带 STATIC 表；替换属行为变更，需单独立项。

**验收实测**

```text
ls /tmp/gen/Ecuc_Dem_Lcfg.c /tmp/gen/Ecuc_Pwm_PBcfg.c            -> 均存在
gcc -std=c99 -Wall -Wextra -Werror -c /tmp/gen/Ecuc_Pwm_PBcfg.c  -> exit 0（0 error）
gcc -std=c99 -Wall -Wextra -Werror -c /tmp/gen/Ecuc_Dem_Lcfg.c   -> exit 0（0 error）
grep -c "postBuild" /tmp/gen/Ecuc_Dem_Lcfg.c                     -> 0
python3 config/tools/check_contracts.py                          -> 检查 91 份契约：0 error / 1 warning
python3 config/tools/check_header_sync.py --strict               -> 96 同源 / 0 分歧
python3 config/tools/audit_alignment.py --check-baseline         -> 八维差距 0，模板 96 / 契约 91
python3 tools/yuleasr-configurator/scripts/self_check.py         -> ok=True errors=0 rendered=92（模板目录未变）
python3 -m pytest tools/yuleasr-configurator/tests -q            -> 28 passed
ctest --test-dir build-native                                    -> 249/249 passed
bash config/tools/verify_all.sh --fast                           -> 12/12 通过
```

**未做（不得声称完成）**

- 其余模块的 `.c` 实例（91 份契约中仅 Dem/Pwm 有 `source` 新产物）与 §7.3 T3.3 的
  `check_variant_exclusivity.py`（PB 参数仅出现在 PBcfg 的自动校验）尚未落地。
- MISRA（G1）/ 覆盖率（G2）未重跑（环境无 `cppcheck` 2.13.0）。

### 7.20 P0-3 T3.3 变体互斥门禁 + 变体实例补齐（2026-12-26）

> 口径：数字均来自本轮命令输出。

**范围裁定（先查实，再动手）**

91 份契约的模块级 variant 实测为 `pre-compile 86 / link-time 3（Com/NvM/PduR）/ post-build 2（Dem/Pwm）`。
`.c` 配置实例只对有 ECUC 配置对象的模块有意义，故补齐范围就是这 5 个模块，**86 个 pre-compile 模块不产 `.c`**。
其中 Com 已有 `Com_Lcfg.c` source 产物（历史命名，非 Ecuc_ 前缀），Pwm 已有 `Ecuc_Pwm_PBcfg.c`，本轮不重复造。

**改动**

| 位置 | 改动 |
|:---|:---|
| `config/templates/Ecuc_Dem_PBcfg.c.j2`（新增） | Dem PB 实例：6 个 `post_build.*` 参数的归宿（NvM 块号 + 存储策略）。T3.2 只给了 Lcfg，这 6 个参数此前无产物承接 |
| `config/templates/Ecuc_NvM_Lcfg.c.j2`（新增） | NvM 块描述表：`nvm_block` 实例展开，含 4 个显式标注 variant=link-time 的参数 |
| `config/templates/Ecuc_PduR_Lcfg.c.j2`（新增） | PduR 路由表：**嵌套容器与引用统一扁平化**——目的 PDU、组内路径引用各铺一张顺序表，父记录用 `FirstXxxIndex/NumXxx` 指向自己的切片；`"PduRRoutingPath.0"` 这类引用只保留末段实例索引 |
| 三份契约 | 各补 `kind: source` 产物 + `implementation`，沿用既有逐字节同源机制 |
| `tools/yuleasr-configurator/scripts/check_variant_exclusivity.py`（新增） | T3.3 校验器，四条规则见下 |
| `tools/yuleasr-configurator/tests/test_variant_exclusivity.py`（新增） | 6 例：真实仓库全绿 + R1/R2/R3/R4 各一个必然违规的变异场景 + 容器参数属性模式识别 |
| `config/tools/verify_all.sh` | 新增第 11 步"变体互斥性"，带 `--generated-dir` 覆盖生成物级检查；闭环 12 → 13 步 |

**T3.3 校验器规则**

- **R1 命名匹配**：PBcfg 产物只能属于 post-build 模块，Lcfg 只能属于 link-time/post-build 模块。
  仅约束 `Ecuc_` 前缀的 ECUC 实例族，不追溯历史遗留的 `<Module>_Lcfg.c`（否则 T3.3 会变成既有债务整改）。
- **R2 归宿齐备**：含 post-build 参数的模块必须有 PBcfg 产物，含 link-time 参数的必须有 Lcfg 产物。
- **R3 互斥**：post-build 参数不得出现在 `*_Cfg.h.j2` / `*_Lcfg.c.j2`；link-time 参数不得出现在 `*_Cfg.h.j2`。
- **R4 防丢**：显式标注的参数必须被对应变体模板引用。
- **关键口径**：R2–R4 只针对**显式**标注 variant 的参数。继承模块级 variant 的参数不参与——Dem 标 post-build 时，
  `general.dev_error_detect` 这类带 macro 的参数事实归宿仍是 pre-compile 宏头，继承语义会把它们误判成 post-build。
- **匹配口径**：顶层参数按完整 key（`post_build.nvm_block_id_event_status`）；容器参数按 `.` + 末段
  （`.block_size`，模板里写作 `block.block_size`）。容器参数 pattern 以 `.` 开头时**不得加左边界**，
  否则 `.` 前紧跟的循环变量字母会让匹配永远落空（首轮实现的实际缺陷，已由变异测试暴露并修复）。

**验收实测**

```text
python3 tools/yuleasr-configurator/scripts/check_variant_exclusivity.py --generated-dir /tmp/gen
  -> 执行 40 项检查，0 处违规，exit 0（§7.3 T3.3 验收达成）
五个 Ecuc_*.c 逐个 gcc -std=c99 -Wall -Wextra -Werror -c   -> 全部 0 error
PduR 扁平化核对：path0/1/2 -> FirstDestIndex 0/1/2、NumDestinations 1/1/1，
  dest 表 (3,60)/(0,100)/(6,61,tp=1)，组引用表 0,1,2，与 bsw_config.json 逐项一致
python3 config/tools/check_contracts.py                     -> 91 份契约 0 error / 1 warning
python3 tools/yuleasr-configurator/scripts/self_check.py    -> ok=True errors=0 rendered=92（该模板目录未改）
python3 -m pytest tools/yuleasr-configurator/tests -q       -> 34 passed（28 + 新增 6）
ctest --test-dir build-native                               -> 249/249 passed
bash config/tools/verify_all.sh --fast                      -> 13/13 通过，审计八维差距全 0（source artifact 11 个 = 6 历史 + 5 新）
```

**仍未做（不得声称完成）**

- 变体实例**未接入驱动**：`Pwm_Lcfg.c` 仍是占位 `Pwm_Config = {0U}`，`Dem_Cfg.c` 仍自带 STATIC 表。
  替换会改变驱动行为，需单独立项并补状态迁移/回归证据。
- `Ecuc_*` 类型与驱动类型（`Pwm_ChannelConfigType` 等）的一致性校验属 T4.2 golden 套件，本轮未覆盖。
- MISRA（G1）/ 覆盖率（G2）未重跑：`cppcheck` 在本环境不可用（`command -v cppcheck` 为空）。

### 7.21 P0-4 工具鉴定（2026-12-26，T4.1 / T4.2 / T4.3 完成）

> 口径：数字均来自本轮命令输出。

**T4.1 工具清单 + TCL/TQL 定级**

- 真源 `tools/tool-qualification.json`（10 个工具）。**旧 §1.2 工具表未收录配置代码生成器**——而它恰是 P0-2/P0-3
  建起来、生成物直接进入交付编译的安全相关工具，本轮补录并定级 TCL2 / TQL-2。
- **TCL 不靠人填**：清单登记 TI（工具影响）与 TD（错误检测能力），校验器按 ISO 26262-8 §12.4.3 重算
  `TI1→TCL1 / TI2+TD1→TCL1 / TI2+TD2→TCL2 / TI2+TD3→TCL3` 并与所填值比对，定级漂移会被直接拦下。
- TQL 为本项目内部鉴定工作量等级（TQL-1 登记 / TQL-2 验证套件 / TQL-3 完整鉴定），由 TCL 映射，同样机器校验。
- 鉴定方法仅允许 §12.4.4 的 1a/1b/1c/1d；五字段（purpose/version/tcl/tql/qualification_methods）缺失或 TBD 即失败。

**T4.3 鉴定报告与交叉引用**

- `--report` 产出五章节报告（定级规则 / 定级表 / 鉴定方法与证据 / 交叉引用 / 未决项）。
- `tool-limitations.md` §1.2 补 TQL 列并对齐工具名（`gcc (macOS)`→`gcc (host)`、`yuleOSH`→`yuleOSH CI`）；
  校验器对 §1.2 与清单做**双向**名称与 TQL 比对。
- §6.2 原先只覆盖 4 个工具且与清单双写，改为按 TQL 分组的要求说明并指回真源，消除漂移面。

**T4.2 生成器验证套件（golden + 变异）**

- `scripts/golden_baseline.py`：复用真实渲染实现，逐产物计算 sha256（不是整目录一个哈希，失败可归因到具体文件）。
  基线 `tests/golden/baseline.json`：88 个模块 / 99 个产物。
- `tests/test_golden.py`：**每份契约一个用例**，共 92 例（91 契约 + 1 个覆盖自检）。
  无模板契约（Boot/Cdd/UartSx）不做静默 skip，登记进 `KNOWN_NO_TEMPLATE` 形成棘轮：补了模板就必须登记基线，缺口只能减少。
- `scripts/mutation_check.py`：10 种受控变异在临时目录副本上施加，逐一跑对应门禁并要求报出预期错误码——
  默认值漂移、宏缺失、参数变体比模块宽、未知变体枚举、key 重复、约束引用缺失、容器引用缺失、
  PB 参数漏进 Lcfg、PB 参数被丢弃、模板改动致 golden 漂移。
- 变异实现要点：契约变异只复制元模型与目标契约（校验范围可归因）；golden 变异通过 `--templates-dir` 注入。

**验收实测**

```text
python3 tools/check_tool_qualification.py                     -> 10 个工具 0 error / 0 warning（T4.1 达成）
python3 tools/check_tool_qualification.py --report            -> 五章节齐全，交叉引用一致（T4.3 达成）
pytest tools/yuleasr-configurator/tests/test_golden.py -q     -> 92 passed（≥91 用例，T4.2 前半达成）
python3 tools/yuleasr-configurator/scripts/mutation_check.py  -> 10/10 变异被检出（T4.2 后半达成）
python3 -m pytest tools/yuleasr-configurator/tests -q         -> 126 passed（34 + 92）
python3 tools/yuleasr-configurator/scripts/self_check.py      -> ok=True errors=0 rendered=92
ctest --test-dir build-native                                 -> 249/249 passed
bash config/tools/verify_all.sh --fast                        -> 16/16 通过（新增工具鉴定 / golden / 变异检出三步）
```

**仍未做（不得声称完成）**

- 变体实例仍未接入驱动（`Pwm_Lcfg.c` 占位、`Dem_Cfg.c` STATIC 表），属行为变更，需单独立项。
- golden 基线保证的是"输出未变"，不是"输出正确"；`Ecuc_*` 类型与驱动类型的逐字段一致性仍未校验。
- MISRA（G1）/ 覆盖率（G2）未重跑：`cppcheck` 本环境不可用。

### 7.22 P0-5 T5.2 覆盖率证据重建（2026-12-26，G2 由 EVIDENCE FAIL 转 PASS）

> 口径：数字均来自本轮命令输出。

**阻塞解除方式**

原 `tools/rebuild_coverage.sh` 依赖本环境缺失的 `lcov`/`genhtml`，且产出的 gcovr JSON 不带 provenance，
`check_coverage_gate.py` 会以 `missing provenance block` 直接拒绝。本轮改为只依赖 gcc/gcov/gcovr
（`pip install gcovr`，8.6）即可完成收集，**不需要 cppcheck，也不需要 lcov**。

**改动**

- 新增 `tools/collect_coverage.sh`：配置 `--coverage -O0` 构建 → 全量编译 → ctest → gcovr → 注入
  provenance/totals/total_files → 末尾直接调用 `check_coverage_gate.py` 透出结果。
- provenance 在**收集开始时**固化（`git_sha` 绑定 HEAD、`git_dirty` 取 `git status --porcelain` 真实结果、
  记录 gcovr 版本）。构建目录与报告均已被 `.gitignore` 覆盖（`/build*/`、`reports/*.json`），
  因此"跑收集"不会反过来污染 dirty 判定；开始时树脏则如实记 `git_dirty=true` 并被门禁拒绝。
- `totals` 与 `total_files` 由逐文件数据求和，不写死数字，满足门禁的内外一致性交叉校验
  （该校验正是为防止"只改 totals 就让覆盖率失真"而设）。
- gcovr 过滤口径与 `.github/workflows/ci.yml` 的 coverage job 一致。
- 未改动 `rebuild_coverage.sh`（历史脚本，仍保留给有 lcov 的环境）。

**实测（HEAD 45d2e46cc，git_dirty=false）**

```text
bash tools/collect_coverage.sh
  -> 311 个源文件（min_files 250 ✓），lines.found=65132（min_lines 60000 ✓），无绝对路径
  -> 行覆盖率 73.8%（48070/65132）>= 73.5%；分支覆盖率 63.8% >= 63.5%；c_fail_under 73 ✓
  -> 13 个模块行阈值 + 6 个分支阈值全部通过
  -> Gate PASSED
python3 tools/check_coverage_gate.py .yuleosh/reports/c-coverage.json   # §7.5 T5.2 验收命令 PASS
```

**未调整任何阈值**。实测值与 `ci-config.yaml` 现有阈值兼容（行 73.8 vs 73.5、分支 63.8 vs 63.5），
因此 §7.5 中"阈值取实测向下取整留余量"这一预案**未启用**——只有在实测低于阈值时才需要，
而本次不需要。当前余量仅 0.3pt 左右，后续代码变更若拉低覆盖率会立即触发门禁。

**P0 统一门禁现状（`bash scripts/p0_gate.sh` 实测）**

| 门禁 | 结果 | 说明 |
|:---|:---|:---|
| G1 MISRA | **FAIL** | `cppcheck` 不可用，T5.1 全量重扫无法执行 |
| G2 覆盖率 | **PASS** | 本轮由 EVIDENCE FAIL 转为 PASS |
| G3 -Werror | PASS | 49/49 CMakeLists，构建 error=0 |
| G4 配置门禁 | PASS | `verify_all --fast` 16/16 |
| G5 回归用例 | PASS | 21 passed, 2 skipped |

**仍未做**

- T5.1 MISRA 基线重扫与通配豁免清零：需要 `cppcheck`，本环境不可用，且其整改（偏差拆到文件级、
  阈值重设、失效日登记）应作为独立任务推进，不在本轮仓促开始。
- 变体实例接入驱动、`Ecuc_*` 与驱动类型逐字段一致性校验：同 §7.21。

### 7.23 P0-5 T5.1 MISRA 收尾（2026-12-26，G1 转 PASS）

> 口径：数字均来自本轮命令输出。

**卡点解除方式**

T5.1 此前一直被「`cppcheck` 不可用」卡住，导致 G1 无法验证。实测这**不是硬限制**：
`apt-get update && apt-get install -y cppcheck` 直接得到 **Cppcheck 2.13.0**，正是
`tool-qualification.json` 与 `ci-config.yaml` 登记的版本。卡点属环境未初始化，非设计缺陷。

**顺带修出的真问题：Ecuc_* 的 MISRA 8.4（17 → 0）**

工具可跑后全量扫描暴露出 T3.2/T3.3 生成的 `Ecuc_*.c` 命中 MISRA C:2012 Rule 8.4
（外部链接对象须先声明后定义）。修法：5 个模板各加 `EXTERN DECLARATIONS` 段，数组用
不完整类型 `extern const T name[];`，避免与定义处的实例数表达式重复维护。
复扫 8.4 = 0，`gcc -std=c99 -Wall -Wextra -Werror` 仍 0 error。详见提交 `e3c254f16`。

> 关键区分：这 17 条**不在** G1 的 total 口径内（G1 的 by_rule 无 8.4），修它是消除真实
> 规范缺陷，不是为了把门禁刷绿。

**基线对齐（需评审记录的棘轮上升）**

修完 8.4 后 G1 仍 FAIL，原因是 `total=1598 > max_total=1588`。核对结论：

| 核对项 | 结果 |
|:---|:---|
| `required` | **538，未变**（= max_required = min_required），无新增强制违规 |
| `Ecuc_*` 违规 | **0**（8.4 修复后该族完全干净） |
| 增量构成 | +10 全在已批准 `deviated` 内（11.9 NULL 宏等工具误报，改代码无法消除） |
| 来源 | 基线 2026-12-24（446 文件）定下后，P0-2/P0-3 代码规模增长所致，非本轮引入 |
| `**/src/**` 通配 | 0（T5.1 验收第 3 条） |

据此按 T5.1「阈值改为实测基线并登记棘轮计划」的要求对齐基线，并**经安全经理确认**
（本轮由用户决策批准）：

- `max_total` 1588 → **1598**；`baseline` 同步 total/scanned_files/deviated；
- 在 `ci-config.yaml` 的 `gate.max_total` 注释与 `baseline.review_2026_12_26` 中留存评审依据；
- 明确写明：**本次为一次性对齐，此后只降不升，不得再以代码规模增长为由上调**。

**验收实测**

```text
python3 .yuleosh/tools/misra_full_scan.py --print-baseline
  -> BASELINE total=1598 required=538 deviated=1060 files=455 / CONFIG max_total=1598
  -> MATCH: yes
grep -c '\*\*/src/\*\*' .yuleosh/ci-config.yaml        -> 0
python3 .yuleosh/tools/misra_full_scan.py --gate       -> 干净树上 exit 0（GATE-PASS）
cppcheck 8.4 复扫 5 个 Ecuc_*.c                         -> 0
```

**仍未做**

- `rule_wide_suppressions=64` 恰好等于 `max_rule_wide_suppressions=64`，**零余量**。
  后续若要新增任何规则级全局抑制，必须先清理旧的，否则门禁立刻失败。
- T5.1 之外：变体实例未接入驱动、`Ecuc_*` 与驱动类型逐字段一致性未校验。
