# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- **P0 五项统一门禁** — `scripts/p0_gate.sh`（MISRA / 覆盖率 / `-Werror` / 配置一致性 / 门禁回归用例），接入 CI `p0-gate` job，任一项失败即阻断
- **ddstrans 4 个用例注册进 ctest** — 此前只有 `add_executable` 没有 `add_test`，CI 无法执行，用例数 243 → 247
- **标准 ECUC 导入导出** — Configurator 导出的 ARXML 改为 `AR-PACKAGES → ECUC-MODULE-CONFIGURATION-VALUES`，`DEFINITION-REF` 指向 `/AUTOSAR/EcucDefs` 定义树并带 `DEST`；内置 AUTOSAR 4.4.0 官方 XSD（`schemas/ecuc/AUTOSAR_00046.xsd`）
- **ECUC 门禁脚本** — `validate_arxml.py`（值/定义双文档 XSD 校验 + 定义引用解析 + 4 个反例控制）、`arxml_roundtrip.py`（92 模块往返无损）、`self_check.py`（配置校验 + 92 模板渲染），接入 CI `ecuc-gate` job
- **ECUC 参数定义文档导出** — `EcucDefinitionExporter` 生成 `/AUTOSAR/EcucDefs/**` 的 `ECUC-MODULE-DEF` 树（972 个定义），值文档的 `DEFINITION-REF` 全部可解析
- **ARXML 导入扩展** — 支持 `ECUC-REFERENCE-VALUE`（`$ref`）、CHOICE 容器、`INDEX` 多实例容器/参数（按索引还原顺序）

### Fixed

- **Fee_Read 读出块头而非块数据** — `Fee_ProcessReadJob()` 对已含块头偏移的地址再减一次头长，读回首字节是 magic `FEEV` 的 `'V'`
- **配置门禁回归** — `Os_Cfg.c` 模板与源不同源（8 条与 `Os.h` 重复的任务入口声明）、`UDPNM_MAIN_FUNCTION_PERIOD` 宏破坏契约默认值
- **基准用例并行抖动** — 5 个性能基准加 `RUN_SERIAL`，避免 `ctest -j` 争抢 CPU 导致绝对时延断言偶发失败
- **配置器自带校验 24 处误报** — 75 份 schema 的 `name.const` 为小写别名（`comM`/`doIP`/`linTp`），与配置的规范短名不一致；`bsw_config.yaml` 中 51 个模块的 `name` 同步对齐为模块键
- **ARXML 嵌套定义引用缺父路径 / 空字符串丢值 / 模块级 `$ref` 变容器** — 子容器改用完整路径；`<VALUE />` 按空串还原；`$ref` 统一走 `REFERENCE-VALUES`

### Security

- **前端依赖漏洞治理（npm 官方源审计）** — `docs/docs-site` 4→0（vite 8.4.5、react-router-dom 7.18.8）、`tools/yuleasr-configurator/web` 12→0（vite 8.4.5、axios 1.23.0、electron-builder 26.18.1 + overrides：tar 8.2.0 / cross-spawn 7.1.2 / minimatch / semver / postcss-selector-parser）、`website` 43→32
- **website 残余 32 条为上游阻塞** — 同一根因：`cheerio@1.2.0` 仍声明 `domutils@^3.2.2`，而通告要求 ≥4.1.2；强制升级会使 `adapter.isTag` 缺失、Docusaurus 构建报错（已验证回退），cheerio/cheerio-select 尚无兼容 domutils 4 的版本
- **Python 工具依赖** — `lxml>=6.1.0`、`black>=26.10.1`；`tools/web_gui/server` 修复并不存在的 `python-engineio==4.14.0`，并升级 Flask-SocketIO 5.7.3 / python-socketio 5.20.0 / PyYAML 6.0.5 / eventlet 0.41.4 / gunicorn 27.0.1（逐版本经 OSV 核验无告警）

### Changed

