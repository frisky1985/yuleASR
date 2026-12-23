/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP i.MX8M Mini
* Dependencies         : Mcu
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/
/* @req SWS_Can_00001 @req SWS_Can_00002 @req SWS_Can_00003 */

/**
 * @file Can_Lcfg.c
 * @brief CAN Link-Time Configuration
 */

#include "Can.h"
#include "Can_Cfg.h"

/* Baudrate Configurations */

static const Can_BaudrateConfigType Can_BaudrateConfig_0[1] = {
    {
        .BaudRate = 500000U,
        .PropSeg = 2U,
        .PhaseSeg1 = 6U,
        .PhaseSeg2 = 3U,
        .SyncJumpWidth = 1U,
        .Prescaler = 1U
    }
};

static const Can_BaudrateConfigType Can_BaudrateConfig_1[1] = {
    {
        .BaudRate = 500000U,
        .PropSeg = 2U,
        .PhaseSeg1 = 6U,
        .PhaseSeg2 = 3U,
        .SyncJumpWidth = 1U,
        .Prescaler = 1U
    }
};


/* Controller Configurations */
static const Can_ControllerConfigType Can_Controllers[2] = {
    {
        .ControllerId = 0U,
        .BaseAddress = 0U,
        .BaudrateConfigs = Can_BaudrateConfig_0,
        .NumBaudrateConfigs = 1U,
        .HardwareObjects = NULL_PTR,
        .NumHardwareObjects = 0U,
        .RxProcessing = 1U,
        .TxProcessing = 1U,
        .BusOffProcessing = FALSE,
        .WakeupProcessing = FALSE,
        .WakeupSupport = FALSE,
        .DefaultBaudrateIndex = 0U
    },
    {
        .ControllerId = 1U,
        .BaseAddress = 0U,
        .BaudrateConfigs = Can_BaudrateConfig_1,
        .NumBaudrateConfigs = 1U,
        .HardwareObjects = NULL_PTR,
        .NumHardwareObjects = 0U,
        .RxProcessing = 1U,
        .TxProcessing = 1U,
        .BusOffProcessing = FALSE,
        .WakeupProcessing = FALSE,
        .WakeupSupport = FALSE,
        .DefaultBaudrateIndex = 0U
    }
};

/* Configuration */
const Can_ConfigType Can_Config = {
    .Controllers = Can_Controllers,
    .NumControllers = 2U,
    .DevErrorDetect = TRUE,
    .VersionInfoApi = TRUE
};
