/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP S32K312
* Dependencies         : Pwm_Hw.h, S32K312.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Pwm_Hw.c
 * @brief Pwm hardware backend for NXP S32K312 (FTM).
 *
 * This file is the only place in the Pwm module that knows about FTM
 * registers.  Adding a chip means adding a sibling directory with another
 * implementation of Pwm_Hw.h; Pwm.c is never touched.
 *
 * Mapping notes:
 *  - Logical channel 0..7 maps onto FTM0..FTM3 hardware channel 0/1:
 *    instance = Channel % 4, hardware channel = Channel / 4.  This keeps the
 *    historical channel-0-of-each-FTM layout for channels 0..3 and extends it
 *    to channels 4..7 without leaving any configured channel unmapped.
 *  - All channels of one FTM instance share the period register, so a
 *    Pwm_SetPeriodAndDuty() on channel N also changes the period seen by the
 *    channel N+4 that shares its instance.  Configuration should not mix
 *    independent periods within one instance.
 *  - Clock gating is owned by the Mcu/PCC configuration; Pwm_Hw_Init() has
 *    nothing to program.
 *  - Notification is routed through the FTM overflow interrupt (SC[TOIE]),
 *    which is the only interrupt control the S32K312 platform header models.
 *    Per-edge channel interrupts are handled by the platform ISR glue.
 */

#include "Pwm_Hw.h"
#include "S32K312.h"

#define PWM_HW_SUPPORTED_CHANNELS   8U
#define PWM_HW_INSTANCES            4U
#define PWM_HW_PRESCALER_MASK       7U

/**
 * @brief Maps a logical channel onto its FTM instance base address.
 * @param[in] Channel Logical AUTOSAR channel
 * @return Instance base address (0 when the channel is unmapped)
 */
static uint32 Pwm_Hw_GetInstanceBase(Pwm_ChannelType Channel)
{
    uint32 base;

    switch ((uint8)(Channel % PWM_HW_INSTANCES))
    {
        case 0U: base = S32K312_FTM0_BASE; break;
        case 1U: base = S32K312_FTM1_BASE; break;
        case 2U: base = S32K312_FTM2_BASE; break;
        case 3U: base = S32K312_FTM3_BASE; break;
        default: base = 0U;               break;
    }

    return base;
}

/**
 * @brief Hardware channel index inside the selected FTM instance.
 * @param[in] Channel Logical AUTOSAR channel
 * @return FTM channel index
 */
static uint8 Pwm_Hw_GetChannelIndex(Pwm_ChannelType Channel)
{
    return (uint8)(Channel / PWM_HW_INSTANCES);
}

void Pwm_Hw_Init(void)
{
    /* FTM clock gating is configured by the Mcu/PCC driver. */
}

boolean Pwm_Hw_IsChannelAvailable(Pwm_ChannelType Channel)
{
    return (Channel < (Pwm_ChannelType)PWM_HW_SUPPORTED_CHANNELS) ? TRUE : FALSE;
}

void Pwm_Hw_ConfigureChannel(Pwm_ChannelType Channel, const Pwm_ChannelConfigType* Config)
{
    uint32 base = Pwm_Hw_GetInstanceBase(Channel);
    uint8 hwChannel = Pwm_Hw_GetChannelIndex(Channel);
    uint32 outMask;
    uint32 sample;
    uint32 scValue;

    if (base == 0U)
    {
        return;
    }

    /* Stop the counter while the period registers are rewritten. */
    REG_WRITE32(base + FTM_SC_OFF, 0U);
    REG_WRITE32(base + FTM_MODE_OFF, FTM_MODE_FTMEN | FTM_MODE_WPDIS | FTM_MODE_INIT);
    REG_WRITE32(base + FTM_CNTIN_OFF, 0U);
    REG_WRITE32(base + FTM_MOD_OFF, Config->DefaultPeriod);
    REG_WRITE32(base + FTM_CNT_OFF, 0U);
    REG_WRITE32(base + FTM_POL_OFF, 0U); /* active-high output */

    outMask = REG_READ32(base + FTM_OUTMASK_OFF);
    outMask &= (uint32)~(1UL << hwChannel);
    REG_WRITE32(base + FTM_OUTMASK_OFF, outMask);

    sample = ((uint32)Config->DefaultDutyCycle * Config->DefaultPeriod) /
             (uint32)PWM_DUTY_CYCLE_RESOLUTION;
    REG_WRITE32(base + FTM_CV_OFF(hwChannel), sample);

    scValue = ((Config->ClockPrescaler & PWM_HW_PRESCALER_MASK) << FTM_SC_PS_SHIFT) |
              FTM_SC_CLKS_SYSTEM;
    REG_WRITE32(base + FTM_SC_OFF, scValue);
}

