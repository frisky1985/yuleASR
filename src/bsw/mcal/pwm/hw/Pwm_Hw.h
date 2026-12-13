/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : Pwm.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Pwm_Hw.h
 * @brief Pwm hardware backend contract.
 *
 * This header is the ONLY interface between the chip-independent Pwm driver
 * logic (src/Pwm.c) and the target hardware.  One implementation is selected
 * at build time from hw/<chip>/Pwm_Hw.c; see src/bsw/mcal/CMakeLists.txt.
 *
 * Rules for backend implementers:
 *  - No AUTOSAR API (Pwm_*) may be called from a backend.
 *  - No DET reporting: parameter validation belongs to the generic layer.
 *  - Channel is the logical AUTOSAR channel (index into Pwm_Config.Channels).
 *    Mapping a logical channel onto a timer instance / hardware channel is a
 *    backend detail; the generic layer never assumes a fixed layout.
 *  - The generic layer calls Pwm_Hw_IsChannelAvailable() before every other
 *    call, but a backend must still return safely for an unmapped channel.
 *  - Period and sample values are raw timer ticks.  The generic layer owns the
 *    AUTOSAR 0..PWM_DUTY_CYCLE_RESOLUTION -> tick conversion.
 *  - A backend that cannot gate a channel interrupt independently may treat
 *    Pwm_Hw_SetNotification() as a best-effort operation, but it must never
 *    disturb the running period/sample configuration.
 */

#ifndef PWM_HW_H
#define PWM_HW_H

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "Std_Types.h"
#include "Pwm.h"

/*==================================================================================================
*                                          TYPE DEFINITIONS
==================================================================================================*/

/*==================================================================================================
*                                   FUNCTION PROTOTYPES
==================================================================================================*/

/**
 * @brief One-time module initialization (clock gating, global enable).
 *
 * Called once by Pwm_Init() before any per-channel configuration.
 */
void Pwm_Hw_Init(void);

/**
 * @brief Reports whether Channel is routed to a PWM channel on this chip.
 * @param[in] Channel Logical AUTOSAR channel
 * @return TRUE if the channel maps to real hardware, FALSE otherwise
 */
boolean Pwm_Hw_IsChannelAvailable(Pwm_ChannelType Channel);

/**
 * @brief Resets and configures one PWM channel (period, sample, polarity).
 *
 * After this call the channel generates the configured waveform.
 *
 * @param[in] Channel Logical AUTOSAR channel
 * @param[in] Config  Validated channel configuration
 */
void Pwm_Hw_ConfigureChannel(Pwm_ChannelType Channel, const Pwm_ChannelConfigType* Config);

/**
 * @brief Applies a new period to a channel.
 * @param[in] Channel Logical AUTOSAR channel
 * @param[in] Period  Period in timer ticks
 */
void Pwm_Hw_SetPeriod(Pwm_ChannelType Channel, Pwm_PeriodType Period);

/**
 * @brief Reads back the active period of a channel.
 * @param[in] Channel Logical AUTOSAR channel
 * @return Period in timer ticks (0 for an unmapped channel)
 */
Pwm_PeriodType Pwm_Hw_GetPeriod(Pwm_ChannelType Channel);

/**
 * @brief Applies a new compare sample (duty) to a channel.
 * @param[in] Channel Logical AUTOSAR channel
 * @param[in] Sample  Compare value in timer ticks
 */
void Pwm_Hw_SetSample(Pwm_ChannelType Channel, uint32 Sample);

/**
 * @brief Samples the current output level of a channel.
 * @param[in] Channel Logical AUTOSAR channel
 * @return PWM_HIGH when the output is currently asserted
 */
Pwm_OutputStateType Pwm_Hw_GetOutputState(Pwm_ChannelType Channel);

/**
 * @brief Enables the notification for the requested edge(s).
 * @param[in] Channel Logical AUTOSAR channel
 * @param[in] Edge    Edge(s) that must raise the notification
 */
void Pwm_Hw_EnableNotification(Pwm_ChannelType Channel, Pwm_EdgeNotificationType Edge);

/**
 * @brief Disables the notification of a channel.
 * @param[in] Channel Logical AUTOSAR channel
 */
void Pwm_Hw_DisableNotification(Pwm_ChannelType Channel);

/**
 * @brief Stops the channel and releases its resources (called from Pwm_DeInit()).
 * @param[in] Channel Logical AUTOSAR channel
 */
void Pwm_Hw_DeInitChannel(Pwm_ChannelType Channel);

#endif /* PWM_HW_H */
