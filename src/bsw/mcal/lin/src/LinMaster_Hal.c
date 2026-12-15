/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : LinMaster_Hal.h, LinMaster_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file LinMaster_Hal.c
 * @brief LinMaster HAL 层 - 串口/总线操作委托给所选后端 provider
 * @version 2.0.0
 * @note 具体 UART 寄存器、波特率编程与 Break 时序由 hw/<chip> 后端实现；
 *       本层只做能力检查与状态映射，能力缺失时返回 LINMASTER_NOT_OK，
 *       不会为从未发出的字节返回成功。
 */

#include "LinMaster_Hal.h"
#include "LinMaster_Hw.h"

/**
 * @brief 初始化UART
 */
/** @req SWS_Lin_00040 */
LinMaster_StatusType LinMaster_Hal_UartInit(uint16 BaudRate)
{
    if (LinMaster_Hw_GetCapabilities()->SupportsUartInit == FALSE) {
        return LINMASTER_NOT_OK;
    }

    return (LinMaster_Hw_UartInit(BaudRate) == E_OK) ? LINMASTER_OK : LINMASTER_NOT_OK;
}

/**
 * @brief 发送单个字节
 */
/** @req SWS_Lin_00041 */
LinMaster_StatusType LinMaster_Hal_SendByte(uint8 Byte)
{
    if (LinMaster_Hw_GetCapabilities()->SupportsByteTransmission == FALSE) {
        return LINMASTER_NOT_OK;
    }

    return (LinMaster_Hw_SendByte(Byte) == E_OK) ? LINMASTER_OK : LINMASTER_NOT_OK;
}

/**
 * @brief 发送Break字段 (13+ 位显性电平)
 */
/** @req SWS_Lin_00042 */
LinMaster_StatusType LinMaster_Hal_SendBreak(void)
{
    if (LinMaster_Hw_GetCapabilities()->SupportsBreakGeneration == FALSE) {
        return LINMASTER_NOT_OK;
    }

    return (LinMaster_Hw_SendBreak() == E_OK) ? LINMASTER_OK : LINMASTER_NOT_OK;
}

/**
 * @brief 发送数据块
 */
/** @req SWS_Lin_00043 */
LinMaster_StatusType LinMaster_Hal_SendBlock(const uint8* DataPtr, uint8 Length)
{
    uint8 i;

    if ((DataPtr == NULL_PTR) || (Length == 0U) ) {
        return LINMASTER_NOT_OK;
    }

    for (i = 0; i < Length; i++) {
        /** @req SWS_Lin_00041 */
        if (LinMaster_Hal_SendByte(DataPtr[i]) != LINMASTER_OK) {
            return LINMASTER_NOT_OK;
        }
    }

    return LINMASTER_OK;
}

/**
 * @brief 使能接收中断
 */
/** @req SWS_Lin_00044 */
void LinMaster_Hal_EnableRxInterrupt(void)
{
    if (LinMaster_Hw_GetCapabilities()->SupportsInterruptControl != FALSE) {
        LinMaster_Hw_EnableRxInterrupt();
    }
}

/**
 * @brief 禁能接收中断
 */
/** @req SWS_Lin_00045 */
void LinMaster_Hal_DisableRxInterrupt(void)
{
    if (LinMaster_Hw_GetCapabilities()->SupportsInterruptControl != FALSE) {
        LinMaster_Hw_DisableRxInterrupt();
    }
}

/**
 * @brief 使能发送完成中断
 */
/** @req SWS_Lin_00046 */
void LinMaster_Hal_EnableTxInterrupt(void)
{
    if (LinMaster_Hw_GetCapabilities()->SupportsInterruptControl != FALSE) {
        LinMaster_Hw_EnableTxInterrupt();
    }
}

/**
 * @brief 禁能发送完成中断
 */
/** @req SWS_Lin_00047 */
void LinMaster_Hal_DisableTxInterrupt(void)
{
    if (LinMaster_Hw_GetCapabilities()->SupportsInterruptControl != FALSE) {
        LinMaster_Hw_DisableTxInterrupt();
    }
}

/**
 * @brief 获取当前时间 (毫秒)
 */
/** @req SWS_Lin_00048 */
uint32 LinMaster_Hal_GetCurrentTimeMs(void)
{
    return LinMaster_Hw_GetCurrentTimeMs();
}

/**
 * @brief 延迟函数 (毫秒)
 */
/** @req SWS_Lin_00049 */
void LinMaster_Hal_DelayMs(uint16 DelayMs)
{
    LinMaster_Hw_DelayMs(DelayMs);
}

/**
 * @brief 获取总线状态
 * @return 总线状态 (0=显性, 1=隐性, 0xFF=该后端不可观测)
 */
/** @req SWS_Lin_00050 */
uint8 LinMaster_Hal_GetBusState(void)
{
    if (LinMaster_Hw_GetCapabilities()->SupportsBusStateMonitoring == FALSE) {
        return 0xFFU;
    }

    return LinMaster_Hw_GetBusState();
}