- **`-Werror` 全量接入** — `src/` 下 49 个 `CMakeLists.txt`（29 个生产目录严格；20 个单测目录保留 3 类外部原因窄豁免），生产代码 0 告警
- **门禁证据可复现性** — 覆盖率证据须能由 `ctest` 单独复现，并与提交（`git_sha` + `git_dirty=false`）绑定

## [1.7.0] - 2026-10-25

93 commits since v1.6.0 (f9b547ff). 主线：Configurator 工作区/项目全生命周期、ECU 模块配置链路、npm 依赖漏洞清零。

### Added

- **Configurator 工作区（Workspace）** — `.yuleasr` 工程文件（workspace + projects 引用），新建/打开/切换/重命名/删除/复制项目，工作区树
- **ECU 模块操作** — Add ECU 向导、Add Module 对话框（按层勾选 + 依赖自动联动）、ECU 模块增删
- **项目保存/导入** — `.yuleasr` 保存与导入（向后兼容旧格式），Electron 启动自动加载工程
- **默认 BSW 模块集** — 芯片无关工作流，覆盖 MCAL/ECUAL/Services/OS/RTE/Integration 全层
- **工作区级 API** — projects 扫描、workspace 读写、add/remove project
- **Configurator HTTP API 冒烟测试** — 覆盖项目保存/导入/删除

### Fixed

- **新建项目 ECU 模块丢失** — create_project 只写入 bsw_config.yaml，`.yuleasr` 的 ECU modules 为空导致树视图无节点
- **添加 ECU 缺少 ECUAL/Services/OS 选项** — 向导与 Add ECU 仅列芯片 MCAL，现统一为全层 BSW 模块
- **Duplicate 未注册工作区 / Add Module 树节点缺少 ECU 上下文**
- **芯片查询大小写敏感** — vendor/series/model 归一化，未知输入不再静默返回空
- **工作区路径混乱与项目创建覆盖** — 移除硬编码绝对路径、修正 project 文件误传、保留 created 时间戳、删除端点后缀校验
- **构建阻断** — 清理未使用变量，vite 8 函数式 manualChunks 兼容

### Changed

- **npm 依赖漏洞清零** — website 34→0、configurator 15→0、docs-site 3→0（overrides + electron 29→45、electron-builder 24→26、vite 5→8、docusaurus 3.10.2）
- **bsw_config.yaml 扁平化** — 配置结构简化
- **仓库卫生** — 停止跟踪 Doxygen 生成物与 configurator 运行产物，运行时文件加入 .gitignore

## [1.6.0] - 2026-08-22

35 commits since v1.5.0 (9c77dcff). 主线：DLT 模块归口服务层、OTA 信息安全增强、工程结构真重构、SDK 导出工具。

### Added

- **DLT context 配置体系（ecual 合并 3 包）** — services/dlt 补全 context 类型+宏 + 配置表合并进 Dlt_Lcfg.c + context API，删除 ecual/dlt 重复模块（refactor 归口服务层）
- **OTA 信息安全增强 G1-G4（GB44496 + R156）** — 抗回滚/用户确认/升级日志/验签 3 步
- **OTA 健康确认钩子 + DOWNLOADING 掉电保护 + WRP 写保护（P1/P2/P3）** — 含 bootloader 接线 Configurator OTA 安全配置（Boot_Cfg.h 驱动 BL_* 常量）
- **SDK 导出工具** — find_package 一键集成
- **Swc_EngineControl SRS** — AUTOSAR 需求模板首个实例
- **.ai-rules.md** — AI 驱动项目编写规范（项目级 AI 系统提示词）

### Fixed

- **CanIf_Cfg.h 重复宏清理** — NUM_TX/RX_PDUS 保留 4U 对齐配置表，DEFAULT_BAUDRATE 单一定义
- **NvM 冗余存储启用 + Crc.h 头文件漂移修复**
- **恢复 15 个对象字面量宏真实值**（08-10 入库带入的 "" 空值缺陷）
- **ComM_Cfg.h 大小写别名条目同步** — comM/comm 双条目 blob 对齐
- **test_Dlt.c 文件名大小写修正**

