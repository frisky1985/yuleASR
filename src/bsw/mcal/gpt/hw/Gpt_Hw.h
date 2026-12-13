/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : Gpt.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Gpt_Hw.h
 * @brief Gpt hardware backend contract.
 *
 * This header is the ONLY interface between the chip-independent Gpt driver
 * logic (src/Gpt.c) and the target hardware.  One implementation is selected
 * at build time from hw/<chip>/Gpt_Hw.c; see src/bsw/mcal/CMakeLists.txt.
 *
 * Rules for backend implementers:
 *  - No AUTOSAR API (Gpt_*) may be called from a backend.
 *  - No DET reporting: parameter validation belongs to the generic layer.
 *  - Channel is the logical AUTOSAR channel (index into Gpt_Config.Channels).
 *    Mapping a logical channel onto a physical timer instance is a backend
 *    detail; the generic layer never assumes a fixed instance layout.
 *  - The generic layer calls Gpt_Hw_IsChannelAvailable() before every other
 *    call, but a backend must still return safely for an unmapped channel.
 *  - Counter semantics are "ticks since Gpt_Hw_StartTimer()", expressed in
 *    the units implied by Gpt_ChannelConfigType.ClockPrescaler (the generic
 *    layer computes GetTimeRemaining as target - GetCounter()).
 */

#ifndef GPT_HW_H
#define GPT_HW_H

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "Std_Types.h"
#include "Gpt.h"

/*==================================================================================================
*                                          TYPE DEFINITIONS
==================================================================================================*/

/*==================================================================================================
*                                   FUNCTION PROTOTYPES
==================================================================================================*/

/**
 * @brief One-time module initialization (clock gating, global enable).
 *
 * Called once by Gpt_Init() before any per-channel configuration.
 */
void Gpt_Hw_Init(void);

/**
 * @brief Reports whether Channel is routed to a timer instance on this chip.
 * @param[in] Channel Logical AUTOSAR channel
 * @return TRUE if the channel maps to real hardware, FALSE otherwise
 */
boolean Gpt_Hw_IsChannelAvailable(Gpt_ChannelType Channel);

/**
 * @brief Resets and configures one timer channel (prescaler / mode / clock).
 *
 * Must leave the timer stopped, its interrupt disabled and its flags cleared.
 *
 * @param[in] Channel Logical AUTOSAR channel
 * @param[in] Config  Validated channel configuration
 */
void Gpt_Hw_ConfigureChannel(Gpt_ChannelType Channel, const Gpt_ChannelConfigType* Config);

/**
 * @brief Loads the target value, optionally enables the interrupt, starts the timer.
 * @param[in] Channel              Logical AUTOSAR channel
 * @param[in] Value                Target value in prescaled ticks
 * @param[in] NotificationEnabled  TRUE to enable the channel interrupt
 */
void Gpt_Hw_StartTimer(Gpt_ChannelType Channel, Gpt_ValueType Value, boolean NotificationEnabled);

/**
 * @brief Stops the timer and disables its interrupt.
 * @param[in] Channel Logical AUTOSAR channel
 */
void Gpt_Hw_StopTimer(Gpt_ChannelType Channel);

/**
 * @brief Enables or disables the channel interrupt without touching the counter.
 * @param[in] Channel Logical AUTOSAR channel
 * @param[in] Enable  TRUE to enable notification, FALSE to disable
 */
void Gpt_Hw_SetNotification(Gpt_ChannelType Channel, boolean Enable);

/**
 * @brief Reads the elapsed tick count of a channel.
 *
 * Returns 0 for a channel that has never been started since the last
 * Gpt_Hw_ConfigureChannel().
 *
 * @param[in] Channel Logical AUTOSAR channel
 * @return Elapsed ticks since start, in prescaled units
 */
Gpt_ValueType Gpt_Hw_GetCounter(Gpt_ChannelType Channel);

/**
 * @brief Reads the free-running counter used for predefined timers.
 * @return Current free-running tick count
 */
Gpt_ValueType Gpt_Hw_GetPredefTimerValue(void);

/**
 * @brief Stops the channel and releases its clock (called from Gpt_DeInit()).
 * @param[in] Channel Logical AUTOSAR channel
 */
void Gpt_Hw_DeInitChannel(Gpt_ChannelType Channel);

#endif /* GPT_HW_H */
