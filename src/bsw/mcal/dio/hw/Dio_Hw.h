/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : Dio.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Dio_Hw.h
 * @brief Dio hardware backend contract.
 *
 * This header is the ONLY interface between the chip-independent Dio driver
 * logic (src/Dio.c) and the target hardware.  One implementation is selected
 * at build time from hw/<chip>/Dio_Hw.c; see src/bsw/mcal/CMakeLists.txt.
 *
 * Rules for backend implementers:
 *  - No AUTOSAR API (Dio_*) may be called from a backend.
 *  - No DET reporting: parameter validation belongs to the generic layer.
 *  - PortId has already been validated by the generic layer, but a backend
 *    must still return safely for an unrouted port (defensive coding).
 *  - Dio_Hw_WriteChannelGroup() and Dio_Hw_MaskedWritePort() perform a
 *    read-modify-write on the port data register and MUST be atomic with
 *    respect to other Dio calls on the same port (interrupt protection is
 *    backend-owned).
 */

#ifndef DIO_HW_H
#define DIO_HW_H

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "Std_Types.h"
#include "Dio.h"

/*==================================================================================================
*                                      DEFINES AND MACROS
==================================================================================================*/

/*==================================================================================================
*                                          TYPE DEFINITIONS
==================================================================================================*/

/*==================================================================================================
*                                   FUNCTION PROTOTYPES
==================================================================================================*/

/**
 * @brief One-time hardware initialization for the configured DIO ports.
 *
 * Called by Dio_Init().  Pin multiplexing and direction are owned by the Port
 * driver; this hook only prepares whatever the backend needs.
 */
void Dio_Hw_Init(void);

/**
 * @brief Reports whether PortId is routed to a GPIO instance on this chip.
 *
 * @param[in] PortId Logical AUTOSAR port identifier
 * @return TRUE if the port maps to real hardware, FALSE otherwise
 */
boolean Dio_Hw_IsPortAvailable(Dio_PortType PortId);

/**
 * @brief Reads a single pin.
 * @param[in] PortId Logical port identifier
 * @param[in] Pin    Pin index within the port (0..31)
 * @return STD_HIGH or STD_LOW
 */
Dio_LevelType Dio_Hw_ReadChannel(Dio_PortType PortId, uint8 Pin);

/**
 * @brief Drives a single pin.
 * @param[in] PortId Logical port identifier
 * @param[in] Pin    Pin index within the port (0..31)
 * @param[in] Level  Level to drive
 */
void Dio_Hw_WriteChannel(Dio_PortType PortId, uint8 Pin, Dio_LevelType Level);

/**
 * @brief Toggles a single pin.
 * @param[in] PortId Logical port identifier
 * @param[in] Pin    Pin index within the port (0..31)
 * @return Level of the pin AFTER the toggle
 */
Dio_LevelType Dio_Hw_FlipChannel(Dio_PortType PortId, uint8 Pin);

/**
 * @brief Reads the whole port.
 * @param[in] PortId Logical port identifier
 * @return Current pin levels of the port
 */
Dio_PortLevelType Dio_Hw_ReadPort(Dio_PortType PortId);

/**
 * @brief Writes the whole port.
 * @param[in] PortId Logical port identifier
 * @param[in] Level  Value to drive on the port
 */
void Dio_Hw_WritePort(Dio_PortType PortId, Dio_PortLevelType Level);

/**
 * @brief Writes only the bits selected by Mask (atomic read-modify-write).
 * @param[in] PortId Logical port identifier
 * @param[in] Level  Level bits to apply
 * @param[in] Mask   Bits to update
 */
void Dio_Hw_MaskedWritePort(Dio_PortType PortId, Dio_PortLevelType Level, Dio_PortLevelType Mask);

/**
 * @brief Reads a group of adjoining bits.
 * @param[in] PortId Logical port identifier
 * @param[in] Mask   Bit mask of the group within the port
 * @param[in] Offset Right shift applied after masking
 * @return Extracted group value
 */
Dio_PortLevelType Dio_Hw_ReadChannelGroup(Dio_PortType PortId, Dio_PortLevelType Mask, uint8 Offset);

/**
 * @brief Writes a group of adjoining bits (atomic read-modify-write).
 * @param[in] PortId Logical port identifier
 * @param[in] Mask   Bit mask of the group within the port
 * @param[in] Offset Left shift applied to Level before masking
 * @param[in] Level  Group value to apply
 */
void Dio_Hw_WriteChannelGroup(Dio_PortType PortId, Dio_PortLevelType Mask, uint8 Offset,
                              Dio_PortLevelType Level);

#endif /* DIO_HW_H */
