/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP S32K312
* Dependencies         : Adc_Hw.h, S32K312.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Adc_Hw.c
 * @brief Adc hardware backend for NXP S32K312 (SAR ADC).
 *
 * This file is the only place in the Adc module that knows about ADC
 * registers.  Adding a chip means adding a sibling directory with another
 * implementation of Adc_Hw.h; Adc.c is never touched.
 *
 * Mapping notes:
 *  - S32K312 exposes two ADC instances (ADC0/ADC1) at a 0x1000 stride; logical
 *    hardware units 0 and 1 map 1:1.  Any other unit reports "not available".
 *  - Logical channels 0..15 are converted on the A side (SC1_A / R_A).  The B
 *    side (SC1_B / R_B) is reserved for differential/precision channels and is
 *    not reachable through the current pre-compile channel set.
 *  - Conversion is software triggered (SC2[ADTRG] = 0) and polled by the
 *    generic layer through SC1_A[COCO]; the backend never waits.
 *  - Clock gating is owned by the Mcu/PCC configuration.
 */

#include "Adc_Hw.h"
#include "S32K312.h"

#define ADC_HW_SUPPORTED_UNITS      2U
#define ADC_HW_SUPPORTED_CHANNELS   16U
#define ADC_HW_CAL_TIMEOUT          100000U
#define ADC_HW_ADCH_DISABLE         (0x1FU)

/**
 * @brief Maps a logical hardware unit onto its ADC instance base address.
 * @param[in] HwUnit Logical AUTOSAR hardware unit
 * @return Base address, or 0 when the unit is not routed
 */
static uint32 Adc_Hw_GetBase(Adc_HWUnitType HwUnit)
{
    uint32 base;

    switch (HwUnit)
    {
        case 0U: base = S32K312_ADC0_BASE; break;
        case 1U: base = S32K312_ADC1_BASE; break;
        default: base = 0U;                break;
    }

    return base;
}

/**
 * @brief Translates an AUTOSAR resolution into the CFG1[MODE] field.
 * @param[in] Resolution Requested resolution
 * @return CFG1 value fragment (already shifted)
 */
static uint32 Adc_Hw_ResolutionField(Adc_ResolutionType Resolution)
{
    uint32 field;

    switch (Resolution)
    {
        case ADC_RESOLUTION_10BIT: field = (0x02U << 2); break;
        case ADC_RESOLUTION_12BIT: field = (0x01U << 2); break;
        case ADC_RESOLUTION_8BIT:
        case ADC_RESOLUTION_6BIT:
        default:                   field = (0x00U << 2); break;
    }

    return field;
}

void Adc_Hw_Init(void)
{
    /* ADC clock gating is configured by the Mcu/PCC driver. */
}

boolean Adc_Hw_IsHwUnitAvailable(Adc_HWUnitType HwUnit)
{
    return (HwUnit < ADC_HW_SUPPORTED_UNITS) ? TRUE : FALSE;
}

boolean Adc_Hw_IsChannelAvailable(Adc_HWUnitType HwUnit, Adc_ChannelType Channel)
{
    return ((HwUnit < ADC_HW_SUPPORTED_UNITS) &&
            (Channel < ADC_HW_SUPPORTED_CHANNELS)) ? TRUE : FALSE;
}

Std_ReturnType Adc_Hw_InitHwUnit(Adc_HWUnitType HwUnit, const Adc_HWUnitConfigType* Config)
{
    uint32 base = Adc_Hw_GetBase(HwUnit);
    uint32 cfg1;
    uint32 timeout;
    Std_ReturnType result = E_OK;

    if (base == 0U)
    {
        return E_NOT_OK;
    }

    /* CFG1: bus clock, resolution, divide-by-2, short sample window. */
    cfg1 = ADC_CFG1_ADICLK_BUSCLK |
           Adc_Hw_ResolutionField(Config->DefaultResolution) |
           ADC_CFG1_ADIV_DIV2;
    REG_WRITE32(base + ADC_CFG1_OFF, cfg1);

    /* SC2: software trigger, no compare function, no DMA. */
    REG_WRITE32(base + ADC_SC2_OFF, 0U);

    /* Start calibration and wait for it to finish. */
    REG_WRITE32(base + ADC_SC3_OFF, ADC_SC3_CAL);
    timeout = ADC_HW_CAL_TIMEOUT;
    while (((REG_READ32(base + ADC_SC2_OFF) & ADC_SC2_ADACT) != 0U) && (timeout > 0U))
    {
        timeout--;
    }

    if (timeout == 0U)
    {
        result = E_NOT_OK;
    }
    else if ((REG_READ32(base + ADC_SC3_OFF) & ADC_SC3_CALF) != 0U)
    {
        /* CALF reports a failed calibration; clear it before reporting. */
        REG_WRITE32(base + ADC_SC3_OFF, ADC_SC3_CALF);
        result = E_NOT_OK;
    }
    else
    {
        /* Calibration succeeded; keep one-shot (ADCO = 0) mode. */
        REG_WRITE32(base + ADC_SC3_OFF, 0U);
    }

    return result;
}

