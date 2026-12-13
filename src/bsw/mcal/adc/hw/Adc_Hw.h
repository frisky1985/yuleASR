/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : Adc.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Adc_Hw.h
 * @brief Adc hardware backend contract.
 *
 * This header is the ONLY interface between the chip-independent Adc driver
 * logic (src/Adc.c) and the target hardware.  One implementation is selected
 * at build time from hw/<chip>/Adc_Hw.c; see src/bsw/mcal/CMakeLists.txt.
 *
 * The backend owns everything that is physical: instance selection, clock
 * gating, resolution/sample-time programming, calibration and the result
 * register layout.  The generic layer owns the AUTOSAR API, DET validation,
 * group/result bookkeeping, the conversion timeout and the plausibility /
 * self-check diagnostics.
 *
 * Rules for backend implementers:
 *  - No AUTOSAR API (Adc_*) may be called from a backend.
 *  - No DET reporting: parameter validation belongs to the generic layer.
 *  - HwUnit is the logical AUTOSAR hardware unit (index into Adc_Config.HwUnits)
 *    and Channel is the logical AUTOSAR channel.  The generic layer calls
 *    Adc_Hw_IsHwUnitAvailable()/Adc_Hw_IsChannelAvailable() before every other
 *    call, but a backend must still return safely for an unmapped unit/channel.
 *  - StartConversion must return immediately; the generic layer polls
 *    Adc_Hw_IsConversionComplete() with its own timeout.  A backend must never
 *    block.
 *  - Adc_Hw_InitHwUnit() returns E_NOT_OK when calibration fails; the generic
 *    layer records the failure for Adc_SelfGroupCheck().
 */

#ifndef ADC_HW_H
#define ADC_HW_H

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "Std_Types.h"
#include "Adc.h"

/*==================================================================================================
*                                   FUNCTION PROTOTYPES
==================================================================================================*/

/**
 * @brief One-time module initialization (clock gating, global resets).
 *
 * Called once by Adc_Init() before any per-unit configuration.
 */
void Adc_Hw_Init(void);

/**
 * @brief Reports whether a hardware unit exists on this chip.
 * @param[in] HwUnit Logical AUTOSAR hardware unit
 * @return TRUE when the unit is routed to real hardware, FALSE otherwise
 */
boolean Adc_Hw_IsHwUnitAvailable(Adc_HWUnitType HwUnit);

/**
 * @brief Reports whether a channel is routed on this chip.
 * @param[in] HwUnit  Logical AUTOSAR hardware unit
 * @param[in] Channel Logical AUTOSAR channel
 * @return TRUE when the channel maps to real hardware, FALSE otherwise
 */
boolean Adc_Hw_IsChannelAvailable(Adc_HWUnitType HwUnit, Adc_ChannelType Channel);

/**
 * @brief Configures and calibrates one hardware unit.
 * @param[in] HwUnit Logical AUTOSAR hardware unit
 * @param[in] Config Validated unit configuration
 * @return E_OK when calibration succeeded, E_NOT_OK otherwise
 */
Std_ReturnType Adc_Hw_InitHwUnit(Adc_HWUnitType HwUnit, const Adc_HWUnitConfigType* Config);

/**
 * @brief Disables one hardware unit (called from Adc_DeInit()).
 * @param[in] HwUnit Logical AUTOSAR hardware unit
 */
void Adc_Hw_DeInitHwUnit(Adc_HWUnitType HwUnit);

/**
 * @brief Starts a single software-triggered conversion on a channel.
 * @param[in] HwUnit  Logical AUTOSAR hardware unit
 * @param[in] Channel Logical AUTOSAR channel
 */
void Adc_Hw_StartConversion(Adc_HWUnitType HwUnit, Adc_ChannelType Channel);

/**
 * @brief Reports whether the active conversion has finished.
 * @param[in] HwUnit Logical AUTOSAR hardware unit
 * @return TRUE when a result is available
 */
boolean Adc_Hw_IsConversionComplete(Adc_HWUnitType HwUnit);

/**
 * @brief Reads the result of the last completed conversion.
 * @param[in] HwUnit Logical AUTOSAR hardware unit
 * @return Raw conversion result
 */
Adc_ValueGroupType Adc_Hw_ReadResult(Adc_HWUnitType HwUnit);

/**
 * @brief Aborts the active conversion on a unit.
 * @param[in] HwUnit Logical AUTOSAR hardware unit
 */
void Adc_Hw_StopConversion(Adc_HWUnitType HwUnit);

/**
 * @brief Enables or disables the hardware trigger of a unit.
 * @param[in] HwUnit Logical AUTOSAR hardware unit
 * @param[in] Enable TRUE to select an external trigger, FALSE for software
 */
void Adc_Hw_SetHardwareTrigger(Adc_HWUnitType HwUnit, boolean Enable);

/**
 * @brief Enables or disables the conversion-complete interrupt of a unit.
 * @param[in] HwUnit Logical AUTOSAR hardware unit
 * @param[in] Enable TRUE to enable the notification interrupt
 */
void Adc_Hw_EnableNotification(Adc_HWUnitType HwUnit, boolean Enable);

#endif /* ADC_HW_H */
