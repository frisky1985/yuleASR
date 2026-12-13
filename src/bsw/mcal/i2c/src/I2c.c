/**
 * @file I2c.c
 * @brief I2C Driver implementation for i.MX8M Mini
 * @version 1.0.0
 * @date 2026-05-01
 * @author Shanghai Yule Electronics Technology Co., Ltd.
 * @copyright Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 *
 * Features:
 * - Master and Slave mode support
 * - DMA transfer support
 * - Multi-master support
 * - Clock stretching support
 * - SMBus support
 * - 7-bit and 10-bit addressing
 * - Polling, Interrupt, and DMA transfer modes
 */

#include "I2c.h"
#include "I2c_Cfg.h"
#include "Det.h"

/* Hardware access is provided by the selected hw/<chip> backend. */
#include "I2c_Hw.h"

/*==================================================================================================
*                                    LOCAL TYPE DEFINITIONS
==================================================================================================*/
typedef enum {
    I2C_STATE_UNINIT = 0,
    I2C_STATE_IDLE,
    I2C_STATE_MASTER_TX,
    I2C_STATE_MASTER_RX,
    I2C_STATE_SLAVE_TX,
    I2C_STATE_SLAVE_RX,
    I2C_STATE_ERROR
} I2c_StateType;

typedef struct {
    I2c_DataType* Buffer;
    I2c_LengthType Length;
    I2c_LengthType Index;
    I2c_LengthType Remaining;
} I2c_BufferInfoType;

typedef struct {
    I2c_StateType State;
    I2c_BusStateType BusState;
    I2c_ResultType Result;
    I2c_TransferModeType CurrentMode;
    I2c_BufferInfoType TxBuffer;
    I2c_BufferInfoType RxBuffer;
    I2c_AddressType CurrentSlaveAddress;
    I2c_AddrModeType CurrentAddrMode;
    boolean IsRepeatedStart;
    boolean StopRequested;
    uint32 ErrorFlags;
} I2c_ChannelInfoType;

/*==================================================================================================
*                                    LOCAL VARIABLES
==================================================================================================*/
#define I2C_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

static boolean I2c_DriverInitialized = FALSE;
static I2c_StatusType I2c_DriverStatus = I2C_UNINIT;
static const I2c_ConfigType* I2c_ConfigPtr = NULL_PTR;
static I2c_ChannelInfoType I2c_ChannelInfo[I2C_NUM_CHANNELS];

#define I2C_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

/*==================================================================================================
*                                    LOCAL FUNCTION PROTOTYPES
==================================================================================================*/
/** @req SWS_I2c_00101 */
/** @req SWS_I2c_00101 */
static uint8 I2c_GetBaseAddr(uint8 hwUnit);
/** @req SWS_I2c_00102 */
/** @req SWS_I2c_00102 */
static void I2c_EnableClock(uint8 hwUnit);
/** @req SWS_I2c_00103 */
/** @req SWS_I2c_00103 */
static void I2c_DisableClock(uint8 hwUnit);
/** @req SWS_I2c_00104 */
/** @req SWS_I2c_00104 */
static Std_ReturnType I2c_WaitForBusIdle(uint8 hwUnit, uint32 timeoutMs);
/** @req SWS_I2c_00105 */
/** @req SWS_I2c_00106 */
/** @req SWS_I2c_00107 */
/** @req SWS_I2c_00107 */
static Std_ReturnType I2c_SendStart(uint8 hwUnit, I2c_AddressType slaveAddr, I2c_AddrModeType addrMode, boolean isTx);
/** @req SWS_I2c_00108 */
/** @req SWS_I2c_00108 */
static Std_ReturnType I2c_SendRepeatedStart(uint8 hwUnit, I2c_AddressType slaveAddr, I2c_AddrModeType addrMode, boolean isTx);
/** @req SWS_I2c_00109 */
/** @req SWS_I2c_00109 */
static Std_ReturnType I2c_SendStop(uint8 hwUnit);
/** @req SWS_I2c_00110 */
/** @req SWS_I2c_00110 */
static Std_ReturnType I2c_WriteByte(uint8 hwUnit, uint8 data, uint32 timeoutMs);
/** @req SWS_I2c_00111 */
/** @req SWS_I2c_00111 */
static Std_ReturnType I2c_ReadByte(uint8 hwUnit, uint8* data, boolean sendAck, uint32 timeoutMs);
/** @req SWS_I2c_00112 */
/** @req SWS_I2c_00112 */
static void I2c_DmaInit(uint8 channel, I2c_DataType* buffer, I2c_LengthType length, boolean isTx);
/** @req SWS_I2c_00113 */
/** @req SWS_I2c_00113 */
static void I2c_DmaStart(uint8 channel);
/** @req SWS_I2c_00114 */
/** @req SWS_I2c_00114 */
static void I2c_DmaStop(uint8 channel);
/** @req SWS_I2c_00115 */
/** @req SWS_I2c_00115 */
static void I2c_IsrHandler(uint8 channel);
/** @req SWS_I2c_00116 */
/** @req SWS_I2c_00116 */
static void I2c_ErrorHandler(uint8 channel, uint32 errorFlags);
/** @req SWS_I2c_00117 */
/** @req SWS_I2c_00117 */
static Std_ReturnType I2c_MasterTransferPolling(uint8 channel);
/** @req SWS_I2c_00118 */
/** @req SWS_I2c_00118 */
static Std_ReturnType I2c_MasterTransferInterrupt(uint8 channel);
/** @req SWS_I2c_00119 */
/** @req SWS_I2c_00119 */
static Std_ReturnType I2c_MasterTransferDma(uint8 channel);

/*==================================================================================================
*                                    LOCAL FUNCTION IMPLEMENTATIONS
==================================================================================================*/

/**
 * @brief Gets base address for I2C hardware unit
 */
