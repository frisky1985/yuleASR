/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : LinSlave_Hal.h, LinSlave_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file LinSlave_Hal.c
 * @brief LinSlave HAL 层 - 串口/Break检测操作委托给所选后端 provider
 * @version 2.0.0
 * @note 具体 UART 寄存器、波特率编程与 Break 检测由 hw/<chip> 后端实现；
 *       本层只做能力检查与调用转发，能力缺失时初始化返回 E_NOT_OK，
 *       发送类接口不会产生任何总线动作。
 */

#include "LinSlave_Hal.h"
#include "LinSlave_Hw.h"

/**
 * @brief UART初始化
 */
/** @req SWS_Lin_00060 */
Std_ReturnType LinSlave_Hal_UartInit(uint32_t BaudRate)
{
    if (LinSlave_Hw_GetCapabilities()->SupportsUartInit == FALSE) {
        return E_NOT_OK;
    }

    return LinSlave_Hw_UartInit((uint32)BaudRate);
}

/**
 * @brief 发送单字节
 */
/** @req SWS_Lin_00061 */
void LinSlave_Hal_UartSend(uint8 Data)
{
    if (LinSlave_Hw_GetCapabilities()->SupportsByteTransmission == FALSE) {
        return;
    }

    (void)LinSlave_Hw_SendByte(Data);
}

/**
 * @brief 发送缓冲区
 */
/** @req SWS_Lin_00062 */
void LinSlave_Hal_UartSendBuffer(const uint8* Buffer, uint8 Length)
{
    uint8 i;

    if (Buffer == NULL_PTR) {
        return;
    }

    for (i = 0U; i < Length; i++) {
        LinSlave_Hal_UartSend(Buffer[i]);
    }
}

/**
 * @brief 使能接收中断
 */
/** @req SWS_Lin_00063 */
void LinSlave_Hal_EnableRxInterrupt(void)
{
    if (LinSlave_Hw_GetCapabilities()->SupportsInterruptControl != FALSE) {
        LinSlave_Hw_EnableRxInterrupt();
    }
}

/**
 * @brief 禁能接收中断
 */
/** @req SWS_Lin_00064 */
void LinSlave_Hal_DisableRxInterrupt(void)
{
    if (LinSlave_Hw_GetCapabilities()->SupportsInterruptControl != FALSE) {
        LinSlave_Hw_DisableRxInterrupt();
    }
}

/**
 * @brief 使能Break检测
 */
/** @req SWS_Lin_00065 */
void LinSlave_Hal_EnableBreakDetection(void)
{
    if (LinSlave_Hw_GetCapabilities()->SupportsBreakDetection != FALSE) {
        LinSlave_Hw_EnableBreakDetection();
    }
}

/**
 * @brief 禁能Break检测
 */
/** @req SWS_Lin_00066 */
void LinSlave_Hal_DisableBreakDetection(void)
{
    if (LinSlave_Hw_GetCapabilities()->SupportsBreakDetection != FALSE) {
        LinSlave_Hw_DisableBreakDetection();
    }
}

/**
 * @brief 获取当前时间戳 (毫秒)
 */
/** @req SWS_Lin_00067 */
uint32_t LinSlave_Hal_GetTimestampMs(void)
{
    return (uint32_t)LinSlave_Hw_GetTimestampMs();
}

/**
 * @brief 微秒级延时
 */
/** @req SWS_Lin_00068 */
void LinSlave_Hal_DelayUs(uint16_t Microseconds)
{
    LinSlave_Hw_DelayUs((uint16)Microseconds);
}