### Changed

- **工程结构真重构（Step 1-4）** — 根目录收敛/文档归位 docs/、物理删除纯产物目录、纠正 coverage_run 误分类、命名审计报告 + logs/changes 真实机制
- **RamTst 寄存器直访 REG 宏化** — 27 处 volatile → REG_READ32/WRITE32
- **CI 8→5 workflow 合并** + 抽公共 composite action
- **Configurator 生成头全量替换入库** — 110 模块宏名版 schema 生成（可追溯）

### Tests

- **真实测试改造** — 挂载 4 个独有驱动测试 + 修复 4 个真实驱动缺口

## [1.5.0] - 2026-08-09

294 commits since v1.4.0 (666d17e4). 主线功能与质量数字如下。

### Added

- **TcpIp 加深 (B1)** — TcpIp 模块 992→2935 行 (TcpIp.c 694→2363 / TcpIp.h 224→474 / TcpIp_Cfg.h 74→98)
  - AUTOSAR SWS TcpIp 接口面补全 (Listen/Connect/Accept/Backlog/Rx-Tx 缓冲/options 等)，导出 API 20→49 个
  - 多连接/多 socket：静态 socket 表 TCPIP_MAX_SOCKETS=8，RFC-793 子集状态机 (CLOSED/LISTEN/SYN-*/ESTABLISHED/FIN-WAIT/TIME-WAIT) + backlog 队列 + 优雅关闭
  - VLAN 支持 (TcpIp_VlanConfigType: VID 12-bit/PCP/DropUntagged)
  - 统计能力 (TcpIp_StatisticsType 13 计数器 + Get/ResetStatistics)
  - 单测 49 项全绿；tcpip_lwip_compile_check 常驻目标 (lwIP 2.2.2 headers, -Werror)
- **EthSwt 补全 (B2)** — EthSwt 模块 763→1760 行 (EthSwt.c 504→1368 / EthSwt.h 197→318 / EthSwt_Cfg.h 62→74)
  - VLAN 成员表/PVID/VID-PCP 映射/入口出口过滤/DropUntagged (对齐 TcpIp_VlanConfigType)
  - 流控 (TxPause/RxPause/水位仿真 + MainFunction 排空)
  - 端口统计 8→15 计数器 + 镜像 (Set/GetPortMirroring + MirroredFrames)
  - 导出 API 12→33 个；单测 25→70 项全绿
- **CDD_FVM (B3-1)** — src/bsw/cdd/ 新增 Flash 虚拟内存复杂驱动：bank 注册 (编译期默认表 + 运行时 RegisterBank)/选择/查询、bank 间搬移 CopyBank (擦除→拷贝→CRC 校验镜像回滚)、擦除/写保护、故障切换 (Failover + MainFunction 周期自检)；Cdd_Fvm_Hw 硬件抽象 (RAM 镜像 native 后端 + Fls 驱动目标后端)；Cdd_Fvm_Cfg.h S32K312 2×256KB 默认 bank；模块 ~1500 行，单测 44 项全绿
- **独立算法库 (B3-2)** — src/libs/ (XMEN Libraries/ 对齐，纯 C99 零依赖，与 BSW 解耦)
  - libs_crc: CRC-8 SAE-J1850 / CRC-8 AUTOSAR(H2F) / CRC-16 CCITT-FALSE / CRC-16 XMODEM / CRC-32 ISO-HDLC，流式增量 API (12 项单测)
  - libs_aes: AES-128/192/256 FIPS-197 单块 + ECB/CBC，程序化 S-box (18 项单测，含 NIST FIPS-197/SP 800-38A 向量)
