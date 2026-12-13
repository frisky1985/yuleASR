/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : host / SIL
* Dependencies         : Adc_Hw.h, Adc_Hw_Mock.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Adc_Hw.c
 * @brief In-memory Adc hardware backend used by host unit tests and SIL.
 *
 * Each unit models an independent ADC instance: a conversion completes as soon
 * as it is started (unless the test asks for a timeout) and returns a scripted
 * raw value.  Unit/channel availability, calibration failure, trigger and
 * notification state are all observable from the test through Adc_Hw_Mock.h.
 */

#include "Adc_Hw.h"
#include "Adc_Hw_Mock.h"

#define ADC_HW_MOCK_DEFAULT_RESULT  0x0800U

typedef struct
{
    boolean              Available;
    boolean              Configured;
    boolean              CalibrationFailed;
    boolean              ConversionCompletes;
    boolean              conversionDone;
    boolean              HwTriggerEnabled;
    boolean              NotificationEnabled;
    Adc_ChannelType      LastChannel;
    Adc_ValueGroupType   Result[ADC_HW_MOCK_MAX_CHANNELS];
    boolean              ChannelAvailable[ADC_HW_MOCK_MAX_CHANNELS];
    uint32               StartCount;
    uint32               InitCount;
} Adc_Hw_MockUnitType;

static Adc_Hw_MockUnitType Adc_Hw_MockUnit[ADC_NUM_HW_UNITS];
static uint32 Adc_Hw_MockInitCount;

void Adc_Hw_MockReset(void)
{
    uint8 unit;
    uint8 ch;

    for (unit = 0U; unit < (uint8)ADC_NUM_HW_UNITS; unit++)
    {
        Adc_Hw_MockUnit[unit].Available = TRUE;
        Adc_Hw_MockUnit[unit].Configured = FALSE;
        Adc_Hw_MockUnit[unit].CalibrationFailed = FALSE;
        Adc_Hw_MockUnit[unit].ConversionCompletes = TRUE;
        Adc_Hw_MockUnit[unit].conversionDone = FALSE;
        Adc_Hw_MockUnit[unit].HwTriggerEnabled = FALSE;
        Adc_Hw_MockUnit[unit].NotificationEnabled = FALSE;
        Adc_Hw_MockUnit[unit].LastChannel = 0U;
        Adc_Hw_MockUnit[unit].StartCount = 0U;
        Adc_Hw_MockUnit[unit].InitCount = 0U;

        for (ch = 0U; ch < (uint8)ADC_HW_MOCK_MAX_CHANNELS; ch++)
        {
            Adc_Hw_MockUnit[unit].Result[ch] = ADC_HW_MOCK_DEFAULT_RESULT;
            Adc_Hw_MockUnit[unit].ChannelAvailable[ch] = TRUE;
        }
    }

    Adc_Hw_MockInitCount = 0U;
}

void Adc_Hw_MockSetHwUnitAvailable(Adc_HWUnitType HwUnit, boolean Available)
{
    if (HwUnit < ADC_NUM_HW_UNITS)
    {
        Adc_Hw_MockUnit[HwUnit].Available = Available;
    }
}

void Adc_Hw_MockSetChannelAvailable(Adc_HWUnitType HwUnit, Adc_ChannelType Channel, boolean Available)
{
    if ((HwUnit < ADC_NUM_HW_UNITS) && (Channel < ADC_HW_MOCK_MAX_CHANNELS))
    {
        Adc_Hw_MockUnit[HwUnit].ChannelAvailable[Channel] = Available;
    }
}

void Adc_Hw_MockSetCalibrationFailed(Adc_HWUnitType HwUnit, boolean Failed)
{
    if (HwUnit < ADC_NUM_HW_UNITS)
    {
        Adc_Hw_MockUnit[HwUnit].CalibrationFailed = Failed;
    }
}

void Adc_Hw_MockSetResult(Adc_HWUnitType HwUnit, Adc_ChannelType Channel, Adc_ValueGroupType Value)
{
    if ((HwUnit < ADC_NUM_HW_UNITS) && (Channel < ADC_HW_MOCK_MAX_CHANNELS))
    {
        Adc_Hw_MockUnit[HwUnit].Result[Channel] = Value;
    }
}

void Adc_Hw_MockSetConversionComplete(Adc_HWUnitType HwUnit, boolean Completes)
{
    if (HwUnit < ADC_NUM_HW_UNITS)
    {
        Adc_Hw_MockUnit[HwUnit].ConversionCompletes = Completes;
    }
}

uint32 Adc_Hw_MockGetInitCount(void)
{
    return Adc_Hw_MockInitCount;
}

uint32 Adc_Hw_MockGetHwUnitInitCount(Adc_HWUnitType HwUnit)
{
    return (HwUnit < ADC_NUM_HW_UNITS) ? Adc_Hw_MockUnit[HwUnit].InitCount : 0U;
}

boolean Adc_Hw_MockIsHwUnitConfigured(Adc_HWUnitType HwUnit)
{
    return (HwUnit < ADC_NUM_HW_UNITS) ? Adc_Hw_MockUnit[HwUnit].Configured : FALSE;
}

