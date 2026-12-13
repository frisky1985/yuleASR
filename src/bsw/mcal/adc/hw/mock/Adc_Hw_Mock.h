/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : host / SIL
* Dependencies         : Adc_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Adc_Hw_Mock.h
 * @brief Test controls for the in-memory Adc hardware backend.
 *
 * Only test code includes this header.  The backend itself implements
 * Adc_Hw.h and is linked instead of a chip backend when running on the host.
 */

#ifndef ADC_HW_MOCK_H
#define ADC_HW_MOCK_H

#include "Adc_Hw.h"

/* Largest number of logical channels the host backend can model. */
#define ADC_HW_MOCK_MAX_CHANNELS    32U

/** Clears all unit state and restores default availability/values. */
void Adc_Hw_MockReset(void);

/** Selects whether a hardware unit is routed to hardware. */
void Adc_Hw_MockSetHwUnitAvailable(Adc_HWUnitType HwUnit, boolean Available);

/** Selects whether a channel is routed to hardware. */
void Adc_Hw_MockSetChannelAvailable(Adc_HWUnitType HwUnit, Adc_ChannelType Channel, boolean Available);

/** Forces the calibration result reported by Adc_Hw_InitHwUnit(). */
void Adc_Hw_MockSetCalibrationFailed(Adc_HWUnitType HwUnit, boolean Failed);

/** Presets the raw result returned for a channel. */
void Adc_Hw_MockSetResult(Adc_HWUnitType HwUnit, Adc_ChannelType Channel, Adc_ValueGroupType Value);

/**
 * @brief Selects whether the next started conversion completes.
 * @param[in] HwUnit    Logical hardware unit
 * @param[in] Completes FALSE forces the generic timeout path
 */
void Adc_Hw_MockSetConversionComplete(Adc_HWUnitType HwUnit, boolean Completes);

/** Number of times Adc_Hw_Init() has been called since the last reset. */
uint32 Adc_Hw_MockGetInitCount(void);

/** Number of times Adc_Hw_InitHwUnit() has been called for a unit. */
uint32 Adc_Hw_MockGetHwUnitInitCount(Adc_HWUnitType HwUnit);

/** TRUE when Adc_Hw_InitHwUnit() succeeded for the unit. */
boolean Adc_Hw_MockIsHwUnitConfigured(Adc_HWUnitType HwUnit);

/** TRUE when the hardware trigger is enabled for the unit. */
boolean Adc_Hw_MockIsHardwareTriggerEnabled(Adc_HWUnitType HwUnit);

/** TRUE when the conversion-complete interrupt is enabled for the unit. */
boolean Adc_Hw_MockIsNotificationEnabled(Adc_HWUnitType HwUnit);

/** Number of conversions started on a unit. */
uint32 Adc_Hw_MockGetStartCount(Adc_HWUnitType HwUnit);

/** Last channel selected on a unit. */
Adc_ChannelType Adc_Hw_MockGetLastChannel(Adc_HWUnitType HwUnit);

#endif /* ADC_HW_MOCK_H */