- **RTE 生成器吸收 cogu 方法论 (A2+A3)** — tools/code_generators/rte/
  - 逆层序 BFS 类型排序 (依赖类型先 typedef)、type_emitter≠RTE 过滤、symbol_name 覆盖 (SYMBOL-PROPS 优先)、RteTypeCodeBlock 确定性渲染
  - Y1 类型模型按 ref 备忘录化 (TypeModel 对齐 cogu ImplementationModel)；Y2 BehaviorSettings 事件命名前缀 (对齐 cogu element.py:2944)
  - golden-string 快照测试：类型创建顺序/type_emitter 过滤/symbol_name 覆盖/完整 Rte_Type.h 快照 (时间戳归一化)；pytest 159 test functions 全绿
- **KeyM NIST SP800-108 KDF 真实实现** — keym_sp800_108_counter/derive + HKDF-SHA256 (RFC 5869) + HMAC-SHA256 (RFC 2104) + CRC32 (IEEE 802.3)；crypto_stack 模拟后端 → mbedTLS 真实后端 (AES-128-CBC+PKCS7, 常数时间 MAC_VERIFY)；test_keym 15/15 + test_csm 9/9

### Fixed

- **技术债 T1-T4 修复**
  - T1 s0_smoke_test 无限挂起：5 根因 (Os_Cfg 配置表未链接 / macOS POSIX port 栈尺寸 / tick 线程标志非 volatile / vTaskEndScheduler 自删 / smoke 链接集不全) 全修复 + 看门狗 + ctest TIMEOUT
  - T2 mcal_uart_test SegFault：Uart.c 38 处裸 MMIO 改 REG_* 宏 (MockHAL 可重定向)，23/23 PASS
  - T3 EthTrcv.c 空编译假 0 error：真实编译 (336B→25,864B/14 函数) + 连带修复 LinNm/LinIf/ComM_Nm/Crypto/blake2 同源缺陷
  - T4 MISRA 剩余 required 核实：官方全量扫描 1447 条 required → 68 在排除路径 + 1379 被已批准 deviations 覆盖，**业务代码 required = 0**
- **MISRA required 清零** — 10.4/12.1/20.7/19.2 批量修复 (宏体 U 后缀/括号化/变体 union 改 struct/类型双关改 memcpy) + deviation 通配收窄为文件级/规则级明细 (57 条拆分)
- **P0 批修复** — mbedTLS 挂 32KB 静态内存池 (HEAP_SIZE 256KB→4KB 回收 252KB)；CryIf/EthSm/DDS 工具级联损坏编译错误修复；bootloader 安全链单测 + 回滚记录 CRC 自包含缺陷
- **P1 批清理** — doip stub 假实现删除统一走主线；safety 模块挂载但永不编译修复 (真实编译 + 交叉构建)；Release 交叉 LTO 库 armap 修复 (gcc-ar/gcc-ranlib)；CI/文档/脚本残留引用清理
- **P2 批清理** — dds-config-tool 三份收敛 + YAML 解析器状态机缺陷修复；deviation 通配收窄；legacy 动态内存标注；web_gui systemd 硬编码去除

### Quality

- 全量 native 构建 0 error
- ctest 45/45 100% PASS
- 新增单测：TcpIp 49 / EthSwt 70 / CDD_FVM 44 / libs 30 / RTE 生成器 pytest 159 全绿
- MISRA 业务代码 required = 0

## [1.2.0] - 2026-05-26

### Added
- **Docusaurus 文档站 - Batch 1** — 迁移84篇AUTOSAR模块文档到 Docusaurus 网站
  - MCAL 驱动文档 (21篇): ADC, CAN, Crypto, DIO, ETH, LIN, MCU, PORT 等
  - ECUAL 驱动文档 (29篇): CanIf, CanTp, EthIf, DoIP, FrIf, FrTp, LinIf 等
  - Services 层模块文档 (34篇): DCM, DEM, NVM, COM, BSWM, ECUM, CSM 等
  - 文件: `website/docs/drivers/mcal/*`, `website/docs/drivers/ecual/*`, `website/docs/drivers/services/*`
