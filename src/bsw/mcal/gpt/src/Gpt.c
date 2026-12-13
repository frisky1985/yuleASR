/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : Gpt.h, Gpt_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Gpt.c
 * @brief GPT Driver implementation - chip-independent logic.
 * @req SHALL_GPT - GPT Driver implementation
 * @version 2.0.0
 * @date 2026-12-13
 * @author Shanghai Yule Electronics Technology Co., Ltd.
 *
 * All hardware access is delegated to the backend contract in Gpt_Hw.h. The
 * backend is selected at build time from hw/<chip>/, so this file contains no
 * chip conditionals and no register addresses.
 */

#include "Gpt.h"
#include "Gpt_Cfg.h"
#include "Gpt_Hw.h"
#include "Det.h"

#define GPT_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

static boolean Gpt_DriverInitialized = FALSE;
static Gpt_ModeType Gpt_DriverMode = GPT_MODE_NORMAL;
static const Gpt_ConfigType* Gpt_ConfigPtr = NULL_PTR;
static Gpt_ValueType Gpt_ChannelTargetValue[GPT_NUM_CHANNELS];
static boolean Gpt_ChannelRunning[GPT_NUM_CHANNELS];

#define GPT_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

#ifdef GPT_UNIT_TEST
/** Test seam: restores the pre-init state so every test starts clean. */
void Gpt_TestReset(void)
{
    uint8 ch;

    Gpt_DriverInitialized = FALSE;
    Gpt_DriverMode = GPT_MODE_NORMAL;
    Gpt_ConfigPtr = NULL_PTR;

    for (ch = 0U; ch < (uint8)GPT_NUM_CHANNELS; ch++)
    {
        Gpt_ChannelTargetValue[ch] = 0U;
        Gpt_ChannelRunning[ch] = FALSE;
    }
}
#endif

/**
 * @brief Resolves the hardware channel id of a logical channel.
 * @param[in] Channel Logical AUTOSAR channel
 * @return Encoded channel id, or GPT_NUM_CHANNELS when out of range
 */
static Gpt_ChannelType Gpt_GetHwChannel(Gpt_ChannelType Channel)
{
    return (Channel < (Gpt_ChannelType)GPT_NUM_CHANNELS)
               ? Gpt_ConfigPtr->Channels[Channel].ChannelId
               : (Gpt_ChannelType)GPT_NUM_CHANNELS;
}

#define GPT_START_SEC_CODE
#include "MemMap.h"

/**
 * @brief Initializes the GPT driver
 * @req SHALL_GPT - Initializes the GPT driver
 */
/** @req SWS_Gpt_00001 */
void Gpt_Init(const Gpt_ConfigType* ConfigPtr)
{
    uint8 i;

    #if (GPT_DEV_ERROR_DETECT == STD_ON)
    if (ConfigPtr == NULL_PTR) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_INIT, GPT_E_PARAM_POINTER);
        return;
    }
    if (Gpt_DriverInitialized == TRUE) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_INIT, GPT_E_ALREADY_INITIALIZED);
        return;
    }
    #endif

    Gpt_ConfigPtr = ConfigPtr;
    Gpt_Hw_Init();

    for (i = 0U; i < (uint8)GPT_NUM_CHANNELS; i++) {
        Gpt_ChannelRunning[i] = FALSE;
        Gpt_ChannelTargetValue[i] = 0U;

        /* Unmapped channels stay idle: a configuration that names more
         * channels than the chip provides must not program a wrong timer. */
        if (Gpt_Hw_IsChannelAvailable(ConfigPtr->Channels[i].ChannelId) != FALSE) {
            Gpt_Hw_ConfigureChannel(ConfigPtr->Channels[i].ChannelId, &ConfigPtr->Channels[i]);
        }
    }

    Gpt_DriverMode = ConfigPtr->DefaultMode;
    Gpt_DriverInitialized = TRUE;
}

