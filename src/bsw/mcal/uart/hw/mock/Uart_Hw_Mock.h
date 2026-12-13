/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Uart - mock backend test control
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *
 * @file    Uart_Hw_Mock.h
 * @brief   Test-only control and observation surface for hw/mock/Uart_Hw.c.
 *          Never include from production code.
 *================================================================================================*/

#ifndef UART_HW_MOCK_H
#define UART_HW_MOCK_H

#include "Std_Types.h"

void    Uart_Hw_MockReset(void);
void    Uart_Hw_MockSetChannelAvailable(uint8 Channel, boolean Available);
void    Uart_Hw_MockSetBaudRateFails(uint8 Channel, boolean Fail);
void    Uart_Hw_MockSetTxReady(uint8 Channel, boolean Ready);
void    Uart_Hw_MockSetTxComplete(uint8 Channel, boolean Complete);
void    Uart_Hw_MockSetRxReady(uint8 Channel, boolean Ready);
void    Uart_Hw_MockSetOverrun(uint8 Channel, boolean Set);
void    Uart_Hw_MockSetBreak(uint8 Channel, boolean Set);
void    Uart_Hw_MockPushRxByte(uint8 Channel, uint8 Data);

uint8   Uart_Hw_MockGetInitCount(uint8 Channel);
boolean Uart_Hw_MockIsConfigured(uint8 Channel);
uint32  Uart_Hw_MockGetBaudRate(uint8 Channel);
uint32  Uart_Hw_MockGetTxByteCount(uint8 Channel);
uint8   Uart_Hw_MockGetTxByte(uint8 Channel, uint32 Index);
uint32  Uart_Hw_MockGetReadCount(uint8 Channel);
boolean Uart_Hw_MockIsTxInterruptEnabled(uint8 Channel);
boolean Uart_Hw_MockIsRxInterruptEnabled(uint8 Channel);
boolean Uart_Hw_MockIsDmaTxEnabled(uint8 Channel);
boolean Uart_Hw_MockIsDmaRxEnabled(uint8 Channel);
uintptr Uart_Hw_MockGetDataAddress(uint8 Channel);

#endif /* UART_HW_MOCK_H */
