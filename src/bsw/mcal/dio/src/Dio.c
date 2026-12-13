/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : Dio_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Dio.c
 * @brief DIO Driver implementation - chip-independent logic.
 *
 * All hardware access is delegated to the backend contract in Dio_Hw.h.  The
 * backend is selected at build time from hw/<chip>/, so this file contains no
 * chip conditionals and no register addresses.
 *
 * @req SHALL_DIO - DIO Driver implementation
 * @version 2.0.0
 * @date 2026-12-13
 * @author Shanghai Yule Electronics Technology Co., Ltd.
 */

#include "Dio.h"
#include "Dio_Cfg.h"
#include "Dio_Hw.h"
#include "Det.h"

/* Channel encoding: (port << 8) | pin, so the port field is one byte wide. */
#define DIO_CHANNEL_PORT_SHIFT          8U
#define DIO_CHANNEL_MAX                 ((DIO_NUM_PORTS) * (1UL << DIO_CHANNEL_PORT_SHIFT))
#define DIO_GET_PORT(channel)           ((uint8)((channel) >> DIO_CHANNEL_PORT_SHIFT))
#define DIO_GET_PIN(channel)            ((uint8)((channel) & 0xFFU))
#define DIO_PIN_IS_VALID(pin)           ((pin) < (uint8)DIO_NUM_CHANNELS_PER_PORT)

#define DIO_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

static boolean Dio_DriverInitialized = FALSE;

#define DIO_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

#ifdef DIO_UNIT_TEST
/** Test seam: restores the pre-init state so every test starts clean. */
void Dio_TestReset(void)
{
    Dio_DriverInitialized = FALSE;
}
#endif

#define DIO_START_SEC_CODE
#include "MemMap.h"

/** @req SWS_Dio_00001 */
void Dio_Init(const Dio_ConfigType* ConfigPtr)
{
    #if (DIO_DEV_ERROR_DETECT == STD_ON)
    if (ConfigPtr == NULL_PTR) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_INIT, DIO_E_PARAM_CONFIG);
        return;
    }
    #endif
    (void)ConfigPtr;
    Dio_DriverInitialized = TRUE;
    Dio_Hw_Init();
}

/** @req SWS_Dio_00002 */
Dio_LevelType Dio_ReadChannel(Dio_ChannelType ChannelId)
{
    #if (DIO_DEV_ERROR_DETECT == STD_ON)
    if (Dio_DriverInitialized == FALSE) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_READ_CHANNEL, DIO_E_UNINIT);
        return STD_LOW;
    }
    if ((ChannelId >= DIO_CHANNEL_MAX) ||
        (DIO_PIN_IS_VALID(DIO_GET_PIN(ChannelId)) == FALSE)) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_READ_CHANNEL, DIO_E_PARAM_INVALID_CHANNEL_ID);
        return STD_LOW;
    }
    #endif

    return Dio_Hw_ReadChannel((Dio_PortType)DIO_GET_PORT(ChannelId), DIO_GET_PIN(ChannelId));
}

/** @req SWS_Dio_00003 */
void Dio_WriteChannel(Dio_ChannelType ChannelId, Dio_LevelType Level)
{
    #if (DIO_DEV_ERROR_DETECT == STD_ON)
    if (Dio_DriverInitialized == FALSE) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_WRITE_CHANNEL, DIO_E_UNINIT);
        return;
    }
    if ((ChannelId >= DIO_CHANNEL_MAX) ||
        (DIO_PIN_IS_VALID(DIO_GET_PIN(ChannelId)) == FALSE)) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_WRITE_CHANNEL, DIO_E_PARAM_INVALID_CHANNEL_ID);
        return;
    }
    #endif

    Dio_Hw_WriteChannel((Dio_PortType)DIO_GET_PORT(ChannelId), DIO_GET_PIN(ChannelId), Level);
}

/** @req SWS_Dio_00004 */
Dio_PortLevelType Dio_ReadPort(Dio_PortType PortId)
{
    #if (DIO_DEV_ERROR_DETECT == STD_ON)
    if (Dio_DriverInitialized == FALSE) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_READ_PORT, DIO_E_UNINIT);
        return 0U;
    }
    if (PortId >= (Dio_PortType)DIO_NUM_PORTS) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_READ_PORT, DIO_E_PARAM_INVALID_PORT_ID);
        return 0U;
    }
    #endif

    if (Dio_Hw_IsPortAvailable(PortId) == FALSE) {
        #if (DIO_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_READ_PORT, DIO_E_PARAM_INVALID_PORT_ID);
        #endif
        return 0U;
    }

    return Dio_Hw_ReadPort(PortId);
}

/** @req SWS_Dio_00005 */
void Dio_WritePort(Dio_PortType PortId, Dio_PortLevelType Level)
{
    #if (DIO_DEV_ERROR_DETECT == STD_ON)
    if (Dio_DriverInitialized == FALSE) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_WRITE_PORT, DIO_E_UNINIT);
        return;
    }
    if (PortId >= (Dio_PortType)DIO_NUM_PORTS) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_WRITE_PORT, DIO_E_PARAM_INVALID_PORT_ID);
        return;
    }
    #endif

    if (Dio_Hw_IsPortAvailable(PortId) == FALSE) {
        #if (DIO_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_WRITE_PORT, DIO_E_PARAM_INVALID_PORT_ID);
        #endif
        return;
    }

    Dio_Hw_WritePort(PortId, Level);
}

