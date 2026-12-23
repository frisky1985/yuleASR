# ECUC 配置工具能力对标报告（2026-12-19）

> 口径声明：本文对比的是**配置能力与工程化属性**，不是模块功能覆盖（那部分见 `gap-matrix-2026-10-09.md`）。
> 我方（yuleASR / yuleASR-Configurator）所有行均可用仓库内命令复现，证据见文末"复现命令"。
> 行业侧（EB tresos Studio、Vector DaVinci Configurator Pro）依据公开文档与通用工程经验判断，**未逐项实测**，凡属推断均已标注。

## 一、本轮结论摘要

| 维度 | tresos Studio | DaVinci Configurator Pro | yuleASR（本轮后） |
|:-----|:--------------|:-------------------------|:------------------|
| 元模型来源 | AUTOSAR ECUC 标准元模型（Artop/XSD） | AUTOSAR ECUC 标准元模型 | 自研 `*.contract.json`（schemaVersion 0.1），**非标准元模型** |
| 配置容器树 | 支持，多实例/嵌套/可选 | 支持，多实例/嵌套/可选 | 支持，多实例/嵌套（最深 2 层实测）/可选 |
| 引用（ECUC-REFERENCE） | 支持，跨模块目标校验 | 支持，跨模块目标校验 | 支持，12 处引用定义，路径级 fail-closed 校验 |
| CHOICE 容器 | 支持 | 支持 | 支持（含 ARXML `ECUC-CHOICE-CONTAINER-DEF` 往返） |
| 变体 | pre-compile / link-time / post-build | 同上，且有参数级后配置 | 三者齐备；**参数级 postBuild 已落地**（10 个参数） |
| C 代码生成 | 模块厂商模板 | MICROSAR 生成器 | 内置 `EcucCodeGenerator`，41 模块 123 个 .c 全部 `-Werror` 通过 |
| ARXML 导入/导出 | 双向，标准格式 | 双向，标准格式 | 双向，已做 Dem 往返验证 |
| 可复现性 | 工程文件 + 生成报告 | 工程文件 + 生成报告 | **sha256 manifest + `--check` 双重生成比对** |
| 编辑界面 | 桌面 GUI（Eclipse RCP） | 桌面 GUI | Web + 桌面 + VS Code 三端；容器树已消费 choice/引用/postBuild 元数据 |
| 工具认证（ISO 26262 等） | 有认证路径 | 有认证路径 | **无** |

一句话：**"能力面"已进入同一量级（容器/引用/CHOICE/三变体/双向 ARXML/确定性），"工程面"仍有明显代差（标准元模型、工具认证、图形化深度、团队协作）。**

## 二、能力矩阵（逐项）

### 2.1 元模型与容器树

| 项 | 行业 | 我方 | 判定 |
|:---|:-----|:-----|:-----|
| 元模型标准性 | ECUC XSD 派生的 ECUC-MODULE-DEF / CONTAINER-DEF / PARAMETER-DEF | 自定义契约 JSON，递归 `containers`，`multiplicity` 用 `0..* / 1 / m..n` 表达 | **落后**：不是标准元模型，第三方 ECUC 描述文件不能直接吃 |
| 多实例 | ✔ | ✔（`instances` 数组，路径 `AdcGroup.0.AdcChannel.1`） | 持平 |
| 嵌套层级 | 任意深 | 实测 2 层（Can: Controller>BaudrateConfig/HardwareObject；Com: IPdu>Signal；Spi: Sequence>Job） | 基本持平（受限于当前契约规模，不是架构限制） |
| 可选/必需 | 由 multiplicity 上下界派生 | 由 multiplicity 派生，缺失必填容器报 `E_CONTAINER_MISSING` | 持平 |
| 参数类型 | 数值/文本/布尔/枚举/引用/函数名等 | integer/string/boolean/enum/array + min/max/options | 略窄（无函数名、无 ECUC 函数指针类型） |

### 2.2 引用与一致性

| 项 | 行业 | 我方 | 判定 |
|:---|:-----|:-----|:-----|
| 引用定义 | ECUC-REFERENCE-DEF，带目标容器定义 | `references: [{key,target,multiplicity}]` | 持平（表达力等价） |
| 目标存在性 | 校验 | `E_REFERENCE_UNKNOWN` | 持平 |
| 目标类型匹配 | 校验 | `E_REFERENCE_TARGET` | 持平 |
| 基数校验 | 校验 | `E_REFERENCE_MULTIPLICITY` | 持平 |
| 值类型校验 | 校验 | `E_REFERENCE_TYPE` | 持平 |
| 跨模块引用 | 支持 | 暂不支持（仅模块内 & 跨层） | **落后**（明确缺口，见 §四） |
| 引用落地到 C | 指针/指针数组 | 单值 `const T*`；多值 `const T* const*` + `NumXxx` | 持平（本轮修复：此前多值引用类型不匹配，`-Werror` 下编译失败） |

### 2.3 变体（Variant）

| 项 | 行业 | 我方 | 判定 |
|:---|:-----|:-----|:-----|
| pre-compile | ✔ 宏头 | ✔ `<module>_Cfg.h` | 持平 |
| link-time | ✔ 配置对象 | ✔ `Ecuc_<M>_Lcfg.c`（ConfigSet + 容器实例） | 持平 |
| post-build | ✔ `Ecuc_<M>_PBcfg.c` + 配置集数组 | ✔ 同形（Pwm 真实启用；`<M>_PBcfgConfigSet[1]`） | 持平 |
| 参数级可否后配置 | ✔（VariantPostBuild 标记） | ✔ `parameter.postBuild`（Dem 6 个、NvM 4 个） | 持平 |
| 参数级互斥约束 | 有（同参数只能落一个变体） | 有：显式标记为 `true` 的参数**只**落 PBcfg，不出现在 Lcfg | 持平 |

### 2.4 生成与工程化

| 项 | 行业 | 我方 | 判定 |
|:---|:-----|:-----|:-----|
| 产物确定性 | 有生成报告，逐字节确定性未强制 | `--check` 二次生成逐字节比对 + `manifest.json`（工程/契约/产物 sha256） | **领先**（可作为 CI 门禁） |
| 构建集成 | 厂商 IDE/CMake 集成 | CMake `YULE_CONFIGURATOR_MODULES` 驱动，13 模块产出 `libyule_ecuc.a` | 持平偏弱（无 IDE 插件级集成） |
| 生成代码可编译性 | 依赖厂商编译器矩阵 | 39 个 `.c` 在 `gcc -std=c99 -Wall -Wextra -Werror` 下 0 error | 持平 |
| 与手写驱动头共存 | 由集成层负责 | `#ifndef` 保护 + 驱动头优先包含序 | 持平（本轮修复） |
| 漂移门禁 | 无统一机制 | `check_config_drift.sh` + `check_contracts.py` + manifest 三重门禁 | **领先** |

### 2.5 界面与协作

| 项 | 行业 | 我方 | 判定 |
|:---|:-----|:-----|:-----|
| 容器树编辑 | 成熟 GUI，树+表联动 | Web/桌面/VS Code 三端；容器树递归、增删实例、条件显隐 | **落后**（交互深度、批量操作、搜索定位差距明显） |
| 契约元数据可视化 | 参数属性面板完整 | 本轮新增：`CHOICE` 徽标、`Post-Build 可改` 徽标、引用 `名字 → 目标类型` 行 + 候选实例下拉 | 追近 |
| 多人协作 | 商业版有团队/版本集成 | Git 原生（配置即文本），但无锁/合并语义 | 各有取舍 |
| 工具认证 | ISO 26262 / ISO 21434 认证路径 | 无 | **落后**（量产交付硬门槛） |

## 三、本轮实际交付的证据

| 证据 | 数值/结果 |
|:-----|:----------|
| 契约数 | 41（MCAL 19、ECUAL 9、Service 13） |
| 契约参数总数 | 986 |
| 容器定义总数 | 35（含多实例、嵌套、CHOICE） |
| 引用定义总数 | 12 |
| 参数级 postBuild 标记 | 10（Dem 6、NvM 4） |
| 生成产物 | 41 模块 123 个 `.c` + 82 个头文件 + `manifest.json` |
| C 编译 | 123 个 `.c`，`-Wall -Wextra -Werror` 0 error |
| CMake | 用 `Ecuc_*.c` 全量构建静态库成功（41 模块，`-Wall -Wextra -Werror`） |
| 单元测试 | core 1040 passed / web 340 passed |
| 配置门禁 | `check_contracts.py` 41 份 0 error；`check_config_drift.sh` 无漂移 |
| ARXML 往返 | Dem：JSON → ARXML → JSON → 再生成，产物一致 |

本轮修掉的四个真实缺陷（都是"对标后跑通编译"才暴露的）：

1. **多值引用类型不匹配**：成员声明为 `const T*`，实例却赋 `T* const[]` 数组名 → `-Werror` 下 8 个文件编译失败。改为多值用 `const T* const*` + `NumXxx`。
2. **生成头与驱动头宏重复定义**：3 个桥接模块（Can/Mcu/Port）在 `-Werror` 下失败。改为参数宏 `#ifndef` 保护 + 驱动头先包含（手写 `Cfg.h` 保持权威）。
3. **字符串参数生成未使用的常量**：`<Module>_<param>_STR` 只有被容器实例引用才使用，模块级字符串参数（CanTp 寻址格式、MemIf 默认模式）在 `-Werror` 下报 `unused-const-variable`。改为与其他生成常量一致的 `__attribute__((unused))`。
4. **数字开头的非法 C 标识符**：AUTOSAR 宏去模块前缀后可能以数字开头（`CRC_8_MODE` → `8_mode`），生成的结构体成员非法。改为字段名补模块前缀（`crc_8_mode`），宏名保持 `CRC_8_MODE` 不变。

## 四、明确差距与建议优先级

| # | 差距 | 影响 | 建议 |
|:--|:-----|:-----|:-----|
| 1 | 契约不是标准 ECUC 元模型 | 无法直接消费第三方 ECUC 描述/交换 | P0：加"契约 ↔ ECUC XSD"双向映射层，或直接从 XSD 生成契约 |
| 2 | 无跨模块引用（如 Dcm→PduR、Dem→NvM 的 PDU/块句柄） | 跨模块配置无法表达，只能各自为政 | P0：引用作用域扩到工程级 + 跨模块校验 |
| 3 | 无工具认证（ISO 26262 / 21434） | 量产/功能安全项目不可用 | P1：建立工具鉴定材料（TCL）与需求-测试追溯 |
| 4 | Web 端映射服务尚未接入 Editor 加载链路 | 元数据只到组件层，用户还看不到 | P1：`contractContainersToConfig` 接入模块加载 |
| 5 | 参数类型窄（无函数名/函数指针/多语言文本） | 部分 ECUC 参数无法建模 | P2 |
| 6 | 交互深度（批量编辑、树表联动、差异高亮） | 大工程效率低 | P2 |
| 7 | 41 份契约（MCAL 19 / ECUAL 9 / Service 13），ECUAL 剩余与 Service 长尾未覆盖 | 覆盖率约 45%（仓内 92 个已配置模块） | P2：按层推进，ECUAL 剩余优先 |
| 8 | 无蓝图/多工程派生（类似 DaVinci 的 variant 工程族） | 车型衍生管理弱 | P3 |

## 五、复现命令

```bash
# 契约一致性
cd /workspace && python3 config/tools/check_contracts.py

# 41 模块确定性生成（失败即非确定性）
MODS=$(cd /workspace && python3 -c "
import glob, json
print(','.join(sorted(json.load(open(f))['module'] for f in glob.glob('config/contracts/*.contract.json'))))")
cd /workspace/.asrcfg/yuleASR-Configurator && pnpm exec tsx scripts/generate-from-yuleasr.mjs \
  --yuleasr /workspace --project /workspace/config/bsw_config.json --out /tmp/gen41 \
  --modules "$MODS" --check

# 逐个编译（包含全部 BSW 头文件目录）
cd /tmp/gen41 && INC=$(for d in . /workspace/include/autosar $(find /workspace/src/bsw -mindepth 3 -maxdepth 3 -type d -name include); do printf -- '-I%s ' "$d"; done) && \
  for f in Ecuc_*.c; do gcc -std=c99 -Wall -Wextra -Werror $INC -c "$f" -o /tmp/o.o || echo "FAIL $f"; done

# 构建集成（tools/build/CMakeLists.txt 的 ECUC 目标只硬编码了 3 个模块且依赖未入库的
# config/generated/Ecuc_*.c，本轮用等价的 STATIC 库工程验证——需后续补齐该目标）

# 漂移门禁
cd /workspace && bash config/tools/check_config_drift.sh

# 测试
cd /workspace/.asrcfg/yuleASR-Configurator && npx vitest run --project @yuletech/core
cd /workspace/.asrcfg/yuleASR-Configurator && npx vitest run --project yuleasr-web
```

## 六、分批对标记录

按"每 3 个模块一批"推进契约覆盖，每批完成后与 TRESOS / DaVinci Configurator 就同一组模块做定点对标。

### Batch 1 — SecOC / CanSm / Nm（安全通信与网络管理栈）

本批新增：`SecOC`（30 参数）、`CanSm`（28 参数）、`Nm`（23 参数），共 81 个参数；累计 44 份契约 / 1067 参数 / 35 容器 / 12 引用 / 4 postBuild 参数。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | 契约以扁平参数路径建模（`general.*` / `counts.*` / `timing.*` / `busoff.*`）；SecOC 的 PDU 实例用 `*_PDU_ID_n` 宏表达，未建模为容器 | SecOC 有 `SecOCPdu` 容器与 `SecOCDataId`、`SecOCAuthInfoTxLength` 等标准参数，CanSm 有 `CanSMManagerNetwork` 容器 | 同属标准 ECUC 容器树，CanSm 网络/收发器为多实例容器并带引用到 CanIf/CanTrcv |
| 引用与一致性 | 三个模块仅声明 `dependencies`（SecOC→Csm/PduR/NvM、CanSm→CanIf/ComM/CanTrcv、Nm→ComM/CanNm/LinNm），无跨模块引用句柄 | SecOC→Csm 作业引用、CanSm→CanIf 控制器/收发器引用由工具做强校验 | 跨模块引用由工程级模型保证（如 CanSm 网络自动带出 CanTrcv 通道） |
| 变体 | 全部 `pre-compile`；SecOC 新鲜度持久化（`SECOC_NVM_BLOCK_FRESHNESS`）只能编译期固定 | 支持 pre-compile / link-time / post-build 三种（SecOC 新鲜度值可 post-build 配置） | 同左，且可按变体容器派生多套工程 |
| 校验能力 | `check_contracts.py` 只做宏级默认值漂移比对：本批 81 个宏与 `*_Cfg.h` 字面量逐一相等，0 error；不做 PDU ID 取值域/重复性校验 | 参数级约束（范围、依赖、唯一性）在工具内建规则引擎中 | 参数依赖表达式 + 工程级一致性检查（如 PDU 引用悬空直接报错） |
| 产物 | 每模块生成 3 个 ECUC C 文件（`Ecuc_X.c` / `_Lcfg.c` / `_PBcfg.c`）+ 1 个配置头；本批 9 个 .c 全部 `-Wall -Wextra -Werror` 通过，3 个 `*_Cfg.h` 可独立 include | 生成 ECUC ARXML + 模块配置头，ARXML 可直接交换到第三方工具 | 生成 ECUC ARXML + RTE + OS 配置，闭环到编译工程 |
| 可用性 | CLI 一条命令按模块生成并可 `--check` 验证确定性；编辑器尚无 SecOC/CanSm/Nm 专属视图，PDU 列表只能手改 JSON | 图形化 + 命令行（TRESOS CLI）双通道，模块界面按标准参数分组 | 图形化成熟，参数树、搜索、批量赋值、差异对比齐备 |

本批结论：

1. **能力对齐点**：本批 3 个模块的"编译期参数空间"已 100% 契约化并与手写头零漂移，生成产物可编译，等效于 TRESOS 的 pre-compile 子集。
2. **主要差距在实例层**：SecOC 的 `SecOCPdu`、CanSm 的 `CanSMManagerNetwork` 在标杆工具里都是多实例容器 + 跨模块引用，我们仍是 `_0.._3` 定长宏。收益最高的一步是把这三处改造成容器（`containers` + `references` 已支持，改造成本集中在模板与生成器）。
3. **校验强度差距**：我们只保证"契约默认值 = 手写宏"，标杆还能校验 PDU ID 重复、引用悬空、波特率档位与控制器能力匹配。这类跨参数约束需要在契约里加 `constraints` 段。

### Batch 2 — Dlt / Csm / CryIf（日志与加密服务栈）

本批新增：`Dlt`（30 参数）、`Csm`（40 参数）、`CryIf`（31 参数），共 101 个参数；累计 47 份契约 / 1168 参数。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | Dlt 用扁平参数（`buffer.*` / `logging.*` / `identity.*`）；Csm 把密钥与作业 ID 建成扁平常量（`ids.key.*` / `ids.job.*`）；CryIf 通道/密钥用 `CRYIF_CFG_CHANNEL_n_*` 定长宏，未建模为容器 | Csm 有 `CsmJob`、`CsmKey` 容器，密钥元素为子容器；CryIf 有 `CryIfChannel`、`CryIfKey` 容器并引用 `CryptoDriverObject` | 同标准容器树；Dlt 有 `DltConfig`/`DltEcu` 等容器，Csm 作业支持算法族+模式+密钥长度三元组建模 |
| 引用与一致性 | 仅声明 `dependencies`（Csm→CryIf/Dem、CryIf→Crypto/Csm、Dlt→Com/Det）；Csm 作业到 CryIf 通道的绑定在代码里隐式约定 | 作业→通道→密钥→驱动对象为显式引用链，工具可反查"谁用了这个密钥" | 引用完整性由工程模型保证，删除被引用密钥会被阻止 |
| 变体 | 全部 `pre-compile`；密钥/作业 ID 编译期固定 | Csm/CryIf 支持 link-time / post-build，密钥作业表可后配置 | 同左，且支持按变体派生密钥集 |
| 校验能力 | 101 个宏与 `*_Cfg.h` 逐一相等，0 error；但对 `ids.job.*` 这类句柄只校验数值，不校验"作业 ID 不重复/不越界（< CSM_CFG_MAX_CONCURRENT_JOBS）" | 句柄唯一性与上限由工具规则保证 | 参数依赖表达式可表达"ID 必须唯一且引用存在的作业" |
| 产物 | 每模块 3 个 ECUC C 文件 + 1 配置头；本批 9 个 .c 全部 `-Wall -Wextra -Werror` 通过，6 个头文件可独立 include | 生成 ECUC ARXML + 模块头；Csm/CryIf 的作业表以配置结构体形式落到 Lcfg | 生成 ARXML + RTE + 作业表代码，直接参与链接 |
| 可用性 | CLI 按模块生成 + `--check`；`Dlt` 的 `version_info_api` 在项目配置里存在但契约无对应宏，生成器给出 `W_PARAM_UNKNOWN` 明确提示而非静默丢弃 | 图形界面按标准参数分组，作业表支持表格批量编辑 | 参数树 + 差异对比 + 批量赋值，作业表编辑体验最成熟 |

本批结论：

1. **暴露了一类真实缺口**：`Dlt` 项目配置有 `general.version_info_api`，但 `Dlt_Cfg.h` 里没有 `DLT_VERSION_INFO_API` 宏——生成器以 `W_PARAM_UNKNOWN` 显式报出，而不是静默吞掉。这正好是契约制的价值：**契约缺失处必须可见**。处理方式是后续在头文件补宏或在项目配置删键，二者都需要人工决策，故本批不擅自改语义。
2. **句柄类参数是本批最大差距**：Csm 的密钥/作业 ID、CryIf 的通道/密钥都是"句柄 + 属性"结构。标杆用容器 + 引用表达，我们目前是扁平常量，无法回答"这个密钥被哪些作业引用"。把 `CsmJob` / `CryIfKey` 容器化是下一阶段最有价值的结构性改造（`containers` + `references` 机制已就绪）。
3. **对等能力**：加密算法族/模式/密钥长度这类枚举化参数，本批已用 `type:string` + 标识符默认值完整表达，与 TRESOS 的算法族建模在信息量上等价，差异只在"是否强制联动校验"。

### Batch 3 — SoAd / TcpIp / DoIP（车载以太网栈）

本批新增：`SoAd`（21 参数）、`TcpIp`（32 参数）、`DoIP`（59 参数），共 112 个参数；累计 50 份契约 / 1280 参数。

**本批发现并修复一个生成器缺陷**：宏名长度 ≥ 40（对齐列宽）时分隔空格被 `padEnd` 吞掉，输出 `#define DOIP_ROUTING_ACTIVATION_CENTRAL_SECURITY(224U)` 这类函数式宏，头文件无法独立编译。修复为"超宽宏名强制补一个空格"，并在 `contract-header.test.ts` 加回归用例；全量 50 模块 150 个 .c + 100 个头文件重新编译通过。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | TcpIp 用 `pool.*` / `buffer.*` / `ipv4.*` / `vlan.*` 扁平参数；SoAd 连接与 PDU 路由用 `SOAD_CONN_ID_*` / `SOAD_PDU_ID_*` 定长宏；DoIP 用 `address.*` / `activation.*` / `ports.*` 扁平常量 | TcpIp 有 `TcpIpLocalAddr`、`TcpIpAddrResolution` 容器；SoAd 有 `SoAdSocketConnectionGroup` → `SoAdSocketConnection` → `SoAdSocketRoute` 三级容器并互相引用；DoIP 有 `DoIpConfig` / `DoIpConnection` 容器 | 同标准容器树，SoAd 连接组到 PDU 路由的引用链完整，DoIP 实体与连接为多实例容器 |
| 引用与一致性 | 仅 `dependencies`（DoIP→SoAd/Dcm、SoAd→TcpIp/PduR/SomeIp、TcpIp→EthIf/EthSM）；本地/远端地址、端口、连接句柄之间无引用关系 | 地址↔连接↔路由为显式引用，改端口会带出所有引用点 | 引用完整性由工程模型保证，端口冲突可直接检出 |
| 变体 | 全部 `pre-compile`；IP 地址、VLAN ID、端口编译期固定 | TcpIp 支持把本地地址配成 post-build，SoAd 路由表可 link-time | 同左，DoIP 逻辑地址支持变体化 |
| 校验能力 | 1280 参数全量零漂移；DoIP 59 个参数中含 VIN/EID/GID 长度、端口范围、逻辑地址上限等 `min/max` 约束，超范围即 error | 工具内建范围 + 依赖 + 唯一性规则 | 参数依赖表达式 + 工程级一致性检查 |
| 产物 | 每模块 3 个 ECUC C 文件 + 1 配置头；全量 50 模块 150 个 .c、100 个头文件在 `-Wall -Wextra -Werror` 下全部通过 | ECUC ARXML + 模块头 | ECUC ARXML + RTE + OS 配置 |
| 可用性 | CLI 一次生成 50 模块并 `--check` 确定性通过；畸形宏名这类问题由"逐头文件独立编译"这道门禁拦住 | 图形界面 + TRESOS CLI | 图形界面成熟 |

本批结论：

1. **以太网栈是当前契约覆盖的最大空白**，本批一次性补齐 SoAd/TcpIp/DoIP 后，通信栈（Can→CanIf→CanTp→PduR→Com 与 Eth→EthIf→TcpIp→SoAd→DoIP）在契约层面已闭合。
2. **新增了一道有实效的门禁**：本批的 `DOIP_ROUTING_ACTIVATION_CENTRAL_SECURITY` 缺陷用"纯 JSON 校验 + 生成成功"完全看不出来，只有"逐个 `*_Cfg.h` 独立 include 编译"才暴露。后续每批都应保留这道检查。
3. **结构差距仍在连接/路由层**：SoAd 的连接组-连接-路由三级引用是标杆工具的核心价值，我们目前是编号常量。这是下一步容器化改造的首选目标（收益 > Csm 密钥容器化，因为涉及端口/IP 一致性）。

### Batch 4 — Sd / SomeIp / SomeIpTp（SOME/IP 服务发现与传输）

本批新增：`Sd`（17 参数）、`SomeIp`（61 参数）、`SomeIpTp`（12 参数），共 90 个参数；累计 53 份契约 / 1379 参数。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | SomeIp 把服务/方法/事件/字段/事件组全建成定长常量（`SOMEIP_SERVICE_ID_*`、`SOMEIP_METHOD_ID_*`、`SOMEIP_MAX_*_PER_SERVICE`）；Sd 只有容量与周期参数，服务实例表未建模 | SomeIp 有 `SomeIpServiceInterfaceDeployment`、`SomeIpMethodDeployment`、`SomeIpEventDeployment`、`SomeIpEventGroup` 容器层级；Sd 有 `SdInstanceTx`/`SdClientService` 容器并引用 SomeIp 部署 | 同标准容器树，服务接口→方法/事件→事件组→实例的引用链完整，支持从 ARXML 导入服务描述 |
| 引用与一致性 | 无服务-方法-事件组的从属引用；`SOMEIP_NUM_CONFIGURED_METHODS=12` 与 `SOMEIP_MAX_METHODS_TOTAL=64` 之间的一致性靠人工保证 | 工具强制"方法必须挂在服务下、事件组必须引用存在的服务实例" | 引用完整性 + 服务 ID 冲突检测 |
| 变体 | 全部 `pre-compile`；服务 ID、实例 ID 编译期固定 | 服务实例、事件组支持 post-build 变体（车型差异化订阅） | 同左，服务部署最常用 post-build |
| 校验能力 | 90 个宏零漂移；对 17 个 `min/max` 约束（服务 ID/方法 ID ≤65535、端口范围等）逐个校验 | 参数范围 + 依赖 + 服务 ID 唯一性 | 参数依赖表达式 + 服务接口一致性检查 |
| 产物 | 每模块 3 个 ECUC C 文件 + 1 配置头；本批 9 个 .c 及 6 个头文件在 `-Werror` 下通过 | ECUC ARXML + 模块头 | ECUC ARXML + RTE + SOME/IP 部署代码 |
| 可用性 | CLI 生成；服务表只能手改 JSON，无可视化服务目录 | 图形界面可从 ARXML 批量导入服务部署 | 图形界面 + 服务目录视图，编辑体验最好 |