void Pwm_Hw_SetPeriod(Pwm_ChannelType Channel, Pwm_PeriodType Period)
{
    uint32 base = Pwm_Hw_GetInstanceBase(Channel);

    if (base == 0U)
    {
        return;
    }

    REG_WRITE32(base + FTM_MOD_OFF, (uint32)Period);
}

Pwm_PeriodType Pwm_Hw_GetPeriod(Pwm_ChannelType Channel)
{
    uint32 base = Pwm_Hw_GetInstanceBase(Channel);

    if (base == 0U)
    {
        return 0U;
    }

    return (Pwm_PeriodType)REG_READ32(base + FTM_MOD_OFF);
}

void Pwm_Hw_SetSample(Pwm_ChannelType Channel, uint32 Sample)
{
    uint32 base = Pwm_Hw_GetInstanceBase(Channel);

    if (base == 0U)
    {
        return;
    }

    REG_WRITE32(base + FTM_CV_OFF(Pwm_Hw_GetChannelIndex(Channel)), Sample);
}

Pwm_OutputStateType Pwm_Hw_GetOutputState(Pwm_ChannelType Channel)
{
    uint32 base = Pwm_Hw_GetInstanceBase(Channel);
    uint32 counter;
    uint32 sample;

    if (base == 0U)
    {
        return PWM_LOW;
    }

    counter = REG_READ32(base + FTM_CNT_OFF);
    sample = REG_READ32(base + FTM_CV_OFF(Pwm_Hw_GetChannelIndex(Channel)));

    return (counter < sample) ? PWM_HIGH : PWM_LOW;
}

void Pwm_Hw_EnableNotification(Pwm_ChannelType Channel, Pwm_EdgeNotificationType Edge)
{
    uint32 base = Pwm_Hw_GetInstanceBase(Channel);
    uint32 scValue;

    (void)Edge; /* edge granularity is provided by the platform ISR glue */

    if (base == 0U)
    {
        return;
    }

    scValue = REG_READ32(base + FTM_SC_OFF);
    scValue |= FTM_SC_TOIE;
    REG_WRITE32(base + FTM_SC_OFF, scValue);
}

void Pwm_Hw_DisableNotification(Pwm_ChannelType Channel)
{
    uint32 base = Pwm_Hw_GetInstanceBase(Channel);
    uint32 scValue;

    if (base == 0U)
    {
        return;
    }

    scValue = REG_READ32(base + FTM_SC_OFF);
    scValue &= ~FTM_SC_TOIE;
    REG_WRITE32(base + FTM_SC_OFF, scValue);
}

void Pwm_Hw_DeInitChannel(Pwm_ChannelType Channel)
{
    uint32 base = Pwm_Hw_GetInstanceBase(Channel);
    uint8 hwChannel = Pwm_Hw_GetChannelIndex(Channel);
    uint32 outMask;

    if (base == 0U)
    {
        return;
    }

    REG_WRITE32(base + FTM_SC_OFF, 0U);
    REG_WRITE32(base + FTM_CV_OFF(hwChannel), 0U);

    /* Mask the output so the pin stops driving a waveform. */
    outMask = REG_READ32(base + FTM_OUTMASK_OFF);
    outMask |= (uint32)(1UL << hwChannel);
    REG_WRITE32(base + FTM_OUTMASK_OFF, outMask);
}
