/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : Adc.h, Adc_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Adc.c
 * @brief ADC driver - chip-independent logic.
 * @version 1.0.0
 * @date 2026-04-14
 * @author Shanghai Yule Electronics Technology Co., Ltd.
 *
 * All hardware access is delegated to the backend contract in Adc_Hw.h. The
 * backend is selected at build time from hw/<chip>/, so this file contains no
 * chip conditionals and no register addresses.
 */

#include "Adc.h"
#include "Adc_Cfg.h"
#include "Adc_Hw.h"
#include "Det.h"

#define ADC_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

static boolean Adc_DriverInitialized = FALSE;
static Adc_StatusType Adc_GroupStatus[ADC_NUM_GROUPS];
static Adc_ValueGroupType Adc_GroupResults[ADC_NUM_GROUPS][ADC_NUM_CHANNELS];
static const Adc_ConfigType* Adc_ConfigPtr = NULL_PTR;
static boolean Adc_CalibrationFailed[ADC_NUM_HW_UNITS];
static uint8 Adc_DiagnosticStatus;

#define ADC_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

__attribute__((weak)) void Adc_ErrorNotification(Adc_GroupType Group, uint8 ErrorCode)
{
    (void)Group;
    (void)ErrorCode;
}

#define ADC_START_SEC_CODE
#include "MemMap.h"

#ifdef ADC_UNIT_TEST
/** Test seam: restores the pre-init state so every test starts clean. */
void Adc_TestReset(void)
{
    uint8 i;
    uint8 j;

    Adc_DriverInitialized = FALSE;
    Adc_ConfigPtr = NULL_PTR;

    for (i = 0U; i < (uint8)ADC_NUM_GROUPS; i++)
    {
        Adc_GroupStatus[i] = ADC_IDLE;
        for (j = 0U; j < (uint8)ADC_NUM_CHANNELS; j++)
        {
            Adc_GroupResults[i][j] = 0U;
        }
    }

    for (i = 0U; i < (uint8)ADC_NUM_HW_UNITS; i++)
    {
        Adc_CalibrationFailed[i] = FALSE;
    }

    Adc_DiagnosticStatus = 0U;
}
#endif

/** @req SWS_Adc_00001 */
void Adc_Init(const Adc_ConfigType* ConfigPtr)
{
    uint8 i;

    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (ConfigPtr == NULL_PTR) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_INIT, ADC_E_PARAM_CONFIG);
        return;
    }
    if (Adc_DriverInitialized == TRUE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_INIT, ADC_E_ALREADY_INITIALIZED);
        return;
    }
    #endif

    Adc_ConfigPtr = ConfigPtr;

    for (i = 0U; i < (uint8)ADC_NUM_HW_UNITS; i++) {
        Adc_CalibrationFailed[i] = FALSE;
    }

    Adc_Hw_Init();

    for (i = 0U; (i < ConfigPtr->NumHwUnits) && (i < (uint8)ADC_NUM_HW_UNITS); i++) {
        Adc_HWUnitType hwUnit = ConfigPtr->HwUnits[i].HwUnitId;

        /* Unmapped units stay untouched: a configuration that names more units
         * than the chip provides must not program a wrong instance. */
        if ((hwUnit >= ADC_NUM_HW_UNITS) ||
            (Adc_Hw_IsHwUnitAvailable(hwUnit) == FALSE)) {
            continue;
        }

        if (Adc_Hw_InitHwUnit(hwUnit, &ConfigPtr->HwUnits[i]) != E_OK) {
            Adc_CalibrationFailed[hwUnit] = TRUE;
            Adc_DiagnosticStatus |= 0x01U;
        }
    }

    for (i = 0U; i < (uint8)ADC_NUM_GROUPS; i++) {
        Adc_GroupStatus[i] = ADC_IDLE;
    }

    Adc_DriverInitialized = TRUE;
}