本批结论：

1. **SOME/IP 是本轮差距最大的一类模块**：标杆工具围绕"服务接口部署（ARXML 导入）"工作，我们仍是编号常量表。信息量上我们覆盖了协议参数（版本、会话、超时、缓冲、上限），但缺少"服务契约"这一层。
2. **一致性风险已显性化**：`SOMEIP_NUM_CONFIGURED_*`（已配置）与 `SOMEIP_MAX_*`（容量）是两组独立常量，人工容易写反。契约里二者都在，但缺少"已配置 ≤ 容量"的跨参数约束——这是契约需要引入 `constraints` 段的第二个实证。
3. **可以直接补的短板**：SomeIp 的 61 个参数里，服务 ID/方法 ID 常量有 20 余个，机器可读性已经具备，缺的只是把它们组织成容器。改造后即可支持"从 ARXML 导入服务接口"。

### Batch 5 — KeyM / Mem / RamSafety（密钥、内存与 RAM 安全）

本批新增：`KeyM`（43 参数）、`Mem`（18 参数）、`RamSafety`（19 参数），共 80 个参数；累计 56 份契约 / 1459 参数。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | KeyM 把 7 个密钥的"类型/长度/用途"展开成扁平宏（`KEYM_CFG_KEY_*_TYPE/LENGTH`），用途为位或表达式故未入契约；Mem 三池参数扁平；RamSafety 四个区域用 `ADDR_*_BASE/SIZE` 成对宏 | KeyM 有 `KeyMKey` 容器（含元素、用途、算法、Csm 作业引用）；Mem 有 `MemPool` 容器（每池独立属性）；RamSafety 类模块有 `RamSafetyRegion` 容器 | 同标准容器树，KeyM 密钥容器直接引用 Csm 作业与 NvM 块 |
| 引用与一致性 | KeyM→Csm/NvM 仅声明依赖；`KEYM_CSM_JOB_ID_*` 与 Csm 契约里的 `CSM_JOB_ID_*_DEFAULT` 是两套独立编号（256/512/768… vs 1..8），跨模块无校验 | 密钥→作业为显式引用，工具可校验"作业存在且算法匹配" | 引用完整性 + 算法/长度匹配校验 |
| 变体 | 全部 `pre-compile`；密钥长度与池大小编译期固定 | KeyM 密钥可 post-build（产线灌装）；Mem 池大小通常 link-time | 同左 |
| 校验能力 | 80 个宏零漂移；Mem 的 `defrag_threshold` 带 0..100 范围约束，`magic_number` 以整数承载 4 字节魔数；RamSafety 地址/大小为纯整数，**无"base+size 不重叠/不越界"校验** | 参数范围 + 区域不重叠由工具或手写规则检查 | 参数依赖表达式可表达区域区间约束 |
| 产物 | 每模块 3 个 ECUC C 文件 + 1 配置头；本批 9 个 .c 与 6 个头文件 `-Werror` 通过 | ECUC ARXML + 模块头 | ECUC ARXML + RTE + 链接脚本片段 |
| 可用性 | CLI 生成；KeyM 密钥表只能改 JSON | 图形界面 + TRESOS CLI；密钥表支持表格编辑 | 图形界面成熟，密钥/证书表编辑体验最好 |

本批结论：

1. **发现一处跨模块编号冲突风险**：`KeyM` 的 Csm 作业 ID（256/257/512/513/768/1024/1280）与 `Csm` 契约的默认作业 ID（1..8）完全不同源。两份契约各自自洽，但工程里同时启用会撞车。这正是"仅声明 dependencies、无跨模块引用"结构的代价，也是把引用作用域扩到工程级的最强动机。
2. **RamSafety 的地址模型暴露类型短板**：`base`/`size` 都是 `integer`，无法表达"必须 4KB 对齐""区域不得重叠"。标杆工具用参数依赖表达式解决；我们需要在契约里加 `constraints`（对齐、区间、互斥）。
3. **Mem 是少数可以完全对齐标杆的模块**：三池参数与 TRESOS 的 `MemPool` 容器信息量等价，容器化成本低（3 个实例），可作为下一轮容器化改造的低风险起点。

### Batch 6 — CanNm / LinSM / IpduM（网络管理与 PDU 多路复用）

本批新增：`CanNm`（40 参数）、`LinSM`（18 参数）、`IpduM`（12 参数），共 70 个参数；累计 59 份契约 / 1529 参数。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | CanNm 把 PDU 布局（`SRC_ADDR_POS`/`CBV_POS`/`USER_DATA_*`）建成扁平常量；LinSM 调度表只建容量与初始索引，调度表项未建模；IpduM 多路复用 PDU 用 `_0.._3` 定长索引宏 | CanNm 有 `CanNmChannelConfig`/`CanNmRxPdu`/`CanNmTxPdu` 容器；LinSM 有 `LinSMChannel` 与调度表引用；IpduM 有 `IpduMContainer` + `IpduMDynamicPart` 容器并带选择器字段属性 | 同标准容器树，IpduM 动态段与选择器位置为容器内参数，支持位级布局校验 |
| 引用与一致性 | CanNm 的 `TX_PDU_ID`/`RX_PDU_ID` 是裸数字，与 CanIf 契约无关联；LinSM 调度表索引与 LinIf 调度表无引用 | PDU ID 引用 CanIf 的 HTH/HRH；调度表引用 LinIf 配置对象 | 引用完整性 + 调度表/PDU 存在性校验 |
| 变体 | 全部 `pre-compile` | CanNm 通道参数支持 post-build（不同车型不同周期）；LinSM 调度表常 post-build | 同左 |
| 校验能力 | 70 个宏零漂移；`SRC_ADDR_POS + CBV_POS + USER_DATA_POS + USER_DATA_LENGTH` 与 `PDU_LENGTH` 的加和关系**未被校验**（本应满足 1+1+6=8） | 布局参数由工具做溢出/越界检查 | 位级布局表达式校验 |
| 产物 | 每模块 3 个 ECUC C 文件 + 1 配置头；本批 9 个 .c 与 6 个头文件 `-Werror` 通过 | ECUC ARXML + 模块头 | ECUC ARXML + RTE + 打包代码 |
| 可用性 | CLI 生成；调度表与多路复用段只能手改 JSON | 图形界面 + 调度表表格编辑 | 图形界面成熟，IpduM 段布局可视化 |

本批结论：

1. **CanNm 有重复实现**：`src/bsw/ecual/canNm` 与 `src/bsw/services/canm` 各有一份 `CanNm_Cfg.h`（前者缺 `DEV_ERROR_DETECT` 等 4 个宏）。契约以 services 层为准，ecual 副本未纳入——这是仓内需要收敛的历史包袱，建议后续删除其一。
2. **布局类参数缺约束是通病**：CanNm 的 `PDU_LENGTH = SRC_ADDR + CBV + USER_DATA` 这类加和关系，与 Batch 3 的端口一致性、Batch 5 的区域不重叠属于同一类问题——契约需要 `constraints` 段支持算术关系。
3. **LinSM 是"参数少但语义强"的典型**：18 个参数就完整描述了模式机与超时，容器化收益低于 CanNm/IpduM；优先级应排在后面。

### Batch 7 — Xcp / WdgIf / FlStSt（标定测量、看门狗抽象、Flash 自检）

本批新增：`Xcp`（79 参数）、`WdgIf`（10 参数）、`FlStSt`（11 参数），共 100 个参数；累计 62 份契约 / 1629 参数。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | Xcp 是本轮参数最多的单模块（79 个），协议层（byte_order/checksum/DAQ 头类型）、资源保护、传输层（CAN/Eth/FlexRay/USB/LIN）、DAQ/STIM 容量、回调函数名全部扁平化；WdgIf 仅设备数与两档超时；FlStSt 为扇区数与图样常量 | Xcp 有 `XcpPage`、`XcpDaqList`、`XcpEventChannel`、`XcpMemoryRange` 等容器，回调为引用型参数；WdgIf 有 `WdgIfDevice` 容器；FlStSt 有 `FlStStSector` 容器 | 同标准容器树，Xcp 的内存段/DAQ 列表为多实例容器并引用 MCU 地址区间 |
| 引用与一致性 | Xcp 的 `CAN_CTO_ID`/`CAN_DTO_ID`、`ETH_PORT` 与 CanIf/TcpIp 契约无引用；`XCP_NUMBER_OF_MEMORY_RANGES=4` 却没有 4 个区间实例，属"声明容量但无实例"的半建模 | 内存段引用 MCU 的内存映射；DAQ 列表引用事件通道 | 引用完整性 + 地址区间与 MCU 配置交叉校验 |
| 变体 | 全部 `pre-compile` | Xcp 的测量列表、标定页普遍 post-build（A2L 配套）；WdgIf 超时周期常 link-time | 同左，Xcp 变体与 A2L 生成强关联 |
| 校验能力 | 100 个宏零漂移；`BYTE_ORDER`、`ADDRESS_GRANULARITY`、`CHECKSUM_TYPE` 等 17 个枚举型整数带 0/1 或范围约束 | 参数范围 + DAQ 一致性 + 地址粒度约束 | 参数依赖表达式 + A2L 一致性 |
| 产物 | 每模块 3 个 ECUC C 文件 + 1 配置头；本批 9 个 .c 与 6 个头文件 `-Werror` 通过 | ECUC ARXML + 模块头 + A2L | ECUC ARXML + A2L + RTE |
| 可用性 | CLI 生成；79 个 Xcp 参数只能手改 JSON，无分组视图 | 图形界面按协议层分组，回调参数有函数选择器 | 图形界面成熟，Xcp 配置体验业内最好 |

本批结论：

1. **Xcp 是"参数能建模、实例不能建模"的最典型例子**：79 个参数覆盖了协议语义，但 DAQ 列表、内存段、标定页这些真正的多实例对象只有容量常量。标杆工具的价值主要就体现在这些实例上（配合 A2L 生成）。
2. **回调类参数可用 `type:string` 承载**，本轮已验证（`XCP_FLASH_ERASE_CALLBACK` → `Xcp_FlashErase`）。这比"参数类型窄、无函数指针"的旧差距项要乐观：函数名可建模，缺的是名字到原型的类型校验。
3. **两个小模块（WdgIf/FlStSt）已可视为对齐**：参数空间完整、语义清晰，容器化收益极低，属于"做完即收敛"的模块。

### Batch 8 — EthSM / EthTSyn / CanTSyn（以太网状态管理与时间同步）

本批新增：`EthSM`（4 参数）、`EthTSyn`（23 参数）、`CanTSyn`（48 参数），共 75 个参数；累计 65 份契约 / 1704 参数。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | EthSM 仅有 4 个参数（主函数周期 + 网络上限），网络实例未建模；EthTSyn 把 gPTP 属性（domain/priority/clock_class/interval）扁平化；CanTSyn 把时间域、时间基准、主从节点、SYNC/FUP/OCS 报文全部建成常量 | EthSM 有 `EthSMNetwork` 容器并引用 EthIf 控制器；EthTSyn 有 `EthTSynPortConfig`/`EthTSynGlobalTimeDomain` 容器；CanTSyn 有 `CanTSynGlobalTimeDomain` + `CanTSynGlobalTimeMaster/Slave` 容器 | 同标准容器树，时间域与 StbM 时间基准建立引用 |
| 引用与一致性 | 三个模块都只声明 `dependencies`；`CANTSYN_SYNC_CAN_ID_BASE=384` 与 CanIf 硬件对象无关联，`ETHTSYN_GPTP_DOMAIN` 与 EthTSyn 端口无关联 | CAN ID/端口引用 CanIf/EthIf 配置对象；时间域引用 StbM | 引用完整性 + 时间域一致性 + CAN ID 冲突检测 |
| 变体 | 全部 `pre-compile` | 时间域与主从角色常 link-time；gPTP 参数支持 post-build | 同左 |
| 校验能力 | 75 个宏零漂移；CLOCK_ACCURACY（0x21）、OFFSET_SCALED_LOG_VAR（0x8000）以十进制整数承载十六进制原值，语义靠 description 保留 | 参数范围 + BMCA 参数合法性 | 参数依赖表达式 + 时间域引用校验 |
| 产物 | 每模块 3 个 ECUC C 文件 + 1 配置头；本批 9 个 .c 与 6 个头文件 `-Werror` 通过 | ECUC ARXML + 模块头 | ECUC ARXML + RTE |
| 可用性 | CLI 生成 | 图形界面按 PTP 属性分组 | 图形界面成熟 |

本批结论：

1. **EthSM 只暴露 4 个宏**，是"有实现、无配置空间"的模块：真正的网络启停策略在代码里硬编码。这类模块契约无法补出语义，需要在实现层补 `EthSMNetwork` 配置表——属于代码改造而非契约工作。
2. **CanTSyn 存在明显的版本宏错值**：`CANTSYN_CFG_AR_RELEASE_MAJOR_VERSION (34U)`（应为 4）。契约按"默认值必须与头文件字面量相等"的原则未纳入版本宏，因此该错误未被契约校验捕获——说明版本宏也应纳入契约，才能把这类错值变成门禁失败。
3. **时间同步栈的引用缺口与以太网/Can 栈相同**：CAN ID、gPTP 域都要引用其它模块配置，目前全是裸常量。

### Batch 9 — CanTrcv / LinTrcv / EthTrcv（收发器抽象层）

本批新增：`CanTrcv`（30 参数）、`LinTrcv`（28 参数）、`EthTrcv`（46 参数），共 104 个参数；累计 68 份契约 / 1808 参数。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | EthTrcv 已按 PHY 实例分组（`trcv0.*` / `trcv1.*`，含型号、MDIO 地址、接口类型、速率、双工、唤醒），是扁平整形里最接近容器的形态；CanTrcv/LinTrcv 把引脚映射做成 `DIO_CHANNEL_*` 标识符宏，未入契约 | CanTrcv 有 `CanTrcvChannel` 容器并引用 Dio 通道与 EcuM 唤醒源；LinTrcv/EthTrcv 同理，PHY 为容器实例 | 同标准容器树，收发器通道引用 Dio/Spi 配置对象，唤醒源引用 EcuM |
| 引用与一致性 | `CANTRCV_CH0_STB_PIN = DIO_CHANNEL_10` 这类跨模块引用以**标识符宏**形式存在于头文件，契约无法表达"这个引脚必须存在于 Dio 配置里"；EthTrcv 的唤醒模式是裸整数 | 引脚/唤醒源为显式引用，删除 Dio 通道会被工具阻止 | 引用完整性 + 引脚冲突检测 |
| 变体 | 全部 `pre-compile` | 收发器通道参数支持 post-build（同 ECU 不同线束） | 同左 |
| 校验能力 | 104 个宏零漂移；EthTrcv 的 `phy_address` 带 0..31 约束、时钟延时带非负约束；**无"两 PHY 地址不得相同"校验** | 参数范围 + 地址唯一性 | 参数依赖表达式 + 地址唯一性 |
| 产物 | 每模块 3 个 ECUC C 文件 + 1 配置头；本批 9 个 .c 与 6 个头文件 `-Werror` 通过 | ECUC ARXML + 模块头 | ECUC ARXML + RTE |
| 可用性 | CLI 生成；Pin 映射需同时改头和 JSON | 图形界面引脚选择器 | 图形界面成熟，Pin 复用检查完善 |

本批结论：

1. **EthTrcv 的 `trcv0.*` / `trcv1.*` 命名法证明"实例前缀"可行**：46 个参数覆盖两个 PHY 的全部可配属性，语义等价于容器的两个实例。把它升级为 `containers` 只需机械改写，是容器化成本最低、收益最直接的一批。
2. **CanTrcv/LinTrcv 的引脚映射是真正的引用型配置**：`DIO_CHANNEL_10` 是跨模块句柄，用 `type:string` 可以"记录"但无法"校验"。这是"引用作用域需扩到工程级"的第三个实证（前两个：KeyM→Csm 作业、DoIP→SoAd PDU）。
3. **本批三模块共同暴露"实例唯一性"缺失**：PHY 地址、Dio 通道、唤醒源都可能重复配置，契约当前只能保证单值合法。

### Batch 10 — Swc / Mqtt / J1939Nm（应用软件组件、车云通道、J1939 网络管理）

本批新增：`Swc`（15 参数）、`Mqtt`（35 参数）、`J1939Nm`（28 参数），共 78 个参数；累计 71 份契约 / 1886 参数。这三份契约第一次覆盖"非经典 BSW"的模块：`Swc` 是 RTE 之上的组件描述层，`Mqtt` 是车云链路，`J1939Nm` 是商用车地址声明。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | `Swc` 只有容量类标量（组件/可运行/端口/事件上限、名称长度）与三个开关，组件实例本身在头文件的 `Swc_ComponentConfigType` 结构体里，契约**无法表达第 N 个组件**；`Mqtt` 全部为连接级标量，无 `MqttConnection` 容器；`J1939Nm` 的 NAME 字段拆成 9 个独立标量 | Swc 的组件/端口/可运行实体均为容器，可逐实例配置并生成 RTE 契约；Mqtt 按连接容器配置（broker URI、QoS、主题表）；J1939Nm 的 NAME 是一个 64 位聚合参数，按位域编辑 | 同标准：组件/端口为容器，Mqtt 连接为容器，J1939 NAME 用位域编辑器，地址声明策略以参数依赖表达式约束 |
| 引用与一致性 | `Mqtt` 的 broker 地址、`J1939Nm` 的通道号、`Swc` 的端口到 RTE 端口全部没有引用关系；依赖仅以 `dependencies` 声明（Mqtt→TcpIp/Tls、J1939Nm→CanIf/CanNm/J1939Tp），不参与校验 | broker 引用 TcpIp 本地地址；J1939Nm 通道引用 CanIf 控制器；Swc 端口引用 RTE 端口原型 | 引用完整性 + 跨模块句柄校验，删除被引用对象会阻断生成 |
| 变体 | 全部 `pre-compile` | J1939Nm 的地址与 NAME 支持 post-build（同一 ECU 不同整车）；Mqtt 连接参数支持 post-build | 同左，且支持多套 post-build 数据集打包 |
| 校验能力 | 本批 78 个宏与手写头字面量逐一相等、零漂移；`J1939Nm` 已补地址 0..255 / 有效地址 0..253 范围约束；**NAME 位域越界、`ac_delay_min > ac_delay_max`、`Mqtt` 缓冲区与队列容量关系均无校验** | 参数范围 + 参数依赖表达式（如延时区间、缓冲区下限） | 完整的参数依赖表达式与位域校验 |
| 产物 | 3 个配置头，`-Wall -Wextra -Werror` 独立 include 通过；本批模块只有头模板，无 ECUC C 模板 | ECUC ARXML + 模块头 + RTE 连接代码 | ECUC ARXML + RTE + 链接脚本 |
| 可用性 | CLI；`Swc` 的组件表仍需手写 C 结构体 | 图形化组件编辑器 + RTE 生成 | 图形化成熟，Swc 描述可导入 ARXML |

本批结论：

1. **`Swc` 暴露了"扁平宏契约"的上限**：15 个参数只描述了"能装多少个组件"，描述不了"组件是什么"。组件/端口/可运行实体天然是三层容器树，而契约里已经有 `containers` 能力——说明瓶颈不在元模型，而在**手写头文件这一默认值来源本身不是容器化的**，需要先把 `Swc_Cfg.h` 的结构体表改成数据驱动的容器描述，契约才能承接。
2. **`Mqtt` 是本项目里第一个"参数全为标量、但语义强依赖外部"的模块**：broker URI、TLS 证书、主题订阅表都不在配置里。对标工具把连接做成容器并引用 TcpIp 与证书容器；我们的 `dependencies` 只写 `TcpIp`/`Tls` 两个名字，属于**声明式依赖，不是可校验引用**——这是引用作用域缺口的第四个实证。
3. **`J1939Nm` 的 NAME 拆分是"位域聚合参数"的第一个案例**：9 个 `DEFAULT_*` 标量共同拼成一个 64 位 NAME，契约能逐字段校验范围，但**校验不了位宽与重叠**（例如 `industry_group` 超过 4 bit 不会被发现）。对标工具用位域编辑器从结构上排除了这类错误。建议在元模型加 `bitfield` 类型（`width` + `offset`），这比继续堆 `max` 更贴近问题本质。
4. **三模块共同验证了"零漂移门禁"的可迁移性**：78 个宏（含 `J1939Nm` 的大整数掩码族之外的 28 个可配项）在重命名 `name` 字段后仍保持生成零漂移，说明契约与生成器之间只通过模板 key 耦合，重命名是安全的机械操作。

### Batch 11 — J1939Tp / RamTst / Srp（长报文传输、内存自检、以太网流预留）

本批新增：`J1939Tp`（39 参数）、`RamTst`（12 参数）、`Srp`（6 参数），共 57 个参数；累计 74 份契约 / 1943 参数。本批第一次把"MCAL 自检模块"（RamTst）纳入契约，并验证了极小配置面模块（Srp 6 参数）也能被元模型承接。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | `RamTst` 只有**一个**被测区域（`RAMTST_START_ADDRESS` + `RAMTST_SIZE` + `RAMTST_ALGORITHM`），整个模块一份算法；`J1939Tp` 的 6 个 PDU 句柄是扁平标量；`Srp` 只有流/域容量与默认优先级 | RamTst 有 `RamTstBlock` 容器（块 ID、起始地址、长度、每块独立算法与测试次数），支持前后台多块；J1939Tp 有 `J1939TpChannel` 容器，通道内引用 PduR 路由；Srp 有 `SrpStream` / `SrpDomain` 容器并按域配置 VLAN/优先级 | 同标准容器树：RamTstBlock 逐块配置、J1939Tp 通道引用 PduR、Srp 流/域容器含 VLAN 与带宽参数 |
| 引用与一致性 | `pdu_ids.*` 是 PduR 句柄的**裸整数**，删掉对应 PDU 不会被发现；Srp 的域与 EthIf 控制器无引用 | PDU 句柄为 PduR 引用，工具阻断悬空句柄 | 引用完整性 + 句柄唯一性 |
| 变体 | 全部 `pre-compile` | RamTst 块参数支持 post-build（同一硬件不同内存布局）；J1939Tp 通道参数支持 post-build | 同左 |
| 校验能力 | 本批 57 个宏零漂移；`RamTst.pattern_seed` 为 32 位无符号、`Srp.ethertype` 限制 0..65535、`J1939Tp.max_dt_data_len` 固定 ≤7、优先级限 0..7；**无"测试区域不得重叠""`size` 必须按块对齐"校验** | 地址/长度对齐校验、块重叠检测 | 地址对齐、区域重叠、容量上限三重校验 |
| 产物 | 3 个配置头，`-Werror` 独立 include 通过 | ECUC ARXML + 模块头 | ECUC ARXML + 启动/自检序列代码 |
| 可用性 | CLI；多块自检需改头文件再重生成 | 图形化块编辑器 | 图形化成熟，可与 OS 自检任务联动 |

本批结论：

1. **`RamTst` 是"扁平契约表达力不足"最严重的一例**：AUTOSAR 的 RamTst 天生按 `RamTstBlock` 多实例建模，而当前实现只有一块 128 KB 区域。契约忠实反映了实现（12 参数），但**对标工具能表达"多块、每块不同算法"**——这里的差距不在契约语法，而在实现只支持单块。要补齐必须同时改 C 实现与契约，属于真正的功能差距而非文档差距。
2. **`J1939Tp` 的 6 个 `pdu_ids.*` 是又一次"裸句柄"实证**：与 Batch 9 的 Dio 通道、Batch 10 的 broker 地址同类。三批合计已出现 4 类裸句柄，说明"引用作用域"不是个别模块的问题，而是**当前手写头文件范式的系统性缺口**：头文件里天然只有整数。
3. **`Srp` 证明小配置面模块的契约成本很低**：6 个参数、5 分钟机械工作即可纳入门禁。这说明"剩余模块未契约化"的主因不是工作量，而是**实现侧没有配置空间**（Batch 10 的 EthSM 同理）。建议后续用"每模块可配宏数"作为补契约的优先级指标，而不是按模块名气排序。
4. **本批三模块的算法/枚举参数都退化成 `type:string`**（`RAMTST_ALGORITHM_MARCH_C`）：能用 `enum` + `values` 精确约束，但手写头里没有集中枚举定义，`values` 只能靠人肉穷举。这是"枚举值应从实现侧导出"的第二个实证（第一个是 Batch 5 的 Dcm 服务表）。

