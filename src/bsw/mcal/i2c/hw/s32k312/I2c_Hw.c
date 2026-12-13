/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : I2c - S32K312 LPI2C backend (master, polling)
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *
 * @file    I2c_Hw.c
 * @brief   S32K312 LPI2C0/LPI2C1 provider.
 *
 * Scope: master-mode polling transfers. Slave mode, 10-bit addressing and DMA
 * are reported as unsupported by the capability descriptor instead of being
 * silently mis-programmed. Pin muxing and PCC gating belong to Port/Mcu.
 *================================================================================================*/

#include "I2c_Hw.h"
#include "S32K312.h"

#define LPI2C_MCFGR1_PRESCALE_MASK      (0x07000000U)
#define LPI2C_MCFGR1_PRESCALE_SHIFT     (24U)

#define LPI2C_MIER_TDIE                 (0x00000001U)
#define LPI2C_MIER_RDIE                 (0x00000002U)
#define LPI2C_MIER_EPFIE                (0x00000100U)
#define LPI2C_MIER_SDIE                 (0x00000200U)
#define LPI2C_MIER_NDIE                 (0x00000400U)
#define LPI2C_MIER_ALIE                 (0x00000800U)
#define LPI2C_MIER_FEIE                 (0x00001000U)
#define LPI2C_MIER_PLTIE                (0x00002000U)
#define LPI2C_MIER_DMIE                 (0x00004000U)

#define LPI2C_MSR_W1C_MASK              (LPI2C_MSR_EPF | LPI2C_MSR_SDF | LPI2C_MSR_NDF | \
                                         LPI2C_MSR_ALF | LPI2C_MSR_FEF | LPI2C_MSR_PLTF | LPI2C_MSR_DMF)

static const I2c_Hw_CapabilitiesType I2c_HwCapabilities =
{
    2U,         /* LPI2C0..1 on S32K312 */
    FALSE,      /* slave mode not implemented in this provider */
    FALSE,      /* 10-bit addressing not implemented */
    FALSE,      /* DMA not implemented */
    1000000U
};

static uint32 I2c_HwReg(uint8 HwUnit, uint32 Offset)
{
    return LPI2C_REG(HwUnit, Offset);
}

static Std_ReturnType I2c_HwWaitSet(uint8 HwUnit, uint32 Offset, uint32 Mask, uint32 TimeoutMs)
{
    uint32 guard = (TimeoutMs == 0U) ? 10000U : (TimeoutMs * 1000U);

    while ((REG_READ32(I2c_HwReg(HwUnit, Offset)) & Mask) == 0U)
    {
        if (guard == 0U)
        {
            return E_NOT_OK;
        }
        guard--;
    }
    return E_OK;
}

static Std_ReturnType I2c_HwWaitClear(uint8 HwUnit, uint32 Offset, uint32 Mask, uint32 TimeoutMs)
{
    uint32 guard = (TimeoutMs == 0U) ? 10000U : (TimeoutMs * 1000U);

    while ((REG_READ32(I2c_HwReg(HwUnit, Offset)) & Mask) != 0U)
    {
        if (guard == 0U)
        {
            return E_NOT_OK;
        }
        guard--;
    }
    return E_OK;
}