#if (ADC_DE_INIT_API == STD_ON)
/** @req SWS_Adc_00002 */
void Adc_DeInit(void)
{
    uint8 i;

    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_DEINIT, ADC_E_UNINIT);
        return;
    }
    #endif

    if (Adc_DriverInitialized == FALSE) {
        return;
    }

    for (i = 0U; i < (uint8)ADC_NUM_GROUPS; i++) {
        if (Adc_GroupStatus[i] == ADC_BUSY) {
            return;
        }
    }

    for (i = 0U; (i < Adc_ConfigPtr->NumHwUnits) && (i < (uint8)ADC_NUM_HW_UNITS); i++) {
        Adc_HWUnitType hwUnit = Adc_ConfigPtr->HwUnits[i].HwUnitId;

        if ((hwUnit < ADC_NUM_HW_UNITS) &&
            (Adc_Hw_IsHwUnitAvailable(hwUnit) != FALSE)) {
            Adc_Hw_DeInitHwUnit(hwUnit);
        }
    }

    Adc_DriverInitialized = FALSE;
}
#endif

/** @req SWS_Adc_00003 */
void Adc_StartGroupConversion(Adc_GroupType Group)
{
    const Adc_GroupConfigType* groupConfig;
    Adc_HWUnitType hwUnit;
    uint8 i;

    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_STARTGROUPCONVERSION, ADC_E_UNINIT);
        return;
    }
    if (Group >= ADC_NUM_GROUPS) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_STARTGROUPCONVERSION, ADC_E_PARAM_GROUP);
        return;
    }
    #endif

    if (Adc_GroupStatus[Group] == ADC_BUSY) {
        return;
    }

    groupConfig = &Adc_ConfigPtr->Groups[Group];
    hwUnit = groupConfig->HwUnit;

    if ((hwUnit >= ADC_NUM_HW_UNITS) ||
        (Adc_Hw_IsHwUnitAvailable(hwUnit) == FALSE)) {
        #if (ADC_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_STARTGROUPCONVERSION, ADC_E_PARAM_CONFIG);
        #endif
        return;
    }

    Adc_GroupStatus[Group] = ADC_BUSY;

    for (i = 0U; i < groupConfig->NumChannels; i++) {
        Adc_ChannelType channel = groupConfig->Channels[i];
        Adc_ValueGroupType rawValue;
        uint32 timeout;

        if (Adc_Hw_IsChannelAvailable(hwUnit, channel) == FALSE) {
            Adc_GroupStatus[Group] = ADC_IDLE;
            #if (ADC_DEV_ERROR_DETECT == STD_ON)
            (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_STARTGROUPCONVERSION, ADC_E_PARAM_CHANNEL);
            #endif
            return;
        }

        Adc_Hw_StartConversion(hwUnit, channel);

        /* Wait for conversion complete with the generic timeout. */
        timeout = ADC_CONVERSION_TIMEOUT_CYCLES;
        while ((Adc_Hw_IsConversionComplete(hwUnit) == FALSE) && (timeout > 0U)) {
            timeout--;
        }

        if (timeout == 0U) {
            Adc_GroupStatus[Group] = ADC_IDLE;
            Adc_DiagnosticStatus |= 0x02U;
            Adc_ErrorNotification(Group, 0x02U);
            return;
        }

        rawValue = Adc_Hw_ReadResult(hwUnit);

        /* Range plausibility check: 12-bit result must not be all-zeros or all-ones */
        if ((rawValue == 0x000U) || (rawValue == 0xFFFU)) {
            Adc_DiagnosticStatus |= 0x04U;
            Adc_ErrorNotification(Group, 0x04U);
        }

        Adc_GroupResults[Group][i] = rawValue;
    }

    Adc_GroupStatus[Group] = ADC_STREAM_COMPLETED;

    /* Call notification if enabled */
    if ((groupConfig->GroupNotification) != FALSE) {
        if (groupConfig->NotificationFn != NULL_PTR) {
            groupConfig->NotificationFn();
        }
    }
}

