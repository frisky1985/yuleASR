/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : Pwm.h, Pwm_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Pwm.c
 * @brief PWM Driver implementation - chip-independent logic.
 * @req SHALL_PWM - PWM Driver implementation
 * @version 2.0.0
 * @date 2026-12-13
 * @author Shanghai Yule Electronics Technology Co., Ltd.
 *
 * All hardware access is delegated to the backend contract in Pwm_Hw.h. The
 * backend is selected at build time from hw/<chip>/, so this file contains no
 * chip conditionals and no register addresses.
 */

#include "Pwm.h"
#include "Pwm_Cfg.h"
#include "Pwm_Hw.h"
#include "Det.h"

#define PWM_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

static boolean Pwm_DriverInitialized = FALSE;
static const Pwm_ConfigType* Pwm_ConfigPtr = NULL_PTR;
static uint16 Pwm_ChannelDutyCycle[PWM_NUM_CHANNELS];

#define PWM_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

#ifdef PWM_UNIT_TEST
/** Test seam: restores the pre-init state so every test starts clean. */
void Pwm_TestReset(void)
{
    uint8 ch;

    Pwm_DriverInitialized = FALSE;
    Pwm_ConfigPtr = NULL_PTR;

    for (ch = 0U; ch < (uint8)PWM_NUM_CHANNELS; ch++)
    {
        Pwm_ChannelDutyCycle[ch] = 0U;
    }
}
#endif

#define PWM_START_SEC_CODE
#include "MemMap.h"

/** @req SWS_Pwm_00001 */
void Pwm_Init(const Pwm_ConfigType* ConfigPtr)
{
    uint8 i;

    #if (PWM_DEV_ERROR_DETECT == STD_ON)
    if (ConfigPtr == NULL_PTR) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_INIT, PWM_E_PARAM_CONFIG);
        return;
    }
    if (Pwm_DriverInitialized == TRUE) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_INIT, PWM_E_ALREADY_INITIALIZED);
        return;
    }
    #endif

    Pwm_ConfigPtr = ConfigPtr;
    Pwm_Hw_Init();

    for (i = 0U; i < (uint8)PWM_NUM_CHANNELS; i++) {
        const Pwm_ChannelConfigType* chConfig = &ConfigPtr->Channels[i];

        /* Unmapped channels stay untouched: a configuration that names more
         * channels than the chip provides must not program a wrong timer. */
        if (Pwm_Hw_IsChannelAvailable(chConfig->ChannelId) != FALSE) {
            Pwm_Hw_ConfigureChannel(chConfig->ChannelId, chConfig);
            Pwm_ChannelDutyCycle[i] = chConfig->DefaultDutyCycle;
        }
    }

    Pwm_DriverInitialized = TRUE;
}

#if (PWM_DE_INIT_API == STD_ON)
/** @req SWS_Pwm_00002 */
void Pwm_DeInit(void)
{
    uint8 i;

    #if (PWM_DEV_ERROR_DETECT == STD_ON)
    if (Pwm_DriverInitialized == FALSE) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_DEINIT, PWM_E_UNINIT);
        return;
    }
    #endif

    for (i = 0U; i < (uint8)PWM_NUM_CHANNELS; i++) {
        Pwm_ChannelType channel = Pwm_ConfigPtr->Channels[i].ChannelId;

        if (Pwm_Hw_IsChannelAvailable(channel) != FALSE) {
            Pwm_Hw_DeInitChannel(channel);
        }
    }

    Pwm_DriverInitialized = FALSE;
}
#endif

/** @req SWS_Pwm_00003 */
void Pwm_SetDutyCycle(Pwm_ChannelType Channel, uint16 DutyCycle)
{
    uint32 period;
    uint32 sample;

    #if (PWM_DEV_ERROR_DETECT == STD_ON)
    if (Pwm_DriverInitialized == FALSE) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_SETDUTYCYCLE, PWM_E_UNINIT);
        return;
    }
    if (Channel >= (Pwm_ChannelType)PWM_NUM_CHANNELS) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_SETDUTYCYCLE, PWM_E_PARAM_CHANNEL);
        return;
    }
    #endif

    if (Pwm_Hw_IsChannelAvailable(Channel) == FALSE) {
        #if (PWM_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_SETDUTYCYCLE, PWM_E_PARAM_CONFIG);
        #endif
        return;
    }

    period = (uint32)Pwm_Hw_GetPeriod(Channel);
    sample = ((uint32)DutyCycle * period) / (uint32)PWM_DUTY_CYCLE_RESOLUTION;

    Pwm_Hw_SetSample(Channel, sample);
    Pwm_ChannelDutyCycle[Channel] = DutyCycle;
}

