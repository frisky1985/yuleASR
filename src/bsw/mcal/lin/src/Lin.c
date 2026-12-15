/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP i.MX8M Mini
* Dependencies         : ...
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Lin.c
 * @brief LIN Driver Implementation
 */

#include "Lin.h"
#include "Lin_Cfg.h"
#include "Lin_Hw.h"
#include "Det.h"

/* Internal State */
static Lin_StatusType Lin_ChannelStatus[LIN_MAX_CHANNELS];
static boolean Lin_ChannelInitialized[LIN_MAX_CHANNELS];
static boolean Lin_ModuleInitialized = FALSE;
static const Lin_ConfigType* Lin_ConfigPtr = NULL_PTR;

/* Internal Buffers */
static uint8 Lin_TxBuffer[LIN_MAX_CHANNELS][LIN_MAX_FRAME_LENGTH];
static uint8 Lin_RxBuffer[LIN_MAX_CHANNELS][LIN_MAX_FRAME_LENGTH];

/* Version Info */
#define LIN_VENDOR_ID                      0x0001
#define LIN_INSTANCE_ID                    0x00

/** @req SWS_Lin_00001 */
/** @req SWS_Lin_00001 */
void Lin_Init(const Lin_ConfigType* Config)
{
#if (LIN_DEV_ERROR_DETECT == STD_ON)
    if (Config == NULL_PTR)
    {
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_INIT_SID, LIN_E_INVALID_POINTER);
        return;
    }
#endif

    /* A backend that cannot drive a LIN channel must reject initialization:
     * the alternative is a module whose channels report frames that never
     * reached the bus. */
    if (Lin_Hw_GetCapabilities()->SupportsChannelInit == FALSE)
    {
#if (LIN_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_INIT_SID, LIN_E_HW_UNAVAILABLE);
#endif
        return;
    }
    if (Lin_Hw_Init(Config) != E_OK)
    {
#if (LIN_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_INIT_SID, LIN_E_HW_UNAVAILABLE);
#endif
        return;
    }

    Lin_ConfigPtr = Config;
    
    /* Initialize all channels */
    for (uint8 i = 0; i < LIN_MAX_CHANNELS; i++)
    {
        if (i < Config->NumChannels)
        {
            Lin_ChannelStatus[i] = LIN_CH_SLEEP;
            Lin_ChannelInitialized[i] = TRUE;
        }
        else
        {
            Lin_ChannelInitialized[i] = FALSE;
        }
    }
    
    Lin_ModuleInitialized = TRUE;
}

/** @req SWS_Lin_00002 */
/** @req SWS_Lin_00002 */
void Lin_DeInit(void)
{
#if (LIN_DEV_ERROR_DETECT == STD_ON)
    if (Lin_ModuleInitialized == 0U) {
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_DEINIT_SID, LIN_E_UNINIT);
        return;
    }
#endif

    /* Deinitialize all channels */
    for (uint8 i = 0; i < LIN_MAX_CHANNELS; i++)
    {
        Lin_ChannelInitialized[i] = FALSE;
        Lin_ChannelStatus[i] = LIN_NOT_OK;
    }

    (void)Lin_Hw_DeInit();

    Lin_ConfigPtr = NULL_PTR;
    Lin_ModuleInitialized = FALSE;
}

/** @req SWS_Lin_00003 */
/** @req SWS_Lin_00003 */
void Lin_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
#if (LIN_VERSION_INFO_API == STD_ON)
    if (versioninfo != NULL_PTR)
    {
        versioninfo->vendorID = LIN_VENDOR_ID;
        versioninfo->moduleID = LIN_MODULE_ID;
        versioninfo->sw_major_version = LIN_SW_MAJOR_VERSION;
        versioninfo->sw_minor_version = LIN_SW_MINOR_VERSION;
        versioninfo->sw_patch_version = LIN_SW_PATCH_VERSION;
    }
#endif
}

/** @req SWS_Lin_00004 */
/** @req SWS_Lin_00004 */
Std_ReturnType Lin_SendFrame(Lin_ChannelType Channel, const Lin_PduType* PduInfoPtr)
{
#if (LIN_DEV_ERROR_DETECT == STD_ON)
    if (Lin_ModuleInitialized == 0U) {
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_SENDFRAME_SID, LIN_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= LIN_MAX_CHANNELS)
    {
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_SENDFRAME_SID, LIN_E_INVALID_CHANNEL);
        return E_NOT_OK;
    }
    if (PduInfoPtr == NULL_PTR)
    {
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_SENDFRAME_SID, LIN_E_INVALID_POINTER);
        return E_NOT_OK;
    }
    if (!Lin_ChannelInitialized[Channel])
    {
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_SENDFRAME_SID, LIN_E_INVALID_CHANNEL);
        return E_NOT_OK;
    }
