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
/* @req SWS_Pwm_00001 @req SWS_Pwm_00002 @req SWS_Pwm_00003 */

/**
 * @file Ecuc_Pwm_PBcfg.c
 * @brief Pwm 配置实例（PB 变体）
 *
 * 由 yuleASR Configurator 依据 config/contracts/Pwm.contract.json 生成，请勿手改。
 *
 * 变体边界（T3.1 元模型）：Pwm 模块变体为 post-build，故通道表与 API 开关全部
 * 落在本文件；pre-compile 宏仍由 Pwm_Cfg.h 承载，两者互不重复。
 *
 * 独立性：刻意只依赖 <stdint.h>，不使用 Std_Types.h/Pwm.h 的类型别名，使生成物
 * 可脱离目标 include 路径独立编译（配置实例本身的自洽性门禁）。
 */

/*==================================================================================================
*                                             INCLUDES
==================================================================================================*/
#include <stdint.h>

/*==================================================================================================
*                                    CONFIGURATION TYPES
==================================================================================================*/
/** 通道配置（字段顺序 = 契约 pwm_channel.parameters） */
typedef struct
{
    uint8_t  ChannelId;
    uint32_t BaseAddress;
    uint8_t  ChannelClass;
    uint32_t DefaultPeriod;
    uint16_t DefaultDutyCycle;
    uint8_t  IdleState;
    uint8_t  Polarity;
    uint8_t  ClockSource;
    uint32_t ClockPrescaler;
    uint8_t  NotificationSupported;
} Ecuc_Pwm_ChannelConfigType;

/** PB 配置聚合：通道表入口、通道数与模块级 PB 开关 */
typedef struct
{
    const Ecuc_Pwm_ChannelConfigType *Channels;
    uint8_t  NumChannels;
    uint32_t ClockFrequencyHz;
    uint8_t  DevErrorDetect;
    uint8_t  VersionInfoApi;
    uint8_t  DeInitApi;
    uint8_t  SetDutyCycleApi;
    uint8_t  SetPeriodAndDutyApi;
    uint8_t  SetOutputToIdleApi;
    uint8_t  GetOutputStateApi;
    uint8_t  NotificationSupported;
    uint8_t  PowerStateSupported;
} Ecuc_Pwm_PBcfgType;

/*==================================================================================================
*                                    EXTERN DECLARATIONS
==================================================================================================*/
/* MISRA C:2012 Rule 8.4：外部链接对象必须先声明后定义。 */
extern const Ecuc_Pwm_ChannelConfigType Ecuc_Pwm_PBcfg_Channels[];
extern const Ecuc_Pwm_PBcfgType Ecuc_Pwm_PBcfg;

/*==================================================================================================
*                                    CONFIGURATION INSTANCES
==================================================================================================*/
/** 通道实例（配置实例数 1，上限见 PWM_NUM_CHANNELS） */
const Ecuc_Pwm_ChannelConfigType Ecuc_Pwm_PBcfg_Channels[1] =
{
    {
        .ChannelId           = 0U,
        .BaseAddress         = 0x40008000U,
        .ChannelClass        = 0U,
        .DefaultPeriod       = 1000U,
        .DefaultDutyCycle    = 500U,
        .IdleState           = 0U,
        .Polarity            = 0U,
        .ClockSource         = 0U,
        .ClockPrescaler      = 1U,
        .NotificationSupported = 0U
    }
};

/** PB 配置聚合实例 */
const Ecuc_Pwm_PBcfgType Ecuc_Pwm_PBcfg =
{
    .Channels              = Ecuc_Pwm_PBcfg_Channels,
    .NumChannels           = 1U,
    .ClockFrequencyHz      = 24000000U,
    .DevErrorDetect        = 1U,
    .VersionInfoApi        = 1U,
    .DeInitApi             = 1U,
    .SetDutyCycleApi       = 1U,
    .SetPeriodAndDutyApi   = 1U,
    .SetOutputToIdleApi    = 1U,
    .GetOutputStateApi     = 1U,
    .NotificationSupported = 1U,
    .PowerStateSupported   = 0U
};

/*==================[end of file]===========================================*/