#if (PWM_SET_PERIOD_AND_DUTY_API == STD_ON)
/** @req SWS_Pwm_00004 */
void Pwm_SetPeriodAndDuty(Pwm_ChannelType Channel, Pwm_PeriodType Period, uint16 DutyCycle)
{
    uint32 sample;

    #if (PWM_DEV_ERROR_DETECT == STD_ON)
    if (Pwm_DriverInitialized == FALSE) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_SETPERIODANDDUTY, PWM_E_UNINIT);
        return;
    }
    if (Channel >= (Pwm_ChannelType)PWM_NUM_CHANNELS) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_SETPERIODANDDUTY, PWM_E_PARAM_CHANNEL);
        return;
    }
    if (Pwm_ConfigPtr->Channels[Channel].ChannelClass == PWM_FIXED_PERIOD) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_SETPERIODANDDUTY, PWM_E_PERIOD_UNCHANGEABLE);
        return;
    }
    #endif

    if (Pwm_Hw_IsChannelAvailable(Channel) == FALSE) {
        #if (PWM_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_SETPERIODANDDUTY, PWM_E_PARAM_CONFIG);
        #endif
        return;
    }

    Pwm_Hw_SetPeriod(Channel, Period);

    sample = ((uint32)DutyCycle * (uint32)Period) / (uint32)PWM_DUTY_CYCLE_RESOLUTION;
    Pwm_Hw_SetSample(Channel, sample);

    Pwm_ChannelDutyCycle[Channel] = DutyCycle;
}
#endif

#if (PWM_SET_OUTPUT_TO_IDLE_API == STD_ON)
/** @req SWS_Pwm_00005 */
void Pwm_SetOutputToIdle(Pwm_ChannelType Channel)
{
    #if (PWM_DEV_ERROR_DETECT == STD_ON)
    if (Pwm_DriverInitialized == FALSE) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_SETOUTPUTTOIDLE, PWM_E_UNINIT);
        return;
    }
    if (Channel >= (Pwm_ChannelType)PWM_NUM_CHANNELS) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_SETOUTPUTTOIDLE, PWM_E_PARAM_CHANNEL);
        return;
    }
    #endif

    if (Pwm_Hw_IsChannelAvailable(Channel) == FALSE) {
        #if (PWM_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_SETOUTPUTTOIDLE, PWM_E_PARAM_CONFIG);
        #endif
        return;
    }

    /* A zero compare sample holds the output in its idle state. */
    Pwm_Hw_SetSample(Channel, 0U);
}
#endif

#if (PWM_GET_OUTPUT_STATE_API == STD_ON)
/** @req SWS_Pwm_00006 */
Pwm_OutputStateType Pwm_GetOutputState(Pwm_ChannelType Channel)
{
    #if (PWM_DEV_ERROR_DETECT == STD_ON)
    if (Pwm_DriverInitialized == FALSE) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_GETOUTPUTSTATE, PWM_E_UNINIT);
        return PWM_LOW;
    }
    if (Channel >= (Pwm_ChannelType)PWM_NUM_CHANNELS) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_GETOUTPUTSTATE, PWM_E_PARAM_CHANNEL);
        return PWM_LOW;
    }
    #endif

    if (Pwm_Hw_IsChannelAvailable(Channel) == FALSE) {
        #if (PWM_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_GETOUTPUTSTATE, PWM_E_PARAM_CONFIG);
        #endif
        return PWM_LOW;
    }

    return Pwm_Hw_GetOutputState(Channel);
}
#endif

#if (PWM_NOTIFICATION_SUPPORTED == STD_ON)
/** @req SWS_Pwm_00007 */
void Pwm_DisableNotification(Pwm_ChannelType Channel)
{
    #if (PWM_DEV_ERROR_DETECT == STD_ON)
    if (Pwm_DriverInitialized == FALSE) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_DISABLENOTIFICATION, PWM_E_UNINIT);
        return;
    }
    if (Channel >= (Pwm_ChannelType)PWM_NUM_CHANNELS) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_DISABLENOTIFICATION, PWM_E_PARAM_CHANNEL);
        return;
    }
    #endif

    if (Pwm_Hw_IsChannelAvailable(Channel) == FALSE) {
        #if (PWM_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_DISABLENOTIFICATION, PWM_E_PARAM_CONFIG);
        #endif
        return;
    }

    Pwm_Hw_DisableNotification(Channel);
}