### Batch 12 — StbM / FiM / FrTp（时间同步、功能抑制、FlexRay 传输层）

本批新增：`StbM`（12 参数）、`FiM`（10 参数）、`FrTp`（22 参数），共 44 个参数；累计 77 份契约 / 1987 参数。三个模块都有一个共同特征：**配置面很小，但语义必须落在实例级**（时基、FID 映射、连接）。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | `StbM` 只有"时基数量 = 4"和 `TIMEBASE_ID_0..3` 四个序号宏，**每个时基没有周期、源、偏移、速率修正等属性**；`FiM` 只有 FID/事件/映射表的**容量**，映射内容在 C 结构体里；`FrTp` 是单个全局连接，6 个 N* 超时全模块共用 | StbM 有 `StbMSynchronizedTimeBase` 容器（周期、同步源引用 EthTSyn/CanTSyn 域、偏移、速率修正、闰秒）；FiM 有 `FiMEventFidMapping` / `FiMInhibitionConfiguration` 容器；FrTp 每个 `FrTpConnection` 引用 FrIf 通道与 PduR | 同标准容器树，且 StbM 时基可绑定到具体同步域，FiM 映射可直接从 Dem 事件表导入 |
| 引用与一致性 | `StbM` 的 4 个时基**不知道自己的时间源是谁**；`FiM` 的 FID 与 Dem 事件之间只有约定俗成的编号（`FIM_EVENT_MISFIRE = 1`），无引用；`FrTp` 与 FrIf 通道无关联 | 三者全部为显式引用：时基→同步域、FID 映射→Dem 事件、FrTp 连接→FrIf 通道 | 引用完整性 + 跨模块一致性检查 |
| 变体 | 全部 `pre-compile` | StbM 时基参数与 FiM 映射支持 post-build（同一 ECU 不同车型的抑制策略） | 同左，支持多数据集打包 |
| 校验能力 | 本批 44 个宏零漂移；`StbM` 的 ppm 值、`FrTp` 的载荷上限 254、`block_size/stmin` 非负均被约束；**无"时基周期必须整除主函数周期""FID 必须存在于映射表"校验** | 参数依赖表达式 + 引用存在性 | 同左，另有周期整除性检查 |
| 产物 | 3 个配置头，`-Werror` 独立 include 通过 | ECUC ARXML + 模块头 | ECUC ARXML + 同步/抑制序列代码 |
| 可用性 | CLI；FiM 映射表需手改 C 结构体 | 图形化时基/映射编辑器 | 图形化成熟，可从 Dem 导入 |

本批结论：

1. **`StbM` 是"容量型契约"最典型的失败案例**：契约能说"有 4 个时基"，但**说不出第 2 个时基的周期是 1 ms 还是 10 ms、源是 gPTP 还是 CAN**。这类"只记录数量、不记录实例属性"的契约在门禁里看起来是绿的，实际对配置工具毫无价值。对标工具的 `StbMSynchronizedTimeBase` 容器才是正确形态——**这是本批最需要升级为 `containers` 的模块**，且手写头里已有 `TIMEBASE_ID_n` 的实例痕迹，改造路径清晰。
2. **`FiM` 与 `Dem` 之间存在"隐式编号耦合"**：`FIM_EVENT_MISFIRE = 1` 必须与 Dem 事件表第 1 项一致，但两侧都是裸数字。这是裸句柄问题的第 5 类，而且比引脚/PDU 更危险——**编号错位不会报错，只会静默抑制错的功能**。建议把 FiM→Dem 的事件映射作为首个"跨模块引用"试点。
3. **`FrTp` 的 6 个 N* 超时全部硬编码为 100 ms**：AUTOSAR 允许每个连接独立配置，我们的实现只支持单连接。与 Batch 11 的 RamTst 单块问题同源：**差距在实现而非契约**。契约按实现如实记录（22 参数零漂移），但没有掩盖这个差距。
4. **本批验证了"小配置面 ≠ 低价值"**：三个模块合计仅 44 个参数，却覆盖了时间同步、功能安全降级、FlexRay 诊断三条关键链路。契约的成本几乎可以忽略（每个模块 10~20 行），**真正的工作量永远在补实现的配置空间上**。

### Batch 13 — EthSwt / DoCan / LinM（交换机、诊断 CAN 桥、LIN 调度）

本批新增：`EthSwt`（22 参数）、`DoCan`（13 参数）、`LinM`（14 参数），共 49 个参数；累计 80 份契约 / 2036 参数。本批首次出现"非 AUTOSAR 标准模块"（DoCan）与"功能重叠模块"（LinM 与 LinSM 并存）。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | `EthSwt` 只有全局容量（8 端口 / 16 VLAN / 32 MAC）与"所有端口共用"的默认速率、双工、MTU、水位，**没有单端口、没有 VLAN 成员表**；`DoCan` 是 5 个容量 + 8 个句柄的桥接层；`LinM` 只有调度表数量与条目总数，**调度内容在 C 表里** | EthSwt 有 `EthSwtPort` 容器（端口号、默认 VLAN、入/出方向、MAC 学习）与 `EthSwtVlan` 容器（成员端口引用）；AUTOSAR **没有 DoCan 模块**，诊断映射由 `DcmDslProtocol` + CanTp NSdu 引用完成；LinSM 有 `LinSMChannel` 容器（调度表引用、从节点超时） | 同标准：EthSwt 端口/VLAN 为容器；诊断通道在 Dcm 下配置；LinSM 通道引用 LinIf 调度表 |
| 引用与一致性 | `DoCan` 的 8 个句柄（Dcm 侧 4 + CanTp 侧 4）是**裸整数**，且 Dcm 与 CanTp 两侧必须人工保证一一对应；`EthSwt` 无端口引用；`LinM` 的调度表与 LinIf 无关联 | 诊断 PDU 映射为引用链：Dcm 通道 → CanTp NSdu → PduR；EthSwt 端口引用 EthIf 端口；LinSM 引用 LinIf 调度表 | 引用完整性 + 映射闭环检查 |
| 变体 | 全部 `pre-compile` | EthSwt 端口/VLAN 支持 post-build（不同线束不同 VLAN 划分）；LinSM 调度表支持 post-build | 同左，VLAN 支持多数据集 |
| 校验能力 | 本批 49 个宏零漂移；`EthSwt` 的水位/MTU/队列深度、`DoCan` 的通道与映射容量、`LinM` 的时隙均带下限；**无"低水位 < 高水位""VLAN 成员必须存在于端口表""Dcm 与 CanTp 句柄必须同序"校验** | 水位关系、VLAN 成员引用、诊断映射闭环全部有校验 | 同左，另有 MAC 表容量与端口带宽校验 |
| 产物 | 3 个配置头，`-Werror` 独立 include 通过 | ECUC ARXML + 模块头 | ECUC ARXML + RTE / 诊断连接代码 |
| 可用性 | CLI；VLAN 与调度表需手改 C 表 | 图形化 VLAN/端口编辑器 | 图形化成熟，VLAN 规划有拓扑视图 |

本批结论：

1. **`EthSwt` 是"全局默认值 + 无实例"的典型**：22 个参数里没有一个能区分"端口 1 是 100M 全双工、端口 2 是 1G 半双工"。真实车载交换机必须逐端口配置 VLAN 成员与速率——**这是本批最该容器化的模块**（`EthSwtPort` / `EthSwtVlan`），且改造只需把头文件里的全局默认值改为端口数组。
2. **`DoCan` 暴露了一个架构问题：我们造了 AUTOSAR 没有的模块**。标准里 Dcm 通过 `DcmDslProtocol` 引用 CanTp 的 NSdu 完成映射，不需要独立模块；我们的 DoCan 把映射做成 8 个裸整数，**额外引入了一层必须人工同步的编号**。建议后续把 DoCan 降级为"生成期映射表"，由契约里的 `references` 直接表达 Dcm→CanTp，而不是运行时模块。
3. **`LinM` 与 `LinSM` 功能重叠**：两者都管 LIN 调度与唤醒，前者管调度表内容、后者管通信模式。对标工具只有一个 LinSM（调度表属于 LinIf）。本批按实现如实契约化，但**应在架构层明确二者边界**，否则配置项会在两个模块间漂移。
4. **"低水位 < 高水位""Dcm/CanTp 句柄同序"这类跨字段约束，当前元模型完全无法表达**。它们不是范围约束（两个值各自都合法），而是**参数间关系**。Batch 10 的 `ac_delay_min/max`、Batch 12 的周期整除性同属此类。建议在元模型增加 `constraints` 表达式（如 `low_watermark < high_watermark`），这是比继续补 `min/max` 更高优先级的演进方向。

### Batch 14 — LinNm / LinTp / SomeIpIf（LIN 网络管理与传输、SOME/IP 接口层）

本批新增：`LinNm`（65 参数）、`LinTp`（27 参数）、`SomeIpIf`（8 参数），共 100 个参数；累计 83 份契约 / 2136 参数。`LinNm` 是本项目**参数最多的单模块契约**，也是"实例前缀"命名法在双通道上的完整实证。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | `LinNm` 用 `ch0.*` / `ch1.*` 完整表达两个通道的 19 个属性（句柄、LinIf 通道、节点 ID/类型、各超时、NM 报文周期、用户数据长度、6 个开关），**是全项目最接近容器实例的扁平契约**；`LinTp` 有 4 个 NSdu 容量但 NSdu 本身无实例属性；`SomeIpIf` 仅 8 个标量 | Nm 有 `NmChannel` 容器并按总线类型派生 LinNm 通道，通道内引用 LinIf 通道、ComM 通道、PDU；LinTp 有 `LinTpNsdu` 容器（含 N_TA、寻址模式、超时重载）；SomeIpIf 有服务/端点容器 | 同标准，Nm 通道引用链完整，LinTp NSdu 可按连接覆盖超时 |
| 引用与一致性 | `ch0.linif_channel` / `ch0.network_handle` / `ch0.tx_pdu_id` 都是裸整数，**与 LinIf 通道、Nm 句柄、PduR 无引用关系**；`LinTp` 的 `nsdu_count = 4` 与实际 NSdu 无对应表 | 全部为引用；删除 LinIf 通道会阻断 Nm 生成 | 引用完整性 + 通道编号一致性 |
| 变体 | 全部 `pre-compile` | Nm 通道参数、LinTp NSdu 参数支持 post-build（同一 ECU 不同 LIN 从节点配置） | 同左 |
| 校验能力 | 本批 100 个宏零漂移；`node_id` 限 0..63、`pdu.size` 固定 ≤8、`user_data_length` ≤6、`sf/ff/cf` 数据长度分别限 6/5/6；**无"`msg_cycle_offset < msg_cycle_time`""NSdu 数量必须等于 tx+rx"校验** | 周期/偏移关系、NSdu 计数自洽、节点 ID 唯一性 | 同左，另有 LIN 调度表与 NM 周期的联合校验 |
| 产物 | 3 个配置头，`-Werror` 独立 include 通过 | ECUC ARXML + 模块头 | ECUC ARXML + RTE |
| 可用性 | CLI；新增第 3 个 LIN 通道需要复制 19 个宏 | 图形化通道编辑器，加通道即加容器实例 | 图形化成熟 |

本批结论：

1. **`LinNm` 证明"实例前缀"能撑到 65 个参数而不失控**：`ch0.*` / `ch1.*` 的分组让契约仍然可读，每个字段都能和头文件宏一一对应，零漂移。这是 Batch 9（EthTrcv 双 PHY）方法的规模化验证——**结论：在容器化改造之前，`<实例>.<属性>` 是唯一可扩展的扁平表达法**。
2. **但 65 个参数也暴露了它的天花板**：增加第 3 个通道要复制 19 个宏、改契约 19 行；而容器化后只需加一个实例。**参数数与实例数成正比，是扁平契约的结构性成本**。LinNm 应作为下一个容器化试点（`NmChannel`，multiplicity `1..*`）。
3. **`LinTp` 的 `nsdu_count = 4` 与 `rx=2 / tx=2` 是三个独立数字**：它们之间必须满足 `nsdu_count == rx + tx`，但契约无法表达。这是 Batch 13 提出的"参数间约束"的又一实例，且这次是**简单的算术恒等式**，用 `constraints` 一行就能表达，收益/成本比极高。
4. **`SomeIpIf` 只有 8 个参数，是"协议常量多、配置项少"的代表**：协议版本、头长度、报文上限都是标准常量。对标工具把真正的配置放在 `SomeIp` / `SoAd` 里（服务、端点、事件组），SomeIpIf 只是胶水层。这与 Batch 13 的 DoCan 同构：**胶水层不需要独立配置空间，需要的是引用**。

### Batch 15 — SomeIpSd / SomeIpXf / Os（服务发现、序列化变换、操作系统）

本批新增：`SomeIpSd`（14 参数）、`SomeIpXf`（28 参数）、`Os`（21 参数），共 63 个参数；累计 86 份契约 / 2199 参数。`Os` 是本轮最后一块核心基础模块，其契约暴露了**条件编译宏**无法被扁平契约表达的问题。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | `SomeIpSd` 是 14 个全局标量（组播地址、端口、Offer 时序），**服务与事件组不在契约里**；`SomeIpXf` 用 15 个 `types.enable_*` 开关表达类型支持；`Os` 只有任务/报警/资源的**数量**，任务表（优先级、调度策略、栈、事件掩码）在 `Os_Cfg.c` 里 | SomeIpSd 有 `SomeIpSdService` / `SomeIpSdEventGroup` 容器并引用 SomeIp 服务；SomeIpXf 有 `DataTransformer` 容器；Os 有 `OsTask` / `OsAlarm` / `OsResource` / `OsIsr` 完整容器树（含优先级、调度表、事件掩码、栈大小、Autostart） | 同标准，Os 容器树是工具的核心资产，支持调度可行性分析与优先级冲突检测 |
| 引用与一致性 | `SomeIpSd` 与 SomeIp 服务无引用；`Os` 的 `OS_EVENT_*`（1/2/4/8/16）是位掩码常量，任务与事件的绑定完全在 C 表里 | SD 服务引用 SomeIp 服务定义；Os 任务引用事件、报警引用计数器与任务、资源引用任务 | 引用完整性 + 调度分析（优先级反转、CPU 占用） |
| 变体 | 全部 `pre-compile` | Os 任务/报警参数支持 post-build（同一 ECU 不同调度配置）；SD 服务支持 post-build | 同左，Os 支持多调度表数据集 |
| 校验能力 | 本批 63 个宏零漂移；`SomeIpSd` 的端口限 1..65535、`SomeIpXf` 的缓冲区/字符串/数组上限均被约束；**`Os` 无法校验"任务优先级唯一""报警周期可被主计数器整除""事件掩码位宽足够"** | Os 的调度可行性、优先级唯一性、计数器整除性是核心校验项 | 同左，并可做最坏响应时间分析 |
| 产物 | 3 个配置头，`-Werror` 独立 include 通过 | ECUC ARXML + OS 配置 + RTE 任务映射 | ECUC ARXML + RTE + 调度分析报告 |
| 可用性 | CLI；`Os` 的任务表需手改 `Os_Cfg.c` | 图形化调度编辑器 | 图形化成熟，与 RTE 任务映射联动 |

本批结论：

1. **`Os` 是"契约只能数个数、实现决定一切"的终极案例**：21 个参数里没有一个能描述"`OsTask_10ms` 的优先级是 3、周期 10 ms、能接收 CAN 事件"。任务表里 9 个任务的全部属性都在 `Os_Cfg.c` 的 C 结构体里。**对标工具的 Os 容器树是它最核心的竞争力**，我们与它的差距不是"少几个参数"，而是"整个任务模型没有配置化"。这是本轮对标中最本质的差距之一。
2. **`Os_Cfg.h` 的条件编译使契约必须"挑一个分支"**：`OS_CFG_NUM_TASKS` 在 `#if OS_CFG_UARTSX_SENDER_TASK` 下有两个定义（9 / 8），漂移校验只能取到后一个。契约因此改用具名常量 `OS_TASK_COUNT`（9）。这说明**元模型缺少"条件默认值"表达力**：`default` 只能是单值，不能是 `if (uartsx_sender_task) 9 else 8`。建议给参数加 `defaultWhen`（条件默认值），这是与 Batch 13 的 `constraints` 同等重要的演进项。
3. **`SomeIpXf` 的 15 个类型开关是"能力位图"的扁平化**：对标工具用一个 `DataTransformer` 容器 + 引用类型表来表达，我们用 15 个 boolean。能校验"是否开启"，但校验不了"开启 union 后缓冲区是否够用"。**能力开关之间的组合约束，是 `constraints` 的另一类诉求**。
4. **`SomeIpSd` 的服务/事件组缺失与 Batch 14 的 SomeIpIf 同源**：SOME/IP 栈真正的配置空间在 `SomeIp`（服务、方法、事件组）里，SD/Xf/If 只是协议胶水。**本批三模块合计 63 参数，但没有任何一个能描述"有哪些服务"**——这印证了 Batch 13/14 的判断：胶水层需要引用，不需要独立配置空间。

### Batch 16 — EcuC / UdpNm（ECU 配置容器、UDP 网络管理）

本批新增：`EcuC`（13 参数）、`UdpNm`（47 参数），共 60 个参数；累计 **88 份契约 / 2260 参数 / 28 个顶层容器 / 11 条引用 / 6 个 postBuild 参数**。本批是剩余可契约化模块的收口批。

| 维度 | yuleASR（本批） | TRESOS | DaVinci Configurator |
|:-----|:---------------|:-------|:---------------------|
| 结构建模 | `UdpNm` 用 `ch0.*..ch3.*` 表达 4 个通道的 PDU 句柄、节点 ID、集群归属，另有 9 个 NM 报文布局参数与 4 个 PN 参数；`EcuC` 是 13 个全局容量与开关，**没有 PDU/信号实例** | UdpNm 有 `UdpNmChannel` 容器并引用 SoAd 的 socket 连接与 NPdu；EcuC 是承载全部 ECUC 容器的根（`EcuC` 容器本身包含 Pdu/Signal/Partition 定义），是标准的"配置总仓" | 同标准：EcuC 是 ARXML 根容器，PDU/信号在此定义并被各模块引用 |
| 引用与一致性 | `UdpNm` 的 8 个 PDU 句柄（256/512…）是裸整数，`cluster_id` 也是裸整数；`EcuC` 的 `max_pdus = 32` 与实际 PduR 配置**没有关联**（三个模块各自数自己的） | PDU 句柄为 SoAd/PduR 引用；EcuC 的 PDU 定义是全局唯一真源，其它模块引用它 | 引用完整性 + 全局唯一性 |
| 变体 | 全部 `pre-compile` | UdpNm 通道参数支持 post-build；EcuC 本身是 link-time 容器 | 同左 |
| 校验能力 | 本批 60 个宏零漂移；`UdpNm` 的节点 ID 1..255、PDU 长度 ≤8、PN 长度/偏移 ≤6/≤7 均被约束；**无"4 个通道的节点 ID 必须互不相同""cluster_id 必须存在于 Nm 集群表"校验** | 节点 ID 唯一性、集群引用存在性 | 同左，另有 PN 过滤掩码一致性检查 |
| 产物 | 2 个配置头 + 由 Configurator 生成的 8 个 ECUC 文件（每模块 `Ecuc_*.c/_Cfg.h/_Lcfg.c/_PBcfg.c`），`-Werror` 通过 | ECUC ARXML + 模块头 | ECUC ARXML + RTE |
| 可用性 | CLI；NM 报文布局需同时改 JSON 与头文件 | 图形化 NM 通道编辑器 | 图形化成熟，可与总线拓扑联动 |

本批结论：

1. **`UdpNm` 的 4 通道 × 4 属性再次验证实例前缀法的规模化边界**：`ch0.*..ch3.*` 共 16 个参数，是 LinNm（65 参数 / 2 通道）之后的第二个多实例案例。**4 通道尚可维护，8 通道就会开始失控**——容器化的收益随实例数线性增长。
2. **`EcuC` 的"容量数字"与真实 PDU 定义脱节，是本轮最系统性的问题**：`max_pdus = 32`、`max_signals = 128` 只是缓冲区尺寸，真正的 PDU/信号定义散落在 Com、PduR、CanIf 各自的配置里。对标工具的 EcuC 是**全局唯一真源**，而我们没有这个真源。这解释了为什么前面 15 批反复出现"裸句柄""编号不一致"——**根因是没有全局配置仓库**。
3. **本批把"可契约化模块"清空**：剩余 `Boot` / `Cdd_Fvm` / `LinMaster` / `LinSlave` / `NvM_EccHandler` / `Os_TimingProtection` 六个 `*_Cfg.h` 均为主模块的子配置头或引导/复杂驱动私有头，不构成独立 ECUC 模块；`UdpNm` 之后无遗漏。**88 份契约 = 92 个模板模块中所有具备独立配置空间的模块**（4 个模板为主模块变体：`docan`/`canNm`/`linm`/`lntm` 等已归并去重）。

## 七、收口：整体结论与演进优先级

### 7.1 本轮成果

| 指标 | 起点 | 终点 | 增量 |
|:-----|:-----|:-----|:-----|
| 契约数 | 68 | 88 | +20 |
| 契约参数 | 1808 | 2260 | +452 |
| 顶层容器 | 25 | 28 | +3 |
| 引用参数 | — | 11 | — |
| postBuild 参数 | 4 | 6 | +2 |
| 覆盖批次 | Batch 1–9 | Batch 1–16 | +7 批 |

验证证据（每批均执行，非抽样）：

- `python3 config/tools/check_contracts.py` → 88 份契约 0 error / 0 warning；
- `bash config/tools/check_config_drift.sh` → 92 个生成头零漂移；
- Configurator 消费 20 个新模块 → 100 个文件（60 个 `.c` + 40 个头），`gcc -std=c99 -Wall -Wextra -Werror` 全部通过；
- `--check` 确定性校验通过（重复生成字节一致）。

### 7.2 对标差距排序（按"修复收益 / 成本"）

| 优先级 | 差距 | 证据批次 | 建议动作 |
|:-------|:-----|:---------|:---------|
| P0 | **无全局配置真源**（EcuC 只有容量）：PDU/信号定义散落，导致裸句柄、编号错位 | 10、11、13、14、16 | 把 PDU/信号/PDU 路由提升为 EcuC 容器，其它模块以引用指向它 |
| P0 | **引用语义缺失**：所有跨模块句柄都是 `integer`/`string`，无法校验存在性与唯一性 | 9、10、11、12、13、14、15、16（8 批） | 元模型已支持 `references`，但路由到工程级需要"全局符号表"；先做 Dio 通道 + Dem 事件两个试点 |
| P1 | **实例级属性缺失**：只记录"有几个"，不记录"第 N 个是什么" | 12（StbM/FiM/FrTp）、15（Os）、11（RamTst） | 优先 Os 任务表、StbM 时基、EthSwt 端口三处容器化 |
| P1 | **参数间约束缺失**：`min/max` 只能约束单值，无法表达 `low < high`、`nsdu == tx + rx`、周期整除 | 10、13、14、15 | 元模型加 `constraints` 表达式字段 |
| P2 | **条件默认值缺失**：`OS_CFG_NUM_TASKS` 随 `OS_CFG_UARTSX_SENDER_TASK` 两值 | 15（Os） | 参数加 `defaultWhen` |
| P2 | **位域聚合参数缺失**：J1939 NAME 拆成 9 个标量，无法校验位宽与重叠 | 10（J1939Nm） | 参数类型加 `bitfield`（width + offset） |
| P3 | **枚举值来源不明**：算法/枚举退化为 `string` | 11（RamTst）、12（FiM） | 从实现侧导出枚举表，契约 `values` 引用之 |

### 7.3 结论

1. **契约覆盖率已到顶**：88 份契约覆盖全部具备独立配置空间的模块，继续补契约不再有收益；后续投入应全部转向 **实现侧配置化**（Os 任务表、EthSwt 端口、StbM 时基、RamTst 多块）与**元模型能力**（constraints / references / defaultWhen / bitfield）。
2. **对标工具的优势不在"参数更多"，而在"结构更真"**：TRESOS / DaVinci 的核心资产是容器树 + 引用图 + 表达式校验，三者共同保证"配置能编译、引用不悬空、约束不违反"。我们当前只做到了第一层的一半（有容器语法，缺容器化的实现）。
3. **零漂移门禁是可持续的**：16 批、2260 个参数全部与手写头逐字对齐，说明"契约作为唯一真源、头文件作为默认值证据"的双向约束能长期维持，不会随模块增加而腐化。

### Batch 17 — 元模型升级：参数间约束（constraints）与位域聚合（bitfield）

本批不新增模块，而是补上"契约只能约束单值"的结构性缺口——这是 Batch 10/13/14/15 反复指出的 P1 项。

新增能力（`module-contract.schema.json` + `check_contracts.py` 同步实现）：