#endif

    /* Check if channel is busy */
    if ((Lin_ChannelStatus[Channel] == LIN_TX_BUSY) || (Lin_ChannelStatus[Channel] == LIN_RX_BUSY))
    {
        return E_NOT_OK;
    }

    /* Copy data to TX buffer */
    for (uint8 i = 0; (i < PduInfoPtr->Length) && (i < LIN_MAX_FRAME_LENGTH); i++)
    {
        Lin_TxBuffer[Channel][i] = PduInfoPtr->SduPtr[i];
    }

    /* Break + header (+ response when this node drives it) is vendor work. */
    if (Lin_Hw_GetCapabilities()->SupportsFrameTransmission == FALSE)
    {
#if (LIN_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_SENDFRAME_SID, LIN_E_HW_UNAVAILABLE);
#endif
        return E_NOT_OK;
    }
    if (Lin_Hw_SendFrame(Channel, PduInfoPtr) != E_OK)
    {
#if (LIN_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_SENDFRAME_SID, LIN_E_HW_UNAVAILABLE);
#endif
        return E_NOT_OK;
    }

    /* Set status to busy only once the frame really left the controller. */
    Lin_ChannelStatus[Channel] = LIN_TX_BUSY;

    return E_OK;
}

/** @req SWS_Lin_00005 */
/** @req SWS_Lin_00005 */
Std_ReturnType Lin_SendResponse(Lin_ChannelType Channel, const Lin_PduType* PduInfoPtr)
{
#if (LIN_DEV_ERROR_DETECT == STD_ON)
    if (Lin_ModuleInitialized == 0U) {
        return E_NOT_OK;
    }
    if (Channel >= LIN_MAX_CHANNELS)
    {
        return E_NOT_OK;
    }
    if (PduInfoPtr == NULL_PTR)
    {
        return E_NOT_OK;
    }
#endif

    /* Copy response data to TX buffer */
    for (uint8 i = 0; (i < PduInfoPtr->Length) && (i < LIN_MAX_FRAME_LENGTH); i++)
    {
        Lin_TxBuffer[Channel][i] = PduInfoPtr->SduPtr[i];
    }

    if (Lin_Hw_GetCapabilities()->SupportsFrameTransmission == FALSE)
    {
#if (LIN_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_SENDRESPONSE_SID, LIN_E_HW_UNAVAILABLE);
#endif
        return E_NOT_OK;
    }

    return Lin_Hw_SendResponse(Channel, PduInfoPtr);
}

/** @req SWS_Lin_00006 */
/** @req SWS_Lin_00006 */
Std_ReturnType Lin_DisableResponse(Lin_ChannelType Channel)
{
#if (LIN_DEV_ERROR_DETECT == STD_ON)
    if (Lin_ModuleInitialized == 0U) {
        return E_NOT_OK;
    }
    if (Channel >= LIN_MAX_CHANNELS)
    {
        return E_NOT_OK;
    }
#endif

    if (Lin_Hw_GetCapabilities()->SupportsFrameTransmission == FALSE)
    {
#if (LIN_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_DISABLERESPONSE_SID, LIN_E_HW_UNAVAILABLE);
#endif
        return E_NOT_OK;
    }

    return Lin_Hw_DisableResponse(Channel);
}

/** @req SWS_Lin_00007 */
/** @req SWS_Lin_00007 */
Std_ReturnType Lin_WakeUp(Lin_ChannelType Channel)
{
#if (LIN_DEV_ERROR_DETECT == STD_ON)
    if (Lin_ModuleInitialized == 0U) {
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_WAKEUP_SID, LIN_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= LIN_MAX_CHANNELS)
    {
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_WAKEUP_SID, LIN_E_INVALID_CHANNEL);
        return E_NOT_OK;
    }
#endif

    /* Send wake-up signal: a 250 us dominant pulse is vendor work. */
    if (Lin_Hw_GetCapabilities()->SupportsWakeup == FALSE)
    {
#if (LIN_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_WAKEUP_SID, LIN_E_HW_UNAVAILABLE);
#endif
        return E_NOT_OK;
    }
    if (Lin_Hw_WakeUp(Channel) != E_OK)
    {
#if (LIN_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_WAKEUP_SID, LIN_E_HW_UNAVAILABLE);
#endif
        return E_NOT_OK;
    }

    Lin_ChannelStatus[Channel] = LIN_OPERATIONAL;

    return E_OK;
}

/** @req SWS_Lin_00008 */
/** @req SWS_Lin_00008 */
Std_ReturnType Lin_WakeUpInternal(Lin_ChannelType Channel)
{
#if (LIN_DEV_ERROR_DETECT == STD_ON)
    if (Lin_ModuleInitialized == 0U) {
        return E_NOT_OK;
    }
    if (Channel >= LIN_MAX_CHANNELS)
    {
        return E_NOT_OK;
    }
#endif

    /* Internal wakeup without signal */
    Lin_ChannelStatus[Channel] = LIN_OPERATIONAL;

    return E_OK;
}