- **Docusaurus 文档站 - Batch 2** — 迁移44篇安全/平台/API/指南/设计文档
  - 安全与合规 (3篇): HARA分析, 安全手册, 验证报告
  - S32K312平台 (12篇): AUTOSAR集成指南, 示例代码
  - API参考 (5篇): 通用API, COM, Crypto, DCM
  - 开发指南 (13篇): COM手册, DEM设计, MISRA, HSM
  - 设计文档 (9篇): 架构概览, 数据流, 错误处理, 测试策略
  - 文件: `website/docs/api/*`, `website/docs/design/*`, `website/docs/guides/*`, `website/docs/safety/*`, `website/docs/platform/*`
  - 侧边栏文章数: 28 → 128 篇
- **RTE 客户端-服务端调用实现** — `src/rte/src/Rte_CSOperations.c` (700行, 20个API)
  - 覆盖8个ASW组件: EngineControl, VehicleDynamics, DiagnosticManager, CommunicationManager, StorageManager, IOControl, ModeManager, WatchdogManager
  - 集成 COM 信号/NvM/BSW 接口
  - DET错误检查 + MISRA C:2012规范
- **ASW 调度集成** — `src/rte/src/Rte_AswScheduler.c` (475行)
  - 创建 Rte_AswScheduler.h/c: 组件注册表、调度器
  - 为所有8个SWC添加 MainFunction + Deinit
  - 多速率调度: 10ms/50ms/100ms 内部分发
  - 调度器集成到现有 Rte_Scheduler 框架
  - 单元测试: `tests/unit/rte/test_rte_cs_operations.c` (689行, 25个测试用例, 100%通过)
- **ComM 完整状态机** — `src/bsw/services/comm/src/ComM.c` (1189行)
  - 完整6状态: NO_COM → FULL_COM → READY_SLEEP → SILENT_COM
  - 状态转换、BusSM通知、唤醒处理 (`ComM_EvaluateWakeup`)
  - DET错误检查, MISRA C:2012, gcc零警告
- **Csm 密钥操作** — `src/bsw/services/csm/src/Csm.c` (974行)
  - `Csm_KeyGenerate`: 硬件 + CryIf + 软件回退(随机)
  - `Csm_KeyDerive`: NIST SP 800-108 KDF
  - `Csm_KeyExchangeCalcPubVal` / `Csm_KeyExchangeCalcSecret`: ECDH模拟
  - CryIf 集成 + Job 异步处理
- **Dem 时间戳支持** — `src/bsw/services/dem/legacy/`
  - `Dem_GetCurrentTimestamp()` + 全局tick计数器
  - 替换所有5处TODO: 时间戳
  - `DEM_NVM_WRITE_DELAY_MS` 延迟检查
- **NvM 测试启用** — `src/bsw/services/nvm/src/NvM_test.c`
  - 启用5/6个测试: WriteProt, WriteOnce, ReadAll, WriteAll, CancelJobs
  - NvM_DeInit 未实现, 该测试保持禁用

### Changed
- **Docusaurus 升级**: 3.8.0 → 3.10.1 (`website/package.json`)
- **CI/CD 工作流修复**:
  - `ci.yml`: 修复CMake构建路径 `tools/build/` → 根目录CMakeLists.txt; 移除不存在的 arm-gcc-toolchain.cmake 引用; 修复测试job: 手动gcc编译 → CMake测试基础设施
  - `deploy-docs.yml`: 切换部署源 `docs-site/` → `website/` (Docusaurus); 更新构建缓存路径和产物目录
- **项目统计更新**: 文档站侧边栏文章从28篇增加到128篇

### Fixed
- **ComM**: 状态机边界条件处理、重复调用保护、空指针检查
- **Csm**: CryIf 回调集成、Job状态管理、MISRA违规修复
- **Dem**: 替换所有5处硬编码TODO时间戳为全新 `Dem_GetCurrentTimestamp()` 实现
- **NvM**: 根据 `NvM.c` 实际行为调整测试逻辑, 修复测试断言

