/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : I2c - mock hardware backend
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *================================================================================================*/

#include "I2c_Hw.h"
#include "I2c_Hw_Mock.h"

#define I2C_MOCK_RX_DEPTH   (32U)

typedef struct
{
    boolean Busy;
    boolean Nack;
    boolean ArbitrationLost;
    boolean ReadFails;
    uint32  StartCount;
    uint32  StopCount;
    uint32  WriteCount;
    uint16  LastAddress;
    boolean LastStartTx;
    uint8   TxBytes[64];
    uint32  TxIndex;
    uint8   RxBytes[I2C_MOCK_RX_DEPTH];
    uint32  RxHead;
    uint32  RxTail;
} I2c_MockStateType;

static I2c_MockStateType I2c_Mock;

static const I2c_Hw_CapabilitiesType I2c_MockCapabilities =
{
    2U,
    TRUE,
    TRUE,
    TRUE,
    1000000U
};

void I2c_Hw_MockReset(void)
{
    I2c_Mock.Busy             = FALSE;
    I2c_Mock.Nack             = FALSE;
    I2c_Mock.ArbitrationLost  = FALSE;
    I2c_Mock.ReadFails        = FALSE;
    I2c_Mock.StartCount       = 0U;
    I2c_Mock.StopCount        = 0U;
    I2c_Mock.WriteCount       = 0U;
    I2c_Mock.LastAddress      = 0U;
    I2c_Mock.LastStartTx      = FALSE;
    I2c_Mock.TxIndex          = 0U;
    I2c_Mock.RxHead           = 0U;
    I2c_Mock.RxTail           = 0U;
}

void I2c_Hw_Init(void)
{
}

const I2c_Hw_CapabilitiesType* I2c_Hw_GetCapabilities(void)
{
    return &I2c_MockCapabilities;
}

boolean I2c_Hw_IsUnitAvailable(uint8 HwUnit)
{
    return (HwUnit < I2c_MockCapabilities.HwUnitCount) ? TRUE : FALSE;
}

void I2c_Hw_EnableClock(uint8 HwUnit)  { (void)HwUnit; }
void I2c_Hw_DisableClock(uint8 HwUnit) { (void)HwUnit; }
void I2c_Hw_InitUnit(uint8 HwUnit, uint32 BusFreqHz, uint32 PeriphClkHz)
{
    (void)HwUnit; (void)BusFreqHz; (void)PeriphClkHz;
}
void I2c_Hw_DeInitUnit(uint8 HwUnit) { (void)HwUnit; }
void I2c_Hw_SoftwareReset(uint8 HwUnit) { (void)HwUnit; }

Std_ReturnType I2c_Hw_WaitBusIdle(uint8 HwUnit, uint32 TimeoutMs)
{
    (void)HwUnit; (void)TimeoutMs;
    return (I2c_Mock.Busy != FALSE) ? E_NOT_OK : E_OK;
}

void I2c_Hw_SetFrequency(uint8 HwUnit, uint32 FreqHz, uint32 PeriphClkHz)
{
    (void)HwUnit; (void)FreqHz; (void)PeriphClkHz;
}

Std_ReturnType I2c_Hw_SendStart(uint8 HwUnit, uint16 SlaveAddr, boolean TenBit, boolean IsTx)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return E_NOT_OK;
    }
    (void)TenBit;
    I2c_Mock.Busy        = TRUE;
    I2c_Mock.LastAddress = SlaveAddr;
    I2c_Mock.LastStartTx = IsTx;
    I2c_Mock.StartCount++;
    return (I2c_Mock.Nack != FALSE) ? E_NOT_OK : E_OK;
}

Std_ReturnType I2c_Hw_SendRepeatedStart(uint8 HwUnit, uint16 SlaveAddr, boolean TenBit, boolean IsTx)
{
    I2c_Mock.StartCount++;
    return I2c_Hw_SendStart(HwUnit, SlaveAddr, TenBit, IsTx);
}

Std_ReturnType I2c_Hw_SendStop(uint8 HwUnit)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return E_NOT_OK;
    }
    I2c_Mock.Busy = FALSE;
    I2c_Mock.StopCount++;
    return E_OK;
}

Std_ReturnType I2c_Hw_WriteByte(uint8 HwUnit, uint8 Data, uint32 TimeoutMs)
{
    (void)TimeoutMs;
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return E_NOT_OK;
    }
    if (I2c_Mock.Nack != FALSE)
    {
        return E_NOT_OK;
    }
    if (I2c_Mock.TxIndex < (uint32)sizeof(I2c_Mock.TxBytes))
    {
        I2c_Mock.TxBytes[I2c_Mock.TxIndex] = Data;
        I2c_Mock.TxIndex++;
    }
    I2c_Mock.WriteCount++;
    return E_OK;
}

