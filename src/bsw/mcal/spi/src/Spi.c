/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : Spi.h, Spi_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/*
 * @file Spi.c
 * @brief SPI driver - chip-independent logic.
 * @req SHALL_SPI - SPI driver implementation
 *
 * All hardware access is delegated to the backend contract in Spi_Hw.h. The
 * backend is selected at build time from hw/<chip>/, so this file contains no
 * chip conditionals, no register addresses and no DMA controller details.
 */

#include "Spi.h"
#include "Spi_Hw.h"

/* 外部函数声明: transfer timeout time base */
extern uint32 Gpt_GetTimeElapsed(uint8 Channel);

#if (SPI_DEV_ERROR_DETECT == STD_ON)
#include "Det.h"

/* Version check */
#if defined(SPI_AR_RELEASE_MAJOR_VERSION) && (SPI_AR_RELEASE_MAJOR_VERSION != 4u)
#error "Spi: AR major mismatch"
#endif
#if defined(SPI_AR_RELEASE_MINOR_VERSION) && (SPI_AR_RELEASE_MINOR_VERSION != 4u)
#error "Spi: AR minor mismatch"
#endif
#endif

/* 全局变量 */
static boolean Spi_Initialized = FALSE;
static const Spi_ConfigType* Spi_ConfigPtr = NULL_PTR;
static Spi_StatusType Spi_Status = SPI_UNINIT;

typedef struct {
    Spi_JobResultType       JobResult;
    uint8                   ActiveDevice;
    const uint8*            TxBuffer;
    uint8*                  RxBuffer;
    uint32                  Length;
    uint32                  Transferred;
    uint32                  StartTime;
} Spi_ChannelStateType;

static Spi_ChannelStateType Spi_ChannelState[SPI_CHANNEL_COUNT];

/* 验证宏 */
#if (SPI_DEV_ERROR_DETECT == STD_ON)
    #define SPI_VALIDATE_INITIALIZED(ApiId)         do { if (Spi_Initialized == FALSE) {             Det_ReportError(SPI_MODULE_ID, 0, (ApiId), SPI_E_UNINIT);             return E_NOT_OK; } } while(0)
#else
    #define SPI_VALIDATE_INITIALIZED(ApiId)
#endif

/* 前向声明 */
/** @req SWS_Spi_00101 */
static void Spi_ApplyDeviceClock(uint8 Channel, uint32 BaudRate);
/** @req SWS_Spi_00102 */
static uint32 Spi_GetCurrentTime(void);
/** @req SWS_Spi_00103 */
static uint32 Spi_GetElapsedTime(uint32 StartTime);

#ifdef SPI_UNIT_TEST
/** Test seam: restores the pre-init state so every test starts clean. */
void Spi_TestReset(void)
{
    uint8 ch;

    Spi_Initialized = FALSE;
    Spi_ConfigPtr = NULL_PTR;
    Spi_Status = SPI_UNINIT;

    for (ch = 0U; ch < (uint8)SPI_CHANNEL_COUNT; ch++)
    {
        Spi_ChannelState[ch].JobResult = SPI_JOB_OK;
        Spi_ChannelState[ch].ActiveDevice = 0xFFU;
        Spi_ChannelState[ch].TxBuffer = NULL_PTR;
        Spi_ChannelState[ch].RxBuffer = NULL_PTR;
        Spi_ChannelState[ch].Length = 0U;
        Spi_ChannelState[ch].Transferred = 0U;
        Spi_ChannelState[ch].StartTime = 0U;
    }
}
#endif

/**
 * @brief SPI初始化
 * @req SHALL_SPI - SPI初始化
 */
/** @req SWS_Spi_00001 */
void Spi_Init(const Spi_ConfigType* Config)
{
    uint8 i;

    if (Config == NULL_PTR) {
        #if (SPI_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(SPI_MODULE_ID, 0, SPI_SERVICE_ID_INIT, SPI_E_PARAM_POINTER);
        #endif
        return;
    }

    Spi_ConfigPtr = Config;
    Spi_Hw_Init();

    for (i = 0U; (i < Config->ChannelCount) && (i < (uint8)SPI_CHANNEL_COUNT); i++) {
        const Spi_ChannelConfigType* chCfg = &Config->ChannelConfig[i];

        /* Unmapped channels stay untouched: a configuration that names more
         * channels than the chip provides must not program a wrong instance. */
        if (Spi_Hw_IsChannelAvailable(i) != FALSE) {
            Spi_Hw_ConfigureChannel(i, chCfg);
            Spi_Hw_SelectDevice(i, 0U);
        }

        Spi_ChannelState[i].JobResult = SPI_JOB_OK;
        Spi_ChannelState[i].ActiveDevice = 0xFFU;
        Spi_ChannelState[i].Length = 0U;
        Spi_ChannelState[i].Transferred = 0U;
    }

    Spi_Initialized = TRUE;
    Spi_Status = SPI_IDLE;
}

/**
 * @brief 内部波特率设置
 * @req SHALL_SPI - 内部波特率设置
 */
