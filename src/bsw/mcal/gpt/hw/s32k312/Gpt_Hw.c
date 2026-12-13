/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP S32K312
* Dependencies         : Gpt_Hw.h, S32K312.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Gpt_Hw.c
 * @brief Gpt hardware backend for NXP S32K312 (PIT timers).
 *
 * This file is the only place in the Gpt module that knows about PIT
 * registers.  Adding a chip means adding a sibling directory with another
 * implementation of Gpt_Hw.h; Gpt.c is never touched.
 *
 * Mapping notes:
 *  - S32K312 exposes four PIT channels; logical channels 0..3 map 1:1 onto
 *    PIT0..PIT3 and channels 4..7 report "not available", so a mismatched
 *    configuration is rejected with GPT_E_PARAM_CONFIG instead of silently
 *    programming the wrong timer.
 *  - The PIT has no per-channel prescaler.  The configured prescaler is
 *    therefore applied by scaling the load value (load = ticks << shift) and
 *    scaling the read-back counter (ticks = elapsed >> shift), which keeps the
 *    AUTOSAR tick semantics intact.
 *  - PIT channels are one-shot by hardware.  A continuous channel must be
 *    re-armed from its notification handler; Gpt_ChannelModeType is not
 *    programmable here.
 *  - The PIT has no free-running counter.  Gpt_Hw_GetPredefTimerValue()
 *    derives its value from channel 0, so configurations that use predefined
 *    timers must reserve channel 0 for that purpose.
 */

#include "Gpt_Hw.h"
#include "S32K312.h"

#define GPT_HW_PIT_CHANNELS        4U
#define GPT_HW_ALL_ONES            0xFFFFFFFFUL

/* Prescaler shift per channel, captured in Gpt_Hw_ConfigureChannel().  The
 * hardware cannot report it back, so the backend keeps it. */
static uint8 Gpt_Hw_PrescalerShift[GPT_HW_PIT_CHANNELS];

/**
 * @brief Maps a logical channel onto a PIT channel index.
 * @param[in] Channel Logical AUTOSAR channel
 * @return PIT channel index, or GPT_HW_PIT_CHANNELS when unmapped
 */
static uint8 Gpt_Hw_PitIndex(Gpt_ChannelType Channel)
{
    return (Channel < (Gpt_ChannelType)GPT_HW_PIT_CHANNELS) ? (uint8)Channel
                                                            : (uint8)GPT_HW_PIT_CHANNELS;
}

/**
 * @brief Converts prescaled ticks into a PIT load value without overflowing.
 * @param[in] Value Tick count
 * @param[in] Shift log2 of the prescaler
 * @return Raw PIT load value
 */
static uint32 Gpt_Hw_LoadValue(Gpt_ValueType Value, uint8 Shift)
{
    uint32 load;

    if (Shift == 0U)
    {
        load = Value;
    }
    else if (Value > (Gpt_ValueType)(GPT_HW_ALL_ONES >> Shift))
    {
        load = GPT_HW_ALL_ONES >> Shift;
    }
    else
    {
        load = Value << Shift;
    }

    return load;
}

void Gpt_Hw_Init(void)
{
    /* Clear MDIS (module disabled) and FRZ (freeze) so all channels run. */
    REG_WRITE32(S32K312_PIT_BASE + PIT_MCR_OFF, 0U);
}

boolean Gpt_Hw_IsChannelAvailable(Gpt_ChannelType Channel)
{
    return (Gpt_Hw_PitIndex(Channel) < GPT_HW_PIT_CHANNELS) ? TRUE : FALSE;
}

void Gpt_Hw_ConfigureChannel(Gpt_ChannelType Channel, const Gpt_ChannelConfigType* Config)
{
    uint8 pit = Gpt_Hw_PitIndex(Channel);
    uint8 shift = (uint8)Config->ClockPrescaler;

    if (pit >= GPT_HW_PIT_CHANNELS)
    {
        return;
    }

    /* Stop the channel before touching its load value. */
    REG_WRITE32(S32K312_PIT_BASE + PIT_TCTRL_OFF(pit), 0U);
    REG_WRITE32(S32K312_PIT_BASE + PIT_LDVAL_OFF(pit), 0U);
    REG_WRITE32(S32K312_PIT_BASE + PIT_TFLG_OFF(pit), PIT_TFLG_TIF);

    Gpt_Hw_PrescalerShift[pit] = shift;
}