boolean Adc_Hw_MockIsHardwareTriggerEnabled(Adc_HWUnitType HwUnit)
{
    return (HwUnit < ADC_NUM_HW_UNITS) ? Adc_Hw_MockUnit[HwUnit].HwTriggerEnabled : FALSE;
}

boolean Adc_Hw_MockIsNotificationEnabled(Adc_HWUnitType HwUnit)
{
    return (HwUnit < ADC_NUM_HW_UNITS) ? Adc_Hw_MockUnit[HwUnit].NotificationEnabled : FALSE;
}

uint32 Adc_Hw_MockGetStartCount(Adc_HWUnitType HwUnit)
{
    return (HwUnit < ADC_NUM_HW_UNITS) ? Adc_Hw_MockUnit[HwUnit].StartCount : 0U;
}

Adc_ChannelType Adc_Hw_MockGetLastChannel(Adc_HWUnitType HwUnit)
{
    return (HwUnit < ADC_NUM_HW_UNITS) ? Adc_Hw_MockUnit[HwUnit].LastChannel : 0U;
}

void Adc_Hw_Init(void)
{
    Adc_Hw_MockInitCount++;
}

boolean Adc_Hw_IsHwUnitAvailable(Adc_HWUnitType HwUnit)
{
    if (HwUnit >= ADC_NUM_HW_UNITS)
    {
        return FALSE;
    }

    return Adc_Hw_MockUnit[HwUnit].Available;
}

boolean Adc_Hw_IsChannelAvailable(Adc_HWUnitType HwUnit, Adc_ChannelType Channel)
{
    if ((HwUnit >= ADC_NUM_HW_UNITS) || (Channel >= ADC_HW_MOCK_MAX_CHANNELS))
    {
        return FALSE;
    }

    return Adc_Hw_MockUnit[HwUnit].ChannelAvailable[Channel];
}

Std_ReturnType Adc_Hw_InitHwUnit(Adc_HWUnitType HwUnit, const Adc_HWUnitConfigType* Config)
{
    (void)Config;

    if (HwUnit >= ADC_NUM_HW_UNITS)
    {
        return E_NOT_OK;
    }

    Adc_Hw_MockUnit[HwUnit].InitCount++;
    Adc_Hw_MockUnit[HwUnit].Configured = (Adc_Hw_MockUnit[HwUnit].CalibrationFailed == FALSE) ? TRUE : FALSE;

    return (Adc_Hw_MockUnit[HwUnit].CalibrationFailed == FALSE) ? E_OK : E_NOT_OK;
}

void Adc_Hw_DeInitHwUnit(Adc_HWUnitType HwUnit)
{
    if (HwUnit >= ADC_NUM_HW_UNITS)
    {
        return;
    }

    Adc_Hw_MockUnit[HwUnit].Configured = FALSE;
    Adc_Hw_MockUnit[HwUnit].HwTriggerEnabled = FALSE;
    Adc_Hw_MockUnit[HwUnit].NotificationEnabled = FALSE;
    Adc_Hw_MockUnit[HwUnit].conversionDone = FALSE;
}

void Adc_Hw_StartConversion(Adc_HWUnitType HwUnit, Adc_ChannelType Channel)
{
    if (HwUnit >= ADC_NUM_HW_UNITS)
    {
        return;
    }

    Adc_Hw_MockUnit[HwUnit].LastChannel = Channel;
    Adc_Hw_MockUnit[HwUnit].StartCount++;
    Adc_Hw_MockUnit[HwUnit].conversionDone = Adc_Hw_MockUnit[HwUnit].ConversionCompletes;
}

boolean Adc_Hw_IsConversionComplete(Adc_HWUnitType HwUnit)
{
    if (HwUnit >= ADC_NUM_HW_UNITS)
    {
        return TRUE;
    }

    return Adc_Hw_MockUnit[HwUnit].conversionDone;
}

Adc_ValueGroupType Adc_Hw_ReadResult(Adc_HWUnitType HwUnit)
{
    Adc_ChannelType ch;

    if (HwUnit >= ADC_NUM_HW_UNITS)
    {
        return 0U;
    }

    ch = Adc_Hw_MockUnit[HwUnit].LastChannel;
    if (ch >= ADC_HW_MOCK_MAX_CHANNELS)
    {
        return 0U;
    }

    return Adc_Hw_MockUnit[HwUnit].Result[ch];
}

void Adc_Hw_StopConversion(Adc_HWUnitType HwUnit)
{
    if (HwUnit < ADC_NUM_HW_UNITS)
    {
        Adc_Hw_MockUnit[HwUnit].conversionDone = FALSE;
    }
}

void Adc_Hw_SetHardwareTrigger(Adc_HWUnitType HwUnit, boolean Enable)
{
    if (HwUnit < ADC_NUM_HW_UNITS)
    {
        Adc_Hw_MockUnit[HwUnit].HwTriggerEnabled = Enable;
    }
}

void Adc_Hw_EnableNotification(Adc_HWUnitType HwUnit, boolean Enable)
{
    if (HwUnit < ADC_NUM_HW_UNITS)
    {
        Adc_Hw_MockUnit[HwUnit].NotificationEnabled = Enable;
    }
}