#if (GPT_DEINIT_API == STD_ON)
/** @req SWS_Gpt_00002 */
void Gpt_DeInit(void)
{
    uint8 i;

    #if (GPT_DEV_ERROR_DETECT == STD_ON)
    if (Gpt_DriverInitialized == FALSE) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_DEINIT, GPT_E_UNINIT);
        return;
    }
    #endif

    for (i = 0U; i < (uint8)GPT_NUM_CHANNELS; i++) {
        if (Gpt_ChannelRunning[i] != FALSE) {
            return; /* Cannot deinit while any channel is running */
        }
    }

    for (i = 0U; i < (uint8)GPT_NUM_CHANNELS; i++) {
        Gpt_ChannelType hwChannel = Gpt_ConfigPtr->Channels[i].ChannelId;

        if (Gpt_Hw_IsChannelAvailable(hwChannel) != FALSE) {
            Gpt_Hw_DeInitChannel(hwChannel);
        }
    }

    Gpt_DriverInitialized = FALSE;
}
#endif

#if (GPT_TIME_ELAPSED_API == STD_ON)
/** @req SWS_Gpt_00003 */
Gpt_ValueType Gpt_GetTimeElapsed(Gpt_ChannelType Channel)
{
    Gpt_ChannelType hwChannel;

    #if (GPT_DEV_ERROR_DETECT == STD_ON)
    if (Gpt_DriverInitialized == FALSE) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_GETTIMEELAPSED, GPT_E_UNINIT);
        return 0U;
    }
    if (Channel >= (Gpt_ChannelType)GPT_NUM_CHANNELS) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_GETTIMEELAPSED, GPT_E_PARAM_CHANNEL);
        return 0U;
    }
    #endif

    hwChannel = Gpt_GetHwChannel(Channel);

    if (Gpt_Hw_IsChannelAvailable(hwChannel) == FALSE) {
        #if (GPT_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_GETTIMEELAPSED, GPT_E_PARAM_CONFIG);
        #endif
        return 0U;
    }

    return Gpt_Hw_GetCounter(hwChannel);
}
#endif

#if (GPT_TIME_REMAINING_API == STD_ON)
/** @req SWS_Gpt_00004 */
Gpt_ValueType Gpt_GetTimeRemaining(Gpt_ChannelType Channel)
{
    Gpt_ChannelType hwChannel;
    Gpt_ValueType current;

    #if (GPT_DEV_ERROR_DETECT == STD_ON)
    if (Gpt_DriverInitialized == FALSE) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_GETTIMEREMAINING, GPT_E_UNINIT);
        return 0U;
    }
    if (Channel >= (Gpt_ChannelType)GPT_NUM_CHANNELS) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_GETTIMEREMAINING, GPT_E_PARAM_CHANNEL);
        return 0U;
    }
    #endif

    if (Gpt_ChannelRunning[Channel] == FALSE) {
        return 0U;
    }

    hwChannel = Gpt_GetHwChannel(Channel);

    if (Gpt_Hw_IsChannelAvailable(hwChannel) == FALSE) {
        #if (GPT_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_GETTIMEREMAINING, GPT_E_PARAM_CONFIG);
        #endif
        return 0U;
    }

    current = Gpt_Hw_GetCounter(hwChannel);

    return (Gpt_ChannelTargetValue[Channel] > current)
               ? (Gpt_ValueType)(Gpt_ChannelTargetValue[Channel] - current)
               : 0U;
}
#endif

/** @req SWS_Gpt_00005 */
void Gpt_StartTimer(Gpt_ChannelType Channel, Gpt_ValueType Value)
{
    Gpt_ChannelType hwChannel;

    #if (GPT_DEV_ERROR_DETECT == STD_ON)
    if (Gpt_DriverInitialized == FALSE) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_STARTTIMER, GPT_E_UNINIT);
        return;
    }
    if (Channel >= (Gpt_ChannelType)GPT_NUM_CHANNELS) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_STARTTIMER, GPT_E_PARAM_CHANNEL);
        return;
    }
    if ((Value == 0U) || (Value > Gpt_ConfigPtr->Channels[Channel].MaxTickValue)) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_STARTTIMER, GPT_E_PARAM_VALUE);
        return;
    }
    if (Gpt_ChannelRunning[Channel] != FALSE) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_STARTTIMER, GPT_E_CHANNEL_BUSY);
        return;
    }
    #endif

    hwChannel = Gpt_GetHwChannel(Channel);

    if (Gpt_Hw_IsChannelAvailable(hwChannel) == FALSE) {
        #if (GPT_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_STARTTIMER, GPT_E_PARAM_CONFIG);
        #endif
        return;
    }

    Gpt_ChannelTargetValue[Channel] = Value;
    Gpt_ChannelRunning[Channel] = TRUE;

    Gpt_Hw_StartTimer(hwChannel, Value,
                      Gpt_ConfigPtr->Channels[Channel].NotificationEnabled);
}