/** @req SWS_Spi_00104 */
static void Spi_ApplyDeviceClock(uint8 Channel, uint32 BaudRate)
{
    Spi_Hw_SetBaudRate(Channel, BaudRate);
}

/**
 * @brief SPI反初始化
 * @req SHALL_SPI - SPI反初始化
 */
/** @req SWS_Spi_00002 */
Std_ReturnType Spi_DeInit(void)
{
    uint8 i;

    SPI_VALIDATE_INITIALIZED(SPI_SERVICE_ID_DEINIT);

    /* 防御: SPI_DEV_ERROR_DETECT=OFF 时 SPI_VALIDATE_INITIALIZED 为空宏,
     * 未初始化调用会直访后端 (host 测试/异常路径) — 无条件兜底 */
    if (Spi_Initialized != TRUE) {
        return E_NOT_OK;
    }

    for (i = 0U; i < (uint8)SPI_CHANNEL_COUNT; i++) {
        if (Spi_Hw_IsChannelAvailable(i) != FALSE) {
            Spi_Hw_DeInitChannel(i);
        }
    }

    Spi_ConfigPtr = NULL_PTR;
    Spi_Initialized = FALSE;
    Spi_Status = SPI_UNINIT;

    return E_OK;
}

/**
 * @brief 同步传输
 * @req SHALL_SPI - 同步传输
 */
/** @req SWS_Spi_00003 */
Std_ReturnType Spi_SyncTransmit(uint8 DeviceId, const uint8* TxData, uint8* RxData, uint32 Length)
{
    const Spi_ExternalDeviceType* dev;
    Spi_ChannelStateType* state;
    uint8 channel;
    uint32 i;
    uint32 startTime;
    uint8 rxByte;

    SPI_VALIDATE_INITIALIZED(SPI_SERVICE_ID_SYNCTRANSMIT);

    if ((Spi_ConfigPtr == NULL_PTR) || (DeviceId >= Spi_ConfigPtr->DeviceCount)) {
        return E_NOT_OK;
    }

    dev = &Spi_ConfigPtr->DeviceConfig[DeviceId];
    channel = dev->ChannelId;

    if ((channel >= (uint8)SPI_CHANNEL_COUNT) ||
        (Spi_Hw_IsChannelAvailable(channel) == FALSE)) {
        return E_NOT_OK;
    }

    state = &Spi_ChannelState[channel];

    /* 检查是否忙 */
    if (Spi_Status == SPI_BUSY) {
        return E_NOT_OK;
    }

    Spi_Status = SPI_BUSY;
    state->ActiveDevice = DeviceId;
    state->TxBuffer = TxData;
    state->RxBuffer = RxData;
    state->Length = Length;
    state->Transferred = 0U;
    state->JobResult = SPI_JOB_PENDING;

    /* 选择从机并设置波特率 */
    Spi_Hw_SelectDevice(channel, (uint8)dev->ChipSelectPin);
    Spi_ApplyDeviceClock(channel, dev->BaudRate);

    startTime = Spi_GetCurrentTime();

    for (i = 0U; i < Length; i++) {
        /* Wait for TX FIFO space; the backend never blocks. */
        while (Spi_Hw_TryWriteByte(channel, (TxData != NULL_PTR) ? TxData[i] : 0xFFU) != E_OK) {
            if (Spi_GetElapsedTime(startTime) > SPI_TRANSFER_TIMEOUT_MS) {
                state->JobResult = SPI_JOB_FAILED;
                Spi_Status = SPI_IDLE;
                return E_NOT_OK;
            }
        }

        /* Wait for the receive byte. */
        while (Spi_Hw_TryReadByte(channel, &rxByte) != E_OK) {
            if (Spi_GetElapsedTime(startTime) > SPI_TRANSFER_TIMEOUT_MS) {
                state->JobResult = SPI_JOB_FAILED;
                Spi_Status = SPI_IDLE;
                return E_NOT_OK;
            }
        }

        if (RxData != NULL_PTR) {
            RxData[i] = rxByte;
        }

        state->Transferred++;
    }

    state->JobResult = SPI_JOB_OK;
    Spi_Status = SPI_IDLE;

    return E_OK;
}

/**
 * @brief 异步传输
 * @req SHALL_SPI - 异步传输
 */
