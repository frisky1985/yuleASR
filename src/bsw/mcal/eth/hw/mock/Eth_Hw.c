/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Eth in-memory backend
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "Eth_Hw.h"
#include "Eth_Hw_Mock.h"

#define ETH_HW_MOCK_MII_REGS    (32U)

/* Defaults are valid so a host test that never calls Eth_Hw_MockReset() still
 * gets a working provider (the same rule as the RamTst mock backend). */
static Eth_Hw_CapabilitiesType Eth_Hw_MockCapabilities =
{
    TRUE,
    TRUE,
    TRUE,
    TRUE
};

static boolean Eth_Hw_MockInitialized[ETH_MAX_CONTROLLERS];
static Eth_ModeType Eth_Hw_MockMode[ETH_MAX_CONTROLLERS];
static Eth_DataType Eth_Hw_MockMiiRegs[ETH_MAX_CONTROLLERS][ETH_HW_MOCK_MII_REGS];

static Std_ReturnType Eth_Hw_MockInitResult = E_OK;
static Std_ReturnType Eth_Hw_MockModeResult = E_OK;
static Std_ReturnType Eth_Hw_MockMiiResult = E_OK;
static Std_ReturnType Eth_Hw_MockTransmitResult = E_OK;

static uint32 Eth_Hw_MockInitCount;
static uint32 Eth_Hw_MockDeInitCount;
static uint32 Eth_Hw_MockModeCount;
static uint32 Eth_Hw_MockMiiWriteCount;
static uint32 Eth_Hw_MockMiiReadCount;
static uint32 Eth_Hw_MockTransmitCount;

static Eth_BufIdxType Eth_Hw_MockLastTransmitBufIdx;
static uint16 Eth_Hw_MockLastTransmitLen;

/**
 * @brief Checks a controller index against the simulated controller array
 */
static boolean Eth_Hw_MockCtrlValid(Eth_ControllerType CtrlIdx)
{
    return (CtrlIdx < ETH_MAX_CONTROLLERS) ? TRUE : FALSE;
}

void Eth_Hw_MockReset(void)
{
    uint32 ctrlIdx;
    uint32 regIdx;

    Eth_Hw_MockCapabilities.SupportsControllerInit = TRUE;
    Eth_Hw_MockCapabilities.SupportsModeControl = TRUE;
    Eth_Hw_MockCapabilities.SupportsMiiAccess = TRUE;
    Eth_Hw_MockCapabilities.SupportsTransmit = TRUE;

    Eth_Hw_MockInitResult = E_OK;
    Eth_Hw_MockModeResult = E_OK;
    Eth_Hw_MockMiiResult = E_OK;
    Eth_Hw_MockTransmitResult = E_OK;

    Eth_Hw_MockInitCount = 0U;
    Eth_Hw_MockDeInitCount = 0U;
    Eth_Hw_MockModeCount = 0U;
    Eth_Hw_MockMiiWriteCount = 0U;
    Eth_Hw_MockMiiReadCount = 0U;
    Eth_Hw_MockTransmitCount = 0U;

    Eth_Hw_MockLastTransmitBufIdx = ETH_INVALID_BUF_INDEX;
    Eth_Hw_MockLastTransmitLen = 0U;

    for (ctrlIdx = 0U; ctrlIdx < ETH_MAX_CONTROLLERS; ctrlIdx++)
    {
        Eth_Hw_MockInitialized[ctrlIdx] = FALSE;
        Eth_Hw_MockMode[ctrlIdx] = ETH_MODE_DOWN;

        for (regIdx = 0U; regIdx < ETH_HW_MOCK_MII_REGS; regIdx++)
        {
            Eth_Hw_MockMiiRegs[ctrlIdx][regIdx] = 0U;
        }
    }
}

const Eth_Hw_CapabilitiesType* Eth_Hw_GetCapabilities(void)
{
    return &Eth_Hw_MockCapabilities;
}