/** @req SWS_Adc_00004 */
void Adc_StopGroupConversion(Adc_GroupType Group)
{
    const Adc_GroupConfigType* groupConfig;
    Adc_HWUnitType hwUnit;

    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_STOPGROUPCONVERSION, ADC_E_UNINIT);
        return;
    }
    if (Group >= ADC_NUM_GROUPS) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_STOPGROUPCONVERSION, ADC_E_PARAM_GROUP);
        return;
    }
    #endif

    if (Adc_GroupStatus[Group] != ADC_BUSY) {
        return;
    }

    groupConfig = &Adc_ConfigPtr->Groups[Group];
    hwUnit = groupConfig->HwUnit;

    Adc_Hw_StopConversion(hwUnit);

    Adc_GroupStatus[Group] = ADC_IDLE;
}

/** @req SWS_Adc_00005 */
Std_ReturnType Adc_ReadGroup(Adc_GroupType Group, Adc_ValueGroupType* DataBufferPtr)
{
    const Adc_GroupConfigType* groupConfig;
    uint8 i;

    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_READGROUP, ADC_E_UNINIT);
        return E_NOT_OK;
    }
    if (Group >= ADC_NUM_GROUPS) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_READGROUP, ADC_E_PARAM_GROUP);
        return E_NOT_OK;
    }
    if (DataBufferPtr == NULL_PTR) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_READGROUP, ADC_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    #endif

    groupConfig = &Adc_ConfigPtr->Groups[Group];

    for (i = 0U; i < groupConfig->NumChannels; i++) {
        DataBufferPtr[i] = Adc_GroupResults[Group][i];
    }

    return E_OK;
}

#if (ADC_HW_TRIGGER_API == STD_ON)
/** @req SWS_Adc_00006 */
void Adc_EnableHardwareTrigger(Adc_GroupType Group)
{
    const Adc_GroupConfigType* groupConfig;

    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_ENABLEHARDWARETRIGGER, ADC_E_UNINIT);
        return;
    }
    if (Group >= ADC_NUM_GROUPS) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_ENABLEHARDWARETRIGGER, ADC_E_PARAM_GROUP);
        return;
    }
    #endif

    groupConfig = &Adc_ConfigPtr->Groups[Group];
    if (groupConfig->TriggerSource != ADC_TRIGG_SRC_HW) {
        return;
    }

    Adc_Hw_SetHardwareTrigger(groupConfig->HwUnit, TRUE);
}

/** @req SWS_Adc_00007 */
void Adc_DisableHardwareTrigger(Adc_GroupType Group)
{
    const Adc_GroupConfigType* groupConfig;

    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_DISABLEHARDWARETRIGGER, ADC_E_UNINIT);
        return;
    }
    if (Group >= ADC_NUM_GROUPS) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_DISABLEHARDWARETRIGGER, ADC_E_PARAM_GROUP);
        return;
    }
    #endif

    groupConfig = &Adc_ConfigPtr->Groups[Group];
    Adc_Hw_SetHardwareTrigger(groupConfig->HwUnit, FALSE);
}
#endif

#if (ADC_GRP_NOTIF_CAPABILITY == STD_ON)
/** @req SWS_Adc_00008 */
void Adc_EnableGroupNotification(Adc_GroupType Group)
{
    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_ENABLEGROUPNOTIFICATION, ADC_E_UNINIT);
        return;
    }
    if (Group >= ADC_NUM_GROUPS) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_ENABLEGROUPNOTIFICATION, ADC_E_PARAM_GROUP);
        return;
    }
    #endif

    Adc_Hw_EnableNotification(Adc_ConfigPtr->Groups[Group].HwUnit, TRUE);
}

