/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : Ocu.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Ocu_Hw.h
 * @brief Ocu hardware backend contract.
 *
 * This header is the ONLY interface between the chip-independent Ocu driver
 * logic (src/Ocu.c, src/Ocu_Irq.c) and the target hardware.  One
 * implementation is selected at build time from hw/<chip>/Ocu_Hw.c; see
 * src/bsw/mcal/CMakeLists.txt.
 *
 * Rules for backend implementers:
 *  - No AUTOSAR API (Ocu_*) may be called from a backend.
 *  - No DET reporting: parameter validation belongs to the generic layer.
 *  - Channel is the logical AUTOSAR channel (index into Ocu_Config.Channels).
 *    Mapping it onto a compare unit, counter bus or timer instance is a
 *    backend detail; the generic layer never assumes an instance layout.
 *  - The generic layer calls Ocu_Hw_IsChannelAvailable() before every other
 *    per-channel call, but a backend must still return safely for an unmapped
 *    channel (no register access, no fault).
 *  - Backends advertise what they can do through Ocu_Hw_GetCapabilities(). A
 *    feature the chip cannot provide (e.g. toggling) must be reported as
 *    FALSE so the generic layer rejects it with a DET error instead of
 *    pretending it works.
 *  - The compare action is applied by the hardware. After a compare match the
 *    generic layer reads the resulting pin level through Ocu_Hw_GetPinState()
 *    and never writes the pin itself while the channel is running.
 */

#ifndef OCU_HW_H
#define OCU_HW_H

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "Std_Types.h"
#include "Ocu.h"

/*==================================================================================================
*                                          TYPE DEFINITIONS
==================================================================================================*/

/**
 * @brief What the selected backend can actually do.
 */
typedef struct
{
    uint8          ChannelCount;          /**< Number of logical channels routed on this chip */
    boolean        SupportsNotification;  /**< Compare match interrupt available */
    boolean        SupportsToggle;        /**< Pin toggling on compare match available */
    Ocu_ValueType  MaxCounterValue;       /**< Largest compare value the counter accepts */
} Ocu_Hw_CapabilitiesType;

/*==================================================================================================
*                                   FUNCTION PROTOTYPES
==================================================================================================*/

/**
 * @brief One-time module initialization (clock gating, global enable, time base).
 *
 * Called once by Ocu_Init() before any per-channel configuration.
 */
void Ocu_Hw_Init(void);

/**
 * @brief One-time module shutdown (global disable).
 *
 * Called by Ocu_DeInit() after all channels have been de-initialized.
 */
void Ocu_Hw_DeInit(void);

/**
 * @brief Returns the capability descriptor of the selected backend.
 * @return Pointer to a static descriptor (never NULL)
 */
const Ocu_Hw_CapabilitiesType* Ocu_Hw_GetCapabilities(void);

/**
 * @brief Reports whether Channel is routed to compare hardware on this chip.
 * @param[in] Channel Logical AUTOSAR channel
 * @return TRUE if the channel maps to real hardware, FALSE otherwise
 */
boolean Ocu_Hw_IsChannelAvailable(Ocu_ChannelType Channel);

/**
 * @brief Resets and configures one compare channel.
 *
 * Must leave the channel stopped, its interrupt disabled and its pin at
 * Config->DefaultPinState. The compare value is preloaded with
 * Config->DefaultThreshold.
 *
 * @param[in] Channel Logical AUTOSAR channel
 * @param[in] Config  Validated channel configuration
 */
void Ocu_Hw_ConfigureChannel(Ocu_ChannelType Channel, const Ocu_ChannelConfigType* Config);

/**
 * @brief Stops the channel and releases its clock (called from Ocu_DeInit()).
 * @param[in] Channel Logical AUTOSAR channel
 */
void Ocu_Hw_DeInitChannel(Ocu_ChannelType Channel);

/**
 * @brief Starts comparing: the configured action is applied on the next match.
 * @param[in] Channel Logical AUTOSAR channel
 */
void Ocu_Hw_StartChannel(Ocu_ChannelType Channel);

/**
 * @brief Stops comparing and leaves the pin at its current level.
 * @param[in] Channel Logical AUTOSAR channel
 */
void Ocu_Hw_StopChannel(Ocu_ChannelType Channel);

/**
 * @brief Forces the output pin level (only used while the channel is stopped).
 * @param[in] Channel  Logical AUTOSAR channel
 * @param[in] PinState OCU_HIGH or OCU_LOW
 */
void Ocu_Hw_SetPinState(Ocu_ChannelType Channel, Ocu_OutputPinStateType PinState);

/**
 * @brief Programs the action applied by hardware on the next compare match.
 * @param[in] Channel   Logical AUTOSAR channel
 * @param[in] PinAction Action to apply
 */
void Ocu_Hw_SetPinAction(Ocu_ChannelType Channel, Ocu_PinActionType PinAction);

/**
 * @brief Loads the absolute compare value.
 * @param[in] Channel Logical AUTOSAR channel
 * @param[in] Value   Compare value in counter ticks
 */
void Ocu_Hw_SetCompareValue(Ocu_ChannelType Channel, Ocu_ValueType Value);

/**
 * @brief Reads the compare value currently programmed in hardware.
 * @param[in] Channel Logical AUTOSAR channel
 * @return Programmed compare value (0 for an unmapped channel)
 */
Ocu_ValueType Ocu_Hw_GetCompareValue(Ocu_ChannelType Channel);

/**
 * @brief Reads the counter value the channel compares against.
 * @param[in] Channel Logical AUTOSAR channel
 * @return Current counter value (0 for an unmapped channel)
 */
Ocu_ValueType Ocu_Hw_GetCounter(Ocu_ChannelType Channel);

/**
 * @brief Reads the current output pin level.
 * @param[in] Channel Logical AUTOSAR channel
 * @return OCU_HIGH or OCU_LOW
 */
Ocu_OutputPinStateType Ocu_Hw_GetPinState(Ocu_ChannelType Channel);

/**
 * @brief Enables or disables the compare match interrupt.
 * @param[in] Channel Logical AUTOSAR channel
 * @param[in] Enable  TRUE to enable the interrupt, FALSE to disable it
 */
void Ocu_Hw_EnableNotification(Ocu_ChannelType Channel, boolean Enable);

/**
 * @brief Reports whether a compare match event is pending.
 * @param[in] Channel Logical AUTOSAR channel
 * @return TRUE when the compare event flag is set
 */
boolean Ocu_Hw_IsCompareEventPending(Ocu_ChannelType Channel);

/**
 * @brief Clears the pending compare match event.
 * @param[in] Channel Logical AUTOSAR channel
 */
void Ocu_Hw_ClearCompareEvent(Ocu_ChannelType Channel);

#endif /* OCU_HW_H */
