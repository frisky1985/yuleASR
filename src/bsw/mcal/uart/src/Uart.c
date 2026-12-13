/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP i.MX8M Mini
* Dependencies         : ...
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/*
 * @file Uart.c
 * @brief UART驱动核心实现
 * 
 * 硬件: i.MX8M Mini UART
 * 特性: 支持轮询/中断/DMA模式，FIFO，流控制
 */

#include "Uart.h"
#include "SchM_Uart.h"
#include "Dma.h"
#include "Gpt.h"

#if (UART_DEV_ERROR_DETECT == STD_ON)
#include "Det.h"
#endif

/*============================================================================
 * Hardware access is provided by the selected hw/<chip> backend.
 * This file must not know register offsets, bit fields or base addresses.
 *===========================================================================*/
#include "Uart_Hw.h"

/*============================================================================
 * 全局变量
 *===========================================================================*/
/* 驱动初始化状态 */
static boolean Uart_Initialized = FALSE;

/* 驱动配置指针 */
static const Uart_ConfigType* Uart_ConfigPtr = NULL_PTR;

/* 通道硬件访问由 hw/<chip> 后端提供 */

/* 通道状态跟踪 */
typedef struct {
    Uart_StatusType         Status;         /* 通道状态 */
    Uart_TxStatusType       TxStatus;       /* 发送状态 */
    Uart_RxStatusType       RxStatus;       /* 接收状态 */
    Uart_BufferType         TxBuffer;       /* 发送缓冲区 */
    Uart_BufferType         RxBuffer;       /* 接收缓冲区 */
    uint32                  TxStartTime;    /* 发送开始时间 */
    uint32                  RxStartTime;    /* 接收开始时间 */
    uint8                   ErrorCode;      /* 错误码 */
    boolean                 DmaActive;      /* DMA活动状态 */
} Uart_ChannelStateType;

static Uart_ChannelStateType Uart_ChannelState[UART_CHANNEL_COUNT];

/* 回调函数指针 */
static Uart_TxNotificationType   Uart_TxNotification[UART_CHANNEL_COUNT];
static Uart_RxNotificationType   Uart_RxNotification[UART_CHANNEL_COUNT];
static Uart_ErrorNotificationType Uart_ErrorNotification[UART_CHANNEL_COUNT];

/*============================================================================
 * 验证宏
 *===========================================================================*/
#if (UART_DEV_ERROR_DETECT == STD_ON)
    #define UART_VALIDATE_CHANNEL(Channel, ApiId)         do {             if ((Channel) >= UART_CHANNEL_COUNT) {                 Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID, (ApiId), UART_E_PARAM_CHANNEL);                 return E_NOT_OK;             }         } while(0)

    #define UART_VALIDATE_POINTER(Ptr, ApiId)         do {             if ((Ptr) == NULL_PTR) {                 Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID, (ApiId), UART_E_PARAM_POINTER);                 return E_NOT_OK;             }         } while(0)

    #define UART_VALIDATE_INITIALIZED(ApiId)         do {             if (Uart_Initialized == FALSE) {                 Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID, (ApiId), UART_E_UNINIT);                 return E_NOT_OK;             }         } while(0)
    #define UART_VALIDATE_INITIALIZED_VOID(ApiId)    do {             if (Uart_Initialized == FALSE) {                 Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID, (ApiId), UART_E_UNINIT);                 return;             }         } while(0)
#else
    #define UART_VALIDATE_CHANNEL(Channel, ApiId)
    #define UART_VALIDATE_POINTER(Ptr, ApiId)
    #define UART_VALIDATE_INITIALIZED(ApiId)
    #define UART_VALIDATE_INITIALIZED_VOID(ApiId)
#endif

/*============================================================================
 * 内部函数声明
 *===========================================================================*/
static uint32 Uart_GetCurrentTime(void);
/** @req SWS_Uart_00103 */
/** @req SWS_Uart_00103 */
static uint32 Uart_GetElapsedTime(uint32 StartTime);
/** @req SWS_Uart_00104 */
/** @req SWS_Uart_00104 */
static void Uart_HwDeInit(Uart_ChannelType Channel);
/** @req SWS_Uart_00106 */
/** @req SWS_Uart_00106 */
static void Uart_ProcessTxInterrupt(Uart_ChannelType Channel);
/** @req SWS_Uart_00107 */
/** @req SWS_Uart_00107 */
static void Uart_ProcessRxInterrupt(Uart_ChannelType Channel);
/** @req SWS_Uart_00108 */
/** @req SWS_Uart_00108 */
static void Uart_ProcessError(Uart_ChannelType Channel);

/*============================================================================
 * API实现
 *===========================================================================*/

/**
 * @brief UART驱动初始化
 * @param Config 驱动配置指针
 */
