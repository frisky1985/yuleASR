/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Platform             : chip-independent
 * Dependencies         : Std_Types.h
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

/**
 * @file LinSlave_Hw.h
 * @brief LinSlave UART/break-detect backend contract.
 *
 * The LinSlave stack owns header parsing, PID validation, checksum handling,
 * the config table, TP and UDS. A provider owns only the serial port: UART
 * bring-up and baud rate programming, response byte transmission, RX
 * interrupt gating, break detection arming, the millisecond time base and the
 * microsecond delay used for inter-byte timing.
 *
 * A provider without a usable serial port reports the matching capability as
 * FALSE. LinSlave_Hal_* then refuses the call and LinSlave_Init fails instead
 * of reporting an initialized node whose responses never reach the bus.
 */
#ifndef LINSLAVE_HW_H
#define LINSLAVE_HW_H

#include "Std_Types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    boolean SupportsUartInit;
    boolean SupportsByteTransmission;
    boolean SupportsInterruptControl;
    boolean SupportsBreakDetection;
    boolean SupportsTimebase;
} LinSlave_Hw_CapabilitiesType;

/** Returns the static capability descriptor of the selected provider. */
const LinSlave_Hw_CapabilitiesType* LinSlave_Hw_GetCapabilities(void);

/** Brings up the UART (pins, frame format, baud rate) and enables the port. */
Std_ReturnType LinSlave_Hw_UartInit(uint32 BaudRate);

/** Queues one response byte on the bus. */
Std_ReturnType LinSlave_Hw_SendByte(uint8 Data);

void LinSlave_Hw_EnableRxInterrupt(void);
void LinSlave_Hw_DisableRxInterrupt(void);

/** Arms the break-detect hardware/firmware path. */
void LinSlave_Hw_EnableBreakDetection(void);
void LinSlave_Hw_DisableBreakDetection(void);

/** Millisecond time base used by the LinSlave timeouts. */
uint32 LinSlave_Hw_GetTimestampMs(void);

/** Microsecond delay used for inter-byte timing. */
void LinSlave_Hw_DelayUs(uint16 Microseconds);

#ifdef __cplusplus
}
#endif

#endif /* LINSLAVE_HW_H */