static void I2c_HwProgramClock(uint8 HwUnit, uint32 BusFreqHz, uint32 PeriphClkHz)
{
    uint32 prescale = 1U;
    uint32 period;
    uint32 clkLo;
    uint32 clkHi;
    uint32 prescaleCode = 0U;
    uint32 mcfgr1;

    if ((BusFreqHz == 0U) || (PeriphClkHz == 0U) || (PeriphClkHz <= BusFreqHz))
    {
        BusFreqHz  = 100000U;
        PeriphClkHz = 24000000U;
    }

    period = PeriphClkHz / BusFreqHz;
    while ((period > 120U) && (prescaleCode < 7U))
    {
        prescale *= 2U;
        prescaleCode++;
        period = PeriphClkHz / (prescale * BusFreqHz);
    }
    if (period < 4U)
    {
        period = 4U;
    }

    clkLo = period / 2U;
    clkHi = period - clkLo;
    if (clkLo < 2U) { clkLo = 2U; }
    if (clkHi < 2U) { clkHi = 2U; }

    mcfgr1 = REG_READ32(I2c_HwReg(HwUnit, LPI2C_MCFGR1_OFF));
    mcfgr1 &= (uint32)~LPI2C_MCFGR1_PRESCALE_MASK;
    mcfgr1 |= (prescaleCode << LPI2C_MCFGR1_PRESCALE_SHIFT);
    REG_WRITE32(I2c_HwReg(HwUnit, LPI2C_MCFGR1_OFF), mcfgr1);

    REG_WRITE32(I2c_HwReg(HwUnit, LPI2C_MCCR0_OFF),
                ((clkLo - 1U) & 0x3FU) |
                (((clkHi - 1U) & 0x3FU) << 8) |
                ((((clkLo / 2U) > 0U ? (clkLo / 2U) : 1U) - 1U) << 16) |
                ((((clkHi / 2U) > 0U ? (clkHi / 2U) : 1U) - 1U) << 24));
}

void I2c_Hw_Init(void)
{
}

const I2c_Hw_CapabilitiesType* I2c_Hw_GetCapabilities(void)
{
    return &I2c_HwCapabilities;
}

boolean I2c_Hw_IsUnitAvailable(uint8 HwUnit)
{
    return (HwUnit < I2c_HwCapabilities.HwUnitCount) ? TRUE : FALSE;
}

void I2c_Hw_EnableClock(uint8 HwUnit)  { (void)HwUnit; /* PCC gating is owned by Mcu. */ }
void I2c_Hw_DisableClock(uint8 HwUnit) { (void)HwUnit; }

void I2c_Hw_InitUnit(uint8 HwUnit, uint32 BusFreqHz, uint32 PeriphClkHz)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return;
    }

    REG_WRITE32(I2c_HwReg(HwUnit, LPI2C_MCR_OFF), LPI2C_MCR_RST);
    REG_WRITE32(I2c_HwReg(HwUnit, LPI2C_MCR_OFF), 0U);

    I2c_HwProgramClock(HwUnit, BusFreqHz, PeriphClkHz);
    REG_WRITE32(I2c_HwReg(HwUnit, LPI2C_MCR_OFF), LPI2C_MCR_MEN);
}

void I2c_Hw_DeInitUnit(uint8 HwUnit)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) != FALSE)
    {
        REG_WRITE32(I2c_HwReg(HwUnit, LPI2C_MCR_OFF), 0U);
    }
}

void I2c_Hw_SoftwareReset(uint8 HwUnit)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) != FALSE)
    {
        REG_WRITE32(I2c_HwReg(HwUnit, LPI2C_MCR_OFF), LPI2C_MCR_RST);
        REG_WRITE32(I2c_HwReg(HwUnit, LPI2C_MCR_OFF), LPI2C_MCR_MEN);
    }
}

Std_ReturnType I2c_Hw_WaitBusIdle(uint8 HwUnit, uint32 TimeoutMs)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return E_NOT_OK;
    }
    return I2c_HwWaitClear(HwUnit, LPI2C_MSR_OFF, LPI2C_MSR_BBF, TimeoutMs);
}

void I2c_Hw_SetFrequency(uint8 HwUnit, uint32 FreqHz, uint32 PeriphClkHz)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) != FALSE)
    {
        I2c_HwProgramClock(HwUnit, FreqHz, PeriphClkHz);
    }
}

