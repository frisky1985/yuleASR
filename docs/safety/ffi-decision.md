# FFI / MPU 隔离决策登记（D-FFI-001）

> 适用范围：`src/bsw/os`（FreeRTOS 端口）与全部运行在单地址空间的 BSW 模块
> 关联计划：`plans/production-readiness-plan.md` §7.1 T1.4
> 门禁脚本：`tools/check_ffi_decision.py`（由 `config/tools/verify_all.sh` 调用）

## 1. 决策登记

- 编号: D-FFI-001
- 理由: S32K312 当前 FreeRTOS 端口未启用 MPU（`configENABLE_MPU=0`、`configENABLE_ARM_MPU=0`），启用需切换到 FreeRTOS-MPU 端口并重做全部任务入口、中断与驱动访问路径（9 个任务、静态分配），本版本不具备该改造窗口；FFI（Freedom From Interference）风险改由软件层措施缓解，并登记为受控偏差。
- 审批人: frisky1985（项目负责人）
- 到期日: 2027-06-30
- 状态: 开放（受控偏差，随版本复审）
- 复审触发条件: ① 任一 ASIL 相关任务新增跨任务共享写；② 切换 FreeRTOS-MPU / TrustZone 端口；③ 到期日到达。

## 2. 事实依据（可复核）

| 事实 | 值 | 来源 |
|:-----|:---|:-----|
| MPU 使能 | `configENABLE_MPU = 0` | `src/bsw/os/include/FreeRTOSConfig.h:66` |
| ARM MPU 使能 | `configENABLE_ARM_MPU = 0` | `src/bsw/os/include/FreeRTOSConfig.h:68` |
| TrustZone | `configENABLE_TRUSTZONE = 0` | `src/bsw/os/include/FreeRTOSConfig.h:67` |
| 栈溢出检测 | `configCHECK_FOR_STACK_OVERFLOW = 0` | `src/bsw/os/include/FreeRTOSConfig.h:59` |
| 任务数量 | 9（Init / 10ms / 50ms / 100ms / Background / ComRx / ComTx / Diagnostic / UartSxSender） | `src/bsw/os/src/Os_Cfg.c:61` |
| 内存分配 | 静态分配可用（`configSUPPORT_STATIC_ALLOCATION=1`），堆上限 64 KB | `src/bsw/os/include/FreeRTOSConfig.h:55,32` |
| 抢占式调度 | `configUSE_PREEMPTION = 1`，6 个优先级 | `src/bsw/os/include/FreeRTOSConfig.h:25,30` |

## 3. 论证（FFI 影响与缓解）

**系统不是单任务系统。** 计划原拟的"单任务无共享写"论证与事实不符：OS 配置表登记了
9 个任务，且为抢占式调度。因此本偏差不采用该论证，改用"任务间无共享写 + 软件级
端到端保护"的设计约束来论证 FFI。

1. **无地址空间隔离的后果。** MPU 关闭时所有任务、BSW 与 ISR 共享同一地址空间，
   任何越界写都会直接破坏其他任务的数据或栈；硬件不会拦截，只能靠软件约定。
2. **共享写约束。** 任务之间不通过裸全局变量传递安全相关数据：跨任务通信统一走
   OS 服务（队列 / 事件 / 信号量）与 COM/PDU 路由接口。ISR 与任务之间共享的
   收/发缓冲区由 OS 临界区（`SchM_Enter/Exit`）保护，且每个缓冲区只有一个写者
   （单生产者/单消费者）。这条约束是本偏差成立的前提，代码评审必须逐条确认。
3. **软件级端到端保护。** 对 ASIL 相关信号使用 E2E 保护（CRC + 计数器 + DataID），
   即使数据被其他分区错误改写，接收端也会判定失效并丢弃；时间维度由 WdgM 的
   监督实体与 Alive/Deadline 监控覆盖，可检出任务卡死或周期失控。
4. **内存健壮性。** 关闭 MPU 后不再有硬件栈保护，因此：生产配置禁用动态分配
   （`configSUPPORT_DYNAMIC_ALLOCATION` 仅用于 host 单元测试），任务栈在链接期
   静态分配并随 map 文件审计；`configCHECK_FOR_STACK_OVERFLOW=0` 是本偏差的
   已知弱点，需在集成阶段以栈水位测量（High Water Mark）与静态栈分析替代。
5. **残余风险（显式接受）。** MPU 关闭无法阻止野指针写他人栈或全局区；一旦发生，
   故障可能表现为多点随机失效而非局部失效，诊断覆盖依赖 Dem/DET 事件与 WdgM。
   该残余风险在安全案例（`docs/safety/SAFETY_MANUAL.md` D-FFI-001）与本文件同时
   登记，属于本版本显式接受的风险。
6. **不启用 MPU 的替代方案评估。** 评估过 FreeRTOS-MPU（Cortex-M33 ARMv8-M）端口：
   需要把 9 个任务入口改为受限任务、所有 BSW 驱动访问加系统调用包装，并重新做
   全量回归与时间分析；在缺少该改造窗口的前提下，强行启用会引入未验证的更大风险，
   故本版本选择"登记偏差 + 软件缓解"，并在到期日/触发条件下重新评估。

## 4. 关闭条件

满足任一条件即关闭本偏差并删除本登记：

- `FreeRTOSConfig.h` 中 `configENABLE_MPU` 或 `configENABLE_ARM_MPU` 置为 1，且
  MPU 隔离测试（任务越界访问应触发 MemManage）通过；
- 安全案例改为多地址空间架构（例如引入 Hypervisor / 独立安全核）。