/** @req SWS_Uart_00001 */
/** @req SWS_Uart_00001 */
void Uart_Init(const Uart_ConfigType* Config)
{
    uint8 channel;
    uint8 channelCount;
    const Uart_Hw_CapabilitiesType* caps;
    
    #if (UART_DEV_ERROR_DETECT == STD_ON)
    if (Config == NULL_PTR) {
        (void)Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID, 
                        UART_SERVICE_ID_INIT, UART_E_PARAM_POINTER);
        return;
    }
    if (Uart_Initialized == TRUE) {
        (void)Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID, 
                        UART_SERVICE_ID_INIT, UART_E_ALREADY_INITIALIZED);
        return;
    }
    #endif
    
    /* 保存配置指针 */
    Uart_ConfigPtr = Config;
    Uart_Hw_Init();
    caps = Uart_Hw_GetCapabilities();

    /* Never walk past the platform array or the provider's routed channels. */
    channelCount = Config->ChannelCount;
    if (channelCount > UART_CHANNEL_COUNT) {
        #if (UART_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID,
                        UART_SERVICE_ID_INIT, UART_E_PARAM_CONFIG);
        #endif
        channelCount = UART_CHANNEL_COUNT;
    }
    if (channelCount > caps->ChannelCount) {
        channelCount = caps->ChannelCount;
    }

    /* 初始化所有通道 */
    for (channel = 0; channel < channelCount; channel++) {
        const Uart_ChannelConfigType* channelConfig = &Config->ChannelConfig[channel];

        /* 清零状态 */
        Uart_ChannelState[channel].Status = UART_STATE_READY;
        Uart_ChannelState[channel].TxStatus = UART_TX_IDLE;
        Uart_ChannelState[channel].RxStatus = UART_RX_IDLE;
        Uart_ChannelState[channel].ErrorCode = UART_E_NO_ERROR;
        Uart_ChannelState[channel].DmaActive = FALSE;

        if (Uart_Hw_IsChannelAvailable(channel) == FALSE) {
            /* Channel is not routed on this chip: skip silently. */
            Uart_ChannelState[channel].Status = UART_STATE_UNINIT;
            continue;
        }

        /* Reject configurations the provider cannot honour instead of
         * silently programming a different frame. */
        if ((channelConfig->HwHandshake != UART_HW_HANDSHAKE_NONE) &&
            (caps->SupportsHwFlowControl == FALSE)) {
            #if (UART_DEV_ERROR_DETECT == STD_ON)
            (void)Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID,
                            UART_SERVICE_ID_INIT, UART_E_PARAM_CONFIG);
            #endif
            Uart_ChannelState[channel].Status = UART_STATE_UNINIT;
            continue;
        }
        if ((channelConfig->DataBits != UART_DATA_BITS_8) &&
            (caps->Supports5To7DataBits == FALSE)) {
            #if (UART_DEV_ERROR_DETECT == STD_ON)
            (void)Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID,
                            UART_SERVICE_ID_INIT, UART_E_PARAM_DATABITS);
            #endif
            Uart_ChannelState[channel].Status = UART_STATE_UNINIT;
            continue;
        }

        /* 硬件初始化 */
        if (Uart_Hw_InitChannel(channel, channelConfig) != E_OK) {
            #if (UART_DEV_ERROR_DETECT == STD_ON)
            (void)Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID,
                            UART_SERVICE_ID_INIT, UART_E_PARAM_BAUDRATE);
            #endif
            Uart_ChannelState[channel].Status = UART_STATE_UNINIT;
        }
    }
    
    Uart_Initialized = TRUE;
}

/**
 * @brief UART驱动反初始化
 */
/** @req SWS_Uart_00002 */
/** @req SWS_Uart_00002 */
void Uart_DeInit(void)
{
    uint8 channel;
    
    UART_VALIDATE_INITIALIZED_VOID(UART_SERVICE_ID_DEINIT);
    
    /* 反初始化所有通道 */
    for (channel = 0; channel < Uart_ConfigPtr->ChannelCount; channel++) {
        Uart_HwDeInit(channel);
        
        Uart_ChannelState[channel].Status = UART_STATE_UNINIT;
        Uart_ChannelState[channel].TxStatus = UART_TX_IDLE;
        Uart_ChannelState[channel].RxStatus = UART_RX_IDLE;
    }
    
    Uart_ConfigPtr = NULL_PTR;
    Uart_Initialized = FALSE;
}

/**
 * @brief 硬件反初始化
 */
/** @req SWS_Uart_00110 */
/** @req SWS_Uart_00104 */
static void Uart_HwDeInit(Uart_ChannelType Channel)
{
    Uart_Hw_DeInitChannel(Channel);
}


/**
 * @brief 轮询方式发送数据
 * @param Channel 通道ID
 * @param Data 数据指针
 * @param Length 数据长度
 * @return E_OK成功，E_NOT_OK失败
 */
