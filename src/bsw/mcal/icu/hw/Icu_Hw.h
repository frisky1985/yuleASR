/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : Icu.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Icu_Hw.h
 * @brief Icu hardware backend contract.
 *
 * This header is the ONLY interface between the chip-independent Icu driver
 * logic (src/Icu.c) and the target hardware.  One implementation is selected
 * at build time from hw/<chip>/Icu_Hw.c; see src/bsw/mcal/CMakeLists.txt.
 *
 * Rules for backend implementers:
 *  - No AUTOSAR API (Icu_*) may be called from a backend.
 *  - No DET reporting: parameter validation belongs to the generic layer.
 *  - Channel is the logical AUTOSAR channel (index into Icu_Config.Channels).
 *    Mapping a logical channel onto a capture unit, counter bus or timer
 *    instance is a backend detail; the generic layer never assumes any
 *    particular instance layout.
 *  - The generic layer calls Icu_Hw_IsChannelAvailable() before every other
 *    per-channel call, but a backend must still return safely for an unmapped
 *    channel (no register access, no fault).
 *  - Backends advertise what they can do through Icu_Hw_GetCapabilities(). A
 *    channel whose configured measurement mode is not covered by the
 *    descriptor must be rejected by the generic layer (ICU_E_PARAM_CONFIG),
 *    never silently degraded.
 *  - Capture values are reported in the timer tick units implied by
 *    Icu_ChannelConfigType.ClockPrescaler; the generic layer does the
 *    arithmetic and buffer management.
 */

#ifndef ICU_HW_H
#define ICU_HW_H

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "Std_Types.h"
#include "Icu.h"

/*==================================================================================================
*                                          TYPE DEFINITIONS
==================================================================================================*/

/**
 * @brief What the selected backend can actually do.
 *
 * A capability field set to FALSE means the hardware has no equivalent
 * feature. The generic layer uses the descriptor to reject a configuration
 * instead of pretending the feature works.
 */
typedef struct
{
    uint8   ChannelCount;               /**< Number of logical channels routed on this chip */
    boolean SupportsEdgeDetection;      /**< Signal edge detection mode available */
    boolean SupportsSignalMeasurement;  /**< Period / pulse width / duty cycle measurement */
    boolean SupportsTimestamp;          /**< Timestamp capture (buffered) available */
    boolean SupportsEdgeCounting;       /**< Hardware edge counting available */
    boolean SupportsInputLevelRead;     /**< Current pin level readable */
    uint8   CounterWidthBits;           /**< Capture counter width in bits (e.g. 16) */
    uint8   MaxPrescaler;               /**< Max channel prescaler; 0 = no per-channel prescaler */
} Icu_Hw_CapabilitiesType;

/*==================================================================================================
*                                   FUNCTION PROTOTYPES
==================================================================================================*/

/**
 * @brief One-time module initialization (clock gating, global enable).
 *
 * Called once by Icu_Init() before any per-channel configuration.
 */
void Icu_Hw_Init(void);

/**
 * @brief One-time module shutdown (global disable).
 *
 * Called by Icu_DeInit() after all channels have been de-initialized.
 */
void Icu_Hw_DeInit(void);

/**
 * @brief Returns the capability descriptor of the selected backend.
 * @return Pointer to a static descriptor (never NULL)
 */
const Icu_Hw_CapabilitiesType* Icu_Hw_GetCapabilities(void);

/**
 * @brief Reports whether Channel is routed to capture hardware on this chip.
 * @param[in] Channel Logical AUTOSAR channel
 * @return TRUE if the channel maps to real hardware, FALSE otherwise
 */
boolean Icu_Hw_IsChannelAvailable(Icu_ChannelType Channel);

/**
 * @brief Resets and configures one capture channel.
 *
 * Must leave the channel stopped, its interrupt disabled and its flag cleared.
 * The backend derives its mode, edge and prescaler programming from Config.
 *
 * @param[in] Channel Logical AUTOSAR channel
 * @param[in] Config  Validated channel configuration
 */
void Icu_Hw_ConfigureChannel(Icu_ChannelType Channel, const Icu_ChannelConfigType* Config);

/**
 * @brief Reprograms the capture edge without touching mode or prescaler.
 * @param[in] Channel    Logical AUTOSAR channel
 * @param[in] Activation ICU_FALLING_EDGE, ICU_RISING_EDGE or ICU_BOTH_EDGES
 */
void Icu_Hw_SetActivation(Icu_ChannelType Channel, Icu_ActivationType Activation);

/**
 * @brief Arms the channel so that it captures according to its configured mode.
 * @param[in] Channel Logical AUTOSAR channel
 */
void Icu_Hw_StartCapture(Icu_ChannelType Channel);

/**
 * @brief Disarms the channel: no further capture events are produced.
 * @param[in] Channel Logical AUTOSAR channel
 */
void Icu_Hw_StopCapture(Icu_ChannelType Channel);

/**
 * @brief Enables or disables the capture interrupt of a channel.
 *
 * Does not change the capture mode: a channel can keep capturing while its
 * notification is disabled (the generic layer polls the flag then). On
 * backends where the flag and the interrupt request share one enable bit
 * (eMIOS C[FEN]) the flag keeps being raised and the generic layer decides
 * whether a notification callback is invoked.
 *
 * @param[in] Channel Logical AUTOSAR channel
 * @param[in] Enable  TRUE to enable the interrupt, FALSE to disable it
 */
void Icu_Hw_EnableNotification(Icu_ChannelType Channel, boolean Enable);

/**
 * @brief Stops the channel and releases its clock (called from Icu_DeInit()).
 * @param[in] Channel Logical AUTOSAR channel
 */
void Icu_Hw_DeInitChannel(Icu_ChannelType Channel);

/**
 * @brief Reports whether a capture event is pending.
 * @param[in] Channel Logical AUTOSAR channel
 * @return TRUE when the channel flag is set
 */
boolean Icu_Hw_IsFlagSet(Icu_ChannelType Channel);

/**
 * @brief Clears the pending capture event of a channel.
 * @param[in] Channel Logical AUTOSAR channel
 */
void Icu_Hw_ClearFlag(Icu_ChannelType Channel);

/**
 * @brief Reads the value captured by the last event.
 * @param[in] Channel Logical AUTOSAR channel
 * @return Captured counter value (0 for an unmapped channel)
 */
Icu_ValueType Icu_Hw_GetCaptureValue(Icu_ChannelType Channel);

/**
 * @brief Reads the channel counter (edge counting / free running capture).
 * @param[in] Channel Logical AUTOSAR channel
 * @return Current counter value (0 for an unmapped channel)
 */
uint32 Icu_Hw_GetCounter(Icu_ChannelType Channel);

/**
 * @brief Clears the channel counter.
 * @param[in] Channel Logical AUTOSAR channel
 */
void Icu_Hw_ResetCounter(Icu_ChannelType Channel);

/**
 * @brief Reads the current input pin level.
 * @param[in] Channel Logical AUTOSAR channel
 * @return 1 when the input is high, 0 when low or unmapped
 */
uint8 Icu_Hw_GetInputLevel(Icu_ChannelType Channel);

/**
 * @brief Reads the free-running timestamp source used by Icu_GetSysTimestamp().
 * @return Current time base value in ticks
 */
uint32 Icu_Hw_GetTimeBase(void);

#endif /* ICU_HW_H */
