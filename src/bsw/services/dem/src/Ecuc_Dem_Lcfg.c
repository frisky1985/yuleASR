/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP i.MX8M Mini
* Dependencies         : ...
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/
/* @req SWS_Dem_00001 @req SWS_Dem_00002 @req SWS_Dem_00003 */

/**
 * @file Ecuc_Dem_Lcfg.c
 * @brief Dem 配置实例（link-time 变体）
 *
 * 由 yuleASR Configurator 依据 config/contracts/Dem.contract.json 生成，请勿手改。
 *
 * 变体边界（T3.1 元模型）：本文件只承载 link-time 可配置量——事件、DTC、冻结帧、
 * 指示器、操作循环的容器实例；模块级 PB 变体参数（NvM 块号、存储开关等）不属于
 * 本文件，由手写头 Dem_Pbcfg.h 与 Dem_Pbcfg.c 承担。
 *
 * 独立性：刻意只依赖 <stdint.h>，不使用 Std_Types.h/Cfg.h 的宏，使生成物可脱离
 * 目标 include 路径独立编译（配置实例本身的自洽性门禁）。
 */

/*==================================================================================================
*                                             INCLUDES
==================================================================================================*/
#include <stdint.h>

/*==================================================================================================
*                                    CONFIGURATION TYPES
==================================================================================================*/
/** 事件配置（字段顺序 = 契约 dem_event.parameters，引用取末段实例索引） */
typedef struct
{
    uint16_t EventId;
    uint8_t  Priority;
    uint8_t  DebounceAlgorithm;
    int8_t   FailedThreshold;
    int8_t   PassedThreshold;
    uint8_t  AgingAllowed;
    uint8_t  AgingThreshold;
    uint16_t OperationCycleIndex;
    uint16_t DtcIndex;
    uint16_t FreezeFrameIndex;
} Ecuc_Dem_EventType;

/** DTC 配置 */
typedef struct
{
    uint32_t DtcNumber;
    uint8_t  Priority;
    uint8_t  FunctionalUnit;
    uint8_t  Severity;
    uint8_t  ImmediateNvStorage;
} Ecuc_Dem_DtcType;

/** 冻结帧记录配置 */
typedef struct
{
    uint8_t  RecordNumber;
    uint8_t  MaxDids;
    uint16_t MaxSize;
} Ecuc_Dem_FreezeFrameType;

/** 指示器配置 */
typedef struct
{
    const char *Name;
    uint8_t     Id;
} Ecuc_Dem_IndicatorType;

/** 操作循环标识配置 */
typedef struct
{
    const char *Name;
    uint8_t     Id;
} Ecuc_Dem_OperationCycleIdType;

/** 操作循环配置 */
typedef struct
{
    uint8_t CycleId;
    uint8_t CycleType;
    uint8_t Autostart;
} Ecuc_Dem_OperationCycleType;

/** link-time 配置聚合：数量与各实例表入口 */
typedef struct
{
    uint16_t NumEvents;
    uint16_t NumDtcs;
    uint16_t NumFreezeFrames;
    uint16_t NumIndicators;
    uint16_t NumOperationCycles;
    const Ecuc_Dem_EventType             *Events;
    const Ecuc_Dem_DtcType               *Dtcs;
    const Ecuc_Dem_FreezeFrameType       *FreezeFrames;
    const Ecuc_Dem_IndicatorType         *Indicators;
    const Ecuc_Dem_OperationCycleIdType  *OperationCycles;
    const Ecuc_Dem_OperationCycleType    *CycleDefinitions;
} Ecuc_Dem_LcfgType;

/*==================================================================================================
*                                    EXTERN DECLARATIONS
==================================================================================================*/
/* MISRA C:2012 Rule 8.4：外部链接对象必须先声明后定义，否则视为"定义了但无声明"。
   数组用不完整类型声明，避免与下方定义里的实例数表达式重复维护。 */
extern const Ecuc_Dem_EventType Ecuc_Dem_Lcfg_Events[];
extern const Ecuc_Dem_DtcType Ecuc_Dem_Lcfg_Dtcs[];
extern const Ecuc_Dem_FreezeFrameType Ecuc_Dem_Lcfg_FreezeFrames[];
extern const Ecuc_Dem_IndicatorType Ecuc_Dem_Lcfg_Indicators[];
extern const Ecuc_Dem_OperationCycleIdType Ecuc_Dem_Lcfg_OperationCycles[];
extern const Ecuc_Dem_OperationCycleType Ecuc_Dem_Lcfg_CycleDefinitions[];
extern const Ecuc_Dem_LcfgType Ecuc_Dem_Lcfg;