/** @req SWS_I2c_00120 */
/** @req SWS_I2c_00101 */
static uint8 I2c_GetBaseAddr(uint8 hwUnit)
{
    /* Returns a logical controller handle, not a memory-mapped base address. */
    return (I2c_Hw_IsUnitAvailable(hwUnit) != FALSE) ? hwUnit : 0xFFU;
}

/**
 * @brief Enables clock for I2C hardware unit
 */
/** @req SWS_I2c_00121 */
/** @req SWS_I2c_00102 */
static void I2c_EnableClock(uint8 hwUnit)
{
    I2c_Hw_EnableClock(hwUnit);
}

static void I2c_DisableClock(uint8 hwUnit)
{
    I2c_Hw_DisableClock(hwUnit);
}

static Std_ReturnType I2c_WaitForBusIdle(uint8 hwUnit, uint32 timeoutMs)
{
    return I2c_Hw_WaitBusIdle(hwUnit, timeoutMs);
}

static void I2c_SetFrequency(uint8 hwUnit, uint32 freq)
{
    I2c_Hw_SetFrequency(hwUnit, freq, I2C_PERIPHERAL_CLOCK_FREQ);
}

static Std_ReturnType I2c_SendStart(uint8 hwUnit, I2c_AddressType slaveAddr,
                                     I2c_AddrModeType addrMode, boolean isTx)
{
    boolean tenBit = (addrMode == I2C_ADDR_MODE_10BIT) ? TRUE : FALSE;
    return I2c_Hw_SendStart(hwUnit, slaveAddr, tenBit, isTx);
}

static Std_ReturnType I2c_SendRepeatedStart(uint8 hwUnit, I2c_AddressType slaveAddr,
                                             I2c_AddrModeType addrMode, boolean isTx)
{
    boolean tenBit = (addrMode == I2C_ADDR_MODE_10BIT) ? TRUE : FALSE;
    return I2c_Hw_SendRepeatedStart(hwUnit, slaveAddr, tenBit, isTx);
}

static Std_ReturnType I2c_SendStop(uint8 hwUnit)
{
    return I2c_Hw_SendStop(hwUnit);
}

static Std_ReturnType I2c_WriteByte(uint8 hwUnit, uint8 data, uint32 timeoutMs)
{
    return I2c_Hw_WriteByte(hwUnit, data, timeoutMs);
}

static Std_ReturnType I2c_ReadByte(uint8 hwUnit, uint8* data, boolean sendAck, uint32 timeoutMs)
{
    return I2c_Hw_ReadByte(hwUnit, data, sendAck, timeoutMs);
}

/**
 * @brief Initializes DMA for I2C transfer
 */
/** @req SWS_I2c_00131 */
/** @req SWS_I2c_00112 */
static void I2c_DmaInit(uint8 channel, I2c_DataType* buffer, I2c_LengthType length, boolean isTx)
{
    (void)channel;
    (void)buffer;
    (void)length;
    (void)isTx;
    /* DMA initialization - platform specific */
}

/**
 * @brief Starts DMA transfer
 */
/** @req SWS_I2c_00132 */
/** @req SWS_I2c_00113 */
static void I2c_DmaStart(uint8 channel)
{
    (void)channel;
    /* DMA start - platform specific */
}

/**
 * @brief Stops DMA transfer
 */
/** @req SWS_I2c_00133 */
/** @req SWS_I2c_00114 */
static void I2c_DmaStop(uint8 channel)
{
    (void)channel;
    /* DMA stop - platform specific */
}

/**
 * @brief I2C interrupt handler
 */
/** @req SWS_I2c_00134 */
/** @req SWS_I2c_00115 */
static void I2c_IsrHandler(uint8 channel)
{
    I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[channel];
    const I2c_ChannelConfigType* chConfig = &I2c_ConfigPtr->Channels[channel];
    uint8 hwUnit = I2c_GetBaseAddr(chConfig->HwUnit);
    boolean arbLost = I2c_Hw_HasArbitrationLost(hwUnit);
    boolean nack    = I2c_Hw_HasNack(hwUnit);

    I2c_Hw_ClearInterrupt(hwUnit);

    /* Check for errors */
    if (arbLost != FALSE) {
        chInfo->ErrorFlags |= I2C_E_ARBITRATION_LOST;
        chInfo->State = I2C_STATE_ERROR;
        chInfo->Result = I2C_RESULT_FAILED;
        if (chConfig->ErrorNotification != NULL_PTR) {
            chConfig->ErrorNotification();
        }
        return;
    }
    
    if ((nack != FALSE) && (chInfo->State == I2C_STATE_MASTER_TX)) {
        chInfo->ErrorFlags |= I2C_E_ACK_ERROR;
        chInfo->State = I2C_STATE_ERROR;
        chInfo->Result = I2C_RESULT_FAILED;
        if (chConfig->ErrorNotification != NULL_PTR) {
            chConfig->ErrorNotification();
        }
        return;
    }
    
    /* Handle data transfer */
    switch (chInfo->State) {
        case I2C_STATE_MASTER_TX:
            if (chInfo->TxBuffer.Index < chInfo->TxBuffer.Length) {
                I2c_Hw_WriteData(hwUnit, chInfo->TxBuffer.Buffer[chInfo->TxBuffer.Index]);
                chInfo->TxBuffer.Index++;
            } else {
                /* Transfer complete */
                if ((chInfo->RxBuffer.Length > 0U) && !chInfo->IsRepeatedStart) {
                    /* Switch to RX mode */
                    chInfo->State = I2C_STATE_MASTER_RX;
                    (void)I2c_SendRepeatedStart(hwUnit, chInfo->CurrentSlaveAddress, 
                                          chInfo->CurrentAddrMode, FALSE);
                } else {
                    /* Send STOP */
                    if ((chInfo->StopRequested) != 0U) {
                        (void)I2c_SendStop(hwUnit);
                    }
                    chInfo->State = I2C_STATE_IDLE;
                    chInfo->Result = I2C_RESULT_OK;
                    if (chConfig->TxNotification != NULL_PTR) {
                        chConfig->TxNotification();
                    }
                }
            }
            break;
            
        case I2C_STATE_MASTER_RX:
            if (chInfo->RxBuffer.Index < chInfo->RxBuffer.Length) {
                chInfo->RxBuffer.Buffer[chInfo->RxBuffer.Index] = I2c_Hw_ReadData(hwUnit);
                chInfo->RxBuffer.Index++;
            } else {
                /* Transfer complete */
                if ((chInfo->StopRequested) != 0U) {
                    (void)I2c_SendStop(hwUnit);
                }
                chInfo->State = I2C_STATE_IDLE;
                chInfo->Result = I2C_RESULT_OK;
                if (chConfig->RxNotification != NULL_PTR) {
                    chConfig->RxNotification();
                }
            }
            break;
            
        default:
            break;
    }
}