/** @req SWS_Gpt_00006 */
void Gpt_StopTimer(Gpt_ChannelType Channel)
{
    Gpt_ChannelType hwChannel;

    #if (GPT_DEV_ERROR_DETECT == STD_ON)
    if (Gpt_DriverInitialized == FALSE) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_STOPTIMER, GPT_E_UNINIT);
        return;
    }
    if (Channel >= (Gpt_ChannelType)GPT_NUM_CHANNELS) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_STOPTIMER, GPT_E_PARAM_CHANNEL);
        return;
    }
    #endif

    hwChannel = Gpt_GetHwChannel(Channel);

    if (Gpt_Hw_IsChannelAvailable(hwChannel) == FALSE) {
        #if (GPT_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_STOPTIMER, GPT_E_PARAM_CONFIG);
        #endif
        return;
    }

    Gpt_Hw_StopTimer(hwChannel);
    Gpt_ChannelRunning[Channel] = FALSE;
}

#if (GPT_ENABLE_DISABLE_NOTIFICATION_API == STD_ON)
/** @req SWS_Gpt_00007 */
void Gpt_EnableNotification(Gpt_ChannelType Channel)
{
    Gpt_ChannelType hwChannel;

    #if (GPT_DEV_ERROR_DETECT == STD_ON)
    if (Gpt_DriverInitialized == FALSE) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_ENABLEINTERRUPT, GPT_E_UNINIT);
        return;
    }
    if (Channel >= (Gpt_ChannelType)GPT_NUM_CHANNELS) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_ENABLEINTERRUPT, GPT_E_PARAM_CHANNEL);
        return;
    }
    #endif

    if (Gpt_ChannelRunning[Channel] != FALSE) {
        hwChannel = Gpt_GetHwChannel(Channel);

        if (Gpt_Hw_IsChannelAvailable(hwChannel) != FALSE) {
            Gpt_Hw_SetNotification(hwChannel, TRUE);
        }
    }
}

/** @req SWS_Gpt_00008 */
void Gpt_DisableNotification(Gpt_ChannelType Channel)
{
    Gpt_ChannelType hwChannel;

    #if (GPT_DEV_ERROR_DETECT == STD_ON)
    if (Gpt_DriverInitialized == FALSE) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_DISABLEINTERRUPT, GPT_E_UNINIT);
        return;
    }
    if (Channel >= (Gpt_ChannelType)GPT_NUM_CHANNELS) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_DISABLEINTERRUPT, GPT_E_PARAM_CHANNEL);
        return;
    }
    #endif

    hwChannel = Gpt_GetHwChannel(Channel);

    if (Gpt_Hw_IsChannelAvailable(hwChannel) == FALSE) {
        return;
    }

    Gpt_Hw_SetNotification(hwChannel, FALSE);
}
#endif

/** @req SWS_Gpt_00009 */
void Gpt_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
    #if (GPT_DEV_ERROR_DETECT == STD_ON)
    if (versioninfo == NULL_PTR) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_GETVERSIONINFO, GPT_E_PARAM_POINTER);
        return;
    }
    #endif
    versioninfo->vendorID = GPT_VENDOR_ID;
    versioninfo->moduleID = GPT_MODULE_ID;
    versioninfo->sw_major_version = GPT_SW_MAJOR_VERSION;
    versioninfo->sw_minor_version = GPT_SW_MINOR_VERSION;
    versioninfo->sw_patch_version = GPT_SW_PATCH_VERSION;
}

/** @req SWS_Gpt_00010 */
void Gpt_SetMode(Gpt_ModeType Mode)
{
    uint8 i;

    #if (GPT_DEV_ERROR_DETECT == STD_ON)
    if (Gpt_DriverInitialized == FALSE) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_SETMODE, GPT_E_UNINIT);
        return;
    }
    #endif

    if (Mode == GPT_MODE_SLEEP) {
        /* Stop all channels */
        for (i = 0U; i < (uint8)GPT_NUM_CHANNELS; i++) {
            if (Gpt_ChannelRunning[i] != FALSE) {
                /** @req SWS_Gpt_00006 */
                Gpt_StopTimer(i);
            }
        }
    }

    Gpt_DriverMode = Mode;
}

