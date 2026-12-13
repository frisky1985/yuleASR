/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Ocu - mock hardware backend control interface
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *================================================================================================*/

/**
 * @file Ocu_Hw_Mock.h
 * @brief Test-only control and observation surface of the Ocu mock backend.
 *
 * The mock implements hw/Ocu_Hw.h in memory with the same capability limits as
 * the S32K312 provider (4 channels, 16-bit counter, toggling supported), so a
 * contract test written against the mock keeps validating any new chip
 * provider.
 */

#ifndef OCU_HW_MOCK_H
#define OCU_HW_MOCK_H

#include "Std_Types.h"
#include "Ocu.h"
#include "Ocu_Hw.h"

/** Restores the mock to its power-on state. */
void Ocu_Hw_MockReset(void);

/** Loads the counter value read by Ocu_GetCounter(). */
void Ocu_Hw_MockSetCounter(Ocu_ChannelType Channel, Ocu_ValueType Value);

/** Returns the counter value the backend currently reports. */
Ocu_ValueType Ocu_Hw_MockGetCounter(Ocu_ChannelType Channel);

/** Returns the compare value programmed by Ocu_SetAbsolute/RelativeThreshold(). */
Ocu_ValueType Ocu_Hw_MockGetCompareValue(Ocu_ChannelType Channel);

/** Returns the pin action programmed by Ocu_SetPinAction(). */
Ocu_PinActionType Ocu_Hw_MockGetPinAction(Ocu_ChannelType Channel);

/** Returns the level currently driven on the output pin. */
Ocu_OutputPinStateType Ocu_Hw_MockGetPinState(Ocu_ChannelType Channel);

/** TRUE while the channel is running. */
boolean Ocu_Hw_MockIsRunning(Ocu_ChannelType Channel);

/** TRUE while the compare interrupt is enabled. */
boolean Ocu_Hw_MockIsNotificationEnabled(Ocu_ChannelType Channel);

/**
 * @brief Simulates a compare match: applies the configured action to the pin
 *        and raises the event flag, exactly like the hardware would.
 */
void Ocu_Hw_MockRaiseCompareEvent(Ocu_ChannelType Channel);

/** Number of Ocu_Hw_SetPinState() calls that reached the pin. */
uint32 Ocu_Hw_MockGetSetPinStateCount(Ocu_ChannelType Channel);

/** Number of times the channel was configured. */
uint32 Ocu_Hw_MockGetConfigureCount(Ocu_ChannelType Channel);

/** Number of times the channel was started. */
uint32 Ocu_Hw_MockGetStartCount(Ocu_ChannelType Channel);

#endif /* OCU_HW_MOCK_H */
