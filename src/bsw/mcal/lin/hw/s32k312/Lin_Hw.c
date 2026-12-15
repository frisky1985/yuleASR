/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Lin S32K312 backend
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "Lin_Hw.h"

/*
 * S32K312.h exposes the LPUART register block only, but the in-tree Uart
 * driver does not provide LIN mode (break generation, header/response
 * scheduling, wake-up detection). Until a vendor LIN/LPUART-LIN driver is
 * bound, the provider claims nothing: every capability is FALSE so Lin_Init
 * fails with LIN_E_HW_UNAVAILABLE instead of reporting channels that can
 * never carry a frame.
 *
 * Adding LIN support later means: bind the vendor LIN driver, flip the
 * capabilities, implement the functions below against it - the generic Lin
 * module stays untouched.
 */
static Lin_Hw_CapabilitiesType Lin_Hw_S32K312Capabilities =
{
    FALSE,
    FALSE,
    FALSE,
    FALSE,
    FALSE
};

const Lin_Hw_CapabilitiesType* Lin_Hw_GetCapabilities(void)
{
    return &Lin_Hw_S32K312Capabilities;
}

Std_ReturnType Lin_Hw_Init(const Lin_ConfigType* ConfigPtr)
{
    (void)ConfigPtr;

    return E_NOT_OK;
}

Std_ReturnType Lin_Hw_DeInit(void)
{
    return E_NOT_OK;
}

Std_ReturnType Lin_Hw_SendFrame(Lin_ChannelType Channel, const Lin_PduType* PduInfoPtr)
{
    (void)Channel;
    (void)PduInfoPtr;

    return E_NOT_OK;
}

Std_ReturnType Lin_Hw_SendResponse(Lin_ChannelType Channel, const Lin_PduType* PduInfoPtr)
{
    (void)Channel;
    (void)PduInfoPtr;

    return E_NOT_OK;
}

Std_ReturnType Lin_Hw_DisableResponse(Lin_ChannelType Channel)
{
    (void)Channel;

    return E_NOT_OK;
}

Std_ReturnType Lin_Hw_WakeUp(Lin_ChannelType Channel)
{
    (void)Channel;

    return E_NOT_OK;
}

Std_ReturnType Lin_Hw_CheckWakeup(Lin_ChannelType Channel)
{
    (void)Channel;

    return E_NOT_OK;
}

Std_ReturnType Lin_Hw_GoToSleep(Lin_ChannelType Channel)
{
    (void)Channel;

    return E_NOT_OK;
}
