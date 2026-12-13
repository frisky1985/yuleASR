/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : host / SIL
* Dependencies         : Gpt_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Gpt_Hw_Mock.h
 * @brief Test controls for the in-memory Gpt hardware backend.
 *
 * Only test code includes this header.  The backend itself implements
 * Gpt_Hw.h and is linked instead of a chip backend when running on the host.
 */

#ifndef GPT_HW_MOCK_H
#define GPT_HW_MOCK_H

#include "Gpt_Hw.h"

/** Clears all channel state and restores default availability (all channels). */
void Gpt_Hw_MockReset(void);

/** Selects whether Channel is routed to hardware. */
void Gpt_Hw_MockSetChannelAvailable(Gpt_ChannelType Channel, boolean Available);

/** Presets the elapsed tick counter of a channel. */
void Gpt_Hw_MockSetCounter(Gpt_ChannelType Channel, Gpt_ValueType Value);

/** Reads the elapsed tick counter of a channel. */
Gpt_ValueType Gpt_Hw_MockGetCounter(Gpt_ChannelType Channel);

/** Reads the target value latched by the last Gpt_Hw_StartTimer(). */
Gpt_ValueType Gpt_Hw_MockGetTarget(Gpt_ChannelType Channel);

/** TRUE when the channel timer is running. */
boolean Gpt_Hw_MockIsRunning(Gpt_ChannelType Channel);

/** TRUE when the channel interrupt is enabled. */
boolean Gpt_Hw_MockIsNotificationEnabled(Gpt_ChannelType Channel);

/** TRUE when Gpt_Hw_ConfigureChannel() has been applied to the channel. */
boolean Gpt_Hw_MockIsConfigured(Gpt_ChannelType Channel);

/** Number of times Gpt_Hw_Init() has been called since the last reset. */
uint32 Gpt_Hw_MockGetInitCount(void);

/** Presets the value returned by Gpt_Hw_GetPredefTimerValue(). */
void Gpt_Hw_MockSetPredefTimerValue(Gpt_ValueType Value);

#endif /* GPT_HW_MOCK_H */