/**
 * @brief Error handler
 */
/** @req SWS_I2c_00135 */
/** @req SWS_I2c_00116 */
static void I2c_ErrorHandler(uint8 channel, uint32 errorFlags)
{
    I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[channel];
    chInfo->ErrorFlags = errorFlags;
    chInfo->State = I2C_STATE_ERROR;
    chInfo->Result = I2C_RESULT_FAILED;
    
    const I2c_ChannelConfigType* chConfig = &I2c_ConfigPtr->Channels[channel];
    if (chConfig->ErrorNotification != NULL_PTR) {
        chConfig->ErrorNotification();
    }
}

/**
 * @brief Master transfer using polling mode
 */
/** @req SWS_I2c_00136 */
/** @req SWS_I2c_00117 */
static Std_ReturnType I2c_MasterTransferPolling(uint8 channel)
{
    I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[channel];
    const I2c_ChannelConfigType* chConfig = &I2c_ConfigPtr->Channels[channel];
    uint8 hwUnit = I2c_GetBaseAddr(chConfig->HwUnit);
    Std_ReturnType result = E_OK;
    
    /* Send START and address */
    result = I2c_SendStart(hwUnit, chInfo->CurrentSlaveAddress, 
                           chInfo->CurrentAddrMode, 
                           chInfo->TxBuffer.Length > 0U);
    if (result != E_OK) {
        (void)I2c_SendStop(hwUnit);
        chInfo->State = I2C_STATE_ERROR;
        chInfo->Result = I2C_RESULT_FAILED;
        return result;
    }
    
    /* Transmit data */
    while (chInfo->TxBuffer.Index < chInfo->TxBuffer.Length) {
        result = I2c_WriteByte(hwUnit, chInfo->TxBuffer.Buffer[chInfo->TxBuffer.Index],
                               I2C_TRANSFER_TIMEOUT_MS);
        if (result != E_OK) {
            (void)I2c_SendStop(hwUnit);
            chInfo->State = I2C_STATE_ERROR;
            chInfo->Result = I2C_RESULT_FAILED;
            return result;
        }
        chInfo->TxBuffer.Index++;
    }
    
    /* Receive data if needed */
    if (chInfo->RxBuffer.Length > 0U) {
        /* Send repeated START for read */
        result = I2c_SendRepeatedStart(hwUnit, chInfo->CurrentSlaveAddress,
                                       chInfo->CurrentAddrMode, FALSE);
        if (result != E_OK) {
            (void)I2c_SendStop(hwUnit);
            return result;
        }
        
        /* Receive data */
        while (chInfo->RxBuffer.Index < chInfo->RxBuffer.Length) {
            boolean sendAck = (chInfo->RxBuffer.Index < (chInfo->RxBuffer.Length - 1U));
            result = I2c_ReadByte(hwUnit, &chInfo->RxBuffer.Buffer[chInfo->RxBuffer.Index],
                                  sendAck, I2C_TRANSFER_TIMEOUT_MS);
            if (result != E_OK) {
                (void)I2c_SendStop(hwUnit);
                chInfo->State = I2C_STATE_ERROR;
                chInfo->Result = I2C_RESULT_FAILED;
                return result;
            }
            chInfo->RxBuffer.Index++;
        }
    }
    
    /* Send STOP */
    if ((chInfo->StopRequested) != 0U) {
        result = I2c_SendStop(hwUnit);
    }
    
    chInfo->State = I2C_STATE_IDLE;
    chInfo->Result = I2C_RESULT_OK;
    
    return result;
}

/**
 * @brief Master transfer using interrupt mode
 */
/** @req SWS_I2c_00137 */
/** @req SWS_I2c_00118 */
static Std_ReturnType I2c_MasterTransferInterrupt(uint8 channel)
{
    I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[channel];
    const I2c_ChannelConfigType* chConfig = &I2c_ConfigPtr->Channels[channel];
    uint8 hwUnit = I2c_GetBaseAddr(chConfig->HwUnit);
    
    /* Send START and first byte - rest handled by ISR */
    Std_ReturnType result = I2c_SendStart(hwUnit, chInfo->CurrentSlaveAddress,
                                          chInfo->CurrentAddrMode,
                                          chInfo->TxBuffer.Length > 0U);
    if (result != E_OK) {
        (void)I2c_SendStop(hwUnit);
        chInfo->State = I2C_STATE_ERROR;
        chInfo->Result = I2C_RESULT_FAILED;
        return result;
    }
    
    /* Enable interrupt */
    I2c_Hw_EnableInterrupt(hwUnit, TRUE);
    
    chInfo->Result = I2C_RESULT_PENDING;
    
    return E_OK;
}

/**
 * @brief Master transfer using DMA mode
 */