/** @req SWS_Lin_00009 */
/** @req SWS_Lin_00009 */
Std_ReturnType Lin_CheckWakeup(Lin_ChannelType Channel)
{
#if (LIN_DEV_ERROR_DETECT == STD_ON)
    if (Lin_ModuleInitialized == 0U) {
        return E_NOT_OK;
    }
    if (Channel >= LIN_MAX_CHANNELS)
    {
        return E_NOT_OK;
    }
#endif

    /* Wake-up detection needs the vendor break/wake-up detection hardware. */
    if (Lin_Hw_GetCapabilities()->SupportsWakeupDetection == FALSE)
    {
#if (LIN_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_CHECKWAKEUP_SID, LIN_E_HW_UNAVAILABLE);
#endif
        return E_NOT_OK;
    }

    return Lin_Hw_CheckWakeup(Channel);
}

/** @req SWS_Lin_00010 */
/** @req SWS_Lin_00010 */
Lin_StatusType Lin_GetStatus(Lin_ChannelType Channel, uint8** Lin_SduPtr)
{
#if (LIN_DEV_ERROR_DETECT == STD_ON)
    if (Lin_ModuleInitialized == 0U) {
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_GETSTATUS_SID, LIN_E_UNINIT);
        return LIN_NOT_OK;
    }
    if (Channel >= LIN_MAX_CHANNELS)
    {
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_GETSTATUS_SID, LIN_E_INVALID_CHANNEL);
        return LIN_NOT_OK;
    }
#endif

    if (Lin_SduPtr != NULL_PTR)
    {
        *Lin_SduPtr = Lin_RxBuffer[Channel];
    }

    return Lin_ChannelStatus[Channel];
}

/** @req SWS_Lin_00011 */
/** @req SWS_Lin_00011 */
Std_ReturnType Lin_GoToSleep(Lin_ChannelType Channel)
{
#if (LIN_DEV_ERROR_DETECT == STD_ON)
    if (Lin_ModuleInitialized == 0U) {
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_GOTOSLEEP_SID, LIN_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= LIN_MAX_CHANNELS)
    {
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_GOTOSLEEP_SID, LIN_E_INVALID_CHANNEL);
        return E_NOT_OK;
    }
#endif

    /* Send go-to-sleep command */
    if (Lin_Hw_GetCapabilities()->SupportsSleep == FALSE)
    {
#if (LIN_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_GOTOSLEEP_SID, LIN_E_HW_UNAVAILABLE);
#endif
        return E_NOT_OK;
    }
    if (Lin_Hw_GoToSleep(Channel) != E_OK)
    {
#if (LIN_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(LIN_MODULE_ID, LIN_INSTANCE_ID, LIN_GOTOSLEEP_SID, LIN_E_HW_UNAVAILABLE);
#endif
        return E_NOT_OK;
    }

    Lin_ChannelStatus[Channel] = LIN_CH_SLEEP;

    return E_OK;
}

/** @req SWS_Lin_00012 */
/** @req SWS_Lin_00012 */
Std_ReturnType Lin_GoToSleepInternal(Lin_ChannelType Channel)
{
#if (LIN_DEV_ERROR_DETECT == STD_ON)
    if (Lin_ModuleInitialized == 0U) {
        return E_NOT_OK;
    }
    if (Channel >= LIN_MAX_CHANNELS)
    {
        return E_NOT_OK;
    }
#endif

    /* Internal sleep transition */
    Lin_ChannelStatus[Channel] = LIN_CH_SLEEP;

    return E_OK;
}

/* Callback Implementations */
/** @req SWS_Lin_00013 */
/** @req SWS_Lin_00013 */
void Lin_WakeUpConfirmation(Lin_ChannelType Channel)
{
    if (Channel < LIN_MAX_CHANNELS)
    {
        Lin_ChannelStatus[Channel] = LIN_OPERATIONAL;
    }
}

/** @req SWS_Lin_00014 */
/** @req SWS_Lin_00014 */
void Lin_WakeUpFrameIndication(void)
{
    /* Wake-up frame received */
}

/* ISR Implementations */
/** @req SWS_Lin_00015 */
/** @req SWS_Lin_00015 */
void Lin_IsrTx(Lin_ChannelType Channel)
{
    if (Channel < LIN_MAX_CHANNELS)
    {
        Lin_ChannelStatus[Channel] = LIN_TX_OK;
    }
}

/** @req SWS_Lin_00016 */
/** @req SWS_Lin_00016 */
void Lin_IsrRx(Lin_ChannelType Channel)
{
    if (Channel < LIN_MAX_CHANNELS)
    {
        Lin_ChannelStatus[Channel] = LIN_RX_OK;
    }
}

/** @req SWS_Lin_00017 */
/** @req SWS_Lin_00017 */
void Lin_IsrErr(Lin_ChannelType Channel)
{
    if (Channel < LIN_MAX_CHANNELS)
    {
        Lin_ChannelStatus[Channel] = LIN_TX_ERROR;
    }
}
