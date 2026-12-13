/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : Port.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Port_Hw.h
 * @brief Port hardware backend contract.
 *
 * This header is the ONLY interface between the chip-independent Port driver
 * logic (src/Port.c) and the target hardware.  One implementation is selected
 * at build time from hw/<chip>/Port_Hw.c; see src/bsw/mcal/CMakeLists.txt.
 *
 * Rules for backend implementers:
 *  - No AUTOSAR API (Port_*) may be called from a backend.
 *  - No DET reporting: parameter validation belongs to the generic layer.
 *  - Pin encoding is (port << 8) | pinIndex.  The generic layer guarantees
 *    pinIndex < 32 before calling a backend.
 *  - SetPinMode()/ConfigurePinPad() must preserve register fields owned by
 *    other pins or by the mux/pad configuration they do not touch.
 */

#ifndef PORT_HW_H
#define PORT_HW_H

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "Std_Types.h"
#include "Port.h"

/*==================================================================================================
*                                          TYPE DEFINITIONS
==================================================================================================*/

/*==================================================================================================
*                                   FUNCTION PROTOTYPES
==================================================================================================*/

/**
 * @brief One-time hardware initialization (clock gating, global resets).
 *
 * Called by Port_Init() before any per-pin configuration.
 */
void Port_Hw_Init(void);

/**
 * @brief Reports whether Pin is routed to a controllable pad on this chip.
 * @param[in] Pin Encoded pin identifier
 * @return TRUE if the pin exists and is routed, FALSE otherwise
 */
boolean Port_Hw_IsPinAvailable(Port_PinType Pin);

/**
 * @brief Applies the pin mux selection for Mode.
 * @param[in] Pin  Encoded pin identifier
 * @param[in] Mode AUTOSAR port pin mode
 */
void Port_Hw_SetPinMode(Port_PinType Pin, Port_PinModeType Mode);

/**
 * @brief Applies electrical pad settings (pull, buffers) for a pin.
 * @param[in] Pin    Encoded pin identifier
 * @param[in] Config Validated pin configuration
 */
void Port_Hw_ConfigurePinPad(Port_PinType Pin, const Port_PinConfigType* Config);

/**
 * @brief Sets the GPIO direction of a pin.
 * @param[in] Pin       Encoded pin identifier
 * @param[in] Direction PORT_PIN_IN or PORT_PIN_OUT
 */
void Port_Hw_SetPinDirection(Port_PinType Pin, Port_PinDirectionType Direction);

/**
 * @brief Drives the output latch of a pin (effective once direction is OUT).
 * @param[in] Pin   Encoded pin identifier
 * @param[in] Level Initial/updated output level
 */
void Port_Hw_WritePin(Port_PinType Pin, Port_PinLevelType Level);

#endif /* PORT_HW_H */
