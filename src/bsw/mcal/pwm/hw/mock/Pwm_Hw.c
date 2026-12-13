/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : host / SIL
* Dependencies         : Pwm_Hw.h, Pwm_Hw_Mock.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Pwm_Hw.c
 * @brief In-memory Pwm hardware backend used by host unit tests and SIL.
 *
 * Period and sample are kept per logical channel, so tests can verify the
 * tick values the generic layer computes without modelling a shared FTM
 * period register.
 */

#include "Pwm_Hw.h"
#include "Pwm_Hw_Mock.h"

static Pwm_PeriodType  Pwm_Hw_MockPeriod[PWM_NUM_CHANNELS];
static uint32          Pwm_Hw_MockSample[PWM_NUM_CHANNELS];
static uint32          Pwm_Hw_MockCounter[PWM_NUM_CHANNELS];
static boolean         Pwm_Hw_MockConfigured[PWM_NUM_CHANNELS];
static boolean         Pwm_Hw_MockAvailable[PWM_NUM_CHANNELS];
static Pwm_EdgeNotificationType Pwm_Hw_MockEdge[PWM_NUM_CHANNELS];
static boolean         Pwm_Hw_MockNotification[PWM_NUM_CHANNELS];
static uint32          Pwm_Hw_MockInitCount;

void Pwm_Hw_MockReset(void)
{
    uint8 ch;

    for (ch = 0U; ch < (uint8)PWM_NUM_CHANNELS; ch++)
    {
        Pwm_Hw_MockPeriod[ch] = 0U;
        Pwm_Hw_MockSample[ch] = 0U;
        Pwm_Hw_MockCounter[ch] = 0U;
        Pwm_Hw_MockConfigured[ch] = FALSE;
        Pwm_Hw_MockAvailable[ch] = TRUE;
        Pwm_Hw_MockEdge[ch] = PWM_RISING_EDGE;
        Pwm_Hw_MockNotification[ch] = FALSE;
    }

    Pwm_Hw_MockInitCount = 0U;
}

void Pwm_Hw_MockSetChannelAvailable(Pwm_ChannelType Channel, boolean Available)
{
    if (Channel < (Pwm_ChannelType)PWM_NUM_CHANNELS)
    {
        Pwm_Hw_MockAvailable[Channel] = Available;
    }
}

uint32 Pwm_Hw_MockGetSample(Pwm_ChannelType Channel)
{
    return (Channel < (Pwm_ChannelType)PWM_NUM_CHANNELS) ? Pwm_Hw_MockSample[Channel] : 0U;
}

void Pwm_Hw_MockSetCounter(Pwm_ChannelType Channel, uint32 Counter)
{
    if (Channel < (Pwm_ChannelType)PWM_NUM_CHANNELS)
    {
        Pwm_Hw_MockCounter[Channel] = Counter;
    }
}

Pwm_EdgeNotificationType Pwm_Hw_MockGetNotificationEdge(Pwm_ChannelType Channel)
{
    return (Channel < (Pwm_ChannelType)PWM_NUM_CHANNELS) ? Pwm_Hw_MockEdge[Channel]
                                                        : PWM_RISING_EDGE;
}

boolean Pwm_Hw_MockIsNotificationEnabled(Pwm_ChannelType Channel)
{
    return (Channel < (Pwm_ChannelType)PWM_NUM_CHANNELS) ? Pwm_Hw_MockNotification[Channel]
                                                        : FALSE;
}

boolean Pwm_Hw_MockIsConfigured(Pwm_ChannelType Channel)
{
    return (Channel < (Pwm_ChannelType)PWM_NUM_CHANNELS) ? Pwm_Hw_MockConfigured[Channel] : FALSE;
}

uint32 Pwm_Hw_MockGetInitCount(void)
{
    return Pwm_Hw_MockInitCount;
}

void Pwm_Hw_Init(void)
{
    Pwm_Hw_MockInitCount++;
}

boolean Pwm_Hw_IsChannelAvailable(Pwm_ChannelType Channel)
{
    if (Channel >= (Pwm_ChannelType)PWM_NUM_CHANNELS)
    {
        return FALSE;
    }

    return Pwm_Hw_MockAvailable[Channel];
}

void Pwm_Hw_ConfigureChannel(Pwm_ChannelType Channel, const Pwm_ChannelConfigType* Config)
{
    if (Channel >= (Pwm_ChannelType)PWM_NUM_CHANNELS)
    {
        return;
    }

    Pwm_Hw_MockConfigured[Channel] = TRUE;
    Pwm_Hw_MockPeriod[Channel] = Config->DefaultPeriod;
    Pwm_Hw_MockSample[Channel] =
        ((uint32)Config->DefaultDutyCycle * Config->DefaultPeriod) /
        (uint32)PWM_DUTY_CYCLE_RESOLUTION;
    Pwm_Hw_MockCounter[Channel] = 0U;
    Pwm_Hw_MockEdge[Channel] = PWM_RISING_EDGE;
    Pwm_Hw_MockNotification[Channel] = FALSE;
}

void Pwm_Hw_SetPeriod(Pwm_ChannelType Channel, Pwm_PeriodType Period)
{
    if (Channel < (Pwm_ChannelType)PWM_NUM_CHANNELS)
    {
        Pwm_Hw_MockPeriod[Channel] = Period;
    }
}

Pwm_PeriodType Pwm_Hw_GetPeriod(Pwm_ChannelType Channel)
{
    return (Channel < (Pwm_ChannelType)PWM_NUM_CHANNELS) ? Pwm_Hw_MockPeriod[Channel] : 0U;
}

void Pwm_Hw_SetSample(Pwm_ChannelType Channel, uint32 Sample)
{
    if (Channel < (Pwm_ChannelType)PWM_NUM_CHANNELS)
    {
        Pwm_Hw_MockSample[Channel] = Sample;
    }
}

Pwm_OutputStateType Pwm_Hw_GetOutputState(Pwm_ChannelType Channel)
{
    if (Channel >= (Pwm_ChannelType)PWM_NUM_CHANNELS)
    {
        return PWM_LOW;
    }

    return (Pwm_Hw_MockCounter[Channel] < Pwm_Hw_MockSample[Channel]) ? PWM_HIGH : PWM_LOW;
}

void Pwm_Hw_EnableNotification(Pwm_ChannelType Channel, Pwm_EdgeNotificationType Edge)
{
    if (Channel >= (Pwm_ChannelType)PWM_NUM_CHANNELS)
    {
        return;
    }

    Pwm_Hw_MockEdge[Channel] = Edge;
    Pwm_Hw_MockNotification[Channel] = TRUE;
}

void Pwm_Hw_DisableNotification(Pwm_ChannelType Channel)
{
    if (Channel < (Pwm_ChannelType)PWM_NUM_CHANNELS)
    {
        Pwm_Hw_MockNotification[Channel] = FALSE;
    }
}

void Pwm_Hw_DeInitChannel(Pwm_ChannelType Channel)
{
    if (Channel >= (Pwm_ChannelType)PWM_NUM_CHANNELS)
    {
        return;
    }

    Pwm_Hw_MockConfigured[Channel] = FALSE;
    Pwm_Hw_MockSample[Channel] = 0U;
    Pwm_Hw_MockNotification[Channel] = FALSE;
}
