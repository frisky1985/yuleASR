/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : I2c - mock backend test control
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *================================================================================================*/

#ifndef I2C_HW_MOCK_H
#define I2C_HW_MOCK_H

#include "Std_Types.h"
#include "I2c_Hw.h"

void     I2c_Hw_MockReset(void);
void     I2c_Hw_MockSetBusBusy(boolean Busy);
void     I2c_Hw_MockSetNack(boolean Nack);
void     I2c_Hw_MockSetArbitrationLost(boolean Lost);
void     I2c_Hw_MockPushRxByte(uint8 Data);
void     I2c_Hw_MockSetReadFails(boolean Fail);

uint32   I2c_Hw_MockGetStartCount(void);
uint32   I2c_Hw_MockGetStopCount(void);
uint32   I2c_Hw_MockGetWriteCount(void);
uint16   I2c_Hw_MockGetLastAddress(void);
boolean  I2c_Hw_MockWasLastStartTx(void);
uint8    I2c_Hw_MockGetTxByte(uint32 Index);

#endif /* I2C_HW_MOCK_H */