void Gpt_Hw_StartTimer(Gpt_ChannelType Channel, Gpt_ValueType Value, boolean NotificationEnabled)
{
    uint8 pit = Gpt_Hw_PitIndex(Channel);
    uint32 tctrl;

    if (pit >= GPT_HW_PIT_CHANNELS)
    {
        return;
    }

    /* A running PIT ignores LDVAL writes: stop, reload, then restart. */
    REG_WRITE32(S32K312_PIT_BASE + PIT_TCTRL_OFF(pit), 0U);
    REG_WRITE32(S32K312_PIT_BASE + PIT_LDVAL_OFF(pit),
                Gpt_Hw_LoadValue(Value, Gpt_Hw_PrescalerShift[pit]));
    REG_WRITE32(S32K312_PIT_BASE + PIT_TFLG_OFF(pit), PIT_TFLG_TIF);

    tctrl = PIT_TCTRL_TEN;
    if (NotificationEnabled != FALSE)
    {
        tctrl |= PIT_TCTRL_TIE;
    }
    REG_WRITE32(S32K312_PIT_BASE + PIT_TCTRL_OFF(pit), tctrl);
}

void Gpt_Hw_StopTimer(Gpt_ChannelType Channel)
{
    uint8 pit = Gpt_Hw_PitIndex(Channel);

    if (pit >= GPT_HW_PIT_CHANNELS)
    {
        return;
    }

    REG_WRITE32(S32K312_PIT_BASE + PIT_TCTRL_OFF(pit), 0U);
    REG_WRITE32(S32K312_PIT_BASE + PIT_TFLG_OFF(pit), PIT_TFLG_TIF);
}

void Gpt_Hw_SetNotification(Gpt_ChannelType Channel, boolean Enable)
{
    uint8 pit = Gpt_Hw_PitIndex(Channel);
    uint32 tctrl;

    if (pit >= GPT_HW_PIT_CHANNELS)
    {
        return;
    }

    tctrl = REG_READ32(S32K312_PIT_BASE + PIT_TCTRL_OFF(pit));
    if (Enable != FALSE)
    {
        tctrl |= PIT_TCTRL_TIE;
    }
    else
    {
        tctrl &= ~PIT_TCTRL_TIE;
    }
    REG_WRITE32(S32K312_PIT_BASE + PIT_TCTRL_OFF(pit), tctrl);
}

Gpt_ValueType Gpt_Hw_GetCounter(Gpt_ChannelType Channel)
{
    uint8 pit = Gpt_Hw_PitIndex(Channel);
    uint32 load;
    uint32 current;

    if (pit >= GPT_HW_PIT_CHANNELS)
    {
        return 0U;
    }

    load = REG_READ32(S32K312_PIT_BASE + PIT_LDVAL_OFF(pit));
    current = REG_READ32(S32K312_PIT_BASE + PIT_CVAL_OFF(pit));

    if (current > load)
    {
        return 0U;
    }

    /* Down-counter: elapsed = load - current, back in prescaled ticks. */
    return (Gpt_ValueType)((load - current) >> Gpt_Hw_PrescalerShift[pit]);
}

Gpt_ValueType Gpt_Hw_GetPredefTimerValue(void)
{
    return Gpt_Hw_GetCounter((Gpt_ChannelType)0U);
}

void Gpt_Hw_DeInitChannel(Gpt_ChannelType Channel)
{
    uint8 pit = Gpt_Hw_PitIndex(Channel);

    if (pit >= GPT_HW_PIT_CHANNELS)
    {
        return;
    }

    REG_WRITE32(S32K312_PIT_BASE + PIT_TCTRL_OFF(pit), 0U);
    REG_WRITE32(S32K312_PIT_BASE + PIT_LDVAL_OFF(pit), 0U);
    REG_WRITE32(S32K312_PIT_BASE + PIT_TFLG_OFF(pit), PIT_TFLG_TIF);
    Gpt_Hw_PrescalerShift[pit] = 0U;
}
