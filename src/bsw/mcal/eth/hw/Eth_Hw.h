/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Platform             : chip-independent
 * Dependencies         : Eth.h
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

/**
 * @file Eth_Hw.h
 * @brief Ethernet driver backend contract.
 *
 * The generic Eth module owns AUTOSAR validation, DET reporting, module and
 * controller state, and the TX/RX descriptor rings. A provider owns only the
 * silicon operations: MAC/DMA initialization, controller mode control, MII
 * (PHY) register access and frame transmission. MAC register layouts, DMA
 * descriptor formats and MDIO timing are vendor-specific and must not be
 * reimplemented in the generic layer.
 *
 * Receive path: the descriptor ring is owned by the generic layer, so polling
 * a READY descriptor is buffer management, not a backend responsibility. A
 * provider only has to publish completed frames into the ring (RX interrupt
 * handler) and the generic layer exposes them through Eth_Receive.
 *
 * Capability flags are static per provider. A provider that cannot drive the
 * MAC (no Ethernet controller on the chip, or no vendor driver bound) reports
 * FALSE and every operation returns E_NOT_OK: the generic layer then reports
 * DET instead of pretending a frame was sent.
 */
#ifndef ETH_HW_H
#define ETH_HW_H

#include "Std_Types.h"
#include "Eth.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    boolean SupportsControllerInit;
    boolean SupportsModeControl;
    boolean SupportsMiiAccess;
    boolean SupportsTransmit;
} Eth_Hw_CapabilitiesType;

/** Returns the static capability descriptor of the selected provider. */
const Eth_Hw_CapabilitiesType* Eth_Hw_GetCapabilities(void);

/** Initializes the MAC/DMA of one controller through the vendor driver. */
Std_ReturnType Eth_Hw_Init(Eth_ControllerType CtrlIdx, const Eth_ControllerConfigType* CfgPtr);

/** Stops the MAC/DMA of one controller. */
Std_ReturnType Eth_Hw_DeInit(Eth_ControllerType CtrlIdx);

/** Applies ETH_MODE_DOWN / ETH_MODE_ACTIVE to the MAC. */
Std_ReturnType Eth_Hw_SetMode(Eth_ControllerType CtrlIdx, Eth_ModeType Mode);

/** Writes one MII (PHY) register through the vendor MDIO access. */
Std_ReturnType Eth_Hw_WriteMii(Eth_ControllerType CtrlIdx, Eth_PhyAddrType PhyAddr,
                               Eth_RegAddrType RegAddr, Eth_DataType Data);

/** Reads one MII (PHY) register through the vendor MDIO access. */
Std_ReturnType Eth_Hw_ReadMii(Eth_ControllerType CtrlIdx, Eth_PhyAddrType PhyAddr,
                              Eth_RegAddrType RegAddr, Eth_DataType* DataPtr);

/**
 * @brief Hands one prepared frame to the MAC for transmission
 * @param CtrlIdx Controller owning the frame
 * @param BufIdx Descriptor index, for vendor DMA bookkeeping
 * @param FramePtr Complete Ethernet frame (destination MAC first)
 * @param Len Frame length in bytes
 * @return E_NOT_OK when the frame was not accepted by the hardware
 */
Std_ReturnType Eth_Hw_Transmit(Eth_ControllerType CtrlIdx, Eth_BufIdxType BufIdx,
                               const uint8* FramePtr, uint16 Len);

#ifdef __cplusplus
}
#endif

#endif /* ETH_HW_H */
