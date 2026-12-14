/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Mcu S32K312 vendor-driver adaptation boundary
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "Mcu_Hw.h"

/*
 * The vendored S32K312 package contains register declarations only
 * (S32K312_MC_CGM.h, S32K312_MC_ME.h, S32K312_MC_RGM.h, S32K312_PLL.h), not
 * the NXP RTD Mcu/Clock IP driver that owns clock-tree programming and reset
 * cause decoding. Those headers expose register layouts without field masks,
 * so programming them here would mean inventing hardware behaviour.
 *
 * Until the NXP driver and its adapter are supplied, every operation reports
 * failure instead of pretending to succeed.
 */
static const Mcu_Hw_CapabilitiesType Mcu_S32K312Capabilities =
{
    FALSE,
    FALSE,
    FALSE
};

Std_ReturnType Mcu_Hw_Init(const Mcu_ConfigType* ConfigPtr)
{
    (void)ConfigPtr;
    return E_NOT_OK;
}

const Mcu_Hw_CapabilitiesType* Mcu_Hw_GetCapabilities(void)
{
    return &Mcu_S32K312Capabilities;
}

Std_ReturnType Mcu_Hw_InitClock(const Mcu_ClockConfigType* ClockConfigPtr)
{
    (void)ClockConfigPtr;
    return E_NOT_OK;
}

Std_ReturnType Mcu_Hw_DistributePllClock(void)
{
    return E_NOT_OK;
}

Mcu_PllStatusType Mcu_Hw_GetPllStatus(void)
{
    return MCU_PLL_STATUS_UNDEFINED;
}

Std_ReturnType Mcu_Hw_SetMode(Mcu_ModeType Mode)
{
    (void)Mode;
    return E_NOT_OK;
}

Mcu_ResetType Mcu_Hw_GetResetReason(void)
{
    return MCU_RST_UNDEFINED;
}

Mcu_RawResetType Mcu_Hw_GetResetRawValue(void)
{
    return 0U;
}

Std_ReturnType Mcu_Hw_PerformReset(void)
{
    return E_NOT_OK;
}

Std_ReturnType Mcu_Hw_InitRamSection(const Mcu_RamSectionType* RamSectionPtr)
{
    (void)RamSectionPtr;
    return E_NOT_OK;
}
