/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Platform             : chip-independent
 * Dependencies         : Std_Types.h
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

/**
 * @file LinMaster_Hw.h
 * @brief LinMaster UART/bus backend contract.
 *
 * The LinMaster stack owns the LIN state machine, PID/checksum arithmetic,
 * scheduling and diagnostics. A provider owns only the serial port behind it:
 * UART bring-up and baud rate programming, byte transmission, break
 * generation (13+ dominant bits), interrupt gating, the millisecond time base
 * and the bus level. None of that can be expressed portably, so it must not be
 * reimplemented in LinMaster_Hal.c.
 *
 * A provider without a usable serial port reports the matching capability as
 * FALSE. LinMaster_Hal_* then refuses the call instead of returning
 * LINMASTER_OK for a byte that never left the chip, and LinMaster_Init fails
 * instead of reporting an initialized module on top of absent hardware.
 */
#ifndef LINMASTER_HW_H
#define LINMASTER_HW_H

#include "Std_Types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    boolean SupportsUartInit;
    boolean SupportsByteTransmission;
    boolean SupportsBreakGeneration;
    boolean SupportsInterruptControl;
    boolean SupportsBusStateMonitoring;
} LinMaster_Hw_CapabilitiesType;

/** Returns the static capability descriptor of the selected provider. */
const LinMaster_Hw_CapabilitiesType* LinMaster_Hw_GetCapabilities(void);

/** Brings up the UART (pins, frame format, baud rate) and enables the port. */
Std_ReturnType LinMaster_Hw_UartInit(uint16 BaudRate);

/** Queues one byte on the bus. */
Std_ReturnType LinMaster_Hw_SendByte(uint8 Byte);

/** Drives the bus dominant for at least 13 bit times, then releases it. */
Std_ReturnType LinMaster_Hw_SendBreak(void);

void LinMaster_Hw_EnableRxInterrupt(void);
void LinMaster_Hw_DisableRxInterrupt(void);
void LinMaster_Hw_EnableTxInterrupt(void);
void LinMaster_Hw_DisableTxInterrupt(void);

/** Millisecond time base used by the LinMaster state-machine timeouts. */
uint32 LinMaster_Hw_GetCurrentTimeMs(void);

/** Millisecond delay used between frames. */
void LinMaster_Hw_DelayMs(uint16 DelayMs);

/**
 * Current bus level: 0 = dominant, 1 = recessive.
 * Returns 0xFF when the provider cannot observe the bus level.
 */
uint8 LinMaster_Hw_GetBusState(void);

#ifdef __cplusplus
}
#endif

#endif /* LINMASTER_HW_H */