/** @req SWS_Uart_00003 */
/** @req SWS_Uart_00003 */
Std_ReturnType Uart_Send(
    Uart_ChannelType Channel,
    const uint8* Data,
    uint32 Length
)
{
    UART_VALIDATE_CHANNEL(Channel, UART_SERVICE_ID_SEND);
    UART_VALIDATE_POINTER(Data, UART_SERVICE_ID_SEND);
    UART_VALIDATE_INITIALIZED(UART_SERVICE_ID_SEND);

    /* Zero-length transmission is a parameter error (T2: unit-test
     * contract — reject before touching channel state). */
    if (Length == 0U) {
        #if (UART_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID,
                        UART_SERVICE_ID_SEND, UART_E_PARAM_LENGTH);
        #endif
        return E_NOT_OK;
    }
    
    const Uart_ChannelConfigType* ChannelConfig = &Uart_ConfigPtr->ChannelConfig[Channel];
    Uart_ChannelStateType* state = &Uart_ChannelState[Channel];
    uint32 i;
    uint32 startTime;
    
    /* 检查通道状态 */
    if ((state->Status == UART_STATE_TX_BUSY) || (state->Status == UART_STATE_TX_RX_BUSY)) {
        #if (UART_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID, 
                        UART_SERVICE_ID_SEND, UART_E_TX_BUSY);
        #endif
        return E_NOT_OK;
    }
    
    /* 设置通道状态 */
    if (state->Status == UART_STATE_RX_BUSY) {
        state->Status = UART_STATE_TX_RX_BUSY;
    } else {
        state->Status = UART_STATE_TX_BUSY;
    }
    state->TxStatus = UART_TX_ACTIVE;
    state->TxBuffer.Buffer = (uint8*)Data;
    state->TxBuffer.Length = Length;
    state->TxBuffer.Transferred = 0;
    state->TxBuffer.Result = UART_RESULT_PENDING;
    
    /* 轮询方式发送 */
    startTime = Uart_GetCurrentTime();
    
    for (i = 0; i < Length; i++) {
        /* 等待TX FIFO可用 */
        while (Uart_Hw_IsTxReady(Channel) == FALSE) {
            if (Uart_GetElapsedTime(startTime) > ChannelConfig->TxTimeout) {
                state->TxBuffer.Result = UART_RESULT_TIMEOUT;
                state->TxStatus = UART_TX_ERROR;
                state->Status = (state->Status == UART_STATE_TX_RX_BUSY) ? 
                                UART_STATE_RX_BUSY : UART_STATE_READY;
                return E_NOT_OK;
            }
        }
        
        /* 写入数据 */
        Uart_Hw_WriteByte(Channel, Data[i]);
        state->TxBuffer.Transferred++;
    }
    
    /* 等待传输完成 */
    while (Uart_Hw_IsTxComplete(Channel) == FALSE) {
        if (Uart_GetElapsedTime(startTime) > ChannelConfig->TxTimeout) {
            state->TxBuffer.Result = UART_RESULT_TIMEOUT;
            state->TxStatus = UART_TX_ERROR;
            state->Status = (state->Status == UART_STATE_TX_RX_BUSY) ? 
                            UART_STATE_RX_BUSY : UART_STATE_READY;
            return E_NOT_OK;
        }
    }
    
    /* 发送完成 */
    state->TxBuffer.Result = UART_RESULT_OK;
    state->TxStatus = UART_TX_COMPLETE;
    state->Status = (state->Status == UART_STATE_TX_RX_BUSY) ? 
                    UART_STATE_RX_BUSY : UART_STATE_READY;
    
    /* 调用回调 */
    if (Uart_TxNotification[Channel] != NULL_PTR) {
        Uart_TxNotification[Channel]();
    }
    
    return E_OK;
}

/**
 * @brief DMA方式发送数据
 */