Std_ReturnType Eth_Hw_Init(Eth_ControllerType CtrlIdx, const Eth_ControllerConfigType* CfgPtr)
{
    if ((Eth_Hw_MockCtrlValid(CtrlIdx) == FALSE) || (CfgPtr == NULL_PTR))
    {
        return E_NOT_OK;
    }

    Eth_Hw_MockInitCount++;
    if (Eth_Hw_MockInitResult != E_OK)
    {
        return Eth_Hw_MockInitResult;
    }

    Eth_Hw_MockInitialized[CtrlIdx] = TRUE;
    Eth_Hw_MockMode[CtrlIdx] = ETH_MODE_DOWN;
    return E_OK;
}

Std_ReturnType Eth_Hw_DeInit(Eth_ControllerType CtrlIdx)
{
    if (Eth_Hw_MockCtrlValid(CtrlIdx) == FALSE)
    {
        return E_NOT_OK;
    }

    Eth_Hw_MockDeInitCount++;
    Eth_Hw_MockInitialized[CtrlIdx] = FALSE;
    Eth_Hw_MockMode[CtrlIdx] = ETH_MODE_DOWN;
    return E_OK;
}

Std_ReturnType Eth_Hw_SetMode(Eth_ControllerType CtrlIdx, Eth_ModeType Mode)
{
    if (Eth_Hw_MockCtrlValid(CtrlIdx) == FALSE)
    {
        return E_NOT_OK;
    }
    if (Eth_Hw_MockInitialized[CtrlIdx] == FALSE)
    {
        return E_NOT_OK;
    }

    Eth_Hw_MockModeCount++;
    if (Eth_Hw_MockModeResult != E_OK)
    {
        return Eth_Hw_MockModeResult;
    }

    Eth_Hw_MockMode[CtrlIdx] = Mode;
    return E_OK;
}

Std_ReturnType Eth_Hw_WriteMii(Eth_ControllerType CtrlIdx, Eth_PhyAddrType PhyAddr,
                               Eth_RegAddrType RegAddr, Eth_DataType Data)
{
    (void)PhyAddr;

    if (Eth_Hw_MockCtrlValid(CtrlIdx) == FALSE)
    {
        return E_NOT_OK;
    }
    if (RegAddr >= ETH_HW_MOCK_MII_REGS)
    {
        return E_NOT_OK;
    }

    Eth_Hw_MockMiiWriteCount++;
    if (Eth_Hw_MockMiiResult != E_OK)
    {
        return Eth_Hw_MockMiiResult;
    }

    Eth_Hw_MockMiiRegs[CtrlIdx][RegAddr] = Data;
    return E_OK;
}

Std_ReturnType Eth_Hw_ReadMii(Eth_ControllerType CtrlIdx, Eth_PhyAddrType PhyAddr,
                              Eth_RegAddrType RegAddr, Eth_DataType* DataPtr)
{
    (void)PhyAddr;

    if ((Eth_Hw_MockCtrlValid(CtrlIdx) == FALSE) || (DataPtr == NULL_PTR))
    {
        return E_NOT_OK;
    }
    if (RegAddr >= ETH_HW_MOCK_MII_REGS)
    {
        return E_NOT_OK;
    }

    Eth_Hw_MockMiiReadCount++;
    if (Eth_Hw_MockMiiResult != E_OK)
    {
        return Eth_Hw_MockMiiResult;
    }

    *DataPtr = Eth_Hw_MockMiiRegs[CtrlIdx][RegAddr];
    return E_OK;
}