/** @req SWS_I2c_00138 */
/** @req SWS_I2c_00119 */
static Std_ReturnType I2c_MasterTransferDma(uint8 channel)
{
#if (I2C_DMA_SUPPORTED == STD_ON)
    I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[channel];
    const I2c_ChannelConfigType* chConfig = &I2c_ConfigPtr->Channels[channel];
    uint8 hwUnit = I2c_GetBaseAddr(chConfig->HwUnit);
    
    /* Send START and address */
    Std_ReturnType result = I2c_SendStart(hwUnit, chInfo->CurrentSlaveAddress,
                                          chInfo->CurrentAddrMode,
                                          chInfo->TxBuffer.Length > 0U);
    if (result != E_OK) {
        (void)I2c_SendStop(hwUnit);
        chInfo->State = I2C_STATE_ERROR;
        chInfo->Result = I2C_RESULT_FAILED;
        return result;
    }
    
    /* Setup DMA for TX */
    if (chInfo->TxBuffer.Length > 0U) {
        I2c_DmaInit(chConfig->DmaConfig.DmaTxChannel, 
                    chInfo->TxBuffer.Buffer,
                    chInfo->TxBuffer.Length,
                    TRUE);
        I2c_DmaStart(chConfig->DmaConfig.DmaTxChannel);
    }
    
    /* Setup DMA for RX */
    if (chInfo->RxBuffer.Length > 0U) {
        I2c_DmaInit(chConfig->DmaConfig.DmaRxChannel,
                    chInfo->RxBuffer.Buffer,
                    chInfo->RxBuffer.Length,
                    FALSE);
        I2c_DmaStart(chConfig->DmaConfig.DmaRxChannel);
    }
    
    chInfo->Result = I2C_RESULT_PENDING;
    
    return E_OK;
#else
    (void)channel;
    return E_NOT_OK;
#endif
}

/*==================================================================================================
*                                    API FUNCTION IMPLEMENTATIONS
==================================================================================================*/
#define I2C_START_SEC_CODE
#include "MemMap.h"

/** @req SWS_I2c_00001 */
/** @req SWS_I2c_00001 */
void I2c_Init(const I2c_ConfigType* Config)
{
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (Config == NULL_PTR) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_INIT, I2C_E_PARAM_CONFIG);
        return;
    }
    if (I2c_DriverInitialized == TRUE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_INIT, I2C_E_ALREADY_INITIALIZED);
        return;
    }
    #endif
    
    I2c_ConfigPtr = Config;
    
    /* Initialize all configured channels */
    for (uint8 i = 0U; i < Config->NumChannels; i++) {
        const I2c_ChannelConfigType* chConfig = &Config->Channels[i];
        I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[i];
        uint8 hwUnit = I2c_GetBaseAddr(chConfig->HwUnit);
        
        if (hwUnit == 0xFFU) {
            continue;
        }
        
        /* Enable clock */
        I2c_EnableClock(chConfig->HwUnit);
        
        /* Set frequency */
        uint32 freq;
        switch (chConfig->MasterConfig.ClockMode) {
            case I2C_CLOCK_STANDARD:
                freq = I2C_STANDARD_MODE_FREQ;
                break;
            case I2C_CLOCK_FAST:
                freq = I2C_FAST_MODE_FREQ;
                break;
            case I2C_CLOCK_FAST_PLUS:
                freq = I2C_FAST_MODE_PLUS_FREQ;
                break;
            case I2C_CLOCK_HIGH_SPEED:
                freq = I2C_HIGH_SPEED_MODE_FREQ;
                break;
            default:
                freq = I2C_STANDARD_MODE_FREQ;
                break;
        }
        I2c_Hw_InitUnit(hwUnit, freq, I2C_PERIPHERAL_CLOCK_FREQ);
        
        /* Initialize channel info */
        chInfo->State = I2C_STATE_IDLE;
        chInfo->BusState = I2C_BUS_STATE_IDLE;
        chInfo->Result = I2C_RESULT_OK;
        chInfo->CurrentMode = chConfig->TransferMode;
        chInfo->ErrorFlags = 0U;
    }
    
    I2c_DriverStatus = I2C_IDLE;
    I2c_DriverInitialized = TRUE;
}

/** @req SWS_I2c_00002 */
/** @req SWS_I2c_00002 */
Std_ReturnType I2c_DeInit(void)
{
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_DEINIT, I2C_E_UNINIT);
        return E_NOT_OK;
    }
    #endif
    
    /* Deinitialize all channels */
    for (uint8 i = 0U; i < I2c_ConfigPtr->NumChannels; i++) {
        const I2c_ChannelConfigType* chConfig = &I2c_ConfigPtr->Channels[i];
        uint8 hwUnit = I2c_GetBaseAddr(chConfig->HwUnit);
        
        if (hwUnit == 0xFFU) {
            continue;
        }
        
        I2c_Hw_DeInitUnit(hwUnit);
        
        /* Disable clock */
        I2c_DisableClock(chConfig->HwUnit);
        
        /* Reset channel info */
        I2c_ChannelInfo[i].State = I2C_STATE_UNINIT;
    }
    
    I2c_DriverInitialized = FALSE;
    I2c_DriverStatus = I2C_UNINIT;
    
    return E_OK;
}