/** @req SWS_Uart_00004 */
/** @req SWS_Uart_00004 */
Std_ReturnType Uart_SendDMA(
    Uart_ChannelType Channel,
    const uint8* Data,
    uint32 Length
)
{
    #if (UART_DMA_SUPPORT == STD_ON)
    UART_VALIDATE_CHANNEL(Channel, UART_SERVICE_ID_SENDDMA);
    UART_VALIDATE_POINTER(Data, UART_SERVICE_ID_SENDDMA);
    UART_VALIDATE_INITIALIZED(UART_SERVICE_ID_SENDDMA);
    
    const Uart_ChannelConfigType* ChannelConfig = &Uart_ConfigPtr->ChannelConfig[Channel];
    Uart_ChannelStateType* state = &Uart_ChannelState[Channel];
    
    if (ChannelConfig->DmaEnabled == FALSE) {
        return E_NOT_OK;
    }
    
    /* 检查通道状态 */
    if ((state->Status == UART_STATE_TX_BUSY) || (state->Status == UART_STATE_TX_RX_BUSY)) {
        return E_NOT_OK;
    }
    
    /* 设置通道状态 */
    if (state->Status == UART_STATE_RX_BUSY) {
        state->Status = UART_STATE_TX_RX_BUSY;
    } else {
        state->Status = UART_STATE_TX_BUSY;
    }
    state->TxStatus = UART_TX_ACTIVE;
    state->TxBuffer.Buffer = (uint8*)Data;
    state->TxBuffer.Length = Length;
    state->TxBuffer.Transferred = 0;
    state->TxBuffer.Result = UART_RESULT_PENDING;
    state->DmaActive = TRUE;
    
    /* 配置DMA */
    Dma_ConfigType dmaConfig;
    dmaConfig.Channel = ChannelConfig->DmaTxChannel;
    dmaConfig.SourceAddr = (uint32)Data;
    dmaConfig.DestAddr = (uint32)Uart_Hw_GetDataAddress(Channel);
    dmaConfig.TransferSize = Length;
    dmaConfig.SourceInc = TRUE;
    dmaConfig.DestInc = FALSE;
    dmaConfig.TransferWidth = DMA_WIDTH_8BIT;
    dmaConfig.Mode = DMA_MODE_NORMAL;
    
    /* 启动DMA传输 */
    Uart_Hw_SetDmaRequest(Channel, TRUE, FALSE);
    Dma_InitChannel(&dmaConfig);
    Dma_EnableChannel(ChannelConfig->DmaTxChannel);
    
    return E_OK;
    #else
    (void)Channel;
    (void)Data;
    (void)Length;
    return E_NOT_OK;
    #endif
}

/**
 * @brief 中断方式发送数据
 */
/** @req SWS_Uart_00005 */
/** @req SWS_Uart_00005 */
Std_ReturnType Uart_SendInterrupt(
    Uart_ChannelType Channel,
    const uint8* Data,
    uint32 Length
)
{
    UART_VALIDATE_CHANNEL(Channel, UART_SERVICE_ID_SEND);
    UART_VALIDATE_POINTER(Data, UART_SERVICE_ID_SEND);
    UART_VALIDATE_INITIALIZED(UART_SERVICE_ID_SEND);
    
    Uart_ChannelStateType* state = &Uart_ChannelState[Channel];
    
    /* 检查通道状态 */
    if ((state->Status == UART_STATE_TX_BUSY) || (state->Status == UART_STATE_TX_RX_BUSY)) {
        return E_NOT_OK;
    }
    
    /* 设置通道状态 */
    if (state->Status == UART_STATE_RX_BUSY) {
        state->Status = UART_STATE_TX_RX_BUSY;
    } else {
        state->Status = UART_STATE_TX_BUSY;
    }
    state->TxStatus = UART_TX_ACTIVE;
    state->TxBuffer.Buffer = (uint8*)Data;
    state->TxBuffer.Length = Length;
    state->TxBuffer.Transferred = 0;
    state->TxBuffer.Result = UART_RESULT_PENDING;
    state->TxStartTime = Uart_GetCurrentTime();
    
    /* 使能发送中断 */
    Uart_Hw_SetTxInterrupt(Channel, TRUE);
    
    return E_OK;
}

/**
 * @brief 轮询方式接收数据
 */
/** @req SWS_Uart_00006 */
/** @req SWS_Uart_00006 */
Std_ReturnType Uart_Receive(
    Uart_ChannelType Channel,
    uint8* Buffer,
    uint32 Length
)
{
    UART_VALIDATE_CHANNEL(Channel, UART_SERVICE_ID_RECEIVE);
    UART_VALIDATE_POINTER(Buffer, UART_SERVICE_ID_RECEIVE);
    UART_VALIDATE_INITIALIZED(UART_SERVICE_ID_RECEIVE);
    
    const Uart_ChannelConfigType* ChannelConfig = &Uart_ConfigPtr->ChannelConfig[Channel];
    Uart_ChannelStateType* state = &Uart_ChannelState[Channel];
    uint32 i;
    uint32 startTime;
    
    /* 检查通道状态 */
    if ((state->Status == UART_STATE_RX_BUSY) || (state->Status == UART_STATE_TX_RX_BUSY)) {
        #if (UART_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID, 
                        UART_SERVICE_ID_RECEIVE, UART_E_RX_BUSY);
        #endif
        return E_NOT_OK;
    }
    
    /* 设置通道状态 */
    if (state->Status == UART_STATE_TX_BUSY) {
        state->Status = UART_STATE_TX_RX_BUSY;
    } else {
        state->Status = UART_STATE_RX_BUSY;
    }
    state->RxStatus = UART_RX_ACTIVE;
    state->RxBuffer.Buffer = Buffer;
    state->RxBuffer.Length = Length;
    state->RxBuffer.Transferred = 0;
    state->RxBuffer.Result = UART_RESULT_PENDING;
    
    startTime = Uart_GetCurrentTime();
    
    for (i = 0; i < Length; i++) {
        /* 等待RX FIFO就绪 */
        while (Uart_Hw_IsRxReady(Channel) == FALSE) {
            if (Uart_GetElapsedTime(startTime) > ChannelConfig->RxTimeout) {
                state->RxBuffer.Result = UART_RESULT_TIMEOUT;
                state->RxStatus = UART_RX_ERROR;
                state->Status = (state->Status == UART_STATE_TX_RX_BUSY) ? 
                                UART_STATE_TX_BUSY : UART_STATE_READY;
                return E_NOT_OK;
            }
            
            /* 检查错误 */
            if (Uart_Hw_HasOverrun(Channel) != FALSE) {
                state->ErrorCode = UART_E_OVERRUN;
                state->RxBuffer.Result = UART_RESULT_ERROR;
                state->RxStatus = UART_RX_ERROR;
                state->Status = (state->Status == UART_STATE_TX_RX_BUSY) ? 
                                UART_STATE_TX_BUSY : UART_STATE_READY;
                Uart_Hw_ClearErrors(Channel); /* 清除标志 */
                return E_NOT_OK;
            }
        }
        
        /* 读取数据 */
        Buffer[i] = Uart_Hw_ReadByte(Channel);
        state->RxBuffer.Transferred++;
    }
    
    /* 接收完成 */
    state->RxBuffer.Result = UART_RESULT_OK;
    state->RxStatus = UART_RX_COMPLETE;
    state->Status = (state->Status == UART_STATE_TX_RX_BUSY) ? 
                    UART_STATE_TX_BUSY : UART_STATE_READY;
    
    /* 调用回调 */
    if (Uart_RxNotification[Channel] != NULL_PTR) {
        Uart_RxNotification[Channel]();
    }
    
    return E_OK;
}

