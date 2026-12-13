/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : host / SIL
* Dependencies         : Pwm_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Pwm_Hw_Mock.h
 * @brief Test controls for the in-memory Pwm hardware backend.
 *
 * Only test code includes this header.  The backend itself implements
 * Pwm_Hw.h and is linked instead of a chip backend when running on the host.
 */

#ifndef PWM_HW_MOCK_H
#define PWM_HW_MOCK_H

#include "Pwm_Hw.h"

/** Clears all channel state and restores default availability (all channels). */
void Pwm_Hw_MockReset(void);

/** Selects whether Channel is routed to hardware. */
void Pwm_Hw_MockSetChannelAvailable(Pwm_ChannelType Channel, boolean Available);

/** Reads the compare sample latched for a channel. */
uint32 Pwm_Hw_MockGetSample(Pwm_ChannelType Channel);

/** Presets the free-running counter used by Pwm_Hw_GetOutputState(). */
void Pwm_Hw_MockSetCounter(Pwm_ChannelType Channel, uint32 Counter);

/** Reads the edge last passed to Pwm_Hw_EnableNotification(). */
Pwm_EdgeNotificationType Pwm_Hw_MockGetNotificationEdge(Pwm_ChannelType Channel);

/** TRUE when a notification edge is currently enabled for the channel. */
boolean Pwm_Hw_MockIsNotificationEnabled(Pwm_ChannelType Channel);

/** TRUE when Pwm_Hw_ConfigureChannel() has been applied to the channel. */
boolean Pwm_Hw_MockIsConfigured(Pwm_ChannelType Channel);

/** Number of times Pwm_Hw_Init() has been called since the last reset. */
uint32 Pwm_Hw_MockGetInitCount(void);

#endif /* PWM_HW_MOCK_H */