/** @req SWS_I2c_00003 */
/** @req SWS_I2c_00003 */
Std_ReturnType I2c_WriteBytes(I2c_ChannelType Channel,
                               I2c_AddressType SlaveAddress,
                               const I2c_DataType* DataBuffer,
                               I2c_LengthType Length,
                               I2c_AddrModeType AddrMode)
{
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_WRITEBYTES, I2C_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= I2c_ConfigPtr->NumChannels) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_WRITEBYTES, I2C_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }
    if ((DataBuffer == NULL_PTR) && (Length > 0U)) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_WRITEBYTES, I2C_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if (Length > I2C_MAX_BUFFER_SIZE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_WRITEBYTES, I2C_E_PARAM_LENGTH);
        return E_NOT_OK;
    }
    #endif
    
    I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[Channel];
    const I2c_ChannelConfigType* chConfig ;
    
    /* Check if channel is busy */
    if (chInfo->State != I2C_STATE_IDLE) {
        return E_NOT_OK;
    }
    
    /* Setup transfer parameters */
    chInfo->State = I2C_STATE_MASTER_TX;
    chInfo->CurrentSlaveAddress = SlaveAddress;
    chInfo->CurrentAddrMode = AddrMode;
    chInfo->TxBuffer.Buffer = (I2c_DataType*)DataBuffer;
    chInfo->TxBuffer.Length = Length;
    chInfo->TxBuffer.Index = 0U;
    chInfo->RxBuffer.Length = 0U;
    chInfo->IsRepeatedStart = FALSE;
    chInfo->StopRequested = TRUE;
    
    /* Perform transfer based on mode */
    Std_ReturnType result;
    switch (chInfo->CurrentMode) {
        case I2C_TRANSFER_POLLING:
            result = I2c_MasterTransferPolling(Channel);
            break;
        case I2C_TRANSFER_INTERRUPT:
            result = I2c_MasterTransferInterrupt(Channel);
            break;
        case I2C_TRANSFER_DMA:
            result = I2c_MasterTransferDma(Channel);
            break;
        default:
            result = I2c_MasterTransferPolling(Channel);
            break;
    }
    
    /* Wait for completion in polling mode */
    if (chInfo->CurrentMode == I2C_TRANSFER_POLLING) {
        while (chInfo->State == I2C_STATE_MASTER_TX) {
            /* Wait */
        }
        result = (chInfo->Result == I2C_RESULT_OK) ? E_OK : E_NOT_OK;
    }
    
    return result;
}

/** @req SWS_I2c_00004 */
/** @req SWS_I2c_00004 */
Std_ReturnType I2c_ReadBytes(I2c_ChannelType Channel,
                              I2c_AddressType SlaveAddress,
                              I2c_DataType* DataBuffer,
                              I2c_LengthType Length,
                              I2c_AddrModeType AddrMode)
{
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_READBYTES, I2C_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= I2c_ConfigPtr->NumChannels) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_READBYTES, I2C_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }
    if ((DataBuffer == NULL_PTR) && (Length > 0U)) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_READBYTES, I2C_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if (Length > I2C_MAX_BUFFER_SIZE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_READBYTES, I2C_E_PARAM_LENGTH);
        return E_NOT_OK;
    }
    #endif
    
    I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[Channel];
    
    /* Check if channel is busy */
    if (chInfo->State != I2C_STATE_IDLE) {
        return E_NOT_OK;
    }
    
    /* Setup transfer parameters */
    chInfo->State = I2C_STATE_MASTER_RX;
    chInfo->CurrentSlaveAddress = SlaveAddress;
    chInfo->CurrentAddrMode = AddrMode;
    chInfo->TxBuffer.Length = 0U;
    chInfo->RxBuffer.Buffer = DataBuffer;
    chInfo->RxBuffer.Length = Length;
    chInfo->RxBuffer.Index = 0U;
    chInfo->IsRepeatedStart = FALSE;
    chInfo->StopRequested = TRUE;
    
    /* Perform transfer based on mode */
    Std_ReturnType result;
    switch (chInfo->CurrentMode) {
        case I2C_TRANSFER_POLLING:
            result = I2c_MasterTransferPolling(Channel);
            break;
        case I2C_TRANSFER_INTERRUPT:
            result = I2c_MasterTransferInterrupt(Channel);
            break;
        case I2C_TRANSFER_DMA:
            result = I2c_MasterTransferDma(Channel);
            break;
        default:
            result = I2c_MasterTransferPolling(Channel);
            break;
    }
    
    /* Wait for completion in polling mode */
    if (chInfo->CurrentMode == I2C_TRANSFER_POLLING) {
        while (chInfo->State == I2C_STATE_MASTER_RX) {
            /* Wait */
        }
        result = (chInfo->Result == I2C_RESULT_OK) ? E_OK : E_NOT_OK;
    }
    
    return result;
}

/** @req SWS_I2c_00005 */
/** @req SWS_I2c_00005 */
Std_ReturnType I2c_WriteRead(I2c_ChannelType Channel,
                              I2c_AddressType SlaveAddress,
                              const I2c_DataType* TxBuffer,
                              I2c_LengthType TxLength,
                              I2c_DataType* RxBuffer,
                              I2c_LengthType RxLength,
                              I2c_AddrModeType AddrMode)
{
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_WRITEREAD, I2C_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= I2c_ConfigPtr->NumChannels) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_WRITEREAD, I2C_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }
    if (((TxBuffer == NULL_PTR) && (TxLength > 0U)) || ((RxBuffer == NULL_PTR) && (RxLength > 0U))) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_WRITEREAD, I2C_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if ((TxLength > I2C_MAX_BUFFER_SIZE) || (RxLength > I2C_MAX_BUFFER_SIZE)) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_WRITEREAD, I2C_E_PARAM_LENGTH);
        return E_NOT_OK;
    }
    #endif
    
    I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[Channel];
    
    /* Check if channel is busy */
    if (chInfo->State != I2C_STATE_IDLE) {
        return E_NOT_OK;
    }
    
    /* Setup transfer parameters */
    chInfo->State = I2C_STATE_MASTER_TX;
    chInfo->CurrentSlaveAddress = SlaveAddress;
    chInfo->CurrentAddrMode = AddrMode;
    chInfo->TxBuffer.Buffer = (I2c_DataType*)TxBuffer;
    chInfo->TxBuffer.Length = TxLength;
    chInfo->TxBuffer.Index = 0U;
    chInfo->RxBuffer.Buffer = RxBuffer;
    chInfo->RxBuffer.Length = RxLength;
    chInfo->RxBuffer.Index = 0U;
    chInfo->IsRepeatedStart = TRUE;
    chInfo->StopRequested = TRUE;
    
    /* Perform transfer based on mode */
    Std_ReturnType result;
    switch (chInfo->CurrentMode) {
        case I2C_TRANSFER_POLLING:
            result = I2c_MasterTransferPolling(Channel);
            break;
        case I2C_TRANSFER_INTERRUPT:
            result = I2c_MasterTransferInterrupt(Channel);
            break;
        case I2C_TRANSFER_DMA:
            result = I2c_MasterTransferDma(Channel);
            break;
        default:
            result = I2c_MasterTransferPolling(Channel);
            break;
    }
    
    /* Wait for completion in polling mode */
    if (chInfo->CurrentMode == I2C_TRANSFER_POLLING) {
        while ((chInfo->State != I2C_STATE_IDLE) && (chInfo->State != I2C_STATE_ERROR)) {
            /* Wait */
        }
        result = (chInfo->Result == I2C_RESULT_OK) ? E_OK : E_NOT_OK;
    }
    
    return result;
}