/**
 * @brief DMA方式接收数据
 */
/** @req SWS_Uart_00007 */
/** @req SWS_Uart_00007 */
Std_ReturnType Uart_ReceiveDMA(
    Uart_ChannelType Channel,
    uint8* Buffer,
    uint32 Length
)
{
    #if (UART_DMA_SUPPORT == STD_ON)
    UART_VALIDATE_CHANNEL(Channel, UART_SERVICE_ID_RECEIVEDMA);
    UART_VALIDATE_POINTER(Buffer, UART_SERVICE_ID_RECEIVEDMA);
    UART_VALIDATE_INITIALIZED(UART_SERVICE_ID_RECEIVEDMA);
    
    const Uart_ChannelConfigType* ChannelConfig = &Uart_ConfigPtr->ChannelConfig[Channel];
    Uart_ChannelStateType* state = &Uart_ChannelState[Channel];
    
    if (ChannelConfig->DmaEnabled == FALSE) {
        return E_NOT_OK;
    }
    
    /* 检查通道状态 */
    if ((state->Status == UART_STATE_RX_BUSY) || (state->Status == UART_STATE_TX_RX_BUSY)) {
        return E_NOT_OK;
    }
    
    /* 设置通道状态 */
    if (state->Status == UART_STATE_TX_BUSY) {
        state->Status = UART_STATE_TX_RX_BUSY;
    } else {
        state->Status = UART_STATE_RX_BUSY;
    }
    state->RxStatus = UART_RX_ACTIVE;
    state->RxBuffer.Buffer = Buffer;
    state->RxBuffer.Length = Length;
    state->RxBuffer.Transferred = 0;
    state->RxBuffer.Result = UART_RESULT_PENDING;
    state->DmaActive = TRUE;
    
    /* 配置DMA */
    Dma_ConfigType dmaConfig;
    dmaConfig.Channel = ChannelConfig->DmaRxChannel;
    dmaConfig.SourceAddr = (uint32)Uart_Hw_GetDataAddress(Channel);
    dmaConfig.DestAddr = (uint32)Buffer;
    dmaConfig.TransferSize = Length;
    dmaConfig.SourceInc = FALSE;
    dmaConfig.DestInc = TRUE;
    dmaConfig.TransferWidth = DMA_WIDTH_8BIT;
    dmaConfig.Mode = DMA_MODE_NORMAL;
    
    /* 启动DMA传输 */
    Uart_Hw_SetDmaRequest(Channel, FALSE, TRUE);
    Dma_InitChannel(&dmaConfig);
    Dma_EnableChannel(ChannelConfig->DmaRxChannel);
    
    return E_OK;
    #else
    (void)Channel;
    (void)Buffer;
    (void)Length;
    return E_NOT_OK;
    #endif
}

/**
 * @brief 中断方式接收数据
 */
