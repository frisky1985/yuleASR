/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : host / SIL
* Dependencies         : Can_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Can_Hw_Mock.h
 * @brief Test controls for the in-memory Can hardware backend.
 */

#ifndef CAN_HW_MOCK_H
#define CAN_HW_MOCK_H

#include "Can_Hw.h"

/** Clears all controller state and restores defaults (all controllers available). */
void Can_Hw_MockReset(void);

/** Selects whether a controller is routed to hardware. */
void Can_Hw_MockSetControllerAvailable(uint8 Controller, boolean Available);

/** FALSE makes Can_Hw_InitController() report a failure. */
void Can_Hw_MockSetInitFails(uint8 Controller, boolean Fails);

/** FALSE makes Can_Hw_SetControllerMode() report a failure. */
void Can_Hw_MockSetModeFails(uint8 Controller, boolean Fails);

/** Selects whether a transmit mailbox reports free. */
void Can_Hw_MockSetTxMailboxFree(uint8 Controller, uint8 MbIndex, boolean Free);

/** Presets the transmit-complete / receive-pending flag registers. */
void Can_Hw_MockSetTxFlags(uint8 Controller, uint32 Flags);
void Can_Hw_MockSetRxFlags(uint8 Controller, uint32 Flags);

/** Presets the error counters and the bus-off / wakeup flags. */
void Can_Hw_MockSetErrorCounters(uint8 Controller, uint8 TxErrorCounter, uint8 RxErrorCounter);
void Can_Hw_MockSetBusOff(uint8 Controller, boolean BusOff);
void Can_Hw_MockSetWakeup(uint8 Controller, boolean Wakeup);

/** Number of times Can_Hw_Init() has been called since the last reset. */
uint32 Can_Hw_MockGetInitCount(void);

/** TRUE when the controller was successfully initialized. */
boolean Can_Hw_MockIsConfigured(uint8 Controller);

/** Last mode requested: TRUE = started, FALSE = stopped. */
boolean Can_Hw_MockIsStarted(uint8 Controller);

/** Interrupt-mask state last programmed. */
boolean Can_Hw_MockIsInterruptsEnabled(uint8 Controller);
boolean Can_Hw_MockIsBusOffInterruptEnabled(uint8 Controller);

/** Number of frames written through Can_Hw_WriteFrame(). */
uint32 Can_Hw_MockGetWriteCount(uint8 Controller);

/** Last mailbox, id, DLC and FD flag written for a controller. */
uint8 Can_Hw_MockGetLastMailbox(uint8 Controller);
uint32 Can_Hw_MockGetLastId(uint8 Controller);
uint8 Can_Hw_MockGetLastDlc(uint8 Controller);
boolean Can_Hw_MockGetLastFd(uint8 Controller);
uint8 Can_Hw_MockGetLastPayloadByte(uint8 Controller, uint8 Index);

/** TRUE when Can_Hw_ClearBusOff() was called. */
boolean Can_Hw_MockIsBusOffCleared(uint8 Controller);

#endif /* CAN_HW_MOCK_H */