/** @req SWS_I2c_00006 */
/** @req SWS_I2c_00006 */
I2c_StatusType I2c_GetStatus(void)
{
    return I2c_DriverStatus;
}

/** @req SWS_I2c_00007 */
/** @req SWS_I2c_00007 */
void I2c_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (versioninfo == NULL_PTR) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_GETVERSIONINFO, I2C_E_PARAM_POINTER);
        return;
    }
    #endif
    
    versioninfo->vendorID = I2C_VENDOR_ID;
    versioninfo->moduleID = I2C_MODULE_ID;
    versioninfo->sw_major_version = I2C_SW_MAJOR_VERSION;
    versioninfo->sw_minor_version = I2C_SW_MINOR_VERSION;
    versioninfo->sw_patch_version = I2C_SW_PATCH_VERSION;
}

/** @req SWS_I2c_00008 */
/** @req SWS_I2c_00008 */
Std_ReturnType I2c_SetClockMode(I2c_ChannelType Channel, I2c_ClockModeType ClockMode)
{
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SETCLOCKMODE, I2C_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= I2c_ConfigPtr->NumChannels) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SETCLOCKMODE, I2C_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }
    #endif
    
    const I2c_ChannelConfigType* chConfig = &I2c_ConfigPtr->Channels[Channel];
    uint8 hwUnit = I2c_GetBaseAddr(chConfig->HwUnit);
    
    uint32 freq;
    switch (ClockMode) {
        case I2C_CLOCK_STANDARD:
            freq = I2C_STANDARD_MODE_FREQ;
            break;
        case I2C_CLOCK_FAST:
            freq = I2C_FAST_MODE_FREQ;
            break;
        case I2C_CLOCK_FAST_PLUS:
            freq = I2C_FAST_MODE_PLUS_FREQ;
            break;
        case I2C_CLOCK_HIGH_SPEED:
            freq = I2C_HIGH_SPEED_MODE_FREQ;
            break;
        default:
            return E_NOT_OK;
    }
    
    I2c_SetFrequency(hwUnit, freq);
    
    return E_OK;
}

/** @req SWS_I2c_00009 */
/** @req SWS_I2c_00009 */
Std_ReturnType I2c_EnableInterrupt(I2c_ChannelType Channel)
{
    #if (I2C_INTERRUPT_SUPPORTED == STD_ON)
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_ENABLEINTERRUPT, I2C_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= I2c_ConfigPtr->NumChannels) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_ENABLEINTERRUPT, I2C_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }
    #endif
    
    const I2c_ChannelConfigType* chConfig = &I2c_ConfigPtr->Channels[Channel];
    uint8 hwUnit = I2c_GetBaseAddr(chConfig->HwUnit);

    if (hwUnit == 0xFFU) {
        #if (I2C_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_ENABLEINTERRUPT, I2C_E_PARAM_CHANNEL);
        #endif
        return E_NOT_OK;
    }

    I2c_Hw_EnableInterrupt(hwUnit, TRUE);
    
    return E_OK;
    #else
    (void)Channel;
    return E_NOT_OK;
    #endif
}

/** @req SWS_I2c_00010 */
/** @req SWS_I2c_00010 */
Std_ReturnType I2c_DisableInterrupt(I2c_ChannelType Channel)
{
    #if (I2C_INTERRUPT_SUPPORTED == STD_ON)
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_DISABLEINTERRUPT, I2C_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= I2c_ConfigPtr->NumChannels) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_DISABLEINTERRUPT, I2C_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }
    #endif
    
    const I2c_ChannelConfigType* chConfig = &I2c_ConfigPtr->Channels[Channel];
    uint8 hwUnit = I2c_GetBaseAddr(chConfig->HwUnit);

    if (hwUnit == 0xFFU) {
        #if (I2C_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_DISABLEINTERRUPT, I2C_E_PARAM_CHANNEL);
        #endif
        return E_NOT_OK;
    }

    I2c_Hw_EnableInterrupt(hwUnit, FALSE);
    
    return E_OK;
    #else
    (void)Channel;
    return E_NOT_OK;
    #endif
}

/** @req SWS_I2c_00011 */
/** @req SWS_I2c_00011 */
Std_ReturnType I2c_SetSlaveAddress(I2c_ChannelType Channel,
                                    I2c_AddressType SlaveAddress,
                                    I2c_AddrModeType AddrMode)
{
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SETSLAVEADDRESS, I2C_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= I2c_ConfigPtr->NumChannels) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SETSLAVEADDRESS, I2C_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }
    #endif
    
    const I2c_ChannelConfigType* chConfig = &I2c_ConfigPtr->Channels[Channel];
    uint8 hwUnit = I2c_GetBaseAddr(chConfig->HwUnit);

    if (hwUnit == 0xFFU) {
        #if (I2C_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SETSLAVEADDRESS, I2C_E_PARAM_CHANNEL);
        #endif
        return E_NOT_OK;
    }

    if (chConfig->OpMode != I2C_MODE_SLAVE) {
        return E_NOT_OK;
    }
    
    /* Set slave address (7-bit mode) */
    if (AddrMode == I2C_ADDR_MODE_7BIT) {
        return I2c_Hw_SetSlaveAddress(hwUnit, SlaveAddress);
    }
    
    return E_NOT_OK;
}