/** @req SWS_Pwm_00008 */
void Pwm_EnableNotification(Pwm_ChannelType Channel, Pwm_EdgeNotificationType Notification)
{
    #if (PWM_DEV_ERROR_DETECT == STD_ON)
    if (Pwm_DriverInitialized == FALSE) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_ENABLENOTIFICATION, PWM_E_UNINIT);
        return;
    }
    if (Channel >= (Pwm_ChannelType)PWM_NUM_CHANNELS) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_ENABLENOTIFICATION, PWM_E_PARAM_CHANNEL);
        return;
    }
    #endif

    if (Pwm_Hw_IsChannelAvailable(Channel) == FALSE) {
        #if (PWM_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_ENABLENOTIFICATION, PWM_E_PARAM_CONFIG);
        #endif
        return;
    }

    Pwm_Hw_EnableNotification(Channel, Notification);
}
#endif

/** @req SWS_Pwm_00009 */
void Pwm_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
    #if (PWM_DEV_ERROR_DETECT == STD_ON)
    if (versioninfo == NULL_PTR) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_GETVERSIONINFO, PWM_E_PARAM_POINTER);
        return;
    }
    #endif
    versioninfo->vendorID = PWM_VENDOR_ID;
    versioninfo->moduleID = PWM_MODULE_ID;
    versioninfo->sw_major_version = PWM_SW_MAJOR_VERSION;
    versioninfo->sw_minor_version = PWM_SW_MINOR_VERSION;
    versioninfo->sw_patch_version = PWM_SW_PATCH_VERSION;
}

#if (PWM_POWER_STATE_SUPPORTED == STD_ON)
/** @req SWS_Pwm_00010 */
void Pwm_SetPowerState(Pwm_PowerStateType PowerState, Pwm_PowerStateRequestResultType* Result)
{
    #if (PWM_DEV_ERROR_DETECT == STD_ON)
    if (Pwm_DriverInitialized == FALSE) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_SETPOWERSTATE, PWM_E_UNINIT);
        return;
    }
    if (Result == NULL_PTR) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_SETPOWERSTATE, PWM_E_PARAM_POINTER);
        return;
    }
    #endif
    (void)PowerState;
    *Result = PWM_SERVICE_ACCEPTED;
}

/** @req SWS_Pwm_00011 */
void Pwm_GetTargetPowerState(Pwm_PowerStateType* TargetPowerState, Pwm_PowerStateRequestResultType* Result)
{
    #if (PWM_DEV_ERROR_DETECT == STD_ON)
    if (Pwm_DriverInitialized == FALSE) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_GETTARGETPOWERSTATE, PWM_E_UNINIT);
        return;
    }
    if (TargetPowerState == NULL_PTR || Result == NULL_PTR) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_GETTARGETPOWERSTATE, PWM_E_PARAM_POINTER);
        return;
    }
    #endif
    *TargetPowerState = PWM_FULL_POWER;
    *Result = PWM_SERVICE_ACCEPTED;
}

/** @req SWS_Pwm_00012 */
void Pwm_GetCurrentPowerState(Pwm_PowerStateType* CurrentPowerState, Pwm_PowerStateRequestResultType* Result)
{
    #if (PWM_DEV_ERROR_DETECT == STD_ON)
    if (Pwm_DriverInitialized == FALSE) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_GETCURRENTPOWERSTATE, PWM_E_UNINIT);
        return;
    }
    if (CurrentPowerState == NULL_PTR || Result == NULL_PTR) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_GETCURRENTPOWERSTATE, PWM_E_PARAM_POINTER);
        return;
    }
    #endif
    *CurrentPowerState = PWM_FULL_POWER;
    *Result = PWM_SERVICE_ACCEPTED;
}

/** @req SWS_Pwm_00013 */
void Pwm_PreparePowerState(Pwm_PowerStateType PowerState, Pwm_PowerStateRequestResultType* Result)
{
    #if (PWM_DEV_ERROR_DETECT == STD_ON)
    if (Pwm_DriverInitialized == FALSE) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_PREPAREPOWERSTATE, PWM_E_UNINIT);
        return;
    }
    if (Result == NULL_PTR) {
        (void)Det_ReportError(PWM_MODULE_ID, 0U, PWM_SID_PREPAREPOWERSTATE, PWM_E_PARAM_POINTER);
        return;
    }
    #endif
    (void)PowerState;
    *Result = PWM_SERVICE_ACCEPTED;
}
#endif

#define PWM_STOP_SEC_CODE
#include "MemMap.h"

/* Version check */
#if defined(PWM_AR_RELEASE_MAJOR_VERSION) && (PWM_AR_RELEASE_MAJOR_VERSION != 4u)
#error "Pwm: AR major mismatch"
#endif
#if defined(PWM_AR_RELEASE_MINOR_VERSION) && (PWM_AR_RELEASE_MINOR_VERSION != 4u)
#error "Pwm: AR minor mismatch"
#endif