/** @req SWS_Adc_00009 */
void Adc_DisableGroupNotification(Adc_GroupType Group)
{
    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_DISABLEGROUPNOTIFICATION, ADC_E_UNINIT);
        return;
    }
    if (Group >= ADC_NUM_GROUPS) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_DISABLEGROUPNOTIFICATION, ADC_E_PARAM_GROUP);
        return;
    }
    #endif

    Adc_Hw_EnableNotification(Adc_ConfigPtr->Groups[Group].HwUnit, FALSE);
}
#endif

/** @req SWS_Adc_00010 */
Adc_StatusType Adc_GetGroupStatus(Adc_GroupType Group)
{
    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_GETGROUPSTATUS, ADC_E_UNINIT);
        return ADC_IDLE;
    }
    if (Group >= ADC_NUM_GROUPS) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_GETGROUPSTATUS, ADC_E_PARAM_GROUP);
        return ADC_IDLE;
    }
    #endif
    return Adc_GroupStatus[Group];
}

/** @req SWS_Adc_00018 */
Std_ReturnType Adc_SelfGroupCheck(Adc_GroupType Group)
{
    Std_ReturnType result = E_NOT_OK;
    const Adc_GroupConfigType* groupConfig;
    Adc_HWUnitType hwUnit;

    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_SELFGROUPCHECK, ADC_E_UNINIT);
        return E_NOT_OK;
    }
    if (Group >= ADC_NUM_GROUPS) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_SELFGROUPCHECK, ADC_E_PARAM_GROUP);
        return E_NOT_OK;
    }
    #endif

    groupConfig = &Adc_ConfigPtr->Groups[Group];
    hwUnit = groupConfig->HwUnit;

    if ((hwUnit >= ADC_NUM_HW_UNITS) ||
        (Adc_Hw_IsHwUnitAvailable(hwUnit) == FALSE)) {
        return E_NOT_OK;
    }

    /* Check calibration status for this HW unit */
    if (Adc_CalibrationFailed[hwUnit] != FALSE) {
        Adc_ErrorNotification(Group, 0x01U);
        return E_NOT_OK;
    }

    /* Trigger a single conversion on channel 0 as BIST */
    if (groupConfig->NumChannels > 0U) {
        Adc_StatusType prevStatus = Adc_GroupStatus[Group];
        Adc_ValueGroupType bistValue;
        uint32 timeout;

        Adc_GroupStatus[Group] = ADC_BUSY;

        Adc_Hw_StartConversion(hwUnit, groupConfig->Channels[0]);

        timeout = ADC_CONVERSION_TIMEOUT_CYCLES;
        while ((Adc_Hw_IsConversionComplete(hwUnit) == FALSE) && (timeout > 0U)) {
            timeout--;
        }

        if (timeout > 0U) {
            bistValue = Adc_Hw_ReadResult(hwUnit);
            if ((bistValue != 0x000U) && (bistValue != 0xFFFU)) {
                result = E_OK;
            } else {
                Adc_DiagnosticStatus |= 0x08U;
                Adc_ErrorNotification(Group, 0x08U);
            }
        } else {
            Adc_DiagnosticStatus |= 0x02U;
            Adc_ErrorNotification(Group, 0x02U);
        }

        Adc_GroupStatus[Group] = prevStatus;
    }

    return result;
}

/** @req SWS_Adc_00011 */
void Adc_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (versioninfo == NULL_PTR) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_GETVERSIONINFO, ADC_E_PARAM_POINTER);
        return;
    }
    #endif
    versioninfo->vendorID = ADC_VENDOR_ID;
    versioninfo->moduleID = ADC_MODULE_ID;
    versioninfo->sw_major_version = ADC_SW_MAJOR_VERSION;
    versioninfo->sw_minor_version = ADC_SW_MINOR_VERSION;
    versioninfo->sw_patch_version = ADC_SW_PATCH_VERSION;
}