| 能力 | 形态 | 校验内容 |
|:-----|:-----|:---------|
| `constraints` | `{ "op": "lt\|le\|gt\|ge\|ne\|eq", "ref": "<参数 key>" }`、`{ "op": "multiple_of", "ref\|value": ... }`、`{ "op": "sum_equals", "refs": [...] }` | 引用必须存在（`E_CONSTRAINT_REF`）、类型必须为数值（`E_CONSTRAINT_TYPE`）、默认值必须满足关系式（`E_CONSTRAINT_VIOLATED`） |
| `bitfield` | `{ "group": "name", "offset": 21, "width": 11 }` | 默认值不得越位宽（`E_BITFIELD_RANGE`）、同组位段不得重叠（`E_BITFIELD_OVERLAP`）、组内应连续覆盖（`W_BITFIELD_GAP`） |

落地范围：12 个模块、29 条约束 + 9 个 J1939 NAME 位域参数。

| 维度 | yuleASR（本批后） | TRESOS | DaVinci Configurator |
|:-----|:------------------|:-------|:---------------------|
| 关系式表达 | 支持 8 种算子，可表达"低 < 高""总数 = 分量和""必须是某值的整数倍""两实例值不等"；**只对默认值求值**，运行期组合不校验 | 参数依赖表达式 + 引用完整性，支持跨模块表达式 | 校验表达式 + 位域编辑器，可在 UI 实时反馈 |
| 位域模型 | `bitfield{group,offset,width}` 让 J1939 NAME 的 9 个标量第一次具备"位宽/位置"语义，越界即报错 | NAME 为 64 位聚合参数，按位域编辑 | 同左，位域冲突在编辑时即拦截 |
| 唯一性 | 用 `ne` 手工展开两两比较（UdpNm 4 通道共 6 条）；**实例数一多就爆炸** | 容器级 `unique` 约束，一条声明覆盖全部实例 | 同左，且有专门的唯一性校验器 |
| 覆盖度检查 | `W_BITFIELD_GAP` 能发现位段空洞 | 位域定义来自标准模板，天然完整 | 同左 |

本批结论：

1. **新校验立刻抓到一个真实缺陷**：`J1939Nm` 的位段覆盖告警为 `[48, 53, 54, 55]`——`J1939NM_NAME_VEHICLE_SYSTEM_INSTANCE_SHIFT` 写的是 **56**，而按 J1939-81 应为 **53**（Vehicle System 占 49..52）。这个错位导致 53..55 三位无人认领，`J1939NM_NAME_RESERVED_SHIFT = 48` 与 mask（bit 51）也不自洽。**这是本轮第一次由工具而非人工审阅发现实现缺陷**，说明约束/位域校验不是纸面能力。
2. **`ne` 手工展开暴露了"实例唯一性"的表达瓶颈**：4 通道需要 6 条约束，8 通道需要 28 条。对标工具用容器级 `unique` 一条搞定。**下一步应把唯一性提升为容器的属性**（`"unique": ["node_id"]`），而不是继续堆 `ne`。
3. **约束只在默认值上求值，是刻意的最小实现**：契约是静态声明，默认配置自相矛盾应被拦在门禁；而工程实际取值由消费端（Configurator）在 `project.values` 上再校验一次。两层各管一段，避免把运行时语义塞进静态检查。
4. **与对标工具的差距从"没有"变成"子集"**：现在能表达 8 类关系式 + 位域，缺的是跨模块表达式与实例级唯一性。**这是可以逐条补齐的工程清单，不再是结构性缺失**。

### Batch 18 — 消费端收口：对象数组按容器校验、遗留重复模块清理、ARXML 全量导出

本批解决三个"生成链路"问题，目标是对标工具的"一键全工程生成"能力。

| 问题 | 现象 | 处理 |
|:-----|:-----|:-----|
| 实例表被当成未知参数 | `Os.tasks / task_priorities / alarms / alarm_periods / resources / events` 6 张表在消费端只报 `W_PARAM_UNKNOWN` 后被丢弃，容器校验形同虚设 | 消费端在 `validateProjectAgainstContracts` 中把"键名命中契约容器声明的对象数组"自动收编为容器实例，走完整的实例级校验（类型/范围/未知字段） |
| 全工程生成被 4 个遗留重复模块阻断 | `canNm` / `lntm` / `ldcom` / `tm` 是历史上与 `CanNm` / `LinTp` / `LdCom` / `Tm` 重复的配置键，没有契约，`E_CONTRACT_MISSING` 直接失败 | 标记为 `enabled: false`：Jinja 生成仍按默认值渲染（零漂移），消费端按"已禁用"跳过 |
| ARXML 从未做过全量验收 | 只在单元测试里导出过小样例 | 对 88 个模块全量导出并做结构校验 |

验收数据：

| 项 | 结果 |
|:---|:-----|
| 全工程生成 | 88 个模块 → **440 个文件**（每模块 4 个 ECUC 文件 + 1 个配置头） |
| ARXML 导出 | **668 KB**，`AUTOSAR` 根，88 个 `ECUC-MODULE-CONFIGURATION-VALUES`、79 个 `ECUC-CONTAINER-VALUE`、1680 个数值参数、100 个文本参数、15 个引用值，XML 解析通过 |
| C 编译 | **264 个 `.c` + 176 个头文件**，`gcc -std=c99 -Wall -Wextra -Werror` 零失败 |
| Configurator 测试 | core 包 **1042 通过**（新增"对象数组按容器校验"用例），web 包 340 通过 |
| 契约/漂移 | 88 份契约 0 error / 1 warning（J1939 NAME 位段空洞）；92 个生成头零漂移 |

| 维度 | yuleASR（本批后） | TRESOS | DaVinci Configurator |
|:-----|:------------------|:-------|:---------------------|
| 全工程生成 | CLI 一条命令产出 440 个文件 + ARXML + manifest | 工程级一键生成，含 RTE | 同左，含 RTE 与链接脚本 |
| 实例表建模 | 支持"显式 `containers`"与"隐式对象数组"两种输入；后者与现有工程 JSON 兼容 | 只认容器树（ARXML 语义） | 同左 |
| ARXML | 可导出 88 模块 / 79 容器 / 1780 参数 / 15 引用，但**无 `DEFINITION-REF` 到标准 ECUC 参数定义** | 完整 ECUC 定义引用（可被第三方工具导入） | 同左，双向导入导出 |
| 失败模式 | fail-closed：缺契约、容器未知、引用悬空、类型/范围/约束违规均阻断生成 | fail-closed + 图形化定位 | 同左 |

本批结论：

1. **"能生成"和"全工程能生成"是两个能力等级**。批量契约化做完后，全工程生成仍被 4 个历史重复键阻断——这类问题只有跑全量才会暴露。**门禁必须包含"全工程生成"，而不是抽样模块。**
2. **隐式对象数组是务实的兼容层，但也说明工程格式尚未规范化**：对标工具只有一种输入（ARXML 容器树）。我们同时支持 `containers` 与对象数组，短期降低迁移成本，长期应收敛为单一格式。
3. **ARXML 的 `DEFINITION-REF` 已存在，但路径不是标准绝对路径**：实测导出 2750 处 `DEFINITION-REF`，形如 `/4.4.0/Mcu/Mcu`、`/general_dev_error_detect`，而 AUTOSAR 要求 `/AUTOSAR/EcucDefs/<Module>/<Container>/<Param>`。结构可解析、可被本仓的 `arxml-import` 回读，但**第三方工具无法据此对齐标准定义**。修正路径本身是机械工作，真正的难点是参数名要与标准 short-name 对齐（我们的 key 是 snake_case，标准是 PascalCase 且带模块前缀语义），因此**在没有 ECUC 定义文件基线前，不宜宣称"标准可导入"**。
4. **禁用而非删除遗留键，是有意的取舍**：删除会连带影响历史工具链（`tools/yuleasr-configurator/schemas` 仍以 `canNm`/`lntm` 为 `const`），禁用则保持向后兼容且让全工程生成转绿。**技术债被显式标记，而不是被隐藏。**

## 八、第二轮收口（Loop 17–19）：从"契约齐"到"链路通"

第二轮不再增加契约数量（88 份已覆盖全部独立配置空间），只解决**工具链自身的结构性问题**。

### 8.1 三批改动

| 批次 | 主题 | 关键改动 | 对标意义 |
|:-----|:-----|:---------|:---------|
| 17 | 元模型补能力 | `constraints`（lt/le/gt/ge/ne/eq/multiple_of/sum_equals）+ `bitfield`（group/offset/width）；12 个模块落 32 条约束、9 个位域参数 | 从"只能约束单值"到"能约束参数关系与位段布局" |
| 18 | 生成链路收口 | 对象数组按容器校验；4 个遗留重复模块禁用；ARXML 全量导出 | 从"抽样模块能生成"到"全工程一条命令生成" |
| 19 | 回归与账本 | 三轮全量回归 + 本文档修订（纠正 DEFINITION-REF 判断） | 证据化，而非结论化 |

### 8.2 最终验证矩阵

| 检查项 | 命令 | 结果 |
|:-------|:-----|:-----|
| 契约一致性 | `python3 config/tools/check_contracts.py` | 88 份 / **0 error** / 1 warning（J1939 NAME 位段空洞，已定位到实现缺陷） |
| 约束/位域反向验证 | 构造 3 个违规样本 | `E_CONSTRAINT_VIOLATED`、`E_BITFIELD_RANGE`、`E_DEFAULT_DRIFT` 全部命中 |
| 配置漂移 | `bash config/tools/check_config_drift.sh` | 92 个生成头 **零漂移** |
| 全工程生成 | `generate-from-yuleasr.mjs`（无 `--modules`） | 88 模块 → **440 个文件** + 668 KB ARXML |
| ARXML 结构 | XML 解析 + 元素计数 | 88 module / 79 container / 1680 数值 / 100 文本 / 15 引用 / 2750 `DEFINITION-REF` |
| C 编译 | `gcc -std=c99 -Wall -Wextra -Werror` | **264 个 `.c` + 176 个头文件** 全通过 |
| 消费端单测 | `pnpm test`（core / web） | core **1042** / web **340** 通过 |
| 平台单测 | `make test`（ctest） | **241/241** 通过 |

### 8.3 剩余问题清单（按可执行性排序）

| # | 问题 | 现状 | 下一步 | 是否需要改实现 |
|:--|:-----|:-----|:-------|:---------------|
| 1 | `J1939NM_NAME_VEHICLE_SYSTEM_INSTANCE_SHIFT` 为 56，标准应为 53 | 已由 `W_BITFIELD_GAP` 捕获 | 改 3 个宏（shift/mask）+ 补位域单元测试 | 是（BSW 代码） |
| 2 | 实例唯一性用 `ne` 手工展开（UdpNm 4 通道 6 条） | 可表达但不可扩展 | 容器加 `"unique": ["<param>"]`，消费端统一校验 | 否（元模型 + 消费端） |
| 3 | ARXML `DEFINITION-REF` 非标准绝对路径 | 已导出 2750 处，路径为 `/general_dev_error_detect` 形式 | 需先有 ECUC 定义基线，再对齐 `/AUTOSAR/EcucDefs/...` | 否（但需标准定义输入） |
| 4 | `Os` 任务表只有 `name/id`，无优先级/调度/事件绑定 | 容器可承接，字段缺失 | 扩 `OsTask` 容器参数 + `Os_Cfg.c` 读表 | 是（BSW + 契约） |
| 5 | `EcuC` 只有容量，无 PDU/信号真源 | 根因级问题 | 以 EcuC 容器承载 PDU/信号，其它模块改为引用 | 是（架构级） |
| 6 | 条件默认值（`OS_CFG_NUM_TASKS` 双分支） | 契约取到 8，实际 ON 分支为 9 | 解析器按 `#if` 分支求值，或统一为单一常量宏 | 是（生成器） |

**结论**：第一轮把"配置空间"描述完整（88 份 / 2260 参数），第二轮把"校验与生成链路"打通（约束、位域、容器、全工程、ARXML、双向单测）。剩余 6 项中，#1、#4、#5、#6 需要动 BSW 实现或生成器，#2、#3 属工具链能力，**都不再是"契约没写"的问题**——契约侧的边际收益已经耗尽。

## 九、第三轮（Loop 20–22）：把"工具发现的缺陷"真正修掉

第二轮的价值是"工具能发现问题"，第三轮验证"发现问题后能闭环修复"。

### 9.1 Loop 20 — 修复 J1939 NAME 位段（工具发现的第一个实现缺陷）

| 项 | 修复前 | 修复后 |
|:---|:-------|:-------|
| Vehicle System Instance | shift **56**（应为 53） | shift **53**，mask `0x01E0000000000000` |
| Industry Group | shift **60**（应为 57），mask 与 AAC 相同 | shift **57**，mask `0x0E00000000000000` |
| Arbitrary Address Capable | shift **63**（应为 60） | shift **60**，mask `0x1000000000000000` |
| 掩码字面量 | 十进制（超过 2^53 后精度丢失，mask 全错） | 十六进制 `ULL`，与 shift/width 严格自洽 |
| 覆盖 | 位段空洞 `[48,53,54,55]` | 10 个字段连续覆盖 bit 0..60，bit 61..63 保留 |
| 门禁 | `W_BITFIELD_GAP` 告警 | 告警消失；契约新增 `name.reserved`（offset 48/w1）显式声明保留位 |

配套加了回归测试 `test_J1939Nm_NameBitfieldLayout`（cmocka）：逐字段断言 `mask == ((1<<width)-1)<<shift`、位段互不重叠、总覆盖 `0x1FFF...`、默认值不越位。**修复前该测试会失败，修复后通过**——工具链从"发现"走到"防回归"。

### 9.2 Loop 21 — 容器级唯一性（`unique`）

- 元模型：容器新增 `"unique": ["<参数>"]`；契约校验 `E_UNIQUE_REF`（引用必须存在于容器参数中）。
- 消费端：实例解析时按 key 建立指纹表，重复即 `E_UNIQUE_VIOLATED`，并指出冲突的两个实例路径。
- 落地：`Os` 的 6 张表全部声明唯一性（tasks/alarms/resources → `id`；task_priorities/alarm_periods → `name`；events → `mask`）。
- 反向验证：Python 侧 `E_UNIQUE_REF` 命中；TS 侧新增用例（同 id 报错、不同 id 通过），core 测试 **1043 通过**。

对标结论：`unique` 把 Batch 17 的"4 通道 6 条 `ne`"从"手工展开"变为"一条声明"，与 TRESOS/DaVinci 的容器唯一性约束对齐。

### 9.3 Loop 22 — 条件分支语义 + 一处真实配置错误

`OS_CFG_NUM_TASKS` 在 `#if (OS_CFG_UARTSX_SENDER_TASK == STD_ON)` 下有两个定义（9 / 8）。原实现取"最后一次出现"，等价于永远取 `#else` 分支——**与生效配置相反**。

- 校验器改为**首定义生效**（与 `#if` 首分支一致），并对同名多定义给出 `W_MULTIDEF_MACRO`（列出全部取值），避免静默选错。
- 契约 `counts.tasks` 由 8 修正为 **9**（含 UartSx 发送任务），工程配置 `counts.tasks`/`task_count_reserved` 同步为 9。
- 全仓扫描确认：**只有 Os 一个模块存在同名多定义**，其余 `#ifndef` 守卫型宏不受影响。

同时暴露一个更深的问题：`config/templates/Os_Cfg.h.j2` 产出的是 `OS_NUM_OF_TASKS`，而 `src/bsw/os/include/Os_Cfg.h` 用的是 `OS_CFG_NUM_TASKS` / `OS_TASK_COUNT`——**同一模块存在三套命名（手写头 / 模板产物 / 工程配置）且互不相等**。这不是 Os 独有：J1939Nm 的模板产出 `J1939NM_NUM_OF_NODES`，源码头是 `J1939NM_NUMBER_OF_NODES`。**"生成头与源码头同源"已成为比契约更高优先级的架构债**，列入 9.4 第 1 项。

### 9.4 第三轮后的剩余清单

| # | 问题 | 本轮状态 | 下一步 |
|:--|:-----|:---------|:-------|
| 1 | **`src/**/*_Cfg.h` 与 `config/generated/*_Cfg.h` 命名/内容分裂**（Os、J1939Nm 已确认） | 新发现，已定性 | 建立"生成头 → 源码头"单向同步（或让源码 include 生成头），并加一致性门禁；这是唯一会阻塞"单一真源"的问题 |
| 2 | `EcuC` 只有容量、无 PDU/信号真源 | 未动 | 架构级改造 |
| 3 | `OsTask` 容器缺优先级/调度/事件绑定 | 未动 | 需改 `Os_Cfg.c` 读表 |
| 4 | ARXML `DEFINITION-REF` 非标准绝对路径 | 未动 | 需 ECUC 定义基线 |
| 5 | 参数间约束只在默认值求值 | 设计如此 | 工程取值由消费端二次校验（已实现） |

### 9.5 本轮验证

| 检查项 | 结果 |
|:-------|:-----|
| 契约 | 88 份 / **0 error** / 1 warning（`W_MULTIDEF_MACRO`，Os 条件分支，已明示） |
| 位域覆盖 | `W_BITFIELD_GAP` 消失，0..60 连续覆盖 |
| 漂移 | 92 个生成头零漂移 |
| C 测试 | `J1939Nm_UnitTest` 通过（含新增位域布局用例）；全量 ctest 见下 |
| 消费端 | Os/J1939Nm/UdpNm/EthSwt 生成 20 文件、编译 12 个 `.c` 通过；core 单测 1043 通过 |

## 十、第四轮（Loop 23–24）：单一真源门禁 + ASR 修改约束

### 10.1 门禁与实测分歧

新增 `config/tools/check_header_sync.py`：以契约为索引，比较 `defaultsSource`（编译真正使用的 `src/**/*_Cfg.h`）与模板生成头，输出"缺失宏 / 取值不一致"，支持 `--modules` 与 `--strict`。

首次全量测量结果：

| 指标 | 数值 |
|:-----|:-----|
| 参与比较的模块 | 88 |
| 同源（生成头 = 源码头） | **0** |
| 缺失宏（源码头有、生成头没有） | **2957** |
| 同名宏取值不一致 | **179** |

结论：**`config/generated` 与 `src/**/include` 从来不是同一份东西**，模板只覆盖了源码头的一个小子集，且部分宏采用另一套命名（`OS_NUM_OF_TASKS` vs `OS_CFG_NUM_TASKS`、`J1939NM_NUM_OF_NODES` vs `J1939NM_NUMBER_OF_NODES`）。在此之前，"契约零漂移"只保证了"契约 ↔ 源码头"一致，**并没有保证"生成产物 ↔ 编译输入"一致**。

### 10.2 样板：Os 与 J1939Nm 打通单一真源

- 重写 `config/templates/Os_Cfg.h.j2`、`config/templates/j1939nm_Cfg.h.j2`，使其覆盖源码头**全部**宏，可配置项走 Jinja 表达式，协议常量与位段定义保持与实现一致。
- 顺带修正工程配置：`Os.counts.alarms` 6 → **8**（补上 `MemIf_MainFunction`/`Fls_MainFunction`），任务表补上 `UartSxSender`（id 8）——否则生成头不可能与源码头相同。
- 结果：`diff src/bsw/os/include/Os_Cfg.h config/generated/Os_Cfg.h` 与 `diff .../J1939Nm_Cfg.h ...` **均为空（逐字节相同）**；门禁显示 `2 同源 / 0 分歧`。

这证明"单一真源"不是重写生成器，而是**把模板补全到与编译输入一致**——是可按模块推进的机械工作。

### 10.3 对 ASR 的修改建议与约束（可直接进开发规范）

**A. 真源与产物**

1. `config/bsw_config.json` + `config/contracts/*.contract.json` 是唯一真源；`src/**/*_Cfg.h` 必须等于生成产物，**禁止手工编辑**，文件头保留 `AUTO-GENERATED ... DO NOT EDIT`。
2. `config/templates/*.j2` 必须覆盖该模块源码头中的**全部**可配置宏；宏名以契约为准，**禁止同义别名**。
3. 编译 include 路径只允许命中一份配置头；`config/generated/` 与 `src/**/include/` 不得同时提供同名头。

**B. 配置语义**

4. 新增配置项的顺序固定为：**先加契约参数（含 min/max/constraints/bitfield）→ 再改模板 → 再生成**。不允许直接在 src 头里加宏。
5. 禁止同名宏多值条件定义（`#if/#else` 给同一宏两个值）。确需条件默认值时在契约显式声明，并由校验器按生效分支比对。
6. 实例型数据（任务、通道、PDU、信号、时基）一律进 `containers`，必须声明 `multiplicity`，需要唯一性的必须声明 `unique`；**禁止用 `X_0`/`X_1` 宏展开代替实例**。
7. 协议常量（掩码、移位、SID、错误码、UDS 状态位）属于实现常量，移到 `<Module>.h`，**不进入 `*_Cfg.h`，也不进入契约**。
8. 版本宏不纳入契约（Batch 8 已证明 `CANTSYN_CFG_AR_RELEASE_MAJOR_VERSION (34U)` 这类错值会被漏过）。

**C. 门禁与迁移**

9. CI 固定执行：`check_contracts.py`（契约↔源码头）、`check_config_drift.sh`（配置↔生成头）、`check_header_sync.py`（生成头↔源码头）。第三个先 report-only，**同源率达到 100% 后再加 `--strict`**。
10. 迁移按"每批 5–10 个模块"补全模板；每批验收标准是 `check_header_sync.py --modules <本批>` 输出 `N 同源 / 0 分歧`，并 `diff` 为空。
11. 门禁未全绿前，**禁止新增模块的 src 手写配置头**——新模块必须直接从模板生成，避免分歧继续扩大。

### 10.4 本轮验证

| 检查项 | 结果 |
|:-------|:-----|
| 契约 | 88 份 / 0 error / 1 warning（Os 条件分支多定义，已明示） |
| 配置漂移 | 92 个生成头零漂移 |
| 同源门禁 | 全量 0 → **2 同源**（Os、J1939Nm，逐字节相同）；其余 86 个为既有分歧，量化在案 |
| C 测试 | ctest **241/241** 通过 |

---

## 十一、第五轮：88/88 同源达成 + CI 严格门禁（2026-12-20）

### 11.1 自动化补全模板

新增 `config/tools/sync_template_from_source.py`：以契约 `defaultsSource` 为蓝本生成 Jinja 模板，
仅对契约声明过的宏做替换（布尔 → `{% if %}`、十进制整型/字符串 → `{{ module.x | default(...) }}`），
其余内容逐字保留；**工程配置取值与编译头不一致的宏保持静态并记录**，从机制上保证产物逐字节相同。
86 个模块一次跑完，无需逐模块手写模板。

### 11.2 过程中发现并修正的两个结构性问题

1. **8 个 MCAL 模块的 `defaultsSource` 指向 legacy `config/input/`** 而非编译头 `src/bsw/mcal/*/include/`。
   已改指编译头——否则"同源"只是在比较两份都不参与编译的文件。
2. **83 个 artifact 文件名大小写与编译头不一致**（`mcu_Cfg.h` vs `Mcu_Cfg.h`），
   在大小写敏感文件系统上生成物根本无法替换编译头。已统一为编译头文件名，模板同步改名。

### 11.3 Spi：三源取值冲突的裁决

契约/legacy 输入说 8 通道、4 硬件单元，编译头 `SPI_CHANNEL_COUNT=4`、工程配置 `hw_units=3`。
以**编译头 + 工程配置**为准：给编译头补齐 8 个 AUTOSAR 标准宏
（`SPI_CHANNEL_BUFFERS_ALLOWED/SPI_INTERRUPTIBLE_SEQ_ALLOWED/SPI_HW_STATUS_API/SPI_CANCEL_API/
SPI_NUM_CHANNELS(4)/SPI_NUM_JOBS(8)/SPI_NUM_SEQUENCES(4)/SPI_NUM_HW_UNITS(3)`），
契约 `channels` 8→4、`hw_units` 4→3。241 项 C 测试全过。

### 11.4 消除"改配置不生效"的 10 处静态宏

`bsw_config.json` 与编译配置不一致的 10 处已全部对齐（Can.hoh 8→16、Crc.dev_error_detect→false、
Gpt.num_channels 4→8、Mcu 三档时钟与 modes 3→4、Port.ports 5→8、Spi 两个 API 开关→true）。
静态保持清单从 10 降为 **0**——现在每一个契约宏都真正由配置驱动。

### 11.5 门禁挂入 CI（严格模式）

`ci.yml` 新增 `Check header source sync (strict)`：重新生成到临时目录后执行
`check_header_sync.py --strict`，缺失宏/取值不一致/未生成均失败。
本地正反向验证：全量通过 exit 0；人为篡改一个生成宏后 exit 1。

| 指标 | 第四轮 | 第五轮 |
|:---|:---|:---|
| 同源模块 | 2 / 88 | **88 / 88** |
| 缺失宏 | 2957 | **0** |
| 取值不一致 | 179 | **0** |
| 配置驱动率 | 部分宏静态 | **静态保持 0 处** |
| 门禁 | report-only | **CI strict** |

### 11.6 与标杆的差距重估

