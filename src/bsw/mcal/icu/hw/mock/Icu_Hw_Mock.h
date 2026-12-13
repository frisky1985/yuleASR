/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Icu - mock hardware backend control interface
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *================================================================================================*/

/**
 * @file Icu_Hw_Mock.h
 * @brief Test-only control and observation surface of the Icu mock backend.
 *
 * The mock implements hw/Icu_Hw.h in memory and advertises the same
 * capability limits as the S32K312 provider (8 channels, 16-bit counter,
 * prescaler up to 4), so a contract test written against the mock keeps
 * validating any new chip provider.
 */

#ifndef ICU_HW_MOCK_H
#define ICU_HW_MOCK_H

#include "Std_Types.h"
#include "Icu.h"
#include "Icu_Hw.h"

/** Restores the mock to its power-on state. */
void Icu_Hw_MockReset(void);

/** Injects the value the next capture event reports. */
void Icu_Hw_MockSetCaptureValue(Icu_ChannelType Channel, Icu_ValueType Value);

/** Raises or clears the pending capture flag. */
void Icu_Hw_MockSetFlag(Icu_ChannelType Channel, boolean Set);

/** Drives the input pin level read by Icu_GetInputLevel(). */
void Icu_Hw_MockSetInputLevel(Icu_ChannelType Channel, uint8 Level);

/** Loads the channel counter read by Icu_GetEdgeNumbers()/GetTimeElapsed(). */
void Icu_Hw_MockSetCounter(Icu_ChannelType Channel, uint32 Value);

/** Reads back the counter that Icu_ResetEdgeCount() cleared. */
uint32 Icu_Hw_MockGetCounter(Icu_ChannelType Channel);

/** Sets the free-running time base read by Icu_GetSysTimestamp(). */
void Icu_Hw_MockSetTimeBase(uint32 Value);

/** Returns the AUTOSAR measurement mode the backend was configured with. */
uint8 Icu_Hw_MockGetMeasurementMode(Icu_ChannelType Channel);

/** Returns the activation condition last programmed into the backend. */
Icu_ActivationType Icu_Hw_MockGetActivation(Icu_ChannelType Channel);

/** Returns the prescaler last programmed into the backend. */
uint32 Icu_Hw_MockGetPrescaler(Icu_ChannelType Channel);

/** TRUE while the channel is armed to produce capture events. */
boolean Icu_Hw_MockIsArmed(Icu_ChannelType Channel);

/** TRUE while the channel interrupt is enabled. */
boolean Icu_Hw_MockIsNotificationEnabled(Icu_ChannelType Channel);

/** Number of times the channel was configured. */
uint32 Icu_Hw_MockGetConfigureCount(Icu_ChannelType Channel);

/** Number of times the channel was armed. */
uint32 Icu_Hw_MockGetStartCount(Icu_ChannelType Channel);

/** Number of global Icu_Hw_Init() calls. */
uint32 Icu_Hw_MockGetInitCount(void);

#endif /* ICU_HW_MOCK_H */