Std_ReturnType I2c_Hw_ReadByte(uint8 HwUnit, uint8* Data, boolean SendAck, uint32 TimeoutMs)
{
    (void)SendAck; (void)TimeoutMs;
    if ((I2c_Hw_IsUnitAvailable(HwUnit) == FALSE) || (Data == NULL_PTR) ||
        (I2c_Mock.ReadFails != FALSE) || (I2c_Mock.RxHead == I2c_Mock.RxTail))
    {
        return E_NOT_OK;
    }
    *Data = I2c_Mock.RxBytes[I2c_Mock.RxHead % I2C_MOCK_RX_DEPTH];
    I2c_Mock.RxHead++;
    return E_OK;
}

Std_ReturnType I2c_Hw_SetSlaveAddress(uint8 HwUnit, uint16 SlaveAddr)
{
    (void)SlaveAddr;
    return (I2c_Hw_IsUnitAvailable(HwUnit) != FALSE) ? E_OK : E_NOT_OK;
}

Std_ReturnType I2c_Hw_ClearBus(uint8 HwUnit)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return E_NOT_OK;
    }
    I2c_Mock.Busy = FALSE;
    return E_OK;
}

boolean I2c_Hw_IsBusBusy(uint8 HwUnit)
{
    (void)HwUnit;
    return I2c_Mock.Busy;
}

boolean I2c_Hw_HasArbitrationLost(uint8 HwUnit)
{
    (void)HwUnit;
    return I2c_Mock.ArbitrationLost;
}

boolean I2c_Hw_HasNack(uint8 HwUnit)
{
    (void)HwUnit;
    return I2c_Mock.Nack;
}

boolean I2c_Hw_IsInterruptPending(uint8 HwUnit)
{
    (void)HwUnit;
    return (I2c_Mock.Nack || I2c_Mock.ArbitrationLost) ? TRUE : FALSE;
}

void I2c_Hw_ClearInterrupt(uint8 HwUnit)
{
    (void)HwUnit;
    I2c_Mock.Nack = FALSE;
    I2c_Mock.ArbitrationLost = FALSE;
}

void I2c_Hw_EnableInterrupt(uint8 HwUnit, boolean Enable)
{
    (void)HwUnit; (void)Enable;
}

boolean I2c_Hw_IsTxReady(uint8 HwUnit) { (void)HwUnit; return TRUE; }
boolean I2c_Hw_IsRxReady(uint8 HwUnit) { (void)HwUnit; return TRUE; }
void    I2c_Hw_WriteData(uint8 HwUnit, uint8 Data) { (void)I2c_Hw_WriteByte(HwUnit, Data, 0U); }
uint8   I2c_Hw_ReadData(uint8 HwUnit)
{
    uint8 data = 0U;
    (void)I2c_Hw_ReadByte(HwUnit, &data, TRUE, 0U);
    return data;
}

/*--------------------------------------------------------------------------------------------------
 * Test control / observation
 *------------------------------------------------------------------------------------------------*/
void I2c_Hw_MockSetBusBusy(boolean Busy)            { I2c_Mock.Busy = Busy; }
void I2c_Hw_MockSetNack(boolean Nack)               { I2c_Mock.Nack = Nack; }
void I2c_Hw_MockSetArbitrationLost(boolean Lost)    { I2c_Mock.ArbitrationLost = Lost; }
void I2c_Hw_MockSetReadFails(boolean Fail)          { I2c_Mock.ReadFails = Fail; }

void I2c_Hw_MockPushRxByte(uint8 Data)
{
    if ((I2c_Mock.RxTail - I2c_Mock.RxHead) < I2C_MOCK_RX_DEPTH)
    {
        I2c_Mock.RxBytes[I2c_Mock.RxTail % I2C_MOCK_RX_DEPTH] = Data;
        I2c_Mock.RxTail++;
    }
}

uint32 I2c_Hw_MockGetStartCount(void)       { return I2c_Mock.StartCount; }
uint32 I2c_Hw_MockGetStopCount(void)        { return I2c_Mock.StopCount; }
uint32 I2c_Hw_MockGetWriteCount(void)       { return I2c_Mock.WriteCount; }
uint16 I2c_Hw_MockGetLastAddress(void)      { return I2c_Mock.LastAddress; }
boolean I2c_Hw_MockWasLastStartTx(void)     { return I2c_Mock.LastStartTx; }

uint8 I2c_Hw_MockGetTxByte(uint32 Index)
{
    return (Index < I2c_Mock.TxIndex) ? I2c_Mock.TxBytes[Index] : 0U;
}