## [1.1.0] - 2026-04-29

### Added
- **MCAL 层新驱动 (3个)**
  - Eth (以太网驱动, Module ID: 0x53) - 支持 10/100/1000 Mbps 以太网 MAC 操作
  - Icu (输入捕获驱动, Module ID: 0x10) - 支持边沿检测、时间戳、信号测量和边沿计数
  - Ocu (输出比较驱动, Module ID: 0x7A) - 支持绝对/相对阈值设置和引脚动作控制
- **ECUAL 层新模块 (1个)**
  - FrTp (FlexRay 传输协议, Module ID: 0x2D) - 支持 ISO TP 分段传输协议
- **完善的车载网络支持**
  - CAN (Can, CanIf, CanTp) - 已完成
  - FlexRay (FrIf, FrTp) - 已完成
  - Ethernet (Eth, EthIf) - 已完成
  - LIN (LinIf) - 已完成
- **MISRA C:2012 合规性验证**
  - 所有新模块通过 MISRA C:2012 规范检查
  - 高达 98% 以上的代码覆盖率

### Technical Details

#### Eth (以太网驱动)
- 基于 AutoSAR Classic Platform 4.4.0 标准
- 支持 10/100/1000 Mbps 操作速率
- 提供 MII/RMII 接口支持
- 支持 MAC 地址过滤器配置
- 支持发送/接收中断处理

#### Icu (输入捕获驱动)
- 基于 AutoSAR Classic Platform 4.4.0 标准
- 支持 4 种测量模式:
  - 信号边沿检测 (Signal Edge Detection)
  - 信号测量 (Signal Measurement)
  - 时间戳 (Timestamp)
  - 边沿计数 (Edge Counter)
- 支持唤醒功能 (Wakeup)

#### Ocu (输出比较驱动)
- 基于 AutoSAR Classic Platform 4.4.0 标准
- 支持 4 种引脚动作:
  - SET_HIGH - 比较匹配时置高
  - SET_LOW - 比较匹配时置低
  - TOGGLE - 比较匹配时翻转
  - HOLD - 保持当前状态
- 支持绝对和相对阈值设置
- ASIL-D 安全等级兼容

#### FrTp (FlexRay 传输协议)
- 基于 AutoSAR Classic Platform 4.4.0 标准
- 支持 ISO TP 分段传输:
  - 单帧 (Single Frame, SF)
  - 首帧 (First Frame, FF)
  - 连续帧 (Consecutive Frame, CF)
  - 流量控制 (Flow Control, FC)
- 支持多连接管理
- 可配置的超时管理 (N_As, N_Bs, N_Cs, N_Ar, N_Br, N_Cr)

### Changed
- 更新项目统计: 模块总数从 32 个增加到 36 个
- MCAL 层驱动从 9 个增加到 12 个
- ECUAL 层模块从 9 个增加到 10 个

### Project Statistics
| 层级 | 模块数 | 状态 |
|:-----|:-------|:-----|
| MCAL | 12 | ✅ 完成 |
| ECUAL | 10 | ✅ 完成 |
| Service | 5 | ✅ 完成 |
| RTE | 1 | ✅ 完成 |
| ASW | 8 | ✅ 完成 |
| **总计** | **36** | **✅ 完成** |

## [1.0.0] - 2026-04-23

### Added
- 完整MCAL层驱动 (ADC, CAN, DIO, GPT, MCU, PORT, PWM, SPI, WDG)
- ECUAL层框架 (CanIf, CanTp, Ea, Fee)
- Services层框架 (COM, DCM, DEM, NVM)
- 130+单元测试用例
- 5层Mock系统
- Python构建系统
- Docusaurus文档站
- GitHub Actions CI/CD
- 初始发布
- Basic BSW structure
- Core MCAL drivers
- Test framework foundation