TRESOS/DaVinci 的"配置即真源"我们现在具备了同等语义：**改 JSON → 生成 → 与编译头逐字节一致 → CI 强制**。
剩余差距已不在"同源"，而在：
1. 配置空间的**结构性表达能力**（Os 任务表只有 id/name/stack，无优先级/调度/事件绑定）；
2. **跨模块引用**（PduR/Com/Dcm 的 PDU 句柄仍是裸整数，无 EcuC 集中定义与引用检查）；
3. **ARXML 互操作**（DEFINITION-REF 非标准路径，第三方工具不可导入）。

---

## 十二、第六轮：ARXML 定义引用标准化 + C 源级同源（2026-12-20）

### 12.1 ARXML DEFINITION-REF 全部转为标准绝对路径

修改 Configurator 的 `arxml-export/serializer.ts` 与 `adapters/yuleasr-arxml-bridge.ts`：

| 元素 | 旧路径 | 新路径 |
|:-----|:-------|:-------|
| 模块定义 | `/4.4.0/Mcu/Mcu` | `/AUTOSAR/EcucDefs/Mcu/Mcu` |
| 容器定义 | `CanIf/CanIfGeneral`（相对） | `/AUTOSAR/EcucDefs/CanIf/CanIfGeneral` |
| 参数定义 | `/general_dev_error_detect`（无上下文） | `/AUTOSAR/EcucDefs/Mcu/general_dev_error_detect` |
| 容器内参数 | 同上，丢失所属容器 | `/AUTOSAR/EcucDefs/Can/CanController/CanControllerBaudRate` |
| VALUE-REF | 指向定义空间 | 指向值空间实例路径 `/PortPin_0` |

全量导出复测：**2760 处 `DEFINITION-REF`，非标准路径 0**，XML 解析通过；legacy `arxml-export-plugin` 同步统一。
core 1043 + web 340 测试通过（3 个断言旧路径的用例已改为标准路径；解析旧格式 fixture 的用例保留，验证向后兼容）。
**仍存在的差距**：参数短名仍是 snake_case（`general_dev_error_detect`），要与 AUTOSAR 标准参数名（`McuDevErrorDetect`）对齐需要 ECUC 定义基线，属下一阶段。

### 12.2 C 源级同源：`Os_Cfg.c` 任务表由配置生成

- 契约 `artifacts` 新增可选 `implementation` 字段（`kind: "source"` 已存在但从未使用）；
  `Os` 注册 `config/generated/Os_Cfg.c ↔ src/bsw/os/src/Os_Cfg.c`。
- `OsTask` 容器补齐结构字段：`priority(1..5)`、`auto_start`、`extended`、`condition`（可选条件宏）。
  这印证了上一轮判断：**C 结构体 `Os_TaskConfigType` 早有 Priority/IsAutoStart/IsExtended，缺的是配置表达**。
- 新增 `config/templates/Os_Cfg.c.j2`：任务表由 `module.tasks` 生成（含 `#if (<condition> == STD_ON)` 保护），
  其余部分逐字保留；生成物覆盖 src 编译输入。
- 门禁 `check_header_sync.py` 扩展：带 `implementation` 的产物**逐字节**比较（C 源不是宏集合，必须全文一致）。

验证：

| 项 | 结果 |
|:---|:-----|
| 同源门禁 | **89 项（88 头 + 1 C 源）全同源**，`--strict` exit 0 |
| 配置驱动验证 | 把 `Init.priority` 5→4，生成 C 变为 `OS_TASK_PRIORITY_HIGH`，门禁 exit 1；恢复后 exit 0 |
| C 测试 | ctest **241/241** 通过（编译的就是生成的 Os_Cfg.c） |
| 契约/漂移 | 0 error / 1 warning；零漂移 |
| 消费端 | Os 生成 5 文件，无告警（资源表误加字段已清理） |

### 12.3 对 ASR 的补充约束

1. **C 配置表与头文件同等对待**：凡 `*_Cfg.c` 中的实例表（任务/报警/资源/通道/PDU），必须可由配置生成，禁止只在 C 里维护。
2. 实例的结构字段（优先级、自启动、条件宏）必须进契约容器，**不允许"C 有字段、配置没字段"**。
3. 条件实例用 `condition` 显式声明，模板生成 `#if` 保护；不要在 C 里手写 `#if` 包围的表项。
4. 门禁按"宏级（头）+ 字节级（源）"两层执行；源级产物一律 `implementation` 登记。

### 12.4 剩余差距（更新后）

1. `Os_Cfg.c` 的**报警/资源/事件表仍是静态文本**（只有任务表配置化）——下一轮把 OsAlarm/OsResource 也接入生成。
2. 其它模块的 `*_Cfg.c`（Can/CanIf/Com/NvM 等实例表）尚未纳入 `implementation` 机制。
3. ARXML 参数短名与 AUTOSAR 标准名的对齐（需 ECUC 定义基线）。
4. EcuC 的 PDU/信号真源（跨模块引用检查的前提）。

---

## 十三、第七轮：Os 全表配置化 + 第二个 C 源样板 + 一键闭环（2026-12-20）

### 13.1 Os 三张表全部由配置驱动

| 表 | 之前 | 现在 |
|:---|:-----|:-----|
| `Os_TaskConfigs` | 已配置化（第六轮） | 保持，补 `condition`（UartSx 任务 `#if` 保护） |
| `Os_AlarmConfigs` | 静态文本 | `OsAlarm` 容器新增 `period/note/label`，由 `module.alarms` 生成 |
| `Os_ResourceConfigs` | 静态文本 | `OsResource` 容器新增 `is_ceiling/ceiling_priority/label`，由 `module.resources` 生成 |

`Os_Cfg.c` 与生成物**逐字节一致**；报警周期改配置即可生效（实测 `NvM_MainFunction` 100MS→50MS，生成 `OS_ALARM_PERIOD_50MS`，门禁 exit 1，恢复后 exit 0）。

### 13.2 严格编译发现一个真实缺陷

用 `-Wall -Wextra -Werror` 独立编译生成 `.c` 时，`Os_ResourceConfigType`（7 字段）的初始化表只写了 6 个，
`error: missing initializer for field 'OriginalPriority'`。**测试构建（cmocka，告警级别未覆盖该诊断）一直没发现**。
已补 `OriginalPriority` 初始化并同步模板——这是"生成产物必须独立严格编译"这条门禁的直接收益。

### 13.3 第二个 C 源样板：RamSafety

`RamSafety_Cfg.c` 的 4 个受监控内存区（DTCM/SRAM/FLEXRAM/STACK）改为 `RamSafetyRegion` 容器生成，
字段含 `memory/priority/startup_test/runtime_test/ecc_enabled/crc_seed/note`；`memory` 通过 `RAMSAFETY_ADDR_<memory>_BASE/SIZE` 派生地址宏。
结果：源文件与生成物逐字节一致，ctest 241/241 通过。

过程中修掉一个**生成器的静默退化**：`module_name_from_template` 只按配置键查找，
模板名 `RamSafety_Cfg.c.j2` 与配置键 `ramsafety` 大小写不一致时会拿到空节点，所有可配置项静默回落默认值。
已改为"配置键 → 模块 `name` 字段 → 忽略大小写"三级解析。

### 13.4 一键闭环 + CI 强化

新增 `config/tools/verify_all.sh`（7 步，任一失败即非 0）：

| # | 步骤 | 结果 |
|:--|:-----|:-----|
| 1 | 契约校验（88 份 ↔ defaultsSource） | 0 error / 1 warning |
| 2 | 配置漂移 | 零漂移 |
| 3 | 生成产物 | 94 文件 |
| 4 | 同源门禁 strict | **90 项全同源**（88 头 + Os_Cfg.c + RamSafety_Cfg.c） |
| 5 | 生成产物严格编译 | 2 个 `.c` 零失败；92 头中 4 个无法独立包含（参考项） |
| 6 | 遗留输入渗透统计 | 见 13.5 |
| 7 | ctest | 241/241 |

CI 新增 `Compile generated artifacts (strict)` 与 `Report legacy config/input include usage` 两步。

### 13.5 新发现的系统性问题：legacy `config/input/` 仍在测试包含路径

| 指标 | 数值 |
|:-----|:-----|
| 测试构建文件总数 | 112 |
| include 路径中仍引用 `config/input` | **39** |
| `config/input` 下遗留 `*_Cfg.h` | **102** |
| 与交付头同名（可被遮蔽） | **99** |

编译 `RamSafety` 测试时出现的 `"RAMSAFETY_ADDR_STACK_SIZE" redefined` 告警就是证据：**同一编译单元同时看到了遗留头与交付头**。
含义很直接：这 39 个测试目录里的单测通过，不能证明交付头正确——它们可能编译在遗留头上。
已作为 report-only 门禁固定下来（`check_legacy_include.py`），下一步应逐个摘除 `config/input/*` 的 include 路径并确认测试仍通过。

### 13.6 与标杆的对照更新

| 维度 | yuleASR 现状 | TRESOS / DaVinci |
|:-----|:-------------|:-----------------|
| 配置→C 源生成 | 2/6 个 `*_Cfg.c` 已配置化（Os 全部三表、RamSafety 区域表），并有字节级门禁 | 全部 BSW 配置表均由配置生成 |
| 配置→头生成 | 88/88 同源 + strict CI | 同 |
| 一键闭环 | `verify_all.sh` 7 步 + CI 双门禁 | 图形化一键生成 + 内置校验 |
| 遗留目录风险 | 39/112 测试构建仍引用 legacy 头（**已量化**） | 无此问题（单一工程模型） |

### 13.7 下一轮候选（按风险从低到高）

1. **摘除遗留 include 路径**：39 个测试 CMakeLists 逐个去掉 `config/input`，跑通后删除或封存 `config/input/`（**最高价值，因为影响测试可信度**）。
2. `Crypto/Csm/Dem/WdgM` 四个 `*_Cfg.c` 配置化（结构更复杂，含函数指针表与 debug 变体）。
3. Os 事件表（`OS_EVENT_*`）从宏升级为容器 + 事件掩码分配校验。
4. EcuC 的 PDU/信号真源（跨模块引用检查前提）。

---

## 十四、第八轮：摘除 legacy 输入目录 + 交付头宏冲突门禁（2026-12-20）

### 14.1 彻底移除 `config/input/{mcal,ecual,services}`

第七轮量化到"39 个测试构建仍引用 `config/input`"，本轮直接摘除：

| 动作 | 数量 |
|:-----|:-----|
| 测试 CMakeLists 删除的 include 行 | **47**（39 个文件） |
| 生产构建 CMakeLists 删除的 include 行 | **8**（5 个文件：platform / mcal / ecual / services / cdd） |
| 删除的遗留头文件 | **102**（mcal 23 + ecual 29 + services 50） |
| 保留 | `config/input/arxml/`（RTE 生成的真实输入，与配置头无关） |

摘除后从零构建（`rm -rf build-native`）复测：**ctest 241/241 通过**。
过程中暴露并修复一处真实缺陷：`DoIP_Lcfg.c` 的 `PduIdType` 一直靠遗留头间接提供，
已按 AUTOSAR 语义补 `#include "ComStack_Types.h"`——**这正是"测试编译在遗留头上"的典型证据**。

`check_legacy_include.py` 复测：引用 0 / 遗留头 0 / 可遮蔽 0。

### 14.2 新增：交付头宏冲突门禁

`check_macro_conflicts.py`：按模块 `include/` 目录聚合 `#define`，
只比较**跨文件**同名宏，并对括号、类型强转、整型后缀、`STD_ON/STD_OFF` 做归一，避免误报。

首轮（未归一）报 60 处；归一后 **17 处 / 5 模块**，其中两处是真实缺陷并已修复：

| 宏 | 冲突 | 判定 | 处理 |
|:---|:-----|:-----|:-----|
| `MEMIF_NUMBER_OF_DEVICES` | `MemIf.h` 默认 1 vs `MemIf_Cfg.h` 2 | Fee + Ea = 2，`MemIf.h` 默认值错误 | 改 `MemIf.h` 为 2U |
| `OS_TASK_COUNT` | `Os_Cfg.h` 9 vs `Os_TimingProtection_Cfg.h` 8 | 任务表实为 9 项 | 改 TimingProtection 为 9U |

剩余 **15 处 / 3 模块**值得单独裁决（宏值取决于 AUTOSAR SWS 原文，不宜臆测）：

| 模块 | 宏 | 两处取值 |
|:-----|:---|:---------|
| CanTrcv | `CANTRCV_E_PARAM_POINTER` 等 2 处 | `0x02`（CanTrcv.h） vs `3`（CanTrcv_Cfg.h） |
| Crypto | `CRYPTO_E_SMALL_BUFFER` 等 6 处 | `0x07`（Crypto.h） vs `0x02`（Crypto_Types.h） |
| EcuM | `ECUM_WKSOURCE_LIN` 等 7 处 | `0x00000800`（EcuM.h） vs `1024`（EcuM_Cfg.h） |

这 15 处的共同特征是**错误码/唤醒源常量被写进了 `*_Cfg.h`**——正好违反第十二节 12.3 第 3 条（协议常量不进配置头）。
门禁已固定为 report-only，修正后即可转 strict。

### 14.3 本轮闭环

| 步骤 | 结果 |
|:-----|:-----|
| 契约校验 | 88 份 / 0 error / 1 warning |
| 配置漂移 | 零漂移 |
| 同源 strict | 90 项全同源 |
| 生成产物严格编译 | 2 个 `.c` 零失败 |
| legacy 渗透 | **0** |
| 宏冲突 | 15（3 模块，已定位到错误码/唤醒源进配置头） |
| ctest（全量重建） | **241/241** |

### 14.4 与标杆对照

| 维度 | yuleASR | TRESOS / DaVinci |
|:-----|:--------|:-----------------|
| 配置头唯一性 | 88/88 同源，legacy 目录已物理删除 | 单一工程模型，天然唯一 |
| 宏定义唯一性 | 已具备检测（105 模块 / 153 处冲突降到 15） | 元模型层面禁止同名参数 |
| 测试可信度 | 测试构建不再命中遗留头，编译的就是交付头 | 同 |
| 一键闭环 | `verify_all.sh` 7 步（含 2 项 report-only 指标） | 图形化一键生成 |

### 14.5 下一轮候选

1. **裁决并修复剩余 15 处宏冲突**（CanTrcv / Crypto / EcuM）：按 SWS 原文取值，把错误码常量移出 `*_Cfg.h`，随后把 `check_macro_conflicts.py --strict` 挂进 CI。
2. `Crypto/Csm/Dem/WdgM` 四个 `*_Cfg.c` 配置化。
3. Os 事件表容器化 + 掩码分配校验。
4. EcuC 的 PDU/信号真源。

---

## 十五、第九轮：15 处宏冲突的 SWS 归属裁决（2026-12-20）

### 15.1 裁决口径

不再"逐值查 PDF 定谁对"，而是用 SWS 的**结构属性**判定归属——SWS 把参数分为
"配置参数（ECUC 模型，工具生成）"与"规范常量（API 常量表，实现方固定）"两类，
后者不作为 `*_Cfg.h` 的配置项存在。据此确立三条：

| 判定依据 | 结论 |
|:---------|:-----|
| 常量属于 SWS 的 **API 常量表**（错误码 `*_E_*`、服务 ID `*_SID_*`、KeyElement ID、唤醒源掩码） | 只在 `<Mod>.h` / `<Mod>_Types.h` 定义，**禁止出现在 `*_Cfg.h`**，也**禁止作为契约参数** |
| 常量取值随 ECU 派生（设备数、通道数、周期、使能开关） | 属于配置参数，只在 `*_Cfg.h` 定义 |
| 两侧都有、且取值不同 | 一律以 API/Types 头为唯一真源；配置头的重复定义视为缺陷删除（不重编号、不重算取值） |

这一口径对 15 处全部适用：它们都是"错误码 / KeyElement ID / 唤醒源掩码被写进了配置头"，
正好违反第十二节 12.3 第 3 条。

### 15.2 逐条裁决表

| # | 模块 | 宏 | 配置头取值 | API 头取值 | 保留方 | 依据 |
|:--|:-----|:---|:-----------|:-----------|:-------|:-----|
| 1 | CanTrcv | `CANTRCV_E_PARAM_POINTER` | `(3U)` | `0x02u`（`CanTrcv.h`） | API 头 | DET 错误码是 SWS API 常量 |
| 2 | CanTrcv | `CANTRCV_E_UNINIT` | `(4U)` | `0x11u`（`CanTrcv.h`） | API 头 | 同上 |
| 3 | Crypto | `CRYPTO_KEY_ELEMENT_SALT` | `(7U)`（`Crypto_Cfg.h`） | `(2U)`（`Crypto_Types.h`） | Types 头 | KeyElement ID 是 SWS 常量表 |
| 4 | Crypto | `CRYPTO_KEY_ELEMENT_SEED` | `(6U)`（`Crypto_Cfg.h`） | `(3U)`（`Crypto_Types.h`） | Types 头 | 同上 |
| 5 | Crypto | `CRYPTO_E_SMALL_BUFFER` | `0x07U`（`Crypto.h`） | `0x02U`（`Crypto_Types.h`） | Types 头 | 错误码归 Types，API 头已 `#include` 它 |
| 6 | Crypto | `CRYPTO_E_QUEUE_FULL` | `0x09U`（`Crypto.h`） | `0x04U`（`Crypto_Types.h`） | Types 头 | 同上 |
| 7 | Crypto | `CRYPTO_E_JOB_CANCELED` | `0x0AU`（`Crypto.h`） | `0x05U`（`Crypto_Types.h`） | Types 头 | 同上 |
| 8 | Crypto | `CRYPTO_E_NOT_SUPPORTED` | `0x08U`（`Crypto.h`） | `0x09U`（`Crypto_Types.h`） | Types 头 | 同上 |
| 9 | EcuM | `ECUM_WKSOURCE_LIN` | `(1024U)` | `0x00000800u`（`EcuM.h`） | API 头 | 唤醒源是位掩码常量表 |
| 10 | EcuM | `ECUM_WKSOURCE_ETH` | `(2048U)` | `0x00008000u` | API 头 | 同上 |
| 11 | EcuM | `ECUM_WKSOURCE_FLEXRAY` | `(4096U)` | `0x00020000u` | API 头 | 同上 |
| 12 | EcuM | `ECUM_WKSOURCE_GPIO` | `(8192U)` | `0x00200000u` | API 头 | 同上 |
| 13 | EcuM | `ECUM_WKSOURCE_SPI` | `(16384U)` | `0x00080000u` | API 头 | 同上 |
| 14 | EcuM | `ECUM_WKSOURCE_I2C` | `(32768U)` | `0x00100000u` | API 头 | 同上 |
| 15 | EcuM | `ECUM_WKSOURCE_ADC` | `(65536U)` | `0x00400000u` | API 头 | 同上 |

EcuM 这 7 处最能说明"顺序编号"的危害：配置头按 1024→65536 递推排位，
其中 `LIN=1024` 恰好**落进 `CAN3`（0x400）的位上**，与 API 头定义的位布局直接相撞——
不是"值不同"，而是**语义占用了别人的位**。

### 15.3 修复动作

| 层 | 动作 |
|:---|:-----|
| 交付头 | `CanTrcv_Cfg.h` 删 2 个 `*_E_*`；`Crypto_Cfg.h` 删 2 个 `KEY_ELEMENT_*`；`Crypto.h` 删 4 个 `CRYPTO_E_*`；`EcuM_Cfg.h` 删 18 个 `ECUM_WKSOURCE_*` `#ifndef` 块 |
| 模板 | `CanTrcv_Cfg.h.j2` / `Crypto_Cfg.h.j2` / `EcuM_Cfg.h.j2` 同步删除，防止下次生成回填 |
| 契约 | `EcuM.contract.json` 删除全部 18 个 `ECUM_WKSOURCE_*` 参数（67 → 49 参数），使"契约参数 ⊆ 可配置量" |
| 残留清理 | 首轮删值时遗留 6 个空壳 `#ifndef X` / `#endif`（`Crypto`），由"配置漂移"门禁在第 2 步直接捕获，已清干净 |

空壳块被漂移门禁抓到的过程本身是有效证据：**生成物与提交物必须字节一致**这条约束，
连带把"模板改了一半"的中间态也拦住了。

### 15.4 门禁转 strict + 闭环脚本证据化

| 项 | 之前 | 现在 |
|:---|:-----|:-----|
| `check_macro_conflicts.py` | report-only（17 处未清零） | **`--strict`，0 冲突**；CI 同步改名 `... (strict)` |
| `check_legacy_include.py` | report-only | `--strict`（上一轮已清零，本轮固化） |
| `verify_all.sh` 第 8 步 | `make test >/dev/null 2>&1 && echo` —— 失败无任何证据，曾出现"脚本报 FAIL、单独跑 exit=0"的不可解释差异 | 改为保留 `${TMPDIR}/verify_all_ctest.log`，成功打印 `100% tests passed, 0 tests failed out of 241`，失败回显日志尾部 20 行 |

第 8 步的调整是**可观测性修复**而非结果修饰：门禁失败时必须给出可复现证据，
否则"FAIL"本身不可信。

### 15.5 本轮闭环（8/8）

| 步骤 | 结果 |
|:-----|:-----|
| 契约校验 | 88 份 / 0 error / 1 warning |
| 配置漂移 | 零漂移（含 6 处空壳块清理） |
| 生成产物 | 94 份成功 |
| 同源 strict | 90 项全同源 / 0 分歧 |
| 生成 `.c` 严格编译 | 2 个 / 0 失败（`-Wall -Wextra -Werror`） |
| legacy 渗透 strict | 0 |
| 宏冲突 strict | **105 模块 / 0 冲突**（17 → 0） |
| ctest | 241/241 |

### 15.6 与标杆对照

| 维度 | yuleASR（本轮后） | TRESOS / DaVinci |
|:-----|:------------------|:-----------------|
| 规范常量归属 | 错误码/位掩码/KeyElement 只在 API/Types 头，配置头零重复，且有 strict 门禁守护 | 常量模板与配置模板物理分离，天然不重复 |
| 常量漂移防护 | "配置头写了不该写的常量"→ 门禁直接失败 | 元模型不允许把常量建成配置参数 |
| 掩码冲突检测 | 归一化（去括号/强转/后缀/STD_ON）后跨文件比对，可发现"位被占用"类错误 | 依赖工具自身的位分配校验 |
| 门禁可观测性 | 每步失败都留日志与计数，CI 与本机同口径 | 图形化报告 |

仍未对齐标杆的一处：**位掩码分配没有"唯一性证明"**（本轮只是消除了重复定义，
没有断言"任意两个唤醒源/事件掩码不重叠"）。这需要把位表变成容器 + 分配校验，列入下一轮第 2 项。
→ **已在第十六节补齐**（位表登记册 + `check_mask_tables.py` + Os 事件表落地）。

### 15.7 下一轮候选

1. `Crypto/Csm/Dem/WdgM` 四个 `*_Cfg.c` 配置化（含函数指针表与 debug 变体）。
2. Os 事件表容器化 + **掩码位重叠校验**（与 EcuM 唤醒源位表共用一个校验器）。
3. EcuC 的 PDU/信号真源（跨模块引用检查前提）。
4. 把 `verify_all.sh` 的 8 步结果输出为 CI 可读的 JSON 摘要（便于趋势化）。

---

## 十六、第十轮：位分配唯一性证明 + Os 事件表落地（2026-12-20）

### 16.1 缺口到底是什么

`check_macro_conflicts.py` 的口径是"**同名宏、两个值**"。历史上真正出问题的形态却是：

```
ECUM_WKSOURCE_CAN3  0x00000200u   （API 头）
ECUM_WKSOURCE_LIN   1024U         （曾写在 EcuM_Cfg.h）
```

名字不同、取值也不同——**任何"同名冲突"口径都发现不了**，但它把 LIN 压在了 CAN3 的 bit10 上。
所以缺的不是"去重"，而是"**位分配的独占性证明**"：同一张位表里，一个 bit 只能归属一个语义。

### 16.2 做法：位表登记册 + 五条校验

新增 `config/mask_tables.json`（声明哪些宏属于同一张位表、哪些是显式别名）
与 `config/tools/check_mask_tables.py`（逐表证明）：

| # | 规则 | 拦的是什么 |
|:--|:-----|:-----------|
| 1 | 取值可解析且落在 `width` 内 | 掩码写越界 / 写成非字面量 |
| 2 | 必须是单 bit（`zero` / `allOnes` 例外，需声明） | 掩码写成递推值、复合值 |
| 3 | 同一 bit 的名称集合必须**是某个别名组的子集** | 跨语义抢位（历史 LIN/CAN3 缺陷） |
| 4 | 别名组成员必须存在且取值完全相同 | 别名漂移（`CAN` 改了 `CAN0` 没改） |
| 5 | 带 `contract` 的表做双向一致 + 组内互斥 | 配置与交付头脱钩、事件掩码重叠 |

EcuM 的 4 个别名组（`CAN`/`CAN0`、`LIN`/`LIN0`、`ETH`/`ETH0`、`FLEXRAY`/`FLEXRAY0`/`FR`）
是 SWS 允许的同义写法，登记为别名而不是"容忍重复"——**容忍会掩盖真缺陷，声明才会暴露漂移**。

当前结果：EcuM 34 宏 / 27 bit 已用（32 − 5 个别名折叠），Os 事件 5 宏 / 5 bit，两表均 OK。