#if (ADC_GET_STREAM_LAST_POINTER_API == STD_ON)
/** @req SWS_Adc_00012 */
Adc_StreamNumSampleType Adc_GetStreamLastPointer(Adc_GroupType Group, Adc_ValueGroupType** PtrToSamplePtr)
{
    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_GETSTREAMLASTPOINTER, ADC_E_UNINIT);
        return 0U;
    }
    if (Group >= ADC_NUM_GROUPS) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_GETSTREAMLASTPOINTER, ADC_E_PARAM_GROUP);
        return 0U;
    }
    if (PtrToSamplePtr == NULL_PTR) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_GETSTREAMLASTPOINTER, ADC_E_PARAM_POINTER);
        return 0U;
    }
    #endif

    *PtrToSamplePtr = Adc_GroupResults[Group];
    return Adc_ConfigPtr->Groups[Group].NumChannels;
}
#endif

#if (ADC_ENABLE_QUEUING == STD_ON)
/** @req SWS_Adc_00013 */
Std_ReturnType Adc_SetupResultBuffer(Adc_GroupType Group, Adc_ValueGroupType* DataBufferPtr)
{
    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_SETUPRESULTBUFFER, ADC_E_UNINIT);
        return E_NOT_OK;
    }
    if (Group >= ADC_NUM_GROUPS) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_SETUPRESULTBUFFER, ADC_E_PARAM_GROUP);
        return E_NOT_OK;
    }
    if (DataBufferPtr == NULL_PTR) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_SETUPRESULTBUFFER, ADC_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    #endif
    (void)Group;
    (void)DataBufferPtr;
    return E_OK;
}
#endif

#if (ADC_POWER_STATE_SUPPORTED == STD_ON)
/** @req SWS_Adc_00014 */
void Adc_SetPowerState(Adc_PowerStateType PowerState, Adc_PowerStateRequestResultType* Result)
{
    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_SETPOWERSTATE, ADC_E_UNINIT);
        return;
    }
    if (Result == NULL_PTR) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_SETPOWERSTATE, ADC_E_PARAM_POINTER);
        return;
    }
    #endif
    (void)PowerState;
    *Result = ADC_SERVICE_ACCEPTED;
}

/** @req SWS_Adc_00015 */
void Adc_GetTargetPowerState(Adc_PowerStateType* TargetPowerState, Adc_PowerStateRequestResultType* Result)
{
    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_GETTARGETPOWERSTATE, ADC_E_UNINIT);
        return;
    }
    if (TargetPowerState == NULL_PTR || Result == NULL_PTR) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_GETTARGETPOWERSTATE, ADC_E_PARAM_POINTER);
        return;
    }
    #endif
    *TargetPowerState = ADC_FULL_POWER;
    *Result = ADC_SERVICE_ACCEPTED;
}

/** @req SWS_Adc_00016 */
void Adc_GetCurrentPowerState(Adc_PowerStateType* CurrentPowerState, Adc_PowerStateRequestResultType* Result)
{
    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_GETCURRENTPOWERSTATE, ADC_E_UNINIT);
        return;
    }
    if (CurrentPowerState == NULL_PTR || Result == NULL_PTR) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_GETCURRENTPOWERSTATE, ADC_E_PARAM_POINTER);
        return;
    }
    #endif
    *CurrentPowerState = ADC_FULL_POWER;
    *Result = ADC_SERVICE_ACCEPTED;
}

/** @req SWS_Adc_00017 */
void Adc_PreparePowerState(Adc_PowerStateType PowerState, Adc_PowerStateRequestResultType* Result)
{
    #if (ADC_DEV_ERROR_DETECT == STD_ON)
    if (Adc_DriverInitialized == FALSE) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_PREPAREPOWERSTATE, ADC_E_UNINIT);
        return;
    }
    if (Result == NULL_PTR) {
        (void)Det_ReportError(ADC_MODULE_ID, 0U, ADC_SID_PREPAREPOWERSTATE, ADC_E_PARAM_POINTER);
        return;
    }
    #endif
    (void)PowerState;
    *Result = ADC_SERVICE_ACCEPTED;
}
#endif

#define ADC_STOP_SEC_CODE
#include "MemMap.h"