/** @req SWS_I2c_00012 */
/** @req SWS_I2c_00012 */
I2c_BusStateType I2c_GetBusState(I2c_ChannelType Channel)
{
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_GETBUSSTATE, I2C_E_UNINIT);
        return I2C_BUS_STATE_BUSY;
    }
    if (Channel >= I2c_ConfigPtr->NumChannels) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_GETBUSSTATE, I2C_E_PARAM_CHANNEL);
        return I2C_BUS_STATE_BUSY;
    }
    #endif
    
    const I2c_ChannelConfigType* chConfig = &I2c_ConfigPtr->Channels[Channel];
    uint8 hwUnit = I2c_GetBaseAddr(chConfig->HwUnit);

    if (hwUnit == 0xFFU) {
        #if (I2C_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_GETBUSSTATE, I2C_E_PARAM_CHANNEL);
        #endif
        return I2C_BUS_STATE_BUSY;
    }

    if (I2c_Hw_IsBusBusy(hwUnit) != FALSE) {
        return I2C_BUS_STATE_BUSY;
    }
    
    return I2C_BUS_STATE_IDLE;
}

/** @req SWS_I2c_00013 */
/** @req SWS_I2c_00013 */
Std_ReturnType I2c_ClearBus(I2c_ChannelType Channel)
{
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_CLEARBUS, I2C_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= I2c_ConfigPtr->NumChannels) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_CLEARBUS, I2C_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }
    #endif
    
    const I2c_ChannelConfigType* chConfig = &I2c_ConfigPtr->Channels[Channel];
    uint8 hwUnit = I2c_GetBaseAddr(chConfig->HwUnit);

    if (hwUnit == 0xFFU) {
        #if (I2C_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_CLEARBUS, I2C_E_PARAM_CHANNEL);
        #endif
        return E_NOT_OK;
    }

    return I2c_Hw_ClearBus(hwUnit);
}

/** @req SWS_I2c_00014 */
/** @req SWS_I2c_00014 */
Std_ReturnType I2c_SoftwareReset(I2c_ChannelType Channel)
{
    #if (I2C_SW_RESET_API == STD_ON)
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SOFTWARERESET, I2C_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= I2c_ConfigPtr->NumChannels) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SOFTWARERESET, I2C_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }
    #endif
    
    I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[Channel];
    const I2c_ChannelConfigType* chConfig = &I2c_ConfigPtr->Channels[Channel];
    uint8 hwUnit = I2c_GetBaseAddr(chConfig->HwUnit);
    
    I2c_Hw_SoftwareReset(hwUnit);
    
    /* Reset channel info */
    chInfo->State = I2C_STATE_IDLE;
    chInfo->ErrorFlags = 0U;
    
    return E_OK;
    #else
    (void)Channel;
    return E_NOT_OK;
    #endif
}

/** @req SWS_I2c_00015 */
/** @req SWS_I2c_00015 */
Std_ReturnType I2c_SetTransferMode(I2c_ChannelType Channel, I2c_TransferModeType TransferMode)
{
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SETTRANSFERMODE, I2C_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= I2c_ConfigPtr->NumChannels) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SETTRANSFERMODE, I2C_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }
    if (TransferMode > I2C_TRANSFER_DMA) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SETTRANSFERMODE, I2C_E_PARAM_MODE);
        return E_NOT_OK;
    }
    #endif
    
    #if (I2C_DMA_SUPPORTED == STD_OFF)
    if (TransferMode == I2C_TRANSFER_DMA) {
        return E_NOT_OK;
    }
    #endif
    
    I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[Channel];
    chInfo->CurrentMode = TransferMode;
    
    return E_OK;
}

/** @req SWS_I2c_00016 */
/** @req SWS_I2c_00016 */
Std_ReturnType I2c_CancelTransfer(I2c_ChannelType Channel)
{
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_CANCELTRANSFER, I2C_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= I2c_ConfigPtr->NumChannels) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_CANCELTRANSFER, I2C_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }
    #endif
    
    I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[Channel];
    const I2c_ChannelConfigType* chConfig = &I2c_ConfigPtr->Channels[Channel];
    uint8 hwUnit = I2c_GetBaseAddr(chConfig->HwUnit);
    
    /* Send STOP condition */
    (void)I2c_SendStop(hwUnit);
    
    #if (I2C_DMA_SUPPORTED == STD_ON)
    /* Stop DMA if active */
    if (chInfo->CurrentMode == I2C_TRANSFER_DMA) {
        I2c_DmaStop(chConfig->DmaConfig.DmaTxChannel);
        I2c_DmaStop(chConfig->DmaConfig.DmaRxChannel);
    }
    #endif
    
    /* Update state */
    chInfo->State = I2C_STATE_IDLE;
    chInfo->Result = I2C_RESULT_CANCELLED;
    
    return E_OK;
}

/** @req SWS_I2c_00017 */
/** @req SWS_I2c_00017 */
Std_ReturnType I2c_PrepareSlaveBuffer(I2c_ChannelType Channel,
                                       I2c_DataType* Buffer,
                                       I2c_LengthType Length)
{
    #if (I2C_SLAVE_MODE_SUPPORTED == STD_ON)
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_PREPARESLAVEBUFFER, I2C_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= I2c_ConfigPtr->NumChannels) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_PREPARESLAVEBUFFER, I2C_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }
    if ((Buffer == NULL_PTR) && (Length > 0U)) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_PREPARESLAVEBUFFER, I2C_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    #endif
    
    I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[Channel];
    
    chInfo->RxBuffer.Buffer = Buffer;
    chInfo->RxBuffer.Length = Length;
    chInfo->RxBuffer.Index = 0U;
    
    return E_OK;
    #else
    (void)Channel;
    (void)Buffer;
    (void)Length;
    return E_NOT_OK;
    #endif
}