### 16.3 反向验证（证明门禁真的会响）

不敢断言"门禁有效"而不给证据，做了两次注入：

| 注入 | 期望 | 实际输出 |
|:-----|:-----|:---------|
| `ECUM_WKSOURCE_LIN` 改回 `0x00000400`（CAN4 占用的 bit） | 抓到跨语义抢位 | `bit10 (0x400) 被 2 个名称占用: ECUM_WKSOURCE_CAN4, ECUM_WKSOURCE_LIN` + `别名组 LIN/LIN0 取值不一致: 1024, 2048` |
| `Os.events` 里把第二个事件掩码也改成 1 | 抓到组内重叠 | `配置内 bit0 被 OS_EVENT_CAN_MESSAGE_RECEIVED, OS_EVENT_INIT_COMPLETE 同时占用` + `配置 1 ≠ 交付头 2` |

第一条正是第八轮之前的真实缺陷形态，说明这个校验器**能复现历史事故**，不是为新写的代码量身定制的空门。

### 16.4 顺带修掉一个"死配置"

`Os.contract.json` 早已声明 `events` 容器（`multiplicity 0..*`、`unique:["mask"]`），
`bsw_config.json` 里也有 5 条实例，但 `Os_Cfg.h` 的 `OS_EVENT_*` 一直是**手写常量**——
契约写了、配置改了、头文件不动，正是前几轮反复清剿的"改配置不生效"。

本轮把 `Os_Cfg.h.j2` 的 5 行改成容器驱动：

```jinja
{% for ev in module.events | default([], true) %}#define OS_EVENT_{{ ev.name }}    ({{ ev.mask }}U)
{% endfor %}#define OS_CFG_TASK_STACK_SIZE    ({{ module.stacks.task_stack_size | default(4096) }}U)
```

验证两点：

| 验证 | 结果 |
|:-----|:-----|
| 生成物与改造前逐字节一致（`check_config_drift` 零漂移） | 5 个事件行原样输出，**改造不动行为** |
| 新增配置项即时生效 | 临时插入 `{"name":"SAFETY_SELFCHECK","mask":32}` → `#define OS_EVENT_SAFETY_SELFCHECK    (32U)` 出现在第 109 行 |

### 16.5 闭环（9/9）

| 步骤 | 结果 |
|:-----|:-----|
| 契约校验 | 88 份 / 0 error / 1 warning |
| 配置漂移 | 零漂移 |
| 生成产物 | 94 份 |
| 同源 strict | 90 项 / 0 分歧 |
| 生成 `.c` 严格编译 | 2 个 / 0 失败 |
| legacy 渗透 strict | 0 |
| 宏冲突 strict | 105 模块 / 0 |
| **位表分配唯一性（新增）** | **2 表 / 0 冲突**（EcuM 27 bit、Os 5 bit） |
| ctest | 241/241 |

### 16.6 与标杆对照

| 维度 | yuleASR（本轮后） | TRESOS / DaVinci |
|:-----|:------------------|:-----------------|
| 位分配校验 | 登记册声明别名 → 跨语义抢位直接失败，且可反向复现历史缺陷 | 元模型内建 bit 分配器，冲突在编辑期即拒绝 |
| 别名处理 | 显式声明 + 同步校验取值一致 | 参数引用同一常量，天然同步 |
| 事件/唤醒源真源 | `Os.events` 容器 → 头文件宏，双向一致校验 | 单一模型生成 |
| 检查时机 | 提交前 `verify_all.sh` 9 步 + CI | 图形化即时反馈 |

仍然领先不了的一处：标杆在**编辑期**就禁止抢位，我们是在**提交前**拦。
要追平需要把 `mask_tables.json` 反向生成为 ARXML 的 `ECUC-INTEGER-PARAM-DEF` 位定义并做编辑器校验，
属于工具链侧（Configurator 仓）的活，不在 BSW 仓范围内。

### 16.7 下一轮候选

1. `Crypto/Csm/Dem/WdgM` 四个 `*_Cfg.c` 配置化（含函数指针表与 debug 变体）。
2. 把位表登记册扩到 `DEM_UDS_STATUS_*`（8 bit UDS 状态字节）与 `LINTRCV_WAKEUP_SOURCE_*`。
3. EcuC 的 PDU/信号真源（跨模块引用检查前提）。
4. `verify_all.sh` 输出 CI 可读 JSON 摘要（便于趋势化）。

---

## 十七、第十一轮：统一审计 —— 3474 → 168（2026-12-20）

### 17.1 先量化，再修

此前每轮都是"发现一类修一类"，没有统一口径回答"还差多少"。本轮先写
`config/tools/audit_alignment.py`：八个可计数维度，全部用静态分析（Jinja AST +
配置树 + 契约树），不靠人工判断。

首轮实测 **3474 处**，其中绝大多数不是语义问题，而是结构问题：

| 维度 | 首测 | 现状 | 处理 |
|:-----|-----:|-----:|:-----|
| 契约覆盖（模板无契约） | 4 | **0** | 4 个死模板 |
| 参数声明（模板读了契约没写） | 562 | **0** | 其中 541 是组前缀误判，21 属 4 个死模块 |
| 死配置（配置写了不生成） | 398 | **168** | 230 是元数据/前缀误判 |
| 必填缺失（无 default 且配置无键） | 2472 | **0** | 2472 全是模块键大小写不一致的假阳性 |
| 值域约束（数值参数缺 min/max） | 1433 | **0** | 补 min/max（gPTP 间隔 −128..127）+ 新契约 |
| 容器唯一性（容器无 unique） | 28 | **0** | 28 个补 unique |
| 生成覆盖（交付头未进契约） | 7 | **0** | 3 新契约 + 4 个 manual-header |
| 源级同源（source 无 implementation） | 0 | **0** | — |

**合计 3474 → 168**（−95%），残余 168 项全部是同一类：配置里有容器/参数数据，
但生成器还没实现对应的表生成。

### 17.2 修掉的结构问题（真缺陷）

**① 92 个模块节点装 88 个模块。** `bsw_config.json` 里 71 个键与模块名不一致
（`adc`/`ecum`/`doIP`/`linSM`…），另有 `canNm`（disabled）与 `canm`（enabled）
两个节点指向同一模块——生成器按"精确键 → name 字段 → 忽略大小写"三级兜底，
恰好取到 **disabled 的那份**。键全部规范化为模块名、删掉 4 个死节点后：
配置键 = 契约名 = 模板名，88/88 一一对应。

**② 4 个模板在生成没人编译的文件。**

| 模板 | 产出的文件 | 实际情况 |
|:-----|:-----------|:---------|
| `canNm_Cfg.h.j2` | `canNm_Cfg.h` | `CanNm_Cfg.h.j2` 才是真模板，交付头是 `CanNm_Cfg.h` |
| `lntm_Cfg.h.j2` | `lntm_Cfg.h` | 源码 `#include "LinTp_Cfg.h"`，由 `LinTp_Cfg.h.j2` 生成 |
| `ldcom_Cfg.h.j2` | `ldcom_Cfg.h` | LdCom 无配置头，源码不引用 |
| `tm_Cfg.h.j2` | `tm_Cfg.h` | Tm 无配置头，源码不引用 |

**③ `unique` 只是注释。** 28 个容器没声明 `unique`，7 个声明了也没有校验器——
契约说"id 唯一"，配置里重复 id 不会有人发现。现在 35/35 容器都有 `unique`，
并新增 `check_config_instances.py` 把声明与 `bsw_config.json` 实例接起来
（字段存在 + 组合不重复 + multiplicity 下界）。反向验证：把第二个 Os 任务的 id
改成 0，门禁报 `Os.tasks: unique=id 重复 —— {id=0} 同时出现在实例 [0] 与 [1]`。

**④ 7 个手写配置头不在契约真源内。** 3 个模块补新契约（`Boot` 32 参数、
`Cdd` 32、`UartSx` 14，全部从交付头反推并由 `check_contracts` 反向验证），
4 个头（`LinMaster`/`LinSlave`/`Os_TimingProtection`/`NvM_EccHandler`）以新增的
`manual-header` artifact 类型登记进既有契约。交付头 95/95 全部在契约内。
`check_header_sync` 只处理 `kind=header`，新类型不会污染同源比对。

### 17.3 残余 168 项的构成与判断

| 类型 | 数量 | 例子 | 说明 |
|:-----|-----:|:-----|:-----|
| 对象列表（容器实例） | 34 | `BswM.rules`、`Com.ipdus`、`CanIf.tx_pdus` | 需要生成规则表/PDU 表 |
| 字典下标量 | 100 | `Can.general.fifo_enable`、`CanTp.timing.stmin_default` | 需要逐个接到宏 |
| 顶层标量 | 31 | `Can.baudrate`、`CanIf.default_baudrate` | 同上 |
| 标量列表 | 3 | `SecOC.rx_pdu_ids` | 需要生成数组 |
| **其中 ARXML 容器树** | **10** | `Adc.containers`、`Com.containers` | 与契约 `containers` 同源但异构，等 EcuC 真源落地 |

判断：这 168 项**不是配置工程缺陷**，而是"生成器还没接管这些容器"。把它们
自动补进契约可以消掉数字，但会造出 600+ 条"声明了却不生成"的参数——那是把
不一致从"配置 vs 契约"挪到"契约 vs 生成器"，属于自欺。因此本轮不做，
作为产品侧待办保留，并由审计步骤每次跑出来可见（`verify_all.sh` 第 10 步）。

### 17.4 闭环（10 步）

契约 91 份 0 error ｜ 漂移 0 ｜ 同源 90 项 ｜ 生成 `.c` 0 失败 ｜ legacy 0 ｜
宏冲突 0 ｜ 位表 2 张 0 冲突 ｜ 容器实例 35/35 通过 ｜ ctest 241/241 ｜ 审计矩阵可见。

### 17.5 与标杆对照

| 维度 | yuleASR（本轮后） | TRESOS / DaVinci |
|:-----|:------------------|:-----------------|
| 模块键规范 | 88/88 与契约名一致，无重复节点 | 模型内 SHORT-NAME 唯一 |
| 模板↔交付物 | 90 个模板产出文件全部有编译对口（0 个孤儿） | 生成清单显式绑定 |
| 容器唯一性 | 契约声明 + 实例校验双向闭环 | 编辑期强制 |
| 配置头覆盖 | 95/95 在契约内（含 manual-header 类型） | 全部参数在模型内 |
| 容器数据→生成 | **168 项未接线** | 全部容器都驱动生成 |
| 差距自证 | 一条命令给出八维矩阵 | 无对应能力（靠人工评估） |

唯一仍然实质落后的就是最后第二行：容器表生成。其余维度已不只对齐，而是把
"差距本身"变成了可复跑的度量。

### 17.6 下一轮候选

1. 把 168 项按模块分批接线：先 `CanIf.tx_pdus/rx_pdus`（16+16 个 PDU，生成表结构）。
2. `BswM.rules/expressions/action_lists` → 生成 BswM 规则表（含引用完整性校验）。
3. `Com.ipdus`/`Adc.containers` 等 ARXML 树与契约 `containers` 统一表示（EcuC 真源）。
4. 审计矩阵输出 JSON 并做趋势化（每轮差值）。

---

## 十八、第十二轮：配置归位与容器表接线 —— 168 → 58（2026-12-20）

### 18.1 先修审计器自身的漏报

继续接线前发现 `Os.tasks/events` 明明已被 `Os_Cfg.c/.h` 消费，却仍列为死配置。
原因是 AST 遍历没有记录 `{% for x in module.<container> %}` 的可迭代对象，
也不能穿透 `| default(...)`，且没有解析循环变量。修正后：

- `for/set` 表达式本身计为配置读取点；
- `Filter` 链可穿透，循环变量字段映射到容器参数；
- 容器实例字段允许按实例省略，不再把 `OsTask.condition/note` 误报为必填缺失；
- 契约声明集合纳入容器参数与嵌套容器，避免"模板已读、契约已声明"被误报。

同时把嵌套容器纳入 `unique` 统计，补齐 7 个嵌套容器（通道、HOH、信号、
目标 PDU、Job 等）的唯一性声明。审计口径从 42 个容器变为 52 个，52/52 有 `unique`。

### 18.2 配置键归位：55 项零生成漂移

第一批不碰模板，只把配置移到模板/契约实际读取的路径：

| 模块 | 归位内容 | 结果 |
|:-----|:---------|:-----|
| CanTp | `general.features`、`addressing`、`pdu_ids`、超时默认值等 16 项 | 死配置 20 → 4 |
| NvM | 块数、数据集、重试、队列、周期 8 项 | 9 → 1 |
| BswM | `limits → counts`、模式/EcuM 状态列表转 ID map | 11 → 4 |
| PduR | 路由数、组数、FIFO、目的地、周期 5 项 | 6 → 1 |
| SecOC | 认证长度、Data ID、加密并发、覆盖状态 4 项 | 19 → 15 |
| WdgM | 独立看门狗拆成内部/窗口两组、Dem/Lockstep 集成 | 14 → 8 |
| CanIf | PDU/控制器/HOH/波特率归位 | 12 → 6 |
| Com | IPDU/信号/组/缓冲容量归位 | 15 → 11 |

其中两处不是简单改名，而是**配置与已编译实现冲突**，按交付代码归一：

- CanIf 原配置写 `tx/rx_pdus=16`、`controllers=2`，但 `CanIf_Lcfg.c` 只有
  4 个 Tx、4 个 Rx、1 个控制器；归一到 4/4/1，未生成 16 项数组造成越界。
- Com 原值是条目数（32 IPDU/64 信号），宏是编译期容量（64/256）；按当前交付容量归一。

### 18.3 容器与硬编码宏接线：再减 47 项

以下改造都以"生成物与交付头逐宏一致"为门禁，不以"模板看起来对了"为结论：

| 模块 | 新接线的配置 | 生成结果 |
|:-----|:-------------|:---------|
| Os | `alarm_periods`、`task_priorities` | 周期/优先级宏由容器生成 |
| CanTp | `channels`、`tx_nsdu`、`rx_nsdu`、`addressing.format` | 数量与 `CANTP_TX/RX_<name>` 由表生成 |
| SecOC | 6 个版本号、算法/CSM Job/Freshness/状态别名、Tx/Rx PDU ID 表 | 15 项死配置清零 |
| WdgM | 版本参数改读 `general.*`、`supervised_entities` | `WDGM_SEID_*` 由实体表生成 |
| Dcm | 协议、会话、安全等级、会话超时 4 张生成视图 | ID/别名/超时宏由表生成 |
| Dem | `indicators`、`operation_cycles`、debounce 两阈值 | 指示器/操作循环 ID 与数量由表生成 |
| Mcu / Port / Swc / Can | `init_clock/no_pll`、Pin API、版本 API、HOH 去重 | 6 项 |

`Dcm` 接线时门禁抓到一次真实错误：直接 `DCM_SEC_LEVEL_{{ level.name }}`
会生成 `DCM_SEC_LEVEL_LEVEL_1`，`check_header_sync` 报告缺少
`DCM_SEC_LEVEL_1/2`；改为剥离 `LEVEL_` 前缀后恢复 90/90 同源。说明"同名同源"
门禁能发现循环生成时的命名偏差，而不只是取值偏差。

### 18.4 残余 58 项

| 类别 | 数量 | 构成 |
|:-----|-----:|:-----|
| ARXML 结构化容器树 | 10 | `Adc/Com/Dcm/Dem/Dio/Gpt/NvM/PduR/Pwm/Spi.containers`，待 EcuC 真源统一 |
| 代码尚无对应配置表/宏 | 44 | Com 10、IoHwAb 9、Dem post-build 6、Can/CanIf 特性开关、Mcu 3 等 |
| 配置与实现语义不一致，需产品裁决 | 4 | BswM 规则/表达式/动作列表/请求端口（与 `BswM_Lcfg.c` 现行规则不同） |

没有为了清零而把 BswM 的配置强行生成到现行代码：两者规则拓扑不同，
强行接线会改变模式仲裁行为，超出配置工程的安全边界。

### 18.5 闭环与证据

- 八维审计只剩"死配置 58"，其余七维均为 0；
- 生成 90 份、漂移 0、同源 90/90、宏冲突 0、位表 0、容器实例 45/45；
- ctest 241/241，`verify_all.sh` 11/11 全绿；
- 反向证据：临时把 `CanTp.tx_nsdu[0].id` 改为 9，生成宏随即变为
  `CANTP_TX_DIAG_PHYSICAL (9U)`，恢复后同源重新通过。

### 18.6 下一轮候选

1. Com 的 IPDU/信号 ARXML 树与 `Com.containers` 统一，并生成 PDU/信号表。
2. BswM 规则拓扑产品裁决后，再生成 `BswM_Lcfg.c`（含表达式/动作列表引用校验）。
3. Can/CanIf/IoHwAb 的特性开关按 SWS 确认是否应生成宏，避免"配置有、代码无"。
4. 审计矩阵输出 JSON 并记录每轮差值，形成趋势门禁。

## 十九、第十三轮：Com 树统一 + BswM 规则拓扑裁决（2026-12-20）

对应第十八节 18.6 的前两项。本轮不改任何模块的运行期行为，只改"配置怎么表示、
由谁生成、如何被门禁证明"。

### 19.1 Com PDU/信号树统一：一种表示、可递归校验

`Com.containers` 此前是"一条 JSON 记录描述整个模块"的扁平结构，与其它 9 个模块的
契约键容器写法不一致，也无法表达 `ComIPdu → ComSignal` 的从属关系。本轮把 10 个
模块统一为**契约键容器 + 子容器嵌套**：

| 模块 | 容器（数量） |
|:-----|:-------------|
| Adc | `adc_group`、`adc_hw_unit`（2） |
| Com | `com_ipdu`、`com_ipdu_group`、`com_gw_mapping`（3） |
| Dcm | `dcm_protocol`、`dcm_session`、`dcm_security_level`、`dcm_did`、`dcm_routine`（5） |
| Dem | `dem_operation_cycle`、`dem_dtc`、`dem_freeze_frame`、`dem_event`（4） |
| Dio / Gpt / Pwm / NvM | `dio_channel_group`、`gpt_channel`、`pwm_channel`、`nvm_block`（各 1） |
| PduR | `pdur_routing_path`、`pdur_routing_path_group`（2） |
| Spi | `spi_channel`、`spi_chip_select`、`spi_sequence`（3） |

Com 的最终形状：

```json
"com_ipdu": [
  { "pdu_id": 0, "direction": 0, "length": 8, "tx_mode": 0,
    "com_signal": [ { "signal_id": 0, "bit_position": 0, ... },
                    { "signal_id": 1, "bit_position": 8, ... } ] },
  { "pdu_id": 1, "direction": 1, "length": 8, "tx_mode": 1,
    "com_signal": [ { "signal_id": 2, ... } ] }
],
"com_ipdu_group": [ { "group_id": 0, "enabled": true, "ipdus": ["ComIPdu.0", "ComIPdu.1"] } ],
"com_gw_mapping": [ { "mapping_id": 0, "source": "ComIPdu.0.ComSignal.0",
                      "destination": "ComIPdu.0.ComSignal.1" } ]
```

引用语义同时定死：配置里的引用一律是**绝对路径** `"<容器名>.<索引>[.<子容器名>.<索引>…]"`，
末段容器名必须等于契约 `references[].target`，`multiplicity` 以 `*` 结尾才是列表。

门禁 `check_config_instances.py` 因此重写为递归校验：嵌套容器逐层套用 `unique` /
`multiplicity`，引用逐段解析并要求目标实例真实存在。首版规则（"引用首段必须是顶层
容器"）误报 9 处——`AdcGroup.0.AdcChannel.0` 这类以父容器开头的绝对路径、以及
`Com.com_gw_mapping.source` 这类单值引用都被判错；改为"逐段解析 + 按 multiplicity
区分单值/列表 + 末段等于 target"后 58 个声明容器（60 个实例化检查点）、33 条引用全部通过。

### 19.2 BswM 规则拓扑裁决：以交付代码为唯一拓扑

第十八节留下的 4 项死配置（`mode_request_ports`/`expressions`/`rules`/`action_lists`）
根因不是"没接线"，而是**配置与 `BswM_Lcfg.c` 描述了两套不同仲裁策略**：配置只有
5 个端口、4 条符号表达式、3 条单动作列表；代码是 16 个端口、6 条索引表达式、
3 条带 `Priority` 的规则、4 个索引复用 3 个静态数组。

裁决原则：**代码拓扑为准**（241 项单元测试覆盖该拓扑），把配置改写成同一拓扑，再由
模板生成该文件，以"生成物 = 交付源"作为等价证明；不保留第二套拓扑。旧符号 → 新拓扑
映射只作为记录留在本节，不再进入配置：

| 旧配置符号 | 新拓扑 | 语义 |
|:-----------|:-------|:-----|
| `RULE_INIT_TO_RUN` | `rules[0]`：cond `BswMExpression.3`，true `BswMActionList.0`，prio 1 | EcuM RUN ∧ ComM RUN → RUN |
| `RULE_COMM_SILENT` | `rules[1]`：cond `BswMExpression.4`，true `1`，false `2`，prio 2 | NM SLEEP → SLEEP，撤销 → RUN |
| `RULE_RUN_TO_SHUTDOWN` | `rules[2]`：cond `BswMExpression.5`，true `3`，prio 0 | EcuM SHUTDOWN → SHUTDOWN（最高优先） |
| `AL_ENTER_RUN` | `action_lists[0]` → `BswM_ActionListRun` | 切 RUN |
| `AL_COMM_SILENT` | `action_lists[1]` → `BswM_ActionListSleep` | 切 SLEEP |
| `AL_SHUTDOWN` | `action_lists[3]` → `BswM_ActionListShutdown` | 切 SHUTDOWN |
| （无对应） | `action_lists[2]` → 复用 `BswM_ActionListRun` | 规则 1 撤销时回 RUN |

表达式表按代码固化：`0/1` = EcuM STARTUP / RUN，`2` = ComM RUN，`3` = AND(1,2)，
`4` = NM SLEEP，`5` = EcuM SHUTDOWN；叶子节点用 `port` + `compare`，逻辑节点用
`left` + `right`，均写成绝对引用交由门禁校验。

契约新增 5 个容器（`BswMModeRequestPort`、`BswMExpression`、`BswMRule`、
`BswMActionList`、`BswMActionListArray` + 嵌套 `BswMAction`），并为 `BswM` 增加
`source` artifact（`config/generated/BswM_Lcfg.c` ↔ `src/bsw/services/bswm/src/BswM_Lcfg.c`）。
"多个索引复用同一数组"用 `action_lists[].array → BswMActionListArray.<i>` 表达，
数组只定义一次，避免同一组动作出现两份真源。

生成侧新增 `config/templates/BswM_Lcfg.c.j2`，生成结果与交付源**逐字节一致**。为此改了两处
通用能力：模板名到模块名的映射支持 `*_Lcfg.c.j2`；新增 `ecuc_index` 过滤器把
`"BswMExpression.3"` 转成 C 表里的 `3U`。审计器同步修正两处漏报——`*_Lcfg` 模板此前
未被纳入扫描（否则 5 个 BswM 容器会被误判死配置）、契约 `references` 此前未计入
"已声明"（引用字段被误判未声明）。

唯一一处交付源码改动：动作项补齐 `BswM_ActionType` 全字段
（`BSWM_ACTION_CALLBACK, FALSE, FALSE, { 0U }`），消除 `-Wextra` 的
`missing-field-initializers`，取值与原来的零初始化完全等价。

### 19.3 指标变化

| 维度 | 十八节末 | 本轮 | 说明 |
|:-----|:---------|:-----|:-----|
| 契约覆盖 | 91/91 | 91/91 | 新增 1 个 `_Lcfg` 模板并被计入 |
| 死配置 | 58 | **35（野键）/ 32（已建模待接线）** | 拆树后按容器计数，需分级看 |
| 容器唯一性 | 52/52 | **58/58** | BswM 6 个容器全带 `unique` |
| 引用校验 | 15 | **33** | 新增 Com 组/网关、BswM 表达式/规则/数组引用 |
| 源级同源 | 2 | **3** | BswM 成为第三个"生成即交付"的 C 源 |
| 合计未对齐 | 58 | **35** | 仅野键计入差距 |

死配置的计数口径要说明白：树统一把原来的"每模块 1 条"拆成"每容器 1 条"，
总额从 58 涨到 71；本轮新增"野键（配置有、契约无、生成不用）"与"契约已建模待接线"
两级后为 39/32，BswM 接线后为 **35/32**。野键 35 项集中在 Can/CanIf/Com 特性开关、
IoHwAb 通道、Det/Dlt 开关，属第十八节 18.6 第 3 项的范畴。

### 19.4 证据

- `verify_all.sh` 11/11 全绿：契约 91 份 0 error（1 处既有 warning：`OS_CFG_NUM_TASKS`
  在 `Os_Cfg.h` 中重复定义）、漂移 0、生成 91 份、91 份契约同源 0 分歧（含 3 个 C 源）、
  编译 3 个 `.c` 严格通过、宏冲突 0、位表 0、
  容器 58 声明 / 60 实例化检查点 / 33 引用 0 违规、ctest 241/241；
