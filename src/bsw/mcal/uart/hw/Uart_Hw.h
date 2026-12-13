/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Uart - hardware backend contract
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *
 * @file    Uart_Hw.h
 * @brief   Chip-independent contract between the generic UART driver and a
 *          chip-specific provider.
 *
 * Rules for providers:
 *  - This header must not include any chip/platform header.
 *  - Providers must not call Uart_* APIs and must not report DET.
 *  - Channel numbers are AUTOSAR logical channels. Mapping to physical
 *    instances is the provider's responsibility.
 *  - Every accessor must be safe for an unmapped channel (no fault, no
 *    register access); IsChannelAvailable() is the capability probe.
 *================================================================================================*/

#ifndef UART_HW_H
#define UART_HW_H

#include "Std_Types.h"
#include "Uart.h"

/*--------------------------------------------------------------------------------------------------
 * Capability descriptor
 *
 * The generic driver validates the ECUC configuration against these values
 * instead of using chip #ifdefs. A missing capability is reported as a DET
 * error, never silently mis-programmed.
 *------------------------------------------------------------------------------------------------*/
typedef struct
{
    uint8   ChannelCount;           /* Number of logical channels routed to hardware */
    uint8   FifoDepth;              /* Hardware FIFO depth (0 = no FIFO) */
    boolean SupportsDma;            /* DMA request lines available */
    boolean SupportsHwFlowControl;  /* RTS/CTS supported by the provider */
    boolean Supports5To7DataBits;   /* 5/6/7-bit frames supported */
    boolean SupportsBreakDetect;    /* Hardware break detection available */
} Uart_Hw_CapabilitiesType;

/*--------------------------------------------------------------------------------------------------
 * Lifecycle
 *------------------------------------------------------------------------------------------------*/
void              Uart_Hw_Init(void);
const Uart_Hw_CapabilitiesType* Uart_Hw_GetCapabilities(void);

boolean           Uart_Hw_IsChannelAvailable(Uart_ChannelType Channel);
Std_ReturnType    Uart_Hw_InitChannel(Uart_ChannelType Channel,
                                      const Uart_ChannelConfigType* Config);
void              Uart_Hw_DeInitChannel(Uart_ChannelType Channel);

/*--------------------------------------------------------------------------------------------------
 * Baud rate
 *------------------------------------------------------------------------------------------------*/
Std_ReturnType    Uart_Hw_SetBaudRate(Uart_ChannelType Channel, uint32 BaudRate);

/*--------------------------------------------------------------------------------------------------
 * Transmit path
 *------------------------------------------------------------------------------------------------*/
boolean           Uart_Hw_IsTxReady(Uart_ChannelType Channel);
boolean           Uart_Hw_IsTxComplete(Uart_ChannelType Channel);
void              Uart_Hw_WriteByte(Uart_ChannelType Channel, uint8 Data);
void              Uart_Hw_SetTxInterrupt(Uart_ChannelType Channel, boolean Enable);

/*--------------------------------------------------------------------------------------------------
 * Receive path / error flags
 *------------------------------------------------------------------------------------------------*/
boolean           Uart_Hw_IsRxReady(Uart_ChannelType Channel);
uint8             Uart_Hw_ReadByte(Uart_ChannelType Channel);
boolean           Uart_Hw_HasOverrun(Uart_ChannelType Channel);
boolean           Uart_Hw_HasBreak(Uart_ChannelType Channel);
void              Uart_Hw_ClearErrors(Uart_ChannelType Channel);
void              Uart_Hw_SetRxInterrupt(Uart_ChannelType Channel, boolean Enable);

/*--------------------------------------------------------------------------------------------------
 * Shared controls
 *------------------------------------------------------------------------------------------------*/
void              Uart_Hw_SetInterrupts(Uart_ChannelType Channel, boolean Enable);
void              Uart_Hw_ClearFifo(Uart_ChannelType Channel);
void              Uart_Hw_SetDmaRequest(Uart_ChannelType Channel,
                                        boolean TxEnable, boolean RxEnable);
uintptr           Uart_Hw_GetDataAddress(Uart_ChannelType Channel);

#endif /* UART_HW_H */