Std_ReturnType Eth_Hw_Transmit(Eth_ControllerType CtrlIdx, Eth_BufIdxType BufIdx,
                               const uint8* FramePtr, uint16 Len)
{
    if ((Eth_Hw_MockCtrlValid(CtrlIdx) == FALSE) || (FramePtr == NULL_PTR))
    {
        return E_NOT_OK;
    }
    if (Eth_Hw_MockInitialized[CtrlIdx] == FALSE)
    {
        return E_NOT_OK;
    }
    if (Eth_Hw_MockMode[CtrlIdx] != ETH_MODE_ACTIVE)
    {
        return E_NOT_OK;
    }

    Eth_Hw_MockTransmitCount++;
    if (Eth_Hw_MockTransmitResult != E_OK)
    {
        return Eth_Hw_MockTransmitResult;
    }

    Eth_Hw_MockLastTransmitBufIdx = BufIdx;
    Eth_Hw_MockLastTransmitLen = Len;
    return E_OK;
}

void Eth_Hw_MockSetCapabilities(boolean SupportsControllerInit, boolean SupportsModeControl,
                                boolean SupportsMiiAccess, boolean SupportsTransmit)
{
    Eth_Hw_MockCapabilities.SupportsControllerInit = SupportsControllerInit;
    Eth_Hw_MockCapabilities.SupportsModeControl = SupportsModeControl;
    Eth_Hw_MockCapabilities.SupportsMiiAccess = SupportsMiiAccess;
    Eth_Hw_MockCapabilities.SupportsTransmit = SupportsTransmit;
}

void Eth_Hw_MockSetInitResult(Std_ReturnType Result)
{
    Eth_Hw_MockInitResult = Result;
}

void Eth_Hw_MockSetModeResult(Std_ReturnType Result)
{
    Eth_Hw_MockModeResult = Result;
}

void Eth_Hw_MockSetMiiResult(Std_ReturnType Result)
{
    Eth_Hw_MockMiiResult = Result;
}

void Eth_Hw_MockSetTransmitResult(Std_ReturnType Result)
{
    Eth_Hw_MockTransmitResult = Result;
}

void Eth_Hw_MockSetMiiRegister(Eth_ControllerType CtrlIdx, Eth_RegAddrType RegAddr, Eth_DataType Data)
{
    if ((Eth_Hw_MockCtrlValid(CtrlIdx) == FALSE) || (RegAddr >= ETH_HW_MOCK_MII_REGS))
    {
        return;
    }

    Eth_Hw_MockMiiRegs[CtrlIdx][RegAddr] = Data;
}

boolean Eth_Hw_MockIsControllerInitialized(Eth_ControllerType CtrlIdx)
{
    if (Eth_Hw_MockCtrlValid(CtrlIdx) == FALSE)
    {
        return FALSE;
    }
    return Eth_Hw_MockInitialized[CtrlIdx];
}

Eth_ModeType Eth_Hw_MockGetMode(Eth_ControllerType CtrlIdx)
{
    if (Eth_Hw_MockCtrlValid(CtrlIdx) == FALSE)
    {
        return ETH_MODE_DOWN;
    }
    return Eth_Hw_MockMode[CtrlIdx];
}

uint32 Eth_Hw_MockGetInitCount(void)
{
    return Eth_Hw_MockInitCount;
}

uint32 Eth_Hw_MockGetDeInitCount(void)
{
    return Eth_Hw_MockDeInitCount;
}

uint32 Eth_Hw_MockGetModeCount(void)
{
    return Eth_Hw_MockModeCount;
}

uint32 Eth_Hw_MockGetMiiWriteCount(void)
{
    return Eth_Hw_MockMiiWriteCount;
}

uint32 Eth_Hw_MockGetMiiReadCount(void)
{
    return Eth_Hw_MockMiiReadCount;
}

uint32 Eth_Hw_MockGetTransmitCount(void)
{
    return Eth_Hw_MockTransmitCount;
}

Eth_BufIdxType Eth_Hw_MockGetLastTransmitBufIdx(void)
{
    return Eth_Hw_MockLastTransmitBufIdx;
}

uint16 Eth_Hw_MockGetLastTransmitLen(void)
{
    return Eth_Hw_MockLastTransmitLen;
}