- 反向证据（`check_config_instances.py`，逐项 exit=1）：
  - `rules[0].condition = "BswMExpression.9"` → `索引 9 超出 BswMExpression 的实例数 6`；
  - 两个端口同 `id` → `unique=id 重复 —— {id=0} 同时出现在实例 [0] 与 [1]`；
  - `rules[0].true_list = "BswMExpression.0"` → `末段为 BswMExpression，契约声明目标 BswMActionList`；
  - 删掉一个动作数组 → `引用 BswMActionListArray.2 的索引 2 超出实例数 2`；
- 反向证据（漂移）：把 `rules[0].priority` 改为 9 后
  `generate_bsw_config.py --diff` 报 `config/generated/BswM_Lcfg.c differs from committed version`，
  恢复后无漂移；
- 等价证据：`diff config/generated/BswM_Lcfg.c src/bsw/services/bswm/src/BswM_Lcfg.c` 为空，
  且 ctest 241/241 未变。

### 19.5 发现但未裁决：Com 配置与实现仍不一致

统一树形表示**不改变**配置里的数值，因此暴露出一个待裁决事实：

| 项 | 配置（`com_ipdu`） | 实现（`Com_Lcfg.c`） |
|:---|:-------------------|:---------------------|
| IPDU 数 | 2（`pdu_id` 0/1） | 1（`NumIPdus = 1`） |
| 信号数 | 3（`signal_id` 0/1/2） | 2（`NumSignals = 2`） |
| 信号 1 起始位 | `bit_position = 8` | `BitPosition = 9` |

这不是门禁能自动判定的错误——两边各自自洽，差别是"设计意图 vs 交付实现"。本轮按
"不改模块配置语义"的要求只记录、不改数值；生成 Com PDU/信号表前必须先做同类裁决
（以代码为准改写配置，或确认配置代表目标设计后改代码），否则会像 BswM 一样生成出
第二套拓扑。

### 19.6 下一轮候选

1. Com PDU/信号表：先裁决 19.5 的 2 IPDU/3 信号 vs 1 IPDU/2 信号，再生成 `Com_Lcfg.c` 表。
2. Can/CanIf/IoHwAb 的 35 项野键：按 SWS 逐项确认"该生成宏 / 该进 ARXML / 该删除"。
3. 审计矩阵输出 JSON 并记录每轮差值，把"野键数不得上升"变成趋势门禁。
4. `EcuM`/`Os` 之外的第三个 Lcfg 已就位，可评估其余 `*_Lcfg.c` 的生成覆盖优先级。

## 二十、第十四轮：环境自愈 + 趋势门禁 + 野键瘦身（2026-12-21）

第十九节 19.6 的开工顺序定为"先做不阻塞批"：先把每轮都要人工修的缓存问题、
和"差距只能人工盯"的审计口径解决掉，再动需要裁决的 Com。

### 20.1 本地生成缓存自愈

`config/generated` 是 gitignored 的本地缓存，本轮开工时又是空的（同时 `jinja2`/`jsonschema`
缺失）。此前 `check_config_drift.sh` 遇到目录缺失直接 exit 1，等于把"缓存未生成"当成
"配置漂移"。改为：缺失时先就地生成再返回，生成失败才 exit 2。

```text
$ mv config/generated /tmp/generated.bak && bash config/tools/check_config_drift.sh
[INFO] 本地生成缓存缺失（config/generated 为 gitignored）：就地重建 ...
[OK] 本地生成缓存已重建：/workspace/config/generated      # 91 份
$ bash config/tools/check_config_drift.sh
[OK] No configuration drift: committed outputs match config/bsw_config.json
```

### 20.2 审计从"信息性"变成"趋势门禁"

`audit_alignment.py` 新增 `--write-baseline` / `--check-baseline`：把八维差距写进
`config/audit-baseline.json`，任一维度**上升**即返回 1，改善只提示"可收紧基线"。
`verify_all.sh` 第 11 步由"信息性审计"改为趋势门禁（步数仍为 11）。

反向证据：给 `Can.general` 注入一个探针键后

```text
[FAIL] 差距上升 死配置（野键）: 24 -> 25      # exit=1
```

恢复后 `[OK] 趋势门禁通过：八维差距均未高于基线`。

### 20.3 野键 35 → 24：清掉 11 项重复/残留键

判定依据只有三条：模板实际读取路径、交付头里有无对应宏、容器是否已被结构化替代。
本轮删除的都是"同一事实的第二份写法"，不改任何模块行为、不改任何生成产物
（漂移 0、91/91 同源）。

| 删除项 | 数量 | 判定依据 |
|:-------|-----:|:---------|
| `IoHwAb.channels.analog_outputs/digital_outputs/icu_inputs/opamp_channels` | 4 | 模板读 `counts.*`；且 analog 8 与 `counts.analog_channels` 16 矛盾 |
| `IoHwAb.adc.resolution` / `adc.vref_mv` | 2 | 模板读 `limits.adc_resolution`；`vref_mv` 无任何宏或消费者 |
| `IoHwAb.pwm.min/max/default_frequency_hz` | 3 | 无任何宏或消费者 |
| `Gpt.channels`（CH0..CH3） | 1 | 已被契约容器 `gpt_channel` 取代（含 clock_frequency） |
| `Com.num_signal_gw_mappings` | 1 | 可由 `com_gw_mapping` 容器长度推导；网关本身未实现 |

剩余 24 项野键分布：Com 8（general 3 + timing 5）、CanIf 6、Can 4、Mcu 3、
Det 1、Dlt 1、Spi 1。这些在代码中都查不到对应宏或实现，只能"删配置"或"补实现"，
需要逐项 SWS 裁决，留到下一轮出决算表。

### 20.4 顺带暴露的两个问题

**（1）编译门禁偶发失败的根因：同名头文件。** 本轮第 5 步一度报

```text
Os_Cfg.c:394: error: implicit declaration of function 'MemIf_MainFunction'
```

`MemIf.h` 在 `src/bsw/ecual/memif/include`（223 行，无 `src/` 实现）和
`src/bsw/services/memif/include`（354 行，声明 `MemIf_MainFunction`）各有一份，
且**共用 `MEMIF_H` 守卫**——谁先进 include 路径谁生效，而路径来自 `find` 的遍历顺序。
已把 `compile_generated.sh` 的 include 顺序按"实现所在层"固定为
services > ecual > mcal > 其它（再按字典序），门禁结果可复现。
同名头的归属（MemIf 到底属于哪一层）是架构裁决，本轮不动。

**（2）`dds_log` 偶发失败。** 本轮 ctest 出现 1 次
`11 - dds_log (Subprocess aborted)`，单跑与随后两次全量重跑均通过（241/241）。
属 flaky，建议后续加 ctest 重试或隔离外部依赖，不宜用"重跑到绿"当结论。

### 20.5 证据与指标

| 项 | 结果 |
|:---|:-----|
| `verify_all.sh` | 11/11 通过（第 11 步已是趋势门禁） |
| 契约 / 漂移 / 同源 | 91 份 0 error（1 处既有 warning）/ 漂移 0 / 91 同源 0 分歧 |
| 生成编译 | 3 个 `.c` 严格通过、88 头条目独立包含参考 4 未通过（未变） |
| ctest | 241/241（`make test` 复跑两次均全绿） |
| 八维差距 | 合计 **24**（十九节末为 35），其中野键 24、已建模待接线 32 |

### 20.6 下一轮

1. **Com 已裁决：按代码归一**（1 IPDU / 2 信号 / 信号 1 起始位 9）。据此改写
   `com_ipdu` 配置、补 signal 字段映射（`Com_SignalConfigType` 的
   UpdateBit/Timeout 字段），网关 `com_gw_mapping` 按"未实现"处理（删配置或标待实现），
   再生成 `Com_Lcfg.c` 并纳入 source artifact。
2. 24 项野键出"删配置 / 补实现"决算表，逐项给 SWS 依据。
3. 裁决 `MemIf.h` 同名头的层归属，消除"两套头一套守卫"的隐患。
4. `dds_log` 的 flaky 归因（端口/进程/超时），给出隔离或重试策略。

## 二十一、第十五轮：Com 按代码归一 + Com_Lcfg.c 生成（2026-12-21）

按 20.6 的裁决口径执行：**以交付代码为准**，把 `com_ipdu` 改写为 `Com_Lcfg.c` 的实际拓扑，
再由模板生成该文件，以逐字节一致作为等价证明——与 BswM 采用同一裁决方式。

### 21.1 数值归一

| 项 | 归一前（配置） | 归一后（= 代码） |
|:---|:---------------|:-----------------|
| IPDU 数 | 2（`pdu_id` 0/1） | 1（`pdu_id` 0，`direction` 保留原值 0） |
| 信号数 | 3（`signal_id` 0/1/2） | 2（`signal_id` 0/1） |
| 信号 1 起始位 | 8 | **9** |
| IPDU 组引用 | `["ComIPdu.0","ComIPdu.1"]` | `["ComIPdu.0"]` |
| `pdu_id`=1 的信号 2 | 存在（`update_bit=true`） | 删除（代码无此信号） |

删除 `signal 2` 后，`com_signal` 的 `unique=signal_id` 仍成立；组引用收敛后
引用完整性门禁继续通过（31 条引用、59 个实例化容器检查点）。

### 21.2 建模补齐：配置字段 ↔ C 表字段

原配置只描述到 `BitSize/byte_order` 一层，`Com_SignalConfigType` 里还有滤波器与组引用字段，
`Com_IPduConfigType` 里还有重复发送与周期字段。不补齐就只能生成"字段不全"的表，
因此本轮新增：

| 容器 | 新增字段 | 对应 C 成员 |
|:-----|:---------|:-----------|
| `com_ipdu` | `repeating_enabled`、`num_repetitions`、`time_between_repetitions`、`time_period` | `Com_IPduConfigType` 同名成员（`length`→`DataLength`） |
| `com_signal` | `transfer_property`、`filter_algorithm`、`filter_mask`、`filter_x`、`signal_group_ref` | `Com_SignalConfigType` 同名成员 |

两个字段改为**符号值**，因为 C 表里本来就是符号而不是数值：`byte_order` →
`COM_LITTLE_ENDIAN/COM_BIG_ENDIAN`，`transfer_property` → `COM_TX_MODE_DIRECT/PERIODIC/MIXED`。
`signal_type`/`init_value`/`update_bit` 保留在配置与契约中（ECUC 参数），当前直接链接变体
的 C 表不承载它们，属"已建模、未落到表"的已知差额。

### 21.3 网关：按"未实现"处理

全仓无网关表、无网关函数，`com_gw_mapping` 的实例已删除，契约容器保留（0 实例）。
但 `Com.general.gateway_support` 仍为 `true`——这是本轮**没有**擅自改的语义：
它属于 24 项野键的决算范围，下一轮按"删配置 / 补实现"给结论，不在归一里顺手改。

### 21.4 生成物 = 交付源

新增 `config/templates/Com_Lcfg.c.j2`，按 `Com_IPduConfigType` / `Com_SignalConfigType`
的指定初始化器逐字段生成；信号跨 IPDU 展开、逗号用命名空间控制，末尾单项不带逗号。

```text
$ diff config/generated/Com_Lcfg.c src/bsw/services/com/src/Com_Lcfg.c
(无输出)
$ python3 config/tools/check_header_sync.py --strict
检查 92 份契约：92 同源 / 0 分歧，缺失宏 0、取值不一致 0
```

Com 成为第 4 个"生成即交付"的产物（Os_Cfg.c、RamSafety_Cfg.c、BswM_Lcfg.c、Com_Lcfg.c）。

### 21.5 指标

| 维度 | 二十节末 | 本轮 | 说明 |
|:-----|:---------|:-----|:-----|
| 模板 / 契约覆盖 | 91 / 91 | **92 / 91** | 新增 1 个 `_Lcfg` 模板（模板数可多于契约数，模块不新增） |
| 容器唯一性 | 58 / 58 | 58 / 58 | `com_gw_mapping` 0 实例，容器定义仍在 |
| 引用校验 | 33 | **31** | 网关映射的 2 条引用随实例删除 |
| 源级同源 | 3 | **4** | 新增 Com 源产物 |
| 已建模待接线 | 32 | **30** | `com_ipdu` 已生成、`com_gw_mapping` 实例已删 |
| 野键 | 24 | **24** | 本轮不动野键 |

### 21.6 证据

- `verify_all.sh` 11/11；契约 91 份 0 error（1 处既有 warning）；漂移 0；92/92 同源；
  4 个 `.c` 严格编译通过；88 个头文件独立包含参考 4 未通过（未变）；ctest 241/241；
- 反向证据：把 `com_signal[1].bit_position` 改回 8 →
  `[FAIL] Configuration drift detected` 且 diff 明确显示 `.BitPosition = 8U`；
  恢复后重新同源通过。说明"配置数值 → 生成表"的链路是真实生效的，不是模板里写死的常量。

### 21.7 下一轮

1. `com_ipdu_group` 的归属：代码只有 `IpduGroupRef`（默认 0）与组向量，没有组配置表。
   要么把组信息降到 `IpduGroupRef` 参数、要么补组表，需裁决后从"待接线"里消项。
2. 24 项野键决算：Can 4、CanIf 6、Com 8（含 `gateway_support` 与 5 项 timing）、Mcu 3、
   Det 1、Dlt 1、Spi 1，逐项给"删配置 / 补实现"与 SWS 依据。
3. `MemIf.h` 同名头归属裁决；`dds_log` flaky 归因。

## 二十二、第十六轮：组引用方向 + 野键清算 + 同名头归一 + flaky 归因（2026-12-23）

按 21.7 的四项逐条闭环，四轮改动各自独立提交，每轮 `verify_all.sh` 11/11 全绿。

### 22.1 Com IPDU 组：方向改为 AUTOSAR 的"IPDU → 组"

| 项 | 改前 | 改后 |
|:---|:-----|:-----|
| 契约方向 | `ComIPduGroup.references.ipdus`（组 → IPDU，反向） | `ComIPdu.references.ipdu_group_ref`（IPDU → 组，AUTOSAR `ComIPduGroupRef` 语义） |
| 实例 | `com_ipdu_group[0] = {group_id:0, enabled:true, ipdus:["ComIPdu.0"]}` | `com_ipdu_group[0] = {group_id:0}`；`com_ipdu[0].ipdu_group_ref = "ComIPduGroup.0"` |
| C 落地 | `.IpduGroupRef` 未写，靠指定初始化器默认 0 | 模板 `{{ ipdu.ipdu_group_ref \| ecuc_index }}` → `.IpduGroupRef = 0U`，与 `src/.../Com_Lcfg.c` 逐字节同源 |
| 删项依据 | `enabled` 无任何消费点；`ipdus` 反向引用与 `ComIPduGroupRef` 构成双真源 | 组容器保留为引用目标（`group_id` 即目标标识），引用完整性由 `check_config_instances.py` 校验 |

结论：组归属只保留一条真源（IPDU 上的引用），`Com_IpduGroupControl` 消费的 `IpduGroupRef` 从"隐式默认 0"变成"契约显式声明"。

### 22.2 24 项野键逐项决算：24 → 0

先按"宏名 / 语义标识符"全仓 grep（`src`、`tests`、`config/templates`），证据显示 24 项均无消费点
（唯一命中的 `COM_GATEWAY_SUPPORT` 只出现在 `Com.c` 的一段 `#if` 死代码里，宏本身从未定义）。
决算结果：**23 项删除配置，1 项补实现**。

| 模块 | 野键 | 决算 | 依据 |
|:-----|:-----|:-----|:-----|
| Can | `fifo_enable`、`hw_transmit_cancellation`、`multiplexed_transmission` | 删除 | 驱动无 FIFO/发送取消/多路复用实现；`Can_Config = {0U}` 占位，无控制器表 |
| Can | `wakeup_support` | 删除 | `Can.h` 有 `WakeupSupport` 字段但无 Lcfg 表装配，也无 `CAN_WAKEUP_SUPPORT` 宏 |
| CanIf | `default_baudrate_config` | 删除 | `CanIf_ConfigType` 无该字段，`CanIf_SetBaudrate` 由调用者传参 |
| CanIf | `dlc_check`、`software_filter` | 删除 | 结构体有 `DLCCheck`/`SoftwareFilter` 字段，但 `CanIf_Lcfg.c` 无 `CanIf_Config` 实例，从未赋值 |
| CanIf | `readrxpdu_data_api`、`readrxpdu_notify_status_api`、`readtxpdu_notify_status_api` | 删除 | 后两者代码按字段读取，但同样无 Lcfg 实例 → 契约侧不建模假开关；待装配 `CanIf_Config` 时再进契约 |
| Com | `enable_mdt_for_cyclic_transmission`、`retry_failed_transmit_requests` | 删除 | 无 MDT / 重传实现 |
| Com | `gateway_support` | 删除 | 网关分支被 `#if (COM_GATEWAY_SUPPORT == STD_ON)` 编译掉，且块内 `COM_NUM_SIGNAL_GW_MAPPINGS` 未定义，一旦打开即编译失败 |
| Com | `timing.*`（5 项） | 删除 | 主函数周期由调度方决定；`TimeoutLimit` 是 per-signal 参数（当前未建模），与这 5 项无关 |
| Mcu | `clock.default_setting` | 删除 | `Mcu_Lcfg.c` 的 `ClockSetting` 硬编码 0U |
| Mcu | `core_count`、`reset_reasons` | 删除 | 全仓无 `MCU_CORE_COUNT` / 复位原因数量宏；`Mcu_GetResetReason` 返回枚举值 |
| Det | `dev_error_detect` | 删除 | Det 自身不检测自身错误；`Det_Cfg.h` 只有 `DET_VERSION_INFO_API` |
| Dlt | `version_info_api` | **补实现** | 代码已有 `Dlt_GetVersionInfo` 且 Dlt 是标准可选 API：契约新增 `general.version_info_api` → `DLT_VERSION_INFO_API`，`Dlt.h`/`Dlt.c` 用它包住声明与定义 |
| Spi | `level_delivered` | 删除 | `Spi` 无 `SpiLevelDelivered` 概念实现 |

证据：`audit_alignment.py` 的"死配置（野键）"由 24 降到 0，基线随之收紧为全 0
（`config/audit-baseline.json` 的 `dead_wild_keys` 变为空数组）；趋势门禁输出
`[INFO] 优于基线 死配置（野键）: 24 -> 0`。

### 22.3 MemIf 同名头归属：收敛到 services 一份

改前两套同名头共存（`MEMIF_H` / `MEMIF_CFG_H` 守卫相同），且**两边都被编译**：

| 位置 | 内容 | 消费方 |
|:-----|:-----|:-------|
| `ecual/memif/include/MemIf.h`（223 行） | `MemIf_Read(… uint16 BlockOffset, uint16 Length)` 等 | ECUAL 目标（`CROSS_INCLUDE_DIRS` 里 ecual 排在 services 前） |
| `services/memif/include/MemIf.h`（354 行） | 与 `MemIf.c` 实现签名一致，另有 `MainFunction/DeInit/GetNumberOfDevices/EraseBlock` | `service_memif`、NvM |
| `ecual/memif/include/MemIf_Cfg.h` | 契约产物（`defaultsSource`，设备表宏） | 无（`MemIf.c` 用的是 services 那份） |
| `services/memif/include/MemIf_Cfg.h` | `MEMIF_FEE_ENABLED`、`MEMIF_NUMBER_OF_DEVICES` 等真实开关 | `MemIf.c`、`MemIf_Lcfg.c` |

裁决与落地：

1. **实现所在层胜出**：`ecual/memif` 早在 Phase 2 就被列为 shim（源码已排除编译），
   `tools/build/CMakeLists.txt` 甚至引用了不存在的 `ecual/memif/src/MemIf.c` → 该目录是遗留副本，整目录删除。
2. **契约改指真实配置头**：`defaultsSource` 改为 `src/bsw/services/memif/include/MemIf_Cfg.h`，
   并把 `MemIf.c`/`MemIf_Lcfg.c` 真正消费的 21 个宏全部进契约（设备数、Fee/Ea 设备索引与块数、
   `FEE/EA_ENABLED`、`FEE/EA_USED`、读写擦超时、轮询模式、`USE_RTE`），模板与交付头逐宏一致。
3. **删掉无人消费的开关**：`*_API` 开关、多核、`PATH_*`、`SID_INIT`、`INSTANCE_ID`、
   `DEFAULT_MODE`、`UNDERLYING_*`、`DEVICE_0_*` 设备表（`MemIf_Lcfg.c` 自己建表）不再出现在配置头。
4. 配置头不再 `#include "Fee.h"/"Ea.h"`（`MemIf.c`/`MemIf_Lcfg.c` 已各自按开关包含），
   测试改为自行包含驱动头。

附带修掉的构建残留：`tests/CMakeLists.txt` 去掉已不存在的 `ecual_memif` 链接，
`tests/unit/{fee,nvm}`、`tools/build` 的 include/source 路径改指 services。
结果：`ctest 241/241`，`_Cfg.h` 交付头 95 份与契约覆盖仍持平（差值 0）。

### 22.4 dds_log 偶发 `Subprocess aborted`：两处测试未定义行为

复现方式：`./bin/test_dds_log` 连续跑，约 1/5 概率在用例 13 之后中止。
core 回溯定位到 glibc `_IO_free_backup_area` 里的 `free()`：

| # | 位置 | 问题 | 修法 |
|:--|:-----|:-----|:-----|
| 1 | `dds_log_expose.c: dds_log_test_trigger_fputs_eof` | 故意把 `log_fp` 指向**已 fclose 的 FILE\***，再 `fputs` → UB（glibc 对已释放的备份区二次 free） | 改用 `/dev/full`（流有效、写入必然 ENOSPC），`fputs` 稳定返回 EOF，覆盖同一分支 |
| 2 | `dds_log_expose.c: dds_log_test_stop_flush_thread` | 用例 20 先手动停一次、`force_cleanup` 再停一次 → 对同一 `pthread_t` **二次 join**（ASAN 报 `ThreadArgRetval::BeforeJoin (t)==0`） | join 成功后把句柄清零作哨兵，重复调用直接返回 |

验证：普通构建连续 60 次全通过；`ctest -R '^dds_log$' --repeat until-fail:30` 全通过；
`verify_all.sh` 11/11、ctest 241/241。结论：这不是"偶发环境抖动"，而是测试助手自身的 UB，
修的是测试而非模块语义。

### 22.5 本轮指标

| 维度 | 二十一轮末 | 本轮 | 说明 |
|:-----|:-----------|:-----|:-----|
| 野键 | 24 | **0** | 23 删 + 1 补实现；基线收紧为 0 |
| 已建模待接线 | 30 | 30 | 容器实例键仍计入该桶（非门禁项） |
| 引用校验 | 31 | **31** | 组引用换向：删 1 条、增 1 条 |
| 契约参数 | 数值参数 1502 | **1509** | MemIf 净增 7 个数值参数（新增 12、移除 5），全部带 `min` |
| 同名配置头 | 2 组（MemIf 头 + 配置头） | **0** | MemIf 只保留 services 一份 |
| ctest | 241 | 241 | dds_log 稳定通过（60 次 + ctest 30 次） |
| 门禁 | 11/11 | **11/11** | 契约 91 份、漂移 0、同源 92/92、审计合计 0 |

### 22.6 下一轮

1. `CanIf_Config` / `Can_Config` 仍无真实 Lcfg 实例（`{0U}` 占位），删除的 CanIf 读状态开关应有归宿：
   装配 `CanIf_Config` 时把 `DLCCheck`/`SoftwareFilter`/`Read*NotifyStatusApi` 重新纳入契约。
2. `Com.c` 里 `#if (COM_GATEWAY_SUPPORT == STD_ON)` 的死代码块（引用了未定义宏）建议随 `com_gw_mapping`
   容器一并裁决：要么补网关表生成，要么删块。
3. 遗留 `config/templates/*.h` 与 `config/templates/templates/`（10+10 份旧头，非 `*.j2`、无消费方）
   仍在仓内，是这批野键的历史来源，待清理。
4. `src/bsw/ecual/memif` 删除后，`ecual/CMakeLists.txt` 的 shim 名单仍留着 `memif` 字样（无害），
   下轮统一收敛注释。

## 二十三、第十七轮：Can/CanIf 配置表落地 + 旧模板清理（2026-12-23）

### 23.1 `Can_Config`：从 `{0U}` 占位到契约生成的控制器表

