/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Platform             : chip-independent
 * Dependencies         : Lin.h
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

/**
 * @file Lin_Hw.h
 * @brief LIN driver backend contract.
 *
 * The generic Lin module owns AUTOSAR validation, DET reporting, channel
 * state and the TX/RX buffers. A provider owns only the bus operations:
 * channel/UART initialization, break + header generation, response
 * transmission, wake-up pulse generation and wake-up detection. Baud rate
 * programming, break timing and LIN/UART mode switching are vendor-specific
 * and must not be reimplemented in the generic layer.
 *
 * A provider that cannot drive a LIN channel (no LIN/UART in LIN mode, or no
 * vendor driver bound) reports the matching capability as FALSE. The generic
 * layer then reports LIN_E_HW_UNAVAILABLE through DET and returns E_NOT_OK
 * instead of marking a channel TX_BUSY for a frame that never left the chip.
 */
#ifndef LIN_HW_H
#define LIN_HW_H

#include "Std_Types.h"
#include "Lin.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    boolean SupportsChannelInit;
    boolean SupportsFrameTransmission;
    boolean SupportsWakeup;
    boolean SupportsSleep;
    boolean SupportsWakeupDetection;
} Lin_Hw_CapabilitiesType;

/** Returns the static capability descriptor of the selected provider. */
const Lin_Hw_CapabilitiesType* Lin_Hw_GetCapabilities(void);

/** Initializes the LIN channels owned by the provider. */
Std_ReturnType Lin_Hw_Init(const Lin_ConfigType* ConfigPtr);

/** Releases the LIN channels. */
Std_ReturnType Lin_Hw_DeInit(void);

/** Sends break + header (and the response when the master drives it). */
Std_ReturnType Lin_Hw_SendFrame(Lin_ChannelType Channel, const Lin_PduType* PduInfoPtr);

/** Sends a slave response for the header already received. */
Std_ReturnType Lin_Hw_SendResponse(Lin_ChannelType Channel, const Lin_PduType* PduInfoPtr);

/** Stops driving the response part of the current frame. */
Std_ReturnType Lin_Hw_DisableResponse(Lin_ChannelType Channel);

/** Generates the wake-up pulse. */
Std_ReturnType Lin_Hw_WakeUp(Lin_ChannelType Channel);

/** Reports whether a wake-up pulse was detected on the channel. */
Std_ReturnType Lin_Hw_CheckWakeup(Lin_ChannelType Channel);

/** Sends the go-to-sleep command frame. */
Std_ReturnType Lin_Hw_GoToSleep(Lin_ChannelType Channel);

#ifdef __cplusplus
}
#endif

#endif /* LIN_HW_H */