/** @req SWS_Uart_00008 */
/** @req SWS_Uart_00008 */
Std_ReturnType Uart_ReceiveInterrupt(
    Uart_ChannelType Channel,
    uint8* Buffer,
    uint32 Length
)
{
    UART_VALIDATE_CHANNEL(Channel, UART_SERVICE_ID_RECEIVE);
    UART_VALIDATE_POINTER(Buffer, UART_SERVICE_ID_RECEIVE);
    UART_VALIDATE_INITIALIZED(UART_SERVICE_ID_RECEIVE);
    
    Uart_ChannelStateType* state = &Uart_ChannelState[Channel];
    
    /* 检查通道状态 */
    if ((state->Status == UART_STATE_RX_BUSY) || (state->Status == UART_STATE_TX_RX_BUSY)) {
        return E_NOT_OK;
    }
    
    /* 设置通道状态 */
    if (state->Status == UART_STATE_TX_BUSY) {
        state->Status = UART_STATE_TX_RX_BUSY;
    } else {
        state->Status = UART_STATE_RX_BUSY;
    }
    state->RxStatus = UART_RX_ACTIVE;
    state->RxBuffer.Buffer = Buffer;
    state->RxBuffer.Length = Length;
    state->RxBuffer.Transferred = 0;
    state->RxBuffer.Result = UART_RESULT_PENDING;
    state->RxStartTime = Uart_GetCurrentTime();
    
    /* 使能接收中断 */
    Uart_Hw_SetRxInterrupt(Channel, TRUE);
    
    return E_OK;
}



/**
 * @brief 获取通道状态
 */
/** @req SWS_Uart_00009 */
/** @req SWS_Uart_00009 */
Uart_StatusType Uart_GetStatus(Uart_ChannelType Channel)
{
    if (Channel >= UART_CHANNEL_COUNT) {
        return UART_STATE_ERROR;
    }
    
    if (Uart_Initialized == FALSE) {
        return UART_STATE_UNINIT;
    }
    
    return Uart_ChannelState[Channel].Status;
}

/**
 * @brief 获取发送结果
 */
/** @req SWS_Uart_00010 */
/** @req SWS_Uart_00010 */
Uart_ResultType Uart_GetTxResult(Uart_ChannelType Channel)
{
    UART_VALIDATE_CHANNEL(Channel, UART_SERVICE_ID_GETSTATUS);
    
    return Uart_ChannelState[Channel].TxBuffer.Result;
}

/**
 * @brief 获取接收结果
 */
/** @req SWS_Uart_00011 */
/** @req SWS_Uart_00011 */
Uart_ResultType Uart_GetRxResult(Uart_ChannelType Channel)
{
    UART_VALIDATE_CHANNEL(Channel, UART_SERVICE_ID_GETSTATUS);
    
    return Uart_ChannelState[Channel].RxBuffer.Result;
}

/**
 * @brief 设置波特率
 */
/** @req SWS_Uart_00012 */
/** @req SWS_Uart_00012 */
Std_ReturnType Uart_SetBaudRate(Uart_ChannelType Channel, uint32 BaudRate)
{
    UART_VALIDATE_CHANNEL(Channel, UART_SERVICE_ID_SETBAUDRATE);
    UART_VALIDATE_INITIALIZED(UART_SERVICE_ID_SETBAUDRATE);
    
    if (BaudRate == 0U ) {
        #if (UART_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID, 
                        UART_SERVICE_ID_SETBAUDRATE, UART_E_PARAM_BAUDRATE);
        #endif
        return E_NOT_OK;
    }
    
    if (Uart_ChannelState[Channel].Status != UART_STATE_READY) {
        return E_NOT_OK;
    }
    
    if (Uart_Hw_SetBaudRate(Channel, BaudRate) != E_OK) {
        #if (UART_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID, 
                        UART_SERVICE_ID_SETBAUDRATE, UART_E_PARAM_BAUDRATE);
        #endif
        return E_NOT_OK;
    }
    
    return E_OK;
}

/**
 * @brief 使能中断
 */
/** @req SWS_Uart_00013 */
/** @req SWS_Uart_00013 */
void Uart_EnableInterrupt(Uart_ChannelType Channel)
{
    if ((Channel >= UART_CHANNEL_COUNT) || (Uart_Initialized == FALSE)) {
        return;
    }
    
    Uart_Hw_SetInterrupts(Channel, TRUE);
}

/**
 * @brief 禁用中断
 */
/** @req SWS_Uart_00014 */
/** @req SWS_Uart_00014 */
void Uart_DisableInterrupt(Uart_ChannelType Channel)
{
    if (Channel >= UART_CHANNEL_COUNT) {
        return;
    }
    
    Uart_Hw_SetInterrupts(Channel, FALSE);
}

/**
 * @brief 清除FIFO
 */
/** @req SWS_Uart_00015 */
/** @req SWS_Uart_00015 */
void Uart_ClearFIFO(Uart_ChannelType Channel)
{
    if ((Channel >= UART_CHANNEL_COUNT) || (Uart_Initialized == FALSE)) {
        return;
    }
    
    #if (UART_FIFO_SUPPORT == STD_ON)
    Uart_Hw_ClearFifo(Channel);
    #endif
}