| 项 | 改前 | 改后 |
|:---|:-----|:-----|
| 定义 | `const Can_ConfigType Can_Config = { 0U };`（无控制器表） | 2 个控制器 + 每控制器独立波特率表的真实 `Can_Config` |
| 来源 | 手写 | 契约 `source` 产物：`config/generated/Can_Lcfg.c` ↔ [`Can_Lcfg.c`](file:///workspace/src/bsw/mcal/can/src/Can_Lcfg.c) 逐字节同源（审计"源级同源 6 个，差距 0"） |
| 实例 | 无 `can_controller` 实例（容器声明空转） | `bsw_config.json` 增 2 个实例：controller 0/1，各带 1 条 `baudrate_config`（500 kbit/s，时序 2/6/3/1/1） |
| `CAN_NUM_BAUDRATE_CONFIGS` | 硬编码 `3U`（与配置里 4 档 `supported_baudrates` 矛盾） | 由配置推导为 `1U`（每控制器一套默认时序；多档位时序无实现，不再虚报） |
| 死全局 | `extern const Can_ConfigType* const Can_ConfigPtr`（`Can.c` 内本就是 `static`，这份全局无人引用） | 删除 |

时序取值来自仓库内已验证的 QEMU 环回配置（`tests/qemu_full_stack/p2a_can_loopback/Can_Qemu_Lcfg.c`），不是凭空的寄存器值。
`HardwareObjects` 保持 `NULL_PTR`/`0U`：`Can.c` 与 HW 层从不读这两个字段（`grep HardwareObjects` 无消费点），因此不伪造 16 个 HOH 表项。

### 23.2 `CanIf_Config`：首次真正落地

改前只有 `extern const CanIf_ConfigType CanIf_Config;`，**全仓唯一一份定义在 `tests/integration/bsw/integration_test.c`（不参与构建）**，
即生产侧链接实际是悬空的。本轮补齐：

| 项 | 改后 |
|:---|:-----|
| 契约容器 | 新增 5 个：`canif_controller` / `canif_hrh` / `canif_hth` / `canif_tx_pdu` / `canif_rx_pdu`（均带 `unique`） |
| 实例 | 1 / 2 / 2 / 4 / 4，表值沿用原 Lcfg 的平台示例：TX `0x100/0x200/0x300/0x700`、RX `0x150/0x250/0x350/0x600`（掩码 `0x7FF`），行为不漂移 |
| 落地 | `config/generated/CanIf_Lcfg.c` ↔ [`CanIf_Lcfg.c`](file:///workspace/src/bsw/ecual/canif/src/CanIf_Lcfg.c) 逐字节同源，定义 `CanIf_Config` 及 5 张静态表 |
| 开关回归 | 上一轮因"字段有、装配无"删除的 5 个开关重新进契约：`CANIF_DLC_CHECK`、`CANIF_SOFTWARE_FILTER`、`CANIF_READ_RX_PDU_DATA_API`、`CANIF_READ_TX_PDU_NOTIFY_STATUS_API`、`CANIF_READ_RX_PDU_NOTIFY_STATUS_API`（配置头宏 + 配置结构体字段双落） |
| 命名冲突 | 集成测试内的同名定义改为 `itCanIf_Config`，避免与库内定义重复符号 |

一致性：`CANIF_NUM_TX_PDUS=4`、`CANIF_NUM_RX_PDUS=4`、`CANIF_HTH_CNT=2`、`CANIF_HOH_CNT=4` 与实例数逐一对齐（2 HRH + 2 HTH = 4 HOH）。

### 23.3 清理 `config/templates` 下的 20 份旧头

删除 `config/templates/*.h` 与 `config/templates/templates/*.h` 共 20 份（`Can/CanIf/Com/Gpt/IoHwAb/Mcu/NvM/PduR/Port/Spi` 各两套）：

- 生成器只 glob `*.j2`，这 20 份从未被消费；
- 它们正是上一轮 24 个野键的历史来源（旧头里还写着 `CAN_WAKEUP_SUPPORT`、`CANIF_DLC_CHECK`、`MCU_CORE_COUNT` 等已无实现的宏），保留会继续制造"配置看起来存在"的假象；
- 本轮净删除 1909 行，其中 ~1800 行来自这批旧头。

### 23.4 指标

| 维度 | 上轮 | 本轮 |
|:-----|:-----|:-----|
| 源级同源产物 | 4（Os/RamSafety/BswM/Com） | **6**（+Can_Lcfg、+CanIf_Lcfg） |
| 配置容器 | 58 | **63**（+5 CanIf 容器） |
| 模板 | 92 | **94**（+2 个 Lcfg 模板） |
| 野键 / 已建模待接线 | 0 / 30 | 0 / 30 |
| 可选缺失 | 1709 | **1703** |
| 交付头 / 契约覆盖 | 95 / 95 | 95 / 95 |
| 旧模板文件 | 20 | **0** |
| ctest | 241 | 241 |
| 门禁 | 11/11 | **11/11** |

### 23.5 下一轮

1. `Can_HardwareObjectType`（HOH）目前是契约里唯一"无消费点"的容器：要么在 `Can_Write`/HW 层接入 HOH 过滤表，要么按 ECUC 导出用途明确标注；
2. `Can` 的 `supported_baudrates`（4 档）尚未有对应时序表，`Can_SetBaudrate` API 也不存在——多波特率能力是"配置有、实现无"的下一处；
3. `CanIf` 的 `CANIF_CONTROLLER_CNT` 仍是模板硬编码 `1U`（与 `counts.controllers` 未联动），建议下轮改为从配置推导；
4. `tests/integration/bsw/integration_test.c`、`tests/integration/ecual/test_mcal_canif_integration.c` 仍未纳入 CMake，建议把这两个集成测试并入 ctest，避免再次出现"同名定义只在不可构建文件里"的盲区。

## 二十四、第十八轮：CanIf/Can/Com 三项收口（2026-12-23）

按 23.5 的三批计划并发执行（3 个 agent 并行改不同文件，编排者统一生成与验收）。

### 24.1 CanIf：悬空符号、硬编码、枚举符号

| 项 | 改前 | 改后 |
|:---|:-----|:-----|
| 旧表 extern | `CanIf_HohCfg`/`CanIf_TxPduCfg`/`CanIf_RxPduCfg`/`CanIf_ControllerCfg`/`CanIf_RxPduHohMap` 5 条悬空声明 + 4 个专属类型 | 全部删除（`src`/`templates` 零命中），段落注释改为"配置表已生成式定义" |
| 计数/ID 宏 | `CANIF_CONTROLLER_CNT (1U)`、`CANIF_CONTROLLER_0`、`CANIF_TX/RX_LPDU_n` 写死 | `CONTROLLER_CNT` 取 `counts.controllers`；controller/TX/RX ID 宏按 `canif_*` 实例循环生成（RX 旧值 4..7 → 0..3，修正独立索引空间） |
| 枚举落 C | `.DefaultMode = 3U`、`.CanIdType = 0U` | `CANIF_CS_STOPPED`、`CANIF_CANID_TYPE_STANDARD`；新增 `CANIF_CANID_TYPE_STANDARD/EXTENDED` 定义 |

### 24.2 Can：HOH 契约化 + 多波特率收口

| 项 | 改前 | 改后 |
|:---|:-----|:-----|
| 邮箱映射 | `Hth / (CAN_NUM_HOH / CAN_NUM_CONTROLLERS)`（16/2 隐式假设） | 契约新增 `hoh_per_controller` → `CAN_HOH_PER_CONTROLLER (8U)`，`Can.c` 3 处（写路径 2 处 + TX 完成轮询 1 处）改用它 |
| 多波特率 | 声明 `CAN_BAUDRATE_500K/250K/125K` 三档，实际只有 `BaudrateConfigs[0]` | 删除 250K/125K，保留 500K 并注明"仅默认档有时序表，多档位未实现"；`supported_baudrates` 契约描述标注"仅工具展示/ECUC 导出" |
| 一致性 | 无 | `CAN_HOH_PER_CONTROLLER × CAN_NUM_CONTROLLERS = 8 × 2 = CAN_NUM_HOH(16)` 成立；仍靠人工维持（契约未加交叉校验，见 24.5） |

遗留（已确认未改）：`Can.c` `Can_MainFunction_Read` 的 `mbCount = CAN_NUM_HOH - firstMb` 仍隐含 16/2 布局，改它会改变接收轮询语义，留待专门一轮。

### 24.3 Com：网关死代码与空容器

- `Com.c` 删除 `#if (COM_GATEWAY_SUPPORT == STD_ON)` 死块（块内引用未定义宏 `COM_NUM_SIGNAL_GW_MAPPINGS`），`Com_MainFunctionRouteSignals()` 保留为空实现（公开 API，3 处单测在调）。
- `Com.contract.json` 删除 `com_gw_mapping` 容器（含只指向它的 `source`/`destination` 引用）；`com_ipdu`、`com_ipdu_group`、`ipdu_group_ref` 保持完好。
- grep：`src`、`config` 中 `COM_GATEWAY_SUPPORT|COM_NUM_SIGNAL_GW_MAPPINGS|com_gw_mapping` 清零。

### 24.4 P1-5 集成测试入构建：确认阻塞，显式登记

实际试编译后发现两个文件都不是"加个 target"能解决的，已在 `tests/integration/CMakeLists.txt` 写明阻塞原因：

| 文件 | 阻塞点 |
|:-----|:-------|
| `bsw/integration_test.c`（1223 行） | 引用旧版 `include/autosar/test_framework.h`（无 `TEST_CASE`/`TEST_MAIN_BEGIN`/`TEST_SUITE`，与 `tests/unit/test_framework.h` 不兼容）；无 main/套件注册；API 早于当前签名 |
| `ecual/test_mcal_canif_integration.c`（125 行） | 同样引用旧框架；`CanConfigSet` 已不存在；`CanIf_RxIndication` 仍是 4 参数旧形式；`CanIf_SetControllerMode` 传错枚举；直接 `Can_Init` 会落到 s32k312 寄存器后端，宿主机不可运行，需先有 mock `Can_Hw` |

复活顺序已写入注释：迁移框架 → 修 API → 提供 mock Can 后端 → 再加 target。本轮不把它们当作配置正确性依据。

### 24.5 指标

| 维度 | 上轮 | 本轮 |
|:-----|:-----|:-----|
| 配置容器 | 63 | **62**（-1 `com_gw_mapping`） |
| 已建模待接线 | 30 | **29** |
| 数值参数 | 1509 | **1510**（+`hoh_per_controller`） |
| 模板读取路径 | 2297 | **2298** |
| 源级同源 | 6 | 6 |
| 野键 / 交付头覆盖 | 0 / 95 | 0 / 95 |
| ctest | 241 | 241 |
| 门禁 | 11/11 | **11/11** |

### 24.6 下一轮

1. 契约加交叉约束 `hoh == hoh_per_controller × controllers`（或生成期校验），否则 `hoh` 单独改大时 `Hth` 会映射到越界控制器。
2. `tests/performance/CanIf_Cfg.h` 仍是过期副本（旧 extern + RX_LPDU 4..7），建议直接 include 真头或加"类型段 diff"门禁。
3. `Can_MainFunction_Read` 的 `mbCount` 语义与 16/2 布局解耦（需先明确每控制器 RX 邮箱规划）。
4. 集成测试复活（按 24.4 的三步）；`tools/arxml/generator/config_generator.py` 里另有一套旧 CanIf 文本模板，按"单一真源"原则也应裁决。

## 二十五、第十九轮：约束门禁、影子头收口、集成测试复活（2026-12-23）

### 25.1 模块级跨参数约束（P1）

契约元模型新增 `constraints`（`$defs.constraint`，当前支持 `type: product`），校验器落地在 `check_config_instances.py`：

- 取值优先读 `bsw_config.json`，缺失回落到契约参数 `default`；
- Can 首条规则：`hoh == hoh_per_controller × controllers`（`Can_Write` 的 Hth→controller/mailbox 映射依赖该等式）；
- 负向验证：临时把 `hoh` 改成 32，门禁报 `Can.constraints: ... hoh=32, hoh_per_controller=8 × controllers=2, 期望 hoh=16`；改回后通过。

门禁第 9 步输出新增「跨参数约束校验 : 1」。

### 25.2 性能基准影子头：从复制改为包装

`tests/performance/CanIf_Cfg.h`（复制生产头、RX_LPDU=4..7 的过期副本）删除，改为 `tests/performance/CanIf_BenchCfg.h`：

```c
#include "CanIf_Cfg.h"          /* 类型/宏的唯一来源 */
#undef CANIF_NUM_RX_PDUS
#define CANIF_NUM_RX_PDUS (64U)  /* 仅此一处与生产不同 */
```

除基准维度外不可能再分叉；CMake 的 `-include` 指向新包装，`comstack_benchmark` 通过。

### 25.3 集成测试复活（两个 target 进 ctest）

| target | 组成 | 用例 |
|:--|:--|:--|
| `it_canif_mcal` | 测试文件 + 真实 `CanIf.c`/`CanIf_Lcfg.c`/`Can.c`/`Can_Lcfg.c` + **mock `Can_Hw`** + `mock_det.c` + Unity | 3（Tx 下行、Rx 上行、控制器模式传播） |
| `it_bsw_stack` | 测试文件（自带模块 mock/config）+ 真实 `CanIf/CanTp/PduR/Com/NvM/Dcm/Dem/BswM/EcuM` + Unity | 5（初始化、诊断、模式切换等） |

关键修复：迁移到 `tests/unit/test_framework.h`（`include_directories(BEFORE tests/unit)` 解决旧 `include/autosar/test_framework.h` 抢占）；补套件注册与 Unity runner（失败能返回非 0）；`CanIf_RxIndication` 改 2 参数、`CanConfigSet`→`Can_Config`、模式枚举改 `CanIf_ControllerModeType`；Can 走 `Can_Hw_MockSetControllerAvailable` 而非 s32k312 寄存器；`it_bsw_stack` 加 `-include Std_Types.h -DSTD_VERSIONINFO_TYPE_DEFINED` 规避 ComM.h 与 Std_Types.h 的 `Std_VersionInfoType` 双定义。

结果：`ctest` 从 241 → **243**，两目标全通过；`verify_all.sh` 仍 11/11。

### 25.4 指标与遗留

| 维度 | 上轮 | 本轮 |
|:-----|:-----|:-----|
| ctest | 241 | **243**（+2 集成） |
| 门禁步骤 | 11/11 | 11/11（第 9 步多 1 类校验） |
| 容器 / 数值参数 | 62 / 1510 | 62 / 1510 |
| 影子头 | 1 份复制 | **0**（改为包装） |

遗留风险（已记录，未在本轮改动 src）：

1. `it_bsw_stack` 三/五个用例共享一次初始化，存在顺序依赖；`Can_DeInit` 缺失导致无法逐用例复位。
2. `DCM_E_POSITIVERESPONSE = 0x00` 疑与 ISO 14229 的 0x40 偏移不符（测试已按实现解耦断言）。
3. `EcuM_Shutdown()` 的 OFF/RESET 分支是硬件死循环，宿主机不可测，需可注入 power-off 钩子。
4. `Std_VersionInfoType` 在 `Std_Types.h` 与 `ComM.h` 双定义，测试用编译旗标绕过，根治需 src 统一。

## 二十六、第二十轮：类型单一来源与 DCM 正响应缺陷（2026-12-23）

### 26.1 `Std_VersionInfoType` 双定义根治

| 文件 | 改前 | 改后 |
|:-----|:-----|:-----|
| `include/autosar/Std_Types.h` | 无条件 `typedef` | 用 `STD_VERSIONINFO_TYPE_DEFINED` 守卫（与 `src/common/autosar_types.h`、OS/LIN 副本同一套机制） |
| `src/bsw/services/comM/include/ComM.h` | 自带一份 `#ifndef` 副本，且内部不置位 guard | 删除副本，改为 `#include "Std_Types.h"` |
| `it_bsw_stack` 构建 | `-DSTD_VERSIONINFO_TYPE_DEFINED` + `-include Std_Types.h` 双旗标 | **全部移除**，重新编译通过 |

全仓 5 处 `Std_VersionInfoType` 定义现状：canonical（带 guard）、`src/common/autosar_types.h`（原已带 guard）、OS/LIN 的 `Std_Types.h`（原已带 guard）、ComM（已删除）。重复定义路径归零。

### 26.2 DCM 正响应 SID 缺陷：确认并修正

确认结论：**确实是缺陷**。`Dcm.h` 把 `DCM_E_POSITIVERESPONSE` 放在 NRC 枚举里取 `0x00`，而 `Dcm.c` 用它做 ISO 14229-1 的正响应偏移：

```c
protocolState->TxBuffer[0] = SID + (uint32_t)(DCM_E_POSITIVERESPONSE);  /* 0x22 + 0x00 = 0x22 */
```

即所有正响应都原样回显请求 SID（0x10/0x19/0x22/0x27/0x31…），与规范要求的 `SID + 0x40`（0x50/0x59/0x62/0x67/0x71…）不符。旁证：`dcm_transfer.c` 早已用正确的 `DCM_TRANSFER_RESPONSE_SID_OFFSET (0x40U)`，同一模块两套口径。

修正：

1. `Dcm.h` 新增 `DCM_POSITIVE_RESPONSE_SID_OFFSET (0x40U)`，删除 NRC 枚举里的 `DCM_E_POSITIVERESPONSE = 0x00`（无其它引用）；
2. `Dcm.c` 改用它；`dcm_transfer.c` 的本地偏移改成引用同一宏；
3. 测试期望同步修正：`test_dcm_uds_matrix.c` 23 处（抽 `POS_RSP()` 宏）、`test_dcm.c` 39 处、`integration_test.c` 1 处（0x22 → 0x62）。

验证：`dcm_uds_matrix_test`、`dcm_test` 均 100% 通过；`it_bsw_stack` 的 VIN 正响应断言为 0x62、DID 0xF190、首字节 `'W'`。

### 26.3 指标

| 维度 | 上轮 | 本轮 |
|:-----|:-----|:-----|
| ctest | 243 | 243（全部通过） |
| 门禁 | 11/11 | **11/11** |
| 审计八维 | 0 | 0（野键 0 / 待接线 29 / 可选缺失 1703 / 容器 62） |
| `Std_VersionInfoType` 定义处 | 5（含重复） | **1 个有效定义 + 3 个带守卫的镜像** |
| DCM 正响应 SID | 回显请求 SID | **ISO 14229-1（+0x40）** |

### 26.4 下一轮

1. `DCM_E_POSITIVERESPONSE` 从 NRC 枚举移除后，若外部脚本/文档仍引用该名字需同步（`src/`、`tests/` 已零引用；文档侧已于 2026-12-23 同步：`openspec/changes/dev-dcm-dem-module/specs/Dcm_spec.md` 移除该枚举成员，改述为 `DCM_POSITIVE_RESPONSE_SID_OFFSET (0x40U)`）；
2. OS/LIN 两份 `Std_Types.h` 仍是独立副本（同名、同 guard，靠 include 顺序择一生效），建议长期收敛到 `include/autosar/Std_Types.h`；
3. `dcm_transfer.c` 之外是否还有模块自算 `SID + 0x40`，建议统一走 `DCM_POSITIVE_RESPONSE_SID_OFFSET`（下轮 grep 收口）。

## 二十七、第二十一轮：Std_Types 语义收敛 + SID 偏移统一 + 文档同步（2026-12-23）

三项并发执行（3 个 agent，分别只改类型头/门禁、DCM 源码、文档）。

### 27.1 `Std_Types.h` 三副本：不删，改为机器门禁

评估结论：**不能删副本**，证据三条：

1. `src/bsw/os/include` 在根 `CMakeLists.txt:161` 与 `src/bsw/mcal/CMakeLists.txt:22` 都排在 `include/autosar` 之前，同名同 guard 时它才是实际生效副本（`gcc -H` 实测确认）；删它等于换掉全仓 100+ 头文件的类型环境。
2. OS 副本独有 `REG_READ/WRITE*`、`SET_BIT/CLEAR_BIT`、`MIN/MAX`、`ENTER_CRITICAL_SECTION`、`PACKED` 等被 OS/MCAL 依赖的 API，中央头没有。
3. LIN 副本是唯一 stdint-free 的裸机版本，且 LIN 单测把它排在 OS 副本之前；沙箱无 `arm-none-eabi-gcc`，无法证明 ARM 构建安全。

因此改为**语义门禁**：新增 [`check_std_types_consistency.py`](file:///workspace/config/tools/check_std_types_consistency.py)，比对 3 份副本的 9 项（`Std_ReturnType` 底层类型、`E_OK/E_NOT_OK`、`Std_VersionInfoType` 字段名/顺序/位宽、`STD_ON/STD_OFF`、`TRUE/FALSE`、`NULL_PTR`），已接入 `verify_all.sh`（第 8 步），门禁从 **11 步 → 12 步**。

负向验证 6 例全部被拦截：`E_NOT_OK` 改值、结构体字段换序、删宏、删结构体、`Std_ReturnType` 改 `uint16`、`NULL_PTR=0xFFU`。

### 27.2 正响应 SID：最后一处硬编码收敛

| 站点 | 改前 | 改后 |
|:---|:-----|:-----|
| `Dcm_Obd.h` 4 个 OBD 正响应 SID | `0x41/0x43/0x44/0x49` 字面量 | `(0x01U + DCM_POSITIVE_RESPONSE_SID_OFFSET)` 等，值经静态断言证明不变 |

跨层站点（**未改**，避免 MCAL/ASW 依赖 `Dcm.h`）：

- `src/application/diagnostic_manager/src/Swc_DiagnosticManager.c` 自带 `UDS_POSITIVE_RESPONSE_OFFSET (0x40U)`（7 处使用）；
- `src/bsw/mcal/lin/src/LinSlave_Uds.c:141` 直接 `Sid + 0x40U`。

建议单独立项：在 `include/autosar/` 提供与模块无关的 `UDS_POSITIVE_RSP_OFFSET`，由 Dcm/MCAL/ASW 三方引用（本轮不新增公共头）。

### 27.3 文档同步

`openspec/.../Dcm_spec.md` 删除枚举成员并改述新宏；`docs/design/modules/services/dcm-design.md` 代码片段改用新宏；`docs/reviews/misra-2026-11-02/fix-ledger.md` 追加"已于 2026-12-23 修复"；本轮报告 §26.4 待办标记完成。历史记录（带日期的缺陷复现）保留原貌。

### 27.4 新发现（未改，建议下轮）

1. **负响应 SID 语义隐患**：`Dcm.c:246` 用 `DCM_E_SERVICENOTSUPPORTEDINACTIVESESSION`（枚举值恰为 0x7F）充当负响应首字节，数值正确但语义是"NRC"，建议引入 `DCM_NEGATIVE_RESPONSE_SID (0x7FU)`。
2. **`uint8_least/uint16_least` 位宽漂移**：LIN 副本 8/16 bit，OS/中央副本 32 bit，未纳入本轮 9 项门禁，仍属 include 顺序敏感项。
3. `src/bsw/services/dcm/src/Dcm_test.c` 是遗留测试副本（旧框架、函数名过期、无法独立编译），与 `tests/` 下的正式测试重复，建议删除或迁出。

### 27.5 指标

| 维度 | 上轮 | 本轮 |
|:-----|:-----|:-----|
| 门禁步骤 | 11 | **12**（新增类型一致性） |
| 类型副本 | 3（无校验） | 3（**9 项机器校验**） |
| ctest | 243 | 243 |
| 审计八维 | 0 | 0 |
| 正响应 SID 硬编码点（dcm 内） | 1（`Dcm_Obd.h`） | **0** |

## 二十八、第二十二轮：清掉 27.4 的四项新发现（2026-12-23）

### 28.1 负响应 SID 语义错位

`Dcm.c` 曾借 `DCM_E_SERVICENOTSUPPORTEDINACTIVESESSION`（NRC 枚举，值恰为 0x7F）充当负响应首字节，数值正确但语义是"某条 NRC"。现新增 `DCM_NEGATIVE_RESPONSE_SID (0x7FU)` 并替换，负响应报文内容（0x7F + SID + NRC）与全部测试结果不变。

### 28.2 `*_least` 位宽漂移

| 副本 | 改前 | 改后 |
|:-----|:-----|:-----|
| `src/bsw/mcal/lin/include/Std_Types.h` | `uint8_least`=`unsigned char`(8)、`uint16_least`=`unsigned short`(16) | 六个 least 类型统一为 32 位 `int`/`unsigned int` |

理由：AUTOSAR 的 "least" 语义是"至少 N 位且访问最快"，目标平台 Cortex-M 是 32 位，`unsigned int` 才是正确选择；旧 LIN 副本取 char/short 既不符合定义，也与 OS/中央副本不一致。

一致性门禁同步从 9 项扩到 **10 项**（六个 `*_least` 合并为一项），并做了负向验证：临时把 LIN 的 `uint8_least` 改回 `unsigned char` → 门禁输出 `1/10 项不通过` 并列出三份副本的位宽差异；还原后通过。

### 28.3 遗留测试副本删除

`src/bsw/services/dcm/src/Dcm_test.c`（旧框架、函数名过期、无法独立编译、不被任何 CMake 目标引用）删除；正式测试仍在 `tests/`，`ctest` 243 项无变化。

### 28.4 CI 补齐新门禁

`.github/workflows/ci.yml` 在 `check_mask_tables.py` 之后新增 `Check Std_Types copy consistency` 步骤——此前 CI 是逐个脚本罗列，本地 12 步门禁与 CI 覆盖面不一致。

### 28.5 指标

| 维度 | 上轮 | 本轮 |
|:-----|:-----|:-----|
| 门禁步骤 | 12 | 12（第 8 步校验项 9 → **10**） |
| CI 与本地门禁差异 | 缺类型一致性 | **已对齐** |
| ctest | 243 | 243 |
| 审计八维 | 0 | 0 |
| `*_least` 位宽 | LIN 8/16，其余 32 | **三份统一 32** |
| dcm 遗留测试副本 | 1（不可编译） | **0** |

至此 27.4 的四项新发现全部关闭，无遗留。
