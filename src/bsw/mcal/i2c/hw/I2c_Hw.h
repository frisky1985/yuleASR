/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : I2c - hardware backend contract
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *
 * @file    I2c_Hw.h
 * @brief   Chip-independent contract between the generic I2C driver and a
 *          chip-specific provider. HwUnit is a logical controller index.
 *================================================================================================*/

#ifndef I2C_HW_H
#define I2C_HW_H

#include "Std_Types.h"

typedef struct
{
    uint8   HwUnitCount;
    boolean SupportsSlave;
    boolean Supports10Bit;
    boolean SupportsDma;
    uint32  MaxBusHz;
} I2c_Hw_CapabilitiesType;

void                            I2c_Hw_Init(void);
const I2c_Hw_CapabilitiesType*  I2c_Hw_GetCapabilities(void);
boolean                         I2c_Hw_IsUnitAvailable(uint8 HwUnit);

void                            I2c_Hw_EnableClock(uint8 HwUnit);
void                            I2c_Hw_DisableClock(uint8 HwUnit);
void                            I2c_Hw_InitUnit(uint8 HwUnit, uint32 BusFreqHz, uint32 PeriphClkHz);
void                            I2c_Hw_DeInitUnit(uint8 HwUnit);
void                            I2c_Hw_SoftwareReset(uint8 HwUnit);

Std_ReturnType                  I2c_Hw_WaitBusIdle(uint8 HwUnit, uint32 TimeoutMs);
void                            I2c_Hw_SetFrequency(uint8 HwUnit, uint32 FreqHz, uint32 PeriphClkHz);
Std_ReturnType                  I2c_Hw_SendStart(uint8 HwUnit, uint16 SlaveAddr, boolean TenBit, boolean IsTx);
Std_ReturnType                  I2c_Hw_SendRepeatedStart(uint8 HwUnit, uint16 SlaveAddr, boolean TenBit, boolean IsTx);
Std_ReturnType                  I2c_Hw_SendStop(uint8 HwUnit);
Std_ReturnType                  I2c_Hw_WriteByte(uint8 HwUnit, uint8 Data, uint32 TimeoutMs);
Std_ReturnType                  I2c_Hw_ReadByte(uint8 HwUnit, uint8* Data, boolean SendAck, uint32 TimeoutMs);
Std_ReturnType                  I2c_Hw_SetSlaveAddress(uint8 HwUnit, uint16 SlaveAddr);
Std_ReturnType                  I2c_Hw_ClearBus(uint8 HwUnit);

boolean                         I2c_Hw_IsBusBusy(uint8 HwUnit);
boolean                         I2c_Hw_HasArbitrationLost(uint8 HwUnit);
boolean                         I2c_Hw_HasNack(uint8 HwUnit);
boolean                         I2c_Hw_IsInterruptPending(uint8 HwUnit);
void                            I2c_Hw_ClearInterrupt(uint8 HwUnit);
void                            I2c_Hw_EnableInterrupt(uint8 HwUnit, boolean Enable);

boolean                         I2c_Hw_IsTxReady(uint8 HwUnit);
boolean                         I2c_Hw_IsRxReady(uint8 HwUnit);
void                            I2c_Hw_WriteData(uint8 HwUnit, uint8 Data);
uint8                           I2c_Hw_ReadData(uint8 HwUnit);

#endif /* I2C_HW_H */
