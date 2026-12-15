/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Eth S32K312 backend
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "Eth_Hw.h"

/*
 * The S32K312 (S32K3xx) family has no on-chip Ethernet MAC: there is no ENET
 * or GETH block in S32K312.h and therefore no vendor driver to bind. Every
 * capability is reported FALSE so the generic layer fails Eth_Init with DET
 * instead of reporting a controller that can never carry a frame.
 *
 * Adding Ethernet to this chip later means: add the vendor MAC/DMA driver,
 * flip the capability flags, and implement the functions below against that
 * driver - the generic Eth module stays untouched.
 */
static Eth_Hw_CapabilitiesType Eth_Hw_S32K312Capabilities =
{
    FALSE,
    FALSE,
    FALSE,
    FALSE
};

const Eth_Hw_CapabilitiesType* Eth_Hw_GetCapabilities(void)
{
    return &Eth_Hw_S32K312Capabilities;
}

Std_ReturnType Eth_Hw_Init(Eth_ControllerType CtrlIdx, const Eth_ControllerConfigType* CfgPtr)
{
    (void)CtrlIdx;
    (void)CfgPtr;

    return E_NOT_OK;
}

Std_ReturnType Eth_Hw_DeInit(Eth_ControllerType CtrlIdx)
{
    (void)CtrlIdx;

    return E_NOT_OK;
}

Std_ReturnType Eth_Hw_SetMode(Eth_ControllerType CtrlIdx, Eth_ModeType Mode)
{
    (void)CtrlIdx;
    (void)Mode;

    return E_NOT_OK;
}

Std_ReturnType Eth_Hw_WriteMii(Eth_ControllerType CtrlIdx, Eth_PhyAddrType PhyAddr,
                               Eth_RegAddrType RegAddr, Eth_DataType Data)
{
    (void)CtrlIdx;
    (void)PhyAddr;
    (void)RegAddr;
    (void)Data;

    return E_NOT_OK;
}

Std_ReturnType Eth_Hw_ReadMii(Eth_ControllerType CtrlIdx, Eth_PhyAddrType PhyAddr,
                              Eth_RegAddrType RegAddr, Eth_DataType* DataPtr)
{
    (void)CtrlIdx;
    (void)PhyAddr;
    (void)RegAddr;
    (void)DataPtr;

    return E_NOT_OK;
}

Std_ReturnType Eth_Hw_Transmit(Eth_ControllerType CtrlIdx, Eth_BufIdxType BufIdx,
                               const uint8* FramePtr, uint16 Len)
{
    (void)CtrlIdx;
    (void)BufIdx;
    (void)FramePtr;
    (void)Len;

    return E_NOT_OK;
}