/*==================================================================================================
*                                    CONFIGURATION INSTANCES
==================================================================================================*/
/** 事件实例（配置实例数 2，上限见 DEM_NUM_EVENTS） */
const Ecuc_Dem_EventType Ecuc_Dem_Lcfg_Events[2] =
{
    {
        .EventId            = 1U,
        .Priority           = 1U,
        .DebounceAlgorithm  = 0U,
        .FailedThreshold    = 127,
        .PassedThreshold    = -128,
        .AgingAllowed       = 1U,
        .AgingThreshold     = 40U,
        .OperationCycleIndex = 0U,
        .DtcIndex           = 0U,
        .FreezeFrameIndex   = 0U
    },
    {
        .EventId            = 2U,
        .Priority           = 2U,
        .DebounceAlgorithm  = 1U,
        .FailedThreshold    = 100,
        .PassedThreshold    = 100,
        .AgingAllowed       = 1U,
        .AgingThreshold     = 40U,
        .OperationCycleIndex = 0U,
        .DtcIndex           = 1U,
        .FreezeFrameIndex   = 0U
    }
};

/** DTC 实例（配置实例数 2，上限见 DEM_NUM_DTCS） */
const Ecuc_Dem_DtcType Ecuc_Dem_Lcfg_Dtcs[2] =
{
    {
        .DtcNumber          = 1U,
        .Priority           = 1U,
        .FunctionalUnit     = 0U,
        .Severity           = 2U,
        .ImmediateNvStorage = 1U
    },
    {
        .DtcNumber          = 2U,
        .Priority           = 2U,
        .FunctionalUnit     = 0U,
        .Severity           = 1U,
        .ImmediateNvStorage = 0U
    }
};

/** 冻结帧记录实例（配置实例数 1） */
const Ecuc_Dem_FreezeFrameType Ecuc_Dem_Lcfg_FreezeFrames[1] =
{
    {
        .RecordNumber = 0U,
        .MaxDids      = 16U,
        .MaxSize      = 256U
    }
};

/** 指示器实例（配置实例数 8） */
const Ecuc_Dem_IndicatorType Ecuc_Dem_Lcfg_Indicators[8] =
{
    {
        .Name = "MIL",
        .Id   = 0U
    },
    {
        .Name = "SVS",
        .Id   = 1U
    },
    {
        .Name = "AWLS",
        .Id   = 2U
    },
    {
        .Name = "PL",
        .Id   = 3U
    },
    {
        .Name = "SBL",
        .Id   = 4U
    },
    {
        .Name = "AWLS2",
        .Id   = 5U
    },
    {
        .Name = "RSL",
        .Id   = 6U
    },
    {
        .Name = "ESL",
        .Id   = 7U
    }
};

/** 操作循环标识实例（配置实例数 5） */
const Ecuc_Dem_OperationCycleIdType Ecuc_Dem_Lcfg_OperationCycles[5] =
{
    {
        .Name = "POWER",
        .Id   = 0U
    },
    {
        .Name = "IGNITION",
        .Id   = 1U
    },
    {
        .Name = "WARMUP",
        .Id   = 2U
    },
    {
        .Name = "OBD_DCY",
        .Id   = 3U
    },
    {
        .Name = "OTHER",
        .Id   = 4U
    }
};

/** 操作循环定义实例（配置实例数 1） */
const Ecuc_Dem_OperationCycleType Ecuc_Dem_Lcfg_CycleDefinitions[1] =
{
    {
        .CycleId   = 0U,
        .CycleType = 0U,
        .Autostart = 1U
    }
};

/** link-time 配置聚合实例 */
const Ecuc_Dem_LcfgType Ecuc_Dem_Lcfg =
{
    .NumEvents          = 2U,
    .NumDtcs            = 2U,
    .NumFreezeFrames    = 1U,
    .NumIndicators      = 8U,
    .NumOperationCycles = 5U,
    .Events             = Ecuc_Dem_Lcfg_Events,
    .Dtcs               = Ecuc_Dem_Lcfg_Dtcs,
    .FreezeFrames       = Ecuc_Dem_Lcfg_FreezeFrames,
    .Indicators         = Ecuc_Dem_Lcfg_Indicators,
    .OperationCycles    = Ecuc_Dem_Lcfg_OperationCycles,
    .CycleDefinitions   = Ecuc_Dem_Lcfg_CycleDefinitions
};

/*==================[end of file]===========================================*/