/**
 * @brief 中断处理函数
 */
/** @req SWS_Uart_00016 */
/** @req SWS_Uart_00016 */
void Uart_IsrHandler(Uart_ChannelType Channel)
{
    if ((Channel >= UART_CHANNEL_COUNT) || (Uart_Initialized == FALSE)) {
        return;
    }
    
    if (Uart_Hw_IsRxReady(Channel) != FALSE) {
        Uart_ProcessRxInterrupt(Channel);
    }
    
    if (Uart_Hw_IsTxReady(Channel) != FALSE) {
        Uart_ProcessTxInterrupt(Channel);
    }
    
    if ((Uart_Hw_HasOverrun(Channel) != FALSE) || (Uart_Hw_HasBreak(Channel) != FALSE)) {
        Uart_ProcessError(Channel);
    }
    
    Uart_Hw_ClearErrors(Channel);
}

/**
 * @brief 主函数
 */
/** @req SWS_Uart_00017 */
/** @req SWS_Uart_00017 */
void Uart_MainFunction(void)
{
    uint8 channel;
    Uart_ChannelStateType* state;
    
    if (Uart_Initialized == FALSE) {
        return;
    }
    
    for (channel = 0; channel < Uart_ConfigPtr->ChannelCount; channel++) {
        state = &Uart_ChannelState[channel];
        
        if (((state->Status == UART_STATE_TX_BUSY) || (state->Status == UART_STATE_TX_RX_BUSY))
            && (state->TxStatus == UART_TX_ACTIVE)) {
            if (Uart_GetElapsedTime(state->TxStartTime) > 
                Uart_ConfigPtr->ChannelConfig[channel].TxTimeout) {
                state->TxBuffer.Result = UART_RESULT_TIMEOUT;
                state->TxStatus = UART_TX_ERROR;
/** @req SWS_Uart_00018 */
                /** @req SWS_Uart_00018 */
                Uart_Abort(channel);
            }
        }
        
        if (((state->Status == UART_STATE_RX_BUSY) || (state->Status == UART_STATE_TX_RX_BUSY))
            && (state->RxStatus == UART_RX_ACTIVE)) {
            if (Uart_GetElapsedTime(state->RxStartTime) > 
                Uart_ConfigPtr->ChannelConfig[channel].RxTimeout) {
                state->RxBuffer.Result = UART_RESULT_TIMEOUT;
                state->RxStatus = UART_RX_ERROR;
/** @req SWS_Uart_00018 */
                /** @req SWS_Uart_00018 */
                Uart_Abort(channel);
            }
        }
    }
}

/**
 * @brief 传输中止
 */
/** @req SWS_Uart_00018 */
/** @req SWS_Uart_00018 */
void Uart_Abort(Uart_ChannelType Channel)
{
    if ((Channel >= UART_CHANNEL_COUNT) || (Uart_Initialized == FALSE)) {
        return;
    }
    
    Uart_ChannelStateType* state = &Uart_ChannelState[Channel];
    
    Uart_Hw_SetInterrupts(Channel, FALSE);
    Uart_Hw_SetDmaRequest(Channel, FALSE, FALSE);
    
    #if (UART_DMA_SUPPORT == STD_ON)
    if ((state->DmaActive) != 0U) {
        Dma_DisableChannel(Uart_ConfigPtr->ChannelConfig[Channel].DmaTxChannel);
        Dma_DisableChannel(Uart_ConfigPtr->ChannelConfig[Channel].DmaRxChannel);
        state->DmaActive = FALSE;
    }
    #endif
    
    state->Status = UART_STATE_READY;
    state->TxStatus = UART_TX_IDLE;
    state->RxStatus = UART_RX_IDLE;
}

#if (UART_VERSION_INFO_API == STD_ON)
/** @req SWS_Uart_00019 */
/** @req SWS_Uart_00019 */
void Uart_GetVersionInfo(Std_VersionInfoType* VersionInfo)
{
    if (VersionInfo == NULL_PTR) {
        #if (UART_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(UART_MODULE_ID, UART_INSTANCE_ID, 
                        UART_SERVICE_ID_GETVERSIONINFO, UART_E_PARAM_POINTER);
        #endif
        return;
    }
    
    VersionInfo->vendorID = UART_VENDOR_ID;
    VersionInfo->moduleID = UART_MODULE_ID;
    VersionInfo->sw_major_version = UART_SW_MAJOR_VERSION;
    VersionInfo->sw_minor_version = UART_SW_MINOR_VERSION;
    VersionInfo->sw_patch_version = UART_SW_PATCH_VERSION;
}
#endif

/* 辅助函数 */
/** @req SWS_Uart_00112 */
/** @req SWS_Uart_00102 */
static uint32 Uart_GetCurrentTime(void)
{
    return Gpt_GetTimeElapsed(0);
}