void Adc_Hw_DeInitHwUnit(Adc_HWUnitType HwUnit)
{
    uint32 base = Adc_Hw_GetBase(HwUnit);

    if (base == 0U)
    {
        return;
    }

    REG_WRITE32(base + ADC_SC1_A_OFF, ADC_HW_ADCH_DISABLE);
    REG_WRITE32(base + ADC_SC3_OFF, 0U);
    REG_WRITE32(base + ADC_SC2_OFF, 0U);
    REG_WRITE32(base + ADC_CFG1_OFF, 0U);
}

void Adc_Hw_StartConversion(Adc_HWUnitType HwUnit, Adc_ChannelType Channel)
{
    uint32 base = Adc_Hw_GetBase(HwUnit);

    if (base == 0U)
    {
        return;
    }

    /* Writing SC1_A selects the channel and starts a single conversion. */
    REG_WRITE32(base + ADC_SC1_A_OFF, (uint32)Channel & ADC_SC1_ADCH_MASK);
}

boolean Adc_Hw_IsConversionComplete(Adc_HWUnitType HwUnit)
{
    uint32 base = Adc_Hw_GetBase(HwUnit);

    if (base == 0U)
    {
        /* Unmapped unit: never leave the generic timeout loop spinning. */
        return TRUE;
    }

    return ((REG_READ32(base + ADC_SC1_A_OFF) & ADC_SC1_COCO) != 0U) ? TRUE : FALSE;
}

Adc_ValueGroupType Adc_Hw_ReadResult(Adc_HWUnitType HwUnit)
{
    uint32 base = Adc_Hw_GetBase(HwUnit);

    if (base == 0U)
    {
        return 0U;
    }

    return (Adc_ValueGroupType)(REG_READ32(base + ADC_R_A_OFF) & ADC_R_D_MASK);
}

void Adc_Hw_StopConversion(Adc_HWUnitType HwUnit)
{
    uint32 base = Adc_Hw_GetBase(HwUnit);

    if (base == 0U)
    {
        return;
    }

    /* ADCH = 0x1F disables the channel on this ADC family. */
    REG_WRITE32(base + ADC_SC1_A_OFF, ADC_HW_ADCH_DISABLE);
}

void Adc_Hw_SetHardwareTrigger(Adc_HWUnitType HwUnit, boolean Enable)
{
    uint32 base = Adc_Hw_GetBase(HwUnit);
    uint32 sc2;

    if (base == 0U)
    {
        return;
    }

    sc2 = REG_READ32(base + ADC_SC2_OFF) & (uint32)~ADC_SC2_ADTRG;
    if (Enable != FALSE)
    {
        sc2 |= ADC_SC2_ADTRG;
    }
    REG_WRITE32(base + ADC_SC2_OFF, sc2);
}

void Adc_Hw_EnableNotification(Adc_HWUnitType HwUnit, boolean Enable)
{
    uint32 base = Adc_Hw_GetBase(HwUnit);
    uint32 sc1;

    if (base == 0U)
    {
        return;
    }

    sc1 = REG_READ32(base + ADC_SC1_A_OFF);
    if (Enable != FALSE)
    {
        sc1 |= ADC_SC1_AIEN;
    }
    else
    {
        sc1 &= (uint32)~ADC_SC1_AIEN;
    }
    REG_WRITE32(base + ADC_SC1_A_OFF, sc1);
}