static Std_ReturnType I2c_HwSendAddress(uint8 HwUnit, uint16 SlaveAddr, boolean TenBit, boolean IsTx)
{
    uint8 addressByte;

    if ((I2c_Hw_IsUnitAvailable(HwUnit) == FALSE) || (TenBit != FALSE))
    {
        return E_NOT_OK;
    }
    if (I2c_HwWaitSet(HwUnit, LPI2C_MSR_OFF, LPI2C_MSR_TDF, 0U) != E_OK)
    {
        return E_NOT_OK;
    }

    addressByte = (uint8)(((uint8)SlaveAddr & 0x7FU) << 1);
    if (IsTx == FALSE)
    {
        addressByte |= 0x01U;
    }
    REG_WRITE32(I2c_HwReg(HwUnit, LPI2C_MTDR_OFF),
                ((uint32)LPI2C_CMD_START_ADDR << LPI2C_MTDR_CMD_SHIFT) | addressByte);
    return E_OK;
}

Std_ReturnType I2c_Hw_SendStart(uint8 HwUnit, uint16 SlaveAddr, boolean TenBit, boolean IsTx)
{
    return I2c_HwSendAddress(HwUnit, SlaveAddr, TenBit, IsTx);
}

Std_ReturnType I2c_Hw_SendRepeatedStart(uint8 HwUnit, uint16 SlaveAddr, boolean TenBit, boolean IsTx)
{
    return I2c_HwSendAddress(HwUnit, SlaveAddr, TenBit, IsTx);
}

Std_ReturnType I2c_Hw_SendStop(uint8 HwUnit)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return E_NOT_OK;
    }
    if (I2c_HwWaitSet(HwUnit, LPI2C_MSR_OFF, LPI2C_MSR_TDF, 0U) != E_OK)
    {
        return E_NOT_OK;
    }
    REG_WRITE32(I2c_HwReg(HwUnit, LPI2C_MTDR_OFF),
                ((uint32)LPI2C_CMD_STOP << LPI2C_MTDR_CMD_SHIFT));
    return E_OK;
}

Std_ReturnType I2c_Hw_WriteByte(uint8 HwUnit, uint8 Data, uint32 TimeoutMs)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return E_NOT_OK;
    }
    if (I2c_HwWaitSet(HwUnit, LPI2C_MSR_OFF, LPI2C_MSR_TDF, TimeoutMs) != E_OK)
    {
        return E_NOT_OK;
    }

    REG_WRITE32(I2c_HwReg(HwUnit, LPI2C_MTDR_OFF),
                ((uint32)LPI2C_CMD_TX << LPI2C_MTDR_CMD_SHIFT) | Data);

    if (I2c_HwWaitSet(HwUnit, LPI2C_MSR_OFF, LPI2C_MSR_TDF, TimeoutMs) != E_OK)
    {
        return E_NOT_OK;
    }
    if (I2c_Hw_HasNack(HwUnit) != FALSE)
    {
        I2c_Hw_ClearInterrupt(HwUnit);
        return E_NOT_OK;
    }
    return E_OK;
}

Std_ReturnType I2c_Hw_ReadByte(uint8 HwUnit, uint8* Data, boolean SendAck, uint32 TimeoutMs)
{
    uint32 command;

    if ((I2c_Hw_IsUnitAvailable(HwUnit) == FALSE) || (Data == NULL_PTR))
    {
        return E_NOT_OK;
    }
    if (I2c_HwWaitSet(HwUnit, LPI2C_MSR_OFF, LPI2C_MSR_TDF, TimeoutMs) != E_OK)
    {
        return E_NOT_OK;
    }

    command = (SendAck != FALSE) ? (uint32)LPI2C_CMD_RX : (uint32)LPI2C_CMD_RX_NACK;
    REG_WRITE32(I2c_HwReg(HwUnit, LPI2C_MTDR_OFF), command << LPI2C_MTDR_CMD_SHIFT);

    if (I2c_HwWaitSet(HwUnit, LPI2C_MSR_OFF, LPI2C_MSR_RDF, TimeoutMs) != E_OK)
    {
        return E_NOT_OK;
    }
    *Data = (uint8)(REG_READ32(I2c_HwReg(HwUnit, LPI2C_MRDR_OFF)) & 0xFFU);
    return E_OK;
}

