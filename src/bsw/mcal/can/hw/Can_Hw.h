/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : Can.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Can_Hw.h
 * @brief Can hardware backend contract.
 *
 * This header is the ONLY interface between the chip-independent Can driver
 * logic (src/Can.c) and the target hardware.  One implementation is selected
 * at build time from hw/<chip>/Can_Hw.c; see src/bsw/mcal/CMakeLists.txt.
 *
 * The backend owns everything that is physical: controller instances, module
 * enable, freeze/halt handshakes, bit-timing registers, message-buffer layout
 * (ID/data/control word packing), interrupt masks and flag registers.  The
 * generic layer owns the AUTOSAR API, DET validation, controller-state
 * bookkeeping, DLC validation and error-state derivation.
 *
 * Rules for backend implementers:
 *  - No AUTOSAR API (Can_*) may be called from a backend.
 *  - No DET reporting: parameter validation belongs to the generic layer.
 *  - Controller is the logical AUTOSAR controller index; MbIndex is the
 *    controller-local message-buffer index in [0, CAN_NUM_HOH/NumControllers).
 *    The generic layer calls Can_Hw_IsControllerAvailable() first, but a
 *    backend must still return safely for an unmapped controller.
 *  - Flag masks returned by Can_Hw_Get*Flags() use the hardware bit positions
 *    (bit N == message buffer N) and may be written back verbatim to
 *    Can_Hw_Clear*Flags().
 */

#ifndef CAN_HW_H
#define CAN_HW_H

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "Std_Types.h"
#include "Can.h"

/*==================================================================================================
*                                   FUNCTION PROTOTYPES
==================================================================================================*/

/** One-time module initialization (clock gating, global resets). */
void Can_Hw_Init(void);

/** TRUE when the controller index is routed to real hardware. */
boolean Can_Hw_IsControllerAvailable(uint8 Controller);

/**
 * @brief Resets and configures one controller (still in freeze/stop mode).
 * @param[in] Controller Logical controller index
 * @param[in] Config     Validated controller configuration
 * @return E_OK when the controller is stopped and ready, E_NOT_OK otherwise
 */
Std_ReturnType Can_Hw_InitController(uint8 Controller, const Can_ControllerConfigType* Config);

/**
 * @brief Enters or leaves freeze mode.
 * @param[in] Controller Logical controller index
 * @param[in] Started    TRUE to leave freeze (start), FALSE to enter freeze
 * @return E_OK on success, E_NOT_OK when the handshake times out
 */
Std_ReturnType Can_Hw_SetControllerMode(uint8 Controller, boolean Started);

/**
 * @brief Controls the controller interrupt mask.
 * @param[in] Controller        Logical controller index
 * @param[in] Enabled           TRUE to enable, FALSE to mask everything
 * @param[in] BusOffProcessing  TRUE to include bus-off/error interrupts
 */
void Can_Hw_SetInterruptsEnabled(uint8 Controller, boolean Enabled, boolean BusOffProcessing);

/** TRUE when the transmit mailbox is inactive (free for a new frame). */
boolean Can_Hw_IsTxMailboxFree(uint8 Controller, uint8 MbIndex);

/**
 * @brief Writes and activates a transmit message buffer.
 * @param[in] Controller Logical controller index
 * @param[in] MbIndex    Controller-local mailbox index
 * @param[in] PduInfo    Validated PDU (classic or FD)
 * @return E_OK on success, E_NOT_OK for an unmapped controller/mailbox
 */
Std_ReturnType Can_Hw_WriteFrame(uint8 Controller, uint8 MbIndex, const Can_PduType* PduInfo);

/** Raw transmit-complete flags (bit N == mailbox N) limited to the region. */
uint32 Can_Hw_GetTxCompleteFlags(uint8 Controller, uint8 FirstMb, uint8 MbCount);

/** Clears the given transmit-complete flags (write-one-to-clear). */
void Can_Hw_ClearTxCompleteFlags(uint8 Controller, uint32 Flags);

/** Raw receive-pending flags (bit N == mailbox N) limited to the region. */
uint32 Can_Hw_GetRxPendingFlags(uint8 Controller, uint8 FirstMb, uint8 MbCount);

/** Clears the given receive-pending flags (write-one-to-clear). */
void Can_Hw_ClearRxPendingFlags(uint8 Controller, uint32 Flags);

/** Reads the hardware transmit/receive error counters. */
void Can_Hw_GetErrorCounters(uint8 Controller, uint8* TxErrorCounter, uint8* RxErrorCounter);

/** TRUE when the controller signalled bus-off. */
boolean Can_Hw_IsBusOff(uint8 Controller);

/** Clears the bus-off interrupt flag. */
void Can_Hw_ClearBusOff(uint8 Controller);

/** TRUE when the controller signalled a wakeup. */
boolean Can_Hw_IsWakeup(uint8 Controller);

#endif /* CAN_HW_H */