/** @req SWS_Spi_00004 */
Std_ReturnType Spi_AsyncTransmit(uint8 DeviceId, const uint8* TxData, uint8* RxData, uint32 Length)
{
    const Spi_ExternalDeviceType* dev;
    const Spi_ChannelConfigType* chCfg;
    Spi_ChannelStateType* state;
    uint8 channel;

    SPI_VALIDATE_INITIALIZED(SPI_SERVICE_ID_ASYNC_TRANSMIT);

    if ((Spi_ConfigPtr == NULL_PTR) || (DeviceId >= Spi_ConfigPtr->DeviceCount)) {
        return E_NOT_OK;
    }

    dev = &Spi_ConfigPtr->DeviceConfig[DeviceId];
    channel = dev->ChannelId;

    if ((channel >= (uint8)SPI_CHANNEL_COUNT) ||
        (Spi_Hw_IsChannelAvailable(channel) == FALSE)) {
        return E_NOT_OK;
    }

    chCfg = &Spi_ConfigPtr->ChannelConfig[channel];
    state = &Spi_ChannelState[channel];

    if (Spi_Status == SPI_BUSY) {
        return E_NOT_OK;
    }

    Spi_Status = SPI_BUSY;
    state->ActiveDevice = DeviceId;
    state->TxBuffer = TxData;
    state->RxBuffer = RxData;
    state->Length = Length;
    state->Transferred = 0U;
    state->StartTime = Spi_GetCurrentTime();
    state->JobResult = SPI_JOB_PENDING;

    /* 选择从机并设置波特率 */
    Spi_Hw_SelectDevice(channel, (uint8)dev->ChipSelectPin);
    Spi_ApplyDeviceClock(channel, dev->BaudRate);

    Spi_Hw_StartAsync(channel, chCfg, TxData, RxData, Length);

    return E_OK;
}

/**
 * @brief 获取状态
 * @req SHALL_SPI - 获取状态
 */
/** @req SWS_Spi_00005 */
Spi_StatusType Spi_GetStatus(void)
{
    return Spi_Status;
}

/**
 * @brief 获取任务结果
 * @req SHALL_SPI - 获取任务结果
 */
/** @req SWS_Spi_00006 */
Spi_JobResultType Spi_GetJobResult(void)
{
    uint8 i;

    if (Spi_Initialized == FALSE) {
        return SPI_JOB_FAILED;
    }

    for (i = 0U; i < (uint8)SPI_CHANNEL_COUNT; i++) {
        if (Spi_ChannelState[i].JobResult == SPI_JOB_PENDING) {
            return SPI_JOB_PENDING;
        }
    }

    return SPI_JOB_OK;
}

/**
 * @brief 中断处理
 * @req SHALL_SPI - 中断处理
 */
/** @req SWS_Spi_00007 */
void Spi_IsrHandler(uint8 Channel)
{
    Spi_ChannelStateType* state;

    if ((Channel >= (uint8)SPI_CHANNEL_COUNT) || (Spi_Initialized == FALSE)) {
        return;
    }

    state = &Spi_ChannelState[Channel];

    Spi_Hw_ServiceAsync(Channel);
    state->Transferred = Spi_Hw_GetTransferred(Channel);

    /* 传输完成 */
    if ((state->Length != 0U) && (state->Transferred >= state->Length)) {
        Spi_Hw_StopAsync(Channel);
        state->JobResult = SPI_JOB_OK;
        Spi_Status = SPI_IDLE;
    }
}

/**
 * @brief 主函数
 * @req SHALL_SPI - 主函数
 */
/** @req SWS_Spi_00008 */
void Spi_MainFunction(void)
{
    uint8 i;

    if ((Spi_Initialized == FALSE) || (Spi_Status != SPI_BUSY)) {
        return;
    }

    for (i = 0U; i < (uint8)SPI_CHANNEL_COUNT; i++) {
        Spi_ChannelStateType* state = &Spi_ChannelState[i];

        if (state->JobResult == SPI_JOB_PENDING) {
            /* 检查超时 */
            if (Spi_GetElapsedTime(state->StartTime) > SPI_TRANSFER_TIMEOUT_MS) {
                state->JobResult = SPI_JOB_FAILED;
                Spi_Status = SPI_IDLE;
                Spi_Hw_StopAsync(i);
            }
        }
    }
}

/* 辅助函数 */
/** @req SWS_Spi_00105 */
/** @req SWS_Spi_00102 */
static uint32 Spi_GetCurrentTime(void)
{
    return Gpt_GetTimeElapsed(0);
}

/** @req SWS_Spi_00106 */
/** @req SWS_Spi_00103 */
static uint32 Spi_GetElapsedTime(uint32 StartTime)
{
    uint32 current = Spi_GetCurrentTime();
    return (current >= StartTime) ? (current - StartTime) :
           ((0xFFFFFFFF - StartTime) + current);
}

#if (SPI_VERSION_INFO_API == STD_ON)
/** @req SWS_Spi_00009 */
void Spi_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
#if (SPI_DEV_ERROR_DETECT == STD_ON)
    if (NULL_PTR == versioninfo) {
        (void)Det_ReportError(SPI_MODULE_ID, SPI_INSTANCE_ID, SPI_SERVICE_ID_GETVERSIONINFO, SPI_E_PARAM_POINTER);
        return;
    }
#endif
    versioninfo->vendorID = SPI_VENDOR_ID;
    versioninfo->moduleID = SPI_MODULE_ID;
    versioninfo->sw_major_version = SPI_SW_MAJOR_VERSION;
    versioninfo->sw_minor_version = SPI_SW_MINOR_VERSION;
    versioninfo->sw_patch_version = SPI_SW_PATCH_VERSION;
}
#endif
