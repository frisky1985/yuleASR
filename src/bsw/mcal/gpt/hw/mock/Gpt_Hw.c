/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : host / SIL
* Dependencies         : Gpt_Hw.h, Gpt_Hw_Mock.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Gpt_Hw.c
 * @brief In-memory Gpt hardware backend used by host unit tests and SIL.
 *
 * Each logical channel keeps its own target, elapsed counter and interrupt
 * flag, so tests can drive the generic driver exactly as a chip backend would
 * be driven.  Counters are not advanced by the mock: a test that needs
 * progress calls Gpt_Hw_MockSetCounter().
 */

#include "Gpt_Hw.h"
#include "Gpt_Hw_Mock.h"

static Gpt_ValueType Gpt_Hw_MockTarget[GPT_NUM_CHANNELS];
static Gpt_ValueType Gpt_Hw_MockCounter[GPT_NUM_CHANNELS];
static boolean       Gpt_Hw_MockRunning[GPT_NUM_CHANNELS];
static boolean       Gpt_Hw_MockNotification[GPT_NUM_CHANNELS];
static boolean       Gpt_Hw_MockConfigured[GPT_NUM_CHANNELS];
static boolean       Gpt_Hw_MockAvailable[GPT_NUM_CHANNELS];
static uint32        Gpt_Hw_MockInitCount;
static Gpt_ValueType Gpt_Hw_MockPredefValue;

void Gpt_Hw_MockReset(void)
{
    uint8 ch;

    for (ch = 0U; ch < (uint8)GPT_NUM_CHANNELS; ch++)
    {
        Gpt_Hw_MockTarget[ch] = 0U;
        Gpt_Hw_MockCounter[ch] = 0U;
        Gpt_Hw_MockRunning[ch] = FALSE;
        Gpt_Hw_MockNotification[ch] = FALSE;
        Gpt_Hw_MockConfigured[ch] = FALSE;
        Gpt_Hw_MockAvailable[ch] = TRUE;
    }

    Gpt_Hw_MockInitCount = 0U;
    Gpt_Hw_MockPredefValue = 0U;
}

void Gpt_Hw_MockSetChannelAvailable(Gpt_ChannelType Channel, boolean Available)
{
    if (Channel < (Gpt_ChannelType)GPT_NUM_CHANNELS)
    {
        Gpt_Hw_MockAvailable[Channel] = Available;
    }
}

void Gpt_Hw_MockSetCounter(Gpt_ChannelType Channel, Gpt_ValueType Value)
{
    if (Channel < (Gpt_ChannelType)GPT_NUM_CHANNELS)
    {
        Gpt_Hw_MockCounter[Channel] = Value;
    }
}

Gpt_ValueType Gpt_Hw_MockGetCounter(Gpt_ChannelType Channel)
{
    return (Channel < (Gpt_ChannelType)GPT_NUM_CHANNELS) ? Gpt_Hw_MockCounter[Channel] : 0U;
}

Gpt_ValueType Gpt_Hw_MockGetTarget(Gpt_ChannelType Channel)
{
    return (Channel < (Gpt_ChannelType)GPT_NUM_CHANNELS) ? Gpt_Hw_MockTarget[Channel] : 0U;
}

boolean Gpt_Hw_MockIsRunning(Gpt_ChannelType Channel)
{
    return (Channel < (Gpt_ChannelType)GPT_NUM_CHANNELS) ? Gpt_Hw_MockRunning[Channel] : FALSE;
}

boolean Gpt_Hw_MockIsNotificationEnabled(Gpt_ChannelType Channel)
{
    return (Channel < (Gpt_ChannelType)GPT_NUM_CHANNELS) ? Gpt_Hw_MockNotification[Channel] : FALSE;
}

boolean Gpt_Hw_MockIsConfigured(Gpt_ChannelType Channel)
{
    return (Channel < (Gpt_ChannelType)GPT_NUM_CHANNELS) ? Gpt_Hw_MockConfigured[Channel] : FALSE;
}

uint32 Gpt_Hw_MockGetInitCount(void)
{
    return Gpt_Hw_MockInitCount;
}

void Gpt_Hw_MockSetPredefTimerValue(Gpt_ValueType Value)
{
    Gpt_Hw_MockPredefValue = Value;
}

void Gpt_Hw_Init(void)
{
    Gpt_Hw_MockInitCount++;
}

boolean Gpt_Hw_IsChannelAvailable(Gpt_ChannelType Channel)
{
    if (Channel >= (Gpt_ChannelType)GPT_NUM_CHANNELS)
    {
        return FALSE;
    }

    return Gpt_Hw_MockAvailable[Channel];
}

void Gpt_Hw_ConfigureChannel(Gpt_ChannelType Channel, const Gpt_ChannelConfigType* Config)
{
    (void)Config;

    if (Channel >= (Gpt_ChannelType)GPT_NUM_CHANNELS)
    {
        return;
    }

    Gpt_Hw_MockConfigured[Channel] = TRUE;
    Gpt_Hw_MockTarget[Channel] = 0U;
    Gpt_Hw_MockCounter[Channel] = 0U;
    Gpt_Hw_MockRunning[Channel] = FALSE;
    Gpt_Hw_MockNotification[Channel] = FALSE;
}

void Gpt_Hw_StartTimer(Gpt_ChannelType Channel, Gpt_ValueType Value, boolean NotificationEnabled)
{
    if (Channel >= (Gpt_ChannelType)GPT_NUM_CHANNELS)
    {
        return;
    }

    Gpt_Hw_MockTarget[Channel] = Value;
    Gpt_Hw_MockCounter[Channel] = 0U;
    Gpt_Hw_MockRunning[Channel] = TRUE;
    Gpt_Hw_MockNotification[Channel] = NotificationEnabled;
}

void Gpt_Hw_StopTimer(Gpt_ChannelType Channel)
{
    if (Channel >= (Gpt_ChannelType)GPT_NUM_CHANNELS)
    {
        return;
    }

    Gpt_Hw_MockRunning[Channel] = FALSE;
    Gpt_Hw_MockNotification[Channel] = FALSE;
}

void Gpt_Hw_SetNotification(Gpt_ChannelType Channel, boolean Enable)
{
    if (Channel >= (Gpt_ChannelType)GPT_NUM_CHANNELS)
    {
        return;
    }

    Gpt_Hw_MockNotification[Channel] = Enable;
}

Gpt_ValueType Gpt_Hw_GetCounter(Gpt_ChannelType Channel)
{
    return (Channel < (Gpt_ChannelType)GPT_NUM_CHANNELS) ? Gpt_Hw_MockCounter[Channel] : 0U;
}

Gpt_ValueType Gpt_Hw_GetPredefTimerValue(void)
{
    return Gpt_Hw_MockPredefValue;
}

void Gpt_Hw_DeInitChannel(Gpt_ChannelType Channel)
{
    if (Channel >= (Gpt_ChannelType)GPT_NUM_CHANNELS)
    {
        return;
    }

    Gpt_Hw_MockRunning[Channel] = FALSE;
    Gpt_Hw_MockNotification[Channel] = FALSE;
    Gpt_Hw_MockCounter[Channel] = 0U;
    Gpt_Hw_MockConfigured[Channel] = FALSE;
}