/** @req SWS_Uart_00113 */
/** @req SWS_Uart_00103 */
static uint32 Uart_GetElapsedTime(uint32 StartTime)
{
    uint32 current = Uart_GetCurrentTime();
    return (current >= StartTime) ? (current - StartTime) : ((0xFFFFFFFF - StartTime) + current);
}

/** @req SWS_Uart_00114 */
/** @req SWS_Uart_00106 */
static void Uart_ProcessTxInterrupt(Uart_ChannelType Channel)
{
    Uart_ChannelStateType* state = &Uart_ChannelState[Channel];
    
    if (state->TxBuffer.Transferred >= state->TxBuffer.Length) {
        state->TxStatus = UART_TX_COMPLETE;
        state->TxBuffer.Result = UART_RESULT_OK;
        state->Status = (state->Status == UART_STATE_TX_RX_BUSY) ? UART_STATE_RX_BUSY : UART_STATE_READY;
        Uart_Hw_SetTxInterrupt(Channel, FALSE);
        if (Uart_TxNotification[Channel] != NULL_PTR) {
            Uart_TxNotification[Channel]();
        }
        return;
    }
    
    Uart_Hw_WriteByte(Channel, state->TxBuffer.Buffer[state->TxBuffer.Transferred]);
    state->TxBuffer.Transferred++;
}

/** @req SWS_Uart_00115 */
/** @req SWS_Uart_00107 */
static void Uart_ProcessRxInterrupt(Uart_ChannelType Channel)
{
    Uart_ChannelStateType* state = &Uart_ChannelState[Channel];
    
    if (state->RxBuffer.Transferred >= state->RxBuffer.Length) {
        state->RxStatus = UART_RX_COMPLETE;
        state->RxBuffer.Result = UART_RESULT_OK;
        state->Status = (state->Status == UART_STATE_TX_RX_BUSY) ? UART_STATE_TX_BUSY : UART_STATE_READY;
        Uart_Hw_SetRxInterrupt(Channel, FALSE);
        if (Uart_RxNotification[Channel] != NULL_PTR) {
            Uart_RxNotification[Channel]();
        }
        return;
    }
    
    state->RxBuffer.Buffer[state->RxBuffer.Transferred] = Uart_Hw_ReadByte(Channel);
    state->RxBuffer.Transferred++;
}

/** @req SWS_Uart_00116 */
/** @req SWS_Uart_00108 */
static void Uart_ProcessError(Uart_ChannelType Channel)
{
    Uart_ChannelStateType* state = &Uart_ChannelState[Channel];
    
    if (Uart_Hw_HasOverrun(Channel) != FALSE) { state->ErrorCode = UART_E_OVERRUN; }
    else if (Uart_Hw_HasBreak(Channel) != FALSE) { state->ErrorCode = UART_E_BREAK; }
    
    state->Status = UART_STATE_ERROR;
    if (Uart_ErrorNotification[Channel] != NULL_PTR) {
        Uart_ErrorNotification[Channel](state->ErrorCode);
    }
    Uart_Hw_ClearErrors(Channel);
}

#ifdef UART_UNIT_TEST
/**
 * @brief Reset all driver-internal state (unit-test seam only).
 *
 * The selected hardware backend owns its own reset; tests call
 * Uart_Hw_MockReset() explicitly when they need a clean provider.
 */
void Uart_TestReset(void)
{
    uint8 channel;

    Uart_Initialized = FALSE;
    Uart_ConfigPtr = NULL_PTR;

    for (channel = 0U; channel < UART_CHANNEL_COUNT; channel++) {
        Uart_ChannelState[channel].Status = UART_STATE_UNINIT;
        Uart_ChannelState[channel].TxStatus = UART_TX_IDLE;
        Uart_ChannelState[channel].RxStatus = UART_RX_IDLE;
        Uart_ChannelState[channel].TxBuffer.Buffer = NULL_PTR;
        Uart_ChannelState[channel].TxBuffer.Length = 0U;
        Uart_ChannelState[channel].TxBuffer.Transferred = 0U;
        Uart_ChannelState[channel].TxBuffer.Result = UART_RESULT_OK;
        Uart_ChannelState[channel].RxBuffer.Buffer = NULL_PTR;
        Uart_ChannelState[channel].RxBuffer.Length = 0U;
        Uart_ChannelState[channel].RxBuffer.Transferred = 0U;
        Uart_ChannelState[channel].RxBuffer.Result = UART_RESULT_OK;
        Uart_ChannelState[channel].TxStartTime = 0U;
        Uart_ChannelState[channel].RxStartTime = 0U;
        Uart_ChannelState[channel].ErrorCode = UART_E_NO_ERROR;
        Uart_ChannelState[channel].DmaActive = FALSE;
        Uart_TxNotification[channel] = NULL_PTR;
        Uart_RxNotification[channel] = NULL_PTR;
        Uart_ErrorNotification[channel] = NULL_PTR;
    }
}
#endif