/** @req SWS_Dio_00006 */
Dio_PortLevelType Dio_ReadChannelGroup(const Dio_ChannelGroupType* ChannelGroupIdPtr)
{
    #if (DIO_DEV_ERROR_DETECT == STD_ON)
    if (Dio_DriverInitialized == FALSE) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_READ_CHANNEL_GROUP, DIO_E_UNINIT);
        return 0U;
    }
    if (ChannelGroupIdPtr == NULL_PTR) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_READ_CHANNEL_GROUP, DIO_E_PARAM_POINTER);
        return 0U;
    }
    #endif

    if (Dio_Hw_IsPortAvailable(ChannelGroupIdPtr->port) == FALSE) {
        #if (DIO_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_READ_CHANNEL_GROUP, DIO_E_PARAM_INVALID_PORT_ID);
        #endif
        return 0U;
    }

    return Dio_Hw_ReadChannelGroup(ChannelGroupIdPtr->port, ChannelGroupIdPtr->mask,
                                   ChannelGroupIdPtr->offset);
}

/** @req SWS_Dio_00007 */
void Dio_WriteChannelGroup(const Dio_ChannelGroupType* ChannelGroupIdPtr, Dio_PortLevelType Level)
{
    #if (DIO_DEV_ERROR_DETECT == STD_ON)
    if (Dio_DriverInitialized == FALSE) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_WRITE_CHANNEL_GROUP, DIO_E_UNINIT);
        return;
    }
    if (ChannelGroupIdPtr == NULL_PTR) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_WRITE_CHANNEL_GROUP, DIO_E_PARAM_POINTER);
        return;
    }
    #endif

    if (Dio_Hw_IsPortAvailable(ChannelGroupIdPtr->port) == FALSE) {
        #if (DIO_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_WRITE_CHANNEL_GROUP, DIO_E_PARAM_INVALID_PORT_ID);
        #endif
        return;
    }

    Dio_Hw_WriteChannelGroup(ChannelGroupIdPtr->port, ChannelGroupIdPtr->mask,
                             ChannelGroupIdPtr->offset, Level);
}

#if (DIO_VERSION_INFO_API == STD_ON)
/** @req SWS_Dio_00008 */
void Dio_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
    #if (DIO_DEV_ERROR_DETECT == STD_ON)
    if (versioninfo == NULL_PTR) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_GET_VERSION_INFO, DIO_E_PARAM_POINTER);
        return;
    }
    #endif
    versioninfo->vendorID = DIO_VENDOR_ID;
    versioninfo->moduleID = DIO_MODULE_ID;
    versioninfo->sw_major_version = DIO_SW_MAJOR_VERSION;
    versioninfo->sw_minor_version = DIO_SW_MINOR_VERSION;
    versioninfo->sw_patch_version = DIO_SW_PATCH_VERSION;
}
#endif

#if (DIO_FLIP_CHANNEL_API == STD_ON)
/** @req SWS_Dio_00009 */
Dio_LevelType Dio_FlipChannel(Dio_ChannelType ChannelId)
{
    #if (DIO_DEV_ERROR_DETECT == STD_ON)
    if (Dio_DriverInitialized == FALSE) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_FLIP_CHANNEL, DIO_E_UNINIT);
        return STD_LOW;
    }
    if ((ChannelId >= DIO_CHANNEL_MAX) ||
        (DIO_PIN_IS_VALID(DIO_GET_PIN(ChannelId)) == FALSE)) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_FLIP_CHANNEL, DIO_E_PARAM_INVALID_CHANNEL_ID);
        return STD_LOW;
    }
    #endif

    return Dio_Hw_FlipChannel((Dio_PortType)DIO_GET_PORT(ChannelId), DIO_GET_PIN(ChannelId));
}
#endif

#if (DIO_MASKED_WRITE_PORT_API == STD_ON)
/** @req SWS_Dio_00010 */
void Dio_MaskedWritePort(Dio_PortType PortId, Dio_PortLevelType Level, Dio_PortLevelType Mask)
{
    #if (DIO_DEV_ERROR_DETECT == STD_ON)
    if (Dio_DriverInitialized == FALSE) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_MASKED_WRITE_PORT, DIO_E_UNINIT);
        return;
    }
    if (PortId >= (Dio_PortType)DIO_NUM_PORTS) {
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_MASKED_WRITE_PORT, DIO_E_PARAM_INVALID_PORT_ID);
        return;
    }
    #endif

    if (Dio_Hw_IsPortAvailable(PortId) == FALSE) {
        #if (DIO_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(DIO_MODULE_ID, 0U, DIO_SID_MASKED_WRITE_PORT, DIO_E_PARAM_INVALID_PORT_ID);
        #endif
        return;
    }

    Dio_Hw_MaskedWritePort(PortId, Level, Mask);
}
#endif

#define DIO_STOP_SEC_CODE
#include "MemMap.h"

/* Version check */
#if defined(DIO_AR_RELEASE_MAJOR_VERSION) && (DIO_AR_RELEASE_MAJOR_VERSION != 4u)
#error "Dio: AR major mismatch"
#endif
#if defined(DIO_AR_RELEASE_MINOR_VERSION) && (DIO_AR_RELEASE_MINOR_VERSION != 4u)
#error "Dio: AR minor mismatch"
#endif