#if (GPT_WAKEUP_FUNCTIONALITY_API == STD_ON)
/** @req SWS_Gpt_00011 */
void Gpt_DisableWakeup(Gpt_ChannelType Channel)
{
    #if (GPT_DEV_ERROR_DETECT == STD_ON)
    if (Gpt_DriverInitialized == FALSE) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_DISABLEWAKEUP, GPT_E_UNINIT);
        return;
    }
    if (Channel >= (Gpt_ChannelType)GPT_NUM_CHANNELS) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_DISABLEWAKEUP, GPT_E_PARAM_CHANNEL);
        return;
    }
    #endif
    (void)Channel;
}

/** @req SWS_Gpt_00012 */
void Gpt_EnableWakeup(Gpt_ChannelType Channel)
{
    #if (GPT_DEV_ERROR_DETECT == STD_ON)
    if (Gpt_DriverInitialized == FALSE) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_ENABLEWAKEUP, GPT_E_UNINIT);
        return;
    }
    if (Channel >= (Gpt_ChannelType)GPT_NUM_CHANNELS) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_ENABLEWAKEUP, GPT_E_PARAM_CHANNEL);
        return;
    }
    #endif
    (void)Channel;
}

/** @req SWS_Gpt_00013 */
Std_ReturnType Gpt_CheckWakeup(Gpt_ChannelType Channel)
{
    #if (GPT_DEV_ERROR_DETECT == STD_ON)
    if (Gpt_DriverInitialized == FALSE) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_CHECKWAKEUP, GPT_E_UNINIT);
        return E_NOT_OK;
    }
    if (Channel >= (Gpt_ChannelType)GPT_NUM_CHANNELS) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_CHECKWAKEUP, GPT_E_PARAM_CHANNEL);
        return E_NOT_OK;
    }
    #endif
    (void)Channel;
    return E_NOT_OK;
}
#else
/** @req SWS_Gpt_00011 */
void Gpt_DisableWakeup(Gpt_ChannelType Channel)
{
    (void)Channel;
}

/** @req SWS_Gpt_00012 */
void Gpt_EnableWakeup(Gpt_ChannelType Channel)
{
    (void)Channel;
}

/** @req SWS_Gpt_00013 */
Std_ReturnType Gpt_CheckWakeup(Gpt_ChannelType Channel)
{
    (void)Channel;
    return E_NOT_OK;
}
#endif

#if (GPT_PREDEF_TIMER_1US_16BIT_ENABLE == STD_ON) || \
    (GPT_PREDEF_TIMER_1US_24BIT_ENABLE == STD_ON) || \
    (GPT_PREDEF_TIMER_1US_32BIT_ENABLE == STD_ON) || \
    (GPT_PREDEF_TIMER_100US_32BIT_ENABLE == STD_ON)
/** @req SWS_Gpt_00014 */
Std_ReturnType Gpt_GetPredefTimerValue(Gpt_PredefTimerType PredefTimer, uint32* TimeValuePtr)
{
    #if (GPT_DEV_ERROR_DETECT == STD_ON)
    if (Gpt_DriverInitialized == FALSE) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_GETPREDEFTIMERVALUE, GPT_E_UNINIT);
        return E_NOT_OK;
    }
    if (TimeValuePtr == NULL_PTR) {
        (void)Det_ReportError(GPT_MODULE_ID, 0U, GPT_SID_GETPREDEFTIMERVALUE, GPT_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    #endif

    (void)PredefTimer;
    *TimeValuePtr = Gpt_Hw_GetPredefTimerValue();
    return E_OK;
}
#endif

#define GPT_STOP_SEC_CODE
#include "MemMap.h"

/* Version check */
#if defined(GPT_AR_RELEASE_MAJOR_VERSION) && (GPT_AR_RELEASE_MAJOR_VERSION != 4u)
#error "Gpt: AR major mismatch"
#endif
#if defined(GPT_AR_RELEASE_MINOR_VERSION) && (GPT_AR_RELEASE_MINOR_VERSION != 4u)
#error "Gpt: AR minor mismatch"
#endif