Std_ReturnType I2c_Hw_SetSlaveAddress(uint8 HwUnit, uint16 SlaveAddr)
{
    (void)SlaveAddr;
    (void)HwUnit;
    /* Slave mode is not implemented by this provider. */
    return E_NOT_OK;
}

Std_ReturnType I2c_Hw_ClearBus(uint8 HwUnit)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return E_NOT_OK;
    }
    I2c_Hw_SoftwareReset(HwUnit);
    return E_OK;
}

boolean I2c_Hw_IsBusBusy(uint8 HwUnit)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return FALSE;
    }
    return ((REG_READ32(I2c_HwReg(HwUnit, LPI2C_MSR_OFF)) & LPI2C_MSR_BBF) != 0U) ? TRUE : FALSE;
}

boolean I2c_Hw_HasArbitrationLost(uint8 HwUnit)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return FALSE;
    }
    return ((REG_READ32(I2c_HwReg(HwUnit, LPI2C_MSR_OFF)) & LPI2C_MSR_ALF) != 0U) ? TRUE : FALSE;
}

boolean I2c_Hw_HasNack(uint8 HwUnit)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return FALSE;
    }
    return ((REG_READ32(I2c_HwReg(HwUnit, LPI2C_MSR_OFF)) & LPI2C_MSR_NDF) != 0U) ? TRUE : FALSE;
}

boolean I2c_Hw_IsInterruptPending(uint8 HwUnit)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return FALSE;
    }
    return ((REG_READ32(I2c_HwReg(HwUnit, LPI2C_MSR_OFF)) & LPI2C_MSR_W1C_MASK) != 0U) ? TRUE : FALSE;
}

void I2c_Hw_ClearInterrupt(uint8 HwUnit)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) != FALSE)
    {
        REG_WRITE32(I2c_HwReg(HwUnit, LPI2C_MSR_OFF), LPI2C_MSR_W1C_MASK);
    }
}

void I2c_Hw_EnableInterrupt(uint8 HwUnit, boolean Enable)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) != FALSE)
    {
        REG_WRITE32(I2c_HwReg(HwUnit, LPI2C_MIER_OFF),
                    (Enable != FALSE) ?
                    (LPI2C_MIER_TDIE | LPI2C_MIER_RDIE | LPI2C_MIER_NDIE |
                     LPI2C_MIER_ALIE | LPI2C_MIER_FEIE | LPI2C_MIER_PLTIE |
                     LPI2C_MIER_DMIE | LPI2C_MIER_EPFIE | LPI2C_MIER_SDIE) : 0U);
    }
}

boolean I2c_Hw_IsTxReady(uint8 HwUnit)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return FALSE;
    }
    return ((REG_READ32(I2c_HwReg(HwUnit, LPI2C_MSR_OFF)) & LPI2C_MSR_TDF) != 0U) ? TRUE : FALSE;
}

boolean I2c_Hw_IsRxReady(uint8 HwUnit)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return FALSE;
    }
    return ((REG_READ32(I2c_HwReg(HwUnit, LPI2C_MSR_OFF)) & LPI2C_MSR_RDF) != 0U) ? TRUE : FALSE;
}

void I2c_Hw_WriteData(uint8 HwUnit, uint8 Data)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) != FALSE)
    {
        REG_WRITE32(I2c_HwReg(HwUnit, LPI2C_MTDR_OFF),
                    ((uint32)LPI2C_CMD_TX << LPI2C_MTDR_CMD_SHIFT) | Data);
    }
}

uint8 I2c_Hw_ReadData(uint8 HwUnit)
{
    if (I2c_Hw_IsUnitAvailable(HwUnit) == FALSE)
    {
        return 0U;
    }
    return (uint8)(REG_READ32(I2c_HwReg(HwUnit, LPI2C_MRDR_OFF)) & 0xFFU);
}