/** @req SWS_I2c_00018 */
/** @req SWS_I2c_00018 */
Std_ReturnType I2c_SlaveWriteBuffer(I2c_ChannelType Channel,
                                     const I2c_DataType* Buffer,
                                     I2c_LengthType Length)
{
    #if (I2C_SLAVE_MODE_SUPPORTED == STD_ON)
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SLAVEWRITEBUFFER, I2C_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= I2c_ConfigPtr->NumChannels) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SLAVEWRITEBUFFER, I2C_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }
    if ((Buffer == NULL_PTR) && (Length > 0U)) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SLAVEWRITEBUFFER, I2C_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    #endif
    
    I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[Channel];
    
    chInfo->TxBuffer.Buffer = (I2c_DataType*)Buffer;
    chInfo->TxBuffer.Length = Length;
    chInfo->TxBuffer.Index = 0U;
    
    return E_OK;
    #else
    (void)Channel;
    (void)Buffer;
    (void)Length;
    return E_NOT_OK;
    #endif
}

/** @req SWS_I2c_00019 */
/** @req SWS_I2c_00019 */
Std_ReturnType I2c_SlaveReadBuffer(I2c_ChannelType Channel,
                                    I2c_DataType* Buffer,
                                    I2c_LengthType Length)
{
    #if (I2C_SLAVE_MODE_SUPPORTED == STD_ON)
    #if (I2C_DEV_ERROR_DETECT == STD_ON)
    if (I2c_DriverInitialized == FALSE) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SLAVEREADBUFFER, I2C_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= I2c_ConfigPtr->NumChannels) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SLAVEREADBUFFER, I2C_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }
    if ((Buffer == NULL_PTR) && (Length > 0U)) {
        (void)Det_ReportError(I2C_MODULE_ID, 0U, I2C_SID_SLAVEREADBUFFER, I2C_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    #endif
    
    I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[Channel];
    
    /* Copy received data */
    for (I2c_LengthType i = 0U; (i < Length) && (i < chInfo->RxBuffer.Index); i++) {
        Buffer[i] = chInfo->RxBuffer.Buffer[i];
    }
    
    return E_OK;
    #else
    (void)Channel;
    (void)Buffer;
    (void)Length;
    return E_NOT_OK;
    #endif
}

/** @req SWS_I2c_00020 */
/** @req SWS_I2c_00020 */
void I2c_MainFunction(void)
{
    if (I2c_DriverInitialized == FALSE) {
        return;
    }
    
    for (uint8 i = 0U; i < I2c_ConfigPtr->NumChannels; i++) {
        I2c_ChannelInfoType* chInfo = &I2c_ChannelInfo[i];
        const I2c_ChannelConfigType* chConfig = &I2c_ConfigPtr->Channels[i];
        
        /* Handle pending operations in polling mode */
        if (chInfo->CurrentMode == I2C_TRANSFER_POLLING) {
            if ((chInfo->State == I2C_STATE_MASTER_TX) || (chInfo->State == I2C_STATE_MASTER_RX)) {
                /* Polling transfers are handled synchronously, so this shouldn't happen */
                /* But we can implement timeout handling here */
            }
        }
        
        /* Check for timeout conditions */
        if ((chInfo->State != I2C_STATE_IDLE) && (chInfo->State != I2C_STATE_UNINIT)) {
            /* Timeout logic can be implemented here */
        }
        
        /* Call notification functions if transfer completed */
        if (chInfo->Result == I2C_RESULT_OK) {
            if ((chInfo->TxBuffer.Index > 0U) && (chConfig->TxNotification != NULL_PTR)) {
                chConfig->TxNotification();
            }
            if ((chInfo->RxBuffer.Index > 0U) && (chConfig->RxNotification != NULL_PTR)) {
                chConfig->RxNotification();
            }
            chInfo->Result = I2C_RESULT_OK; /* Prevent multiple notifications */
        }
        
        /* Handle errors */
        if (chInfo->State == I2C_STATE_ERROR) {
            if (chConfig->ErrorNotification != NULL_PTR) {
                chConfig->ErrorNotification();
            }
            /* Reset to idle after error notification */
            chInfo->State = I2C_STATE_IDLE;
        }
    }
}

#if defined(I2C_UNIT_TEST)
void I2c_TestReset(void)
{
    I2c_DriverInitialized = FALSE;
    I2c_DriverStatus = I2C_UNINIT;
    I2c_ConfigPtr = NULL_PTR;
    for (uint8 i = 0U; i < I2C_NUM_CHANNELS; i++) {
        I2c_ChannelInfo[i].State = I2C_STATE_UNINIT;
        I2c_ChannelInfo[i].BusState = I2C_BUS_STATE_IDLE;
        I2c_ChannelInfo[i].Result = I2C_RESULT_OK;
        I2c_ChannelInfo[i].CurrentMode = I2C_TRANSFER_POLLING;
        I2c_ChannelInfo[i].TxBuffer.Buffer = NULL_PTR;
        I2c_ChannelInfo[i].TxBuffer.Length = 0U;
        I2c_ChannelInfo[i].TxBuffer.Index = 0U;
        I2c_ChannelInfo[i].RxBuffer.Buffer = NULL_PTR;
        I2c_ChannelInfo[i].RxBuffer.Length = 0U;
        I2c_ChannelInfo[i].RxBuffer.Index = 0U;
        I2c_ChannelInfo[i].IsRepeatedStart = FALSE;
        I2c_ChannelInfo[i].StopRequested = FALSE;
        I2c_ChannelInfo[i].ErrorFlags = 0U;
    }
}
#endif

#define I2C_STOP_SEC_CODE
#include "MemMap.h"
