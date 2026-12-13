/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Dependencies         : Icu_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Icu.c
 * @brief ICU (Input Capture Unit) Driver - chip independent logic.
 * @version 1.0.0
 * @date 2026-04-30
 * @author Shanghai Yule Electronics Technology Co., Ltd.
 *
 * All register access lives in hw/<chip>/Icu_Hw.c. This file owns the
 * AUTOSAR behaviour (state machine, DET checks, timestamp buffers, duty cycle
 * arithmetic) and adapts itself to the selected backend through the
 * capability descriptor: a feature the chip cannot provide is rejected with
 * ICU_E_PARAM_CONFIG instead of being silently downgraded.
 */

#include "Icu.h"
#include "Icu_Cfg.h"
#include "Det.h"

/* Hardware access is provided by the selected hw/<chip> backend. */
#include "Icu_Hw.h"

/*==================================================================================================
*                                    INTERNAL VARIABLES
==================================================================================================*/
#define ICU_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

static boolean Icu_DriverInitialized = FALSE;
static Icu_ModeType Icu_DriverMode = ICU_MODE_NORMAL;
static const Icu_ConfigType* Icu_ConfigPtr = NULL_PTR;

/* Channel runtime data */
static Icu_InputStateType Icu_ChannelInputState[ICU_NUM_CHANNELS];
static Icu_ActivationType Icu_ChannelActivation[ICU_NUM_CHANNELS];
static boolean Icu_ChannelNotificationEnabled[ICU_NUM_CHANNELS];
static boolean Icu_ChannelRunning[ICU_NUM_CHANNELS];
static boolean Icu_ChannelWakeupEnabled[ICU_NUM_CHANNELS];

/* Timestamp data */
static uint32* Icu_TimestampBuffer[ICU_NUM_CHANNELS];
static uint16 Icu_TimestampBufferSize[ICU_NUM_CHANNELS];
static Icu_IndexType Icu_TimestampIndex[ICU_NUM_CHANNELS];
static uint16 Icu_TimestampNotifyInterval[ICU_NUM_CHANNELS];
static uint16 Icu_TimestampCaptureCount[ICU_NUM_CHANNELS];

/* Edge counting data */
static uint16 Icu_EdgeCount[ICU_NUM_CHANNELS];
static boolean Icu_EdgeCountEnabled[ICU_NUM_CHANNELS];

/* Signal measurement data */
static uint16 Icu_SignalPeriodTime[ICU_NUM_CHANNELS];
static uint16 Icu_SignalActiveTime[ICU_NUM_CHANNELS];
static uint16 Icu_SignalLastCapture[ICU_NUM_CHANNELS];
static boolean Icu_SignalMeasurementRunning[ICU_NUM_CHANNELS];
static Icu_SignalMeasurementPropertyType Icu_SignalProperty[ICU_NUM_CHANNELS];

#define ICU_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

/*==================================================================================================
*                                    INTERNAL FUNCTIONS
==================================================================================================*/
#define ICU_START_SEC_CODE
#include "MemMap.h"

/**
 * @brief Reports whether the selected backend covers a measurement mode.
 * @param[in] Mode Requested measurement mode
 * @return TRUE when the mode is supported by the hardware backend
 */
static boolean Icu_IsModeSupported(Icu_MeasurementModeType Mode)
{
    const Icu_Hw_CapabilitiesType* caps = Icu_Hw_GetCapabilities();
    boolean supported;

    switch (Mode) {
        case ICU_MODE_SIGNAL_EDGE_DETECT:
            supported = caps->SupportsEdgeDetection;
            break;

        case ICU_MODE_SIGNAL_MEASUREMENT:
            supported = caps->SupportsSignalMeasurement;
            break;

        case ICU_MODE_TIMESTAMP:
            supported = caps->SupportsTimestamp;
            break;

        case ICU_MODE_EDGE_COUNTER:
            supported = caps->SupportsEdgeCounting;
            break;

        default:
            supported = FALSE;
            break;
    }

    return supported;
}

/**
 * @brief Re-arms a channel in a different measurement mode.
 *
 * Used by the start APIs: AUTOSAR allows Icu_StartTimestamp() /
 * Icu_StartSignalMeasurement() / Icu_EnableEdgeCount() to select the operating
 * mode, so the backend is reconfigured from a copy of the channel config.
 *
 * @param[in] Channel Channel to reprogram
 * @param[in] Mode    Measurement mode to select
 * @param[in] Property Signal property (only used for signal measurement)
 */
static void Icu_ReprogramChannel(Icu_ChannelType Channel,
                                 Icu_MeasurementModeType Mode,
                                 Icu_SignalMeasurementPropertyType Property)
{
    Icu_ChannelConfigType reconfig = Icu_ConfigPtr->Channels[Channel];

    reconfig.MeasurementMode = Mode;
    if (Mode == ICU_MODE_SIGNAL_MEASUREMENT) {
        reconfig.SignalMeasurementProperty = Property;
    }

    Icu_Hw_ConfigureChannel(Channel, &reconfig);
    Icu_Hw_StartCapture(Channel);

    if (Icu_ChannelNotificationEnabled[Channel] != FALSE) {
        Icu_Hw_EnableNotification(Channel, TRUE);
    }
}

/**
 * @brief Initialize per-channel runtime data
 */
static void Icu_InitChannelRuntimeData(Icu_ChannelType channel, const Icu_ChannelConfigType* chConfig)
{
    Icu_ChannelInputState[channel] = ICU_IDLE;
    Icu_ChannelActivation[channel] = chConfig->DefaultActivation;
    Icu_ChannelNotificationEnabled[channel] = chConfig->NotificationEnabled;
    Icu_ChannelRunning[channel] = FALSE;
    Icu_ChannelWakeupEnabled[channel] = FALSE;
    Icu_TimestampBuffer[channel] = NULL_PTR;
    Icu_TimestampBufferSize[channel] = 0U;
    Icu_TimestampIndex[channel] = 0U;
    Icu_TimestampNotifyInterval[channel] = 0U;
    Icu_TimestampCaptureCount[channel] = 0U;
    Icu_EdgeCount[channel] = 0U;
    Icu_EdgeCountEnabled[channel] = FALSE;
    Icu_SignalPeriodTime[channel] = 0U;
    Icu_SignalActiveTime[channel] = 0U;
    Icu_SignalLastCapture[channel] = 0U;
    Icu_SignalMeasurementRunning[channel] = FALSE;
    Icu_SignalProperty[channel] = chConfig->SignalMeasurementProperty;
}

/**
 * @brief Reset and configure a single capture channel
 */
static void Icu_InitChannel(const Icu_ChannelConfigType* chConfig)
{
    Icu_ChannelType channel = chConfig->ChannelId;
    const Icu_Hw_CapabilitiesType* caps = Icu_Hw_GetCapabilities();

    if (channel >= ICU_NUM_CHANNELS) {
        return;
    }

    /* Refuse a configuration the chip cannot honor instead of degrading it. */
    if ((Icu_Hw_IsChannelAvailable(channel) == FALSE) ||
        (Icu_IsModeSupported(chConfig->MeasurementMode) == FALSE) ||
        ((chConfig->ClockPrescaler > caps->MaxPrescaler) && (caps->MaxPrescaler > 0U))) {
        #if (ICU_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_INIT, ICU_E_PARAM_CONFIG);
        #endif
        return;
    }

    Icu_Hw_ConfigureChannel(channel, chConfig);
    Icu_InitChannelRuntimeData(channel, chConfig);
}

/*==================================================================================================
*                                    API IMPLEMENTATION
==================================================================================================*/

/** @req SWS_Icu_00001 */
void Icu_Init(const Icu_ConfigType* ConfigPtr)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (ConfigPtr == NULL_PTR) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_INIT, ICU_E_PARAM_POINTER);
        return;
    }
    if (Icu_DriverInitialized == TRUE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_INIT, ICU_E_ALREADY_INITIALIZED);
        return;
    }
    if (ConfigPtr->NumChannels > ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_INIT, ICU_E_PARAM_CONFIG);
        return;
    }
    #endif

    Icu_ConfigPtr = ConfigPtr;

    Icu_Hw_Init();

    /* Initialize all configured channels */
    for (uint8 i = 0U; i < ConfigPtr->NumChannels; i++) {
        Icu_InitChannel(&ConfigPtr->Channels[i]);
    }

    Icu_DriverMode = ConfigPtr->DefaultMode;
    Icu_DriverInitialized = TRUE;
}

#if (ICU_DE_INIT_API == STD_ON)
/** @req SWS_Icu_00002 */
void Icu_DeInit(void)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_DEINIT, ICU_E_UNINIT);
        return;
    }
    #endif

    /* Deinitialize all channels */
    for (uint8 i = 0U; i < Icu_ConfigPtr->NumChannels; i++) {
        Icu_ChannelType channel = Icu_ConfigPtr->Channels[i].ChannelId;

        /* Config may carry an out-of-range channel id; skip it instead of
         * indexing the per-channel state arrays out of bounds. */
        if (channel >= ICU_NUM_CHANNELS) {
            continue;
        }

        Icu_Hw_DeInitChannel(channel);
        Icu_ChannelRunning[channel] = FALSE;
        Icu_EdgeCountEnabled[channel] = FALSE;
        Icu_SignalMeasurementRunning[channel] = FALSE;
    }

    Icu_Hw_DeInit();

    Icu_DriverInitialized = FALSE;
}
#endif

#if (ICU_SET_MODE_API == STD_ON)
/** @req SWS_Icu_00003 */
void Icu_SetMode(Icu_ModeType Mode)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_SETMODE, ICU_E_UNINIT);
        return;
    }
    if ((Mode != ICU_MODE_NORMAL) && (Mode != ICU_MODE_SLEEP)) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_SETMODE, ICU_E_PARAM_POINTER);
        return;
    }
    #endif

    if (Mode == ICU_MODE_SLEEP) {
        /* Stop all running channels */
        for (uint8 i = 0U; i < Icu_ConfigPtr->NumChannels; i++) {
            Icu_ChannelType channel = Icu_ConfigPtr->Channels[i].ChannelId;
            if (channel >= ICU_NUM_CHANNELS) {
                continue;
            }
            if (Icu_ChannelRunning[channel] != FALSE) {
                Icu_Hw_EnableNotification(channel, FALSE);
                Icu_ChannelRunning[channel] = FALSE;
            }
        }
    } else {
        /* Resume channels if needed */
        for (uint8 i = 0U; i < Icu_ConfigPtr->NumChannels; i++) {
            Icu_ChannelType channel = Icu_ConfigPtr->Channels[i].ChannelId;
            if (channel >= ICU_NUM_CHANNELS) {
                continue;
            }
            if (Icu_ChannelNotificationEnabled[channel] != FALSE) {
                Icu_Hw_EnableNotification(channel, TRUE);
            }
        }
    }

    Icu_DriverMode = Mode;
}
#endif

#if (ICU_DISABLE_WAKEUP_API == STD_ON)
/** @req SWS_Icu_00004 */
void Icu_DisableWakeup(Icu_ChannelType Channel)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_DISABLEWAKEUP, ICU_E_UNINIT);
        return;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_DISABLEWAKEUP, ICU_E_PARAM_CHANNEL);
        return;
    }
    #endif

    Icu_ChannelWakeupEnabled[Channel] = FALSE;
}
#else
/** @req SWS_Icu_00004 */
void Icu_DisableWakeup(Icu_ChannelType Channel)
{
    (void)Channel;
}
#endif

#if (ICU_ENABLE_WAKEUP_API == STD_ON)
/** @req SWS_Icu_00005 */
void Icu_EnableWakeup(Icu_ChannelType Channel)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_ENABLEWAKEUP, ICU_E_UNINIT);
        return;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_ENABLEWAKEUP, ICU_E_PARAM_CHANNEL);
        return;
    }
    #endif

    Icu_ChannelWakeupEnabled[Channel] = TRUE;
}
#else
/** @req SWS_Icu_00005 */
void Icu_EnableWakeup(Icu_ChannelType Channel)
{
    (void)Channel;
}
#endif

#if (ICU_CHECK_WAKEUP_API == STD_ON)
/** @req SWS_Icu_00006 */
Std_ReturnType Icu_CheckWakeup(uint32 WakeupSource)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_CHECKWAKEUP, ICU_E_UNINIT);
        return E_NOT_OK;
    }
    #endif

    (void)WakeupSource;

    /* Check if the wakeup source matches any ICU channel */
    for (uint8 i = 0U; i < Icu_ConfigPtr->NumChannels; i++) {
        Icu_ChannelType channel = Icu_ConfigPtr->Channels[i].ChannelId;
        if (channel >= ICU_NUM_CHANNELS) {
            continue;
        }
        if (Icu_ChannelWakeupEnabled[channel] != FALSE) {
            if (Icu_Hw_IsFlagSet(channel) != FALSE) {
                return E_OK;
            }
        }
    }

    return E_NOT_OK;
}
#else
/** @req SWS_Icu_00006 */
Std_ReturnType Icu_CheckWakeup(uint32 WakeupSource)
{
    (void)WakeupSource;
    return E_NOT_OK;
}
#endif

/** @req SWS_Icu_00007 */
void Icu_SetActivationCondition(Icu_ChannelType Channel, Icu_ActivationType Activation)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_SETACTIVATIONCONDITION, ICU_E_UNINIT);
        return;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_SETACTIVATIONCONDITION, ICU_E_PARAM_CHANNEL);
        return;
    }
    if ((Activation != ICU_FALLING_EDGE) &&
        (Activation != ICU_RISING_EDGE) &&
        (Activation != ICU_BOTH_EDGES)) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_SETACTIVATIONCONDITION, ICU_E_PARAM_ACTIVATION);
        return;
    }
    #endif

    Icu_Hw_SetActivation(Channel, Activation);
    Icu_ChannelActivation[Channel] = Activation;
}

/** @req SWS_Icu_00008 */
void Icu_DisableNotification(Icu_ChannelType Channel)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_DISABLENOTIFICATION, ICU_E_UNINIT);
        return;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_DISABLENOTIFICATION, ICU_E_PARAM_CHANNEL);
        return;
    }
    #endif

    Icu_ChannelNotificationEnabled[Channel] = FALSE;
    Icu_Hw_EnableNotification(Channel, FALSE);
}

/** @req SWS_Icu_00009 */
void Icu_EnableNotification(Icu_ChannelType Channel)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_ENABLENOTIFICATION, ICU_E_UNINIT);
        return;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_ENABLENOTIFICATION, ICU_E_PARAM_CHANNEL);
        return;
    }
    #endif

    Icu_ChannelNotificationEnabled[Channel] = TRUE;
    Icu_Hw_EnableNotification(Channel, TRUE);
}

/** @req SWS_Icu_00010 */
Icu_InputStateType Icu_GetInputState(Icu_ChannelType Channel)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETINPUTSTATE, ICU_E_UNINIT);
        return ICU_IDLE;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETINPUTSTATE, ICU_E_PARAM_CHANNEL);
        return ICU_IDLE;
    }
    #endif

    if (Icu_Hw_IsFlagSet(Channel) != FALSE) {
        Icu_ChannelInputState[Channel] = ICU_ACTIVE;
        Icu_Hw_ClearFlag(Channel);
    } else {
        Icu_ChannelInputState[Channel] = ICU_IDLE;
    }

    return Icu_ChannelInputState[Channel];
}

#if (ICU_TIMESTAMP_API == STD_ON)
/** @req SWS_Icu_00011 */
void Icu_StartTimestamp(Icu_ChannelType Channel, uint32* BufferPtr, uint16 BufferSize, uint16 NotifyInterval)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_STARTTIMESTAMP, ICU_E_UNINIT);
        return;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_STARTTIMESTAMP, ICU_E_PARAM_CHANNEL);
        return;
    }
    if (BufferPtr == NULL_PTR) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_STARTTIMESTAMP, ICU_E_PARAM_POINTER);
        return;
    }
    if (BufferSize == 0U) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_STARTTIMESTAMP, ICU_E_PARAM_BUFFER_SIZE);
        return;
    }
    if (Icu_ChannelRunning[Channel] != FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_STARTTIMESTAMP, ICU_E_BUSY);
        return;
    }
    if (Icu_IsModeSupported(ICU_MODE_TIMESTAMP) == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_STARTTIMESTAMP, ICU_E_PARAM_CONFIG);
        return;
    }
    #endif

    Icu_TimestampBuffer[Channel] = BufferPtr;
    Icu_TimestampBufferSize[Channel] = BufferSize;
    Icu_TimestampIndex[Channel] = 0U;
    Icu_TimestampNotifyInterval[Channel] = NotifyInterval;
    Icu_TimestampCaptureCount[Channel] = 0U;

    /* Clear buffer */
    for (uint16 i = 0U; i < BufferSize; i++) {
        BufferPtr[i] = 0U;
    }

    Icu_ReprogramChannel(Channel, ICU_MODE_TIMESTAMP, ICU_PERIOD_TIME);
    Icu_ChannelRunning[Channel] = TRUE;
}

/** @req SWS_Icu_00012 */
void Icu_StopTimestamp(Icu_ChannelType Channel)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_STOPTIMESTAMP, ICU_E_UNINIT);
        return;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_STOPTIMESTAMP, ICU_E_PARAM_CHANNEL);
        return;
    }
    #endif

    Icu_Hw_EnableNotification(Channel, FALSE);
    Icu_Hw_StopCapture(Channel);
    Icu_ChannelRunning[Channel] = FALSE;
    Icu_TimestampBuffer[Channel] = NULL_PTR;
}

/** @req SWS_Icu_00013 */
Icu_IndexType Icu_GetTimestampIndex(Icu_ChannelType Channel)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETTIMESTAMPINDEX, ICU_E_UNINIT);
        return 0U;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETTIMESTAMPINDEX, ICU_E_PARAM_CHANNEL);
        return 0U;
    }
    if (Icu_ChannelRunning[Channel] == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETTIMESTAMPINDEX, ICU_E_STAMP_NOT_RUNNING);
        return 0U;
    }
    #endif

    return Icu_TimestampIndex[Channel];
}
#endif

#if (ICU_EDGE_COUNT_API == STD_ON)
/** @req SWS_Icu_00014 */
void Icu_ResetEdgeCount(Icu_ChannelType Channel)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_RESETEDGECOUNT, ICU_E_UNINIT);
        return;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_RESETEDGECOUNT, ICU_E_PARAM_CHANNEL);
        return;
    }
    #endif

    Icu_Hw_ResetCounter(Channel);
    Icu_EdgeCount[Channel] = 0U;
}

/** @req SWS_Icu_00015 */
void Icu_EnableEdgeCount(Icu_ChannelType Channel)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_ENABLEEDGECOUNT, ICU_E_UNINIT);
        return;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_ENABLEEDGECOUNT, ICU_E_PARAM_CHANNEL);
        return;
    }
    if (Icu_IsModeSupported(ICU_MODE_EDGE_COUNTER) == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_ENABLEEDGECOUNT, ICU_E_PARAM_CONFIG);
        return;
    }
    #endif

    Icu_ReprogramChannel(Channel, ICU_MODE_EDGE_COUNTER, ICU_PERIOD_TIME);
    Icu_EdgeCountEnabled[Channel] = TRUE;
}

/** @req SWS_Icu_00016 */
void Icu_DisableEdgeCount(Icu_ChannelType Channel)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_DISABLEEDGECOUNT, ICU_E_UNINIT);
        return;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_DISABLEEDGECOUNT, ICU_E_PARAM_CHANNEL);
        return;
    }
    #endif

    Icu_Hw_EnableNotification(Channel, FALSE);
    Icu_Hw_StopCapture(Channel);
    Icu_EdgeCountEnabled[Channel] = FALSE;
}

/** @req SWS_Icu_00017 */
uint16 Icu_GetEdgeNumbers(Icu_ChannelType Channel)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETEDGENUMBERS, ICU_E_UNINIT);
        return 0U;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETEDGENUMBERS, ICU_E_PARAM_CHANNEL);
        return 0U;
    }
    if (Icu_EdgeCountEnabled[Channel] == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETEDGENUMBERS, ICU_E_EDGE_COUNTING_NOT_RUNNING);
        return 0U;
    }
    #endif

    Icu_EdgeCount[Channel] = (uint16)Icu_Hw_GetCounter(Channel);

    return Icu_EdgeCount[Channel];
}
#endif

#if (ICU_SIGNAL_MEASUREMENT_API == STD_ON)
/** @req SWS_Icu_00018 */
void Icu_StartSignalMeasurement(Icu_ChannelType Channel, Icu_SignalMeasurementPropertyType MeasureKind)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_STARTSIGNALMEASUREMENT, ICU_E_UNINIT);
        return;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_STARTSIGNALMEASUREMENT, ICU_E_PARAM_CHANNEL);
        return;
    }
    if (Icu_SignalMeasurementRunning[Channel] != FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_STARTSIGNALMEASUREMENT, ICU_E_MEASUREMENT_RUNNING);
        return;
    }
    if (Icu_IsModeSupported(ICU_MODE_SIGNAL_MEASUREMENT) == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_STARTSIGNALMEASUREMENT, ICU_E_PARAM_CONFIG);
        return;
    }
    #endif

    /* Reset measurement data */
    Icu_SignalPeriodTime[Channel] = 0U;
    Icu_SignalActiveTime[Channel] = 0U;
    Icu_SignalLastCapture[Channel] = 0U;

    Icu_ReprogramChannel(Channel, ICU_MODE_SIGNAL_MEASUREMENT, MeasureKind);
    Icu_SignalProperty[Channel] = MeasureKind;
    Icu_SignalMeasurementRunning[Channel] = TRUE;
}

/** @req SWS_Icu_00019 */
void Icu_StopSignalMeasurement(Icu_ChannelType Channel)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_STOPSIGNALMEASUREMENT, ICU_E_UNINIT);
        return;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_STOPSIGNALMEASUREMENT, ICU_E_PARAM_CHANNEL);
        return;
    }
    #endif

    Icu_Hw_EnableNotification(Channel, FALSE);
    Icu_Hw_StopCapture(Channel);
    Icu_SignalMeasurementRunning[Channel] = FALSE;
}

/** @req SWS_Icu_00020 */
uint16 Icu_GetTimeElapsed(Icu_ChannelType Channel)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETTIMEELAPSED, ICU_E_UNINIT);
        return 0U;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETTIMEELAPSED, ICU_E_PARAM_CHANNEL);
        return 0U;
    }
    #endif

    return Icu_SignalPeriodTime[Channel];
}

/** @req SWS_Icu_00021 */
void Icu_GetDutyCycleValues(Icu_ChannelType Channel, Icu_DutyCycleType* DutyCycleValues)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETDUTYCYCLEVALUES, ICU_E_UNINIT);
        return;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETDUTYCYCLEVALUES, ICU_E_PARAM_CHANNEL);
        return;
    }
    if (DutyCycleValues == NULL_PTR) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETDUTYCYCLEVALUES, ICU_E_PARAM_POINTER);
        return;
    }
    #endif

    DutyCycleValues->ActiveTime = Icu_SignalActiveTime[Channel];
    DutyCycleValues->PeriodTime = Icu_SignalPeriodTime[Channel];
}
#endif

/** @req SWS_Icu_00022 */
void Icu_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (versioninfo == NULL_PTR) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETVERSIONINFO, ICU_E_PARAM_POINTER);
        return;
    }
    #endif

    versioninfo->vendorID = ICU_VENDOR_ID;
    versioninfo->moduleID = ICU_MODULE_ID;
    versioninfo->sw_major_version = ICU_SW_MAJOR_VERSION;
    versioninfo->sw_minor_version = ICU_SW_MINOR_VERSION;
    versioninfo->sw_patch_version = ICU_SW_PATCH_VERSION;
}

/** @req SWS_Icu_00023 */
uint8 Icu_GetInputLevel(Icu_ChannelType Channel)
{
    #if (ICU_DEV_ERROR_DETECT == STD_ON)
    if (Icu_DriverInitialized == FALSE) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETINPUTLEVEL, ICU_E_UNINIT);
        return 0U;
    }
    if (Channel >= ICU_NUM_CHANNELS) {
        (void)Det_ReportError(ICU_MODULE_ID, 0U, ICU_SID_GETINPUTLEVEL, ICU_E_PARAM_CHANNEL);
        return 0U;
    }
    #endif

    return Icu_Hw_GetInputLevel(Channel);
}

/** @req SWS_Icu_00024 */
uint32 Icu_GetSysTimestamp(void)
{
    return Icu_Hw_GetTimeBase();
}

/*==================================================================================================
*                                    INTERRUPT HANDLER
==================================================================================================*/

/**
 * @brief 通道通知使能时调用回调 (等价重构助手)
 */
static void Icu_NotifyIfEnabled(Icu_ChannelType Channel)
{
    if (Icu_ChannelNotificationEnabled[Channel] &&
        (Icu_ConfigPtr->Channels[Channel].NotificationFn != NULL_PTR)) {
        Icu_ConfigPtr->Channels[Channel].NotificationFn();
    }
}

/**
 * @brief ICU_TIMESTAMP 模式: 存储时间戳并处理环形/线性缓冲与通知间隔 (等价重构助手)
 */
static void Icu_ProcessTimestampCapture(Icu_ChannelType Channel, uint16 captureValue)
{
    /* Store timestamp */
    if (Icu_TimestampBuffer[Channel] != NULL_PTR) {
        Icu_TimestampBuffer[Channel][Icu_TimestampIndex[Channel]] = captureValue;
        Icu_TimestampIndex[Channel]++;

        /* Wrap around for circular buffer */
        if (Icu_TimestampIndex[Channel] >= Icu_TimestampBufferSize[Channel]) {
            if (Icu_ConfigPtr->Channels[Channel].TimestampBufferType == ICU_CIRCULAR_BUFFER) {
                Icu_TimestampIndex[Channel] = 0U;
            } else {
                /* Linear buffer - stop capturing */
/** @req SWS_Icu_00012 */
                Icu_StopTimestamp(Channel);
            }
        }

        /* Check for notification */
        if (Icu_TimestampNotifyInterval[Channel] > 0U) {
            Icu_TimestampCaptureCount[Channel]++;
            if (Icu_TimestampCaptureCount[Channel] >= Icu_TimestampNotifyInterval[Channel]) {
                Icu_TimestampCaptureCount[Channel] = 0U;
                if (Icu_ConfigPtr->Channels[Channel].NotificationFn != NULL_PTR) {
                    Icu_ConfigPtr->Channels[Channel].NotificationFn();
                }
            }
        }
    }
}

/**
 * @brief Process signal measurement for a channel
 */
/** @req SWS_Icu_00109 */
static void Icu_ProcessSignalMeasurement(Icu_ChannelType channel, uint16 currentCapture)
{
    uint16 period;
    uint16 activeTime;
    const Icu_Hw_CapabilitiesType* caps = Icu_Hw_GetCapabilities();

    if (Icu_SignalLastCapture[channel] == 0U) {
        /* First capture - just store it */
        Icu_SignalLastCapture[channel] = currentCapture;
        return;
    }

    /* Calculate period, including the counter roll-over of this backend */
    if (currentCapture >= Icu_SignalLastCapture[channel]) {
        period = (uint16)(currentCapture - Icu_SignalLastCapture[channel]);
    } else {
        /* Counter overflow: the counter wraps at 2^CounterWidthBits */
        uint32 modulus = (uint32)1U << caps->CounterWidthBits;
        period = (uint16)((modulus - (uint32)Icu_SignalLastCapture[channel]) + currentCapture);
    }

    Icu_SignalLastCapture[channel] = currentCapture;

    /* Store results based on measurement property */
    switch (Icu_SignalProperty[channel]) {
        case ICU_PERIOD_TIME:
            Icu_SignalPeriodTime[channel] = period;
            break;

        case ICU_HIGH_TIME:
            Icu_SignalActiveTime[channel] = period;
            break;

        case ICU_LOW_TIME:
            Icu_SignalActiveTime[channel] = period;
            break;

        case ICU_DUTY_CYCLE:
            /* For duty cycle, we need both period and active time */
            Icu_SignalPeriodTime[channel] = period;
            /* Active time is calculated from edge to edge based on polarity */
            activeTime = period / 2U;  /* Simplified - actual implementation would track edges */
            Icu_SignalActiveTime[channel] = activeTime;
            break;

        default:
            /* Do nothing */
            break;
    }
}

/**
 * @brief ICU Interrupt Handler
 * @param Channel Channel that triggered the interrupt
 */
/** @req SWS_Icu_00025 */
void Icu_ProcessInterrupt(Icu_ChannelType Channel)
{
    if ((Channel >= ICU_NUM_CHANNELS) || (Icu_ConfigPtr == NULL_PTR)) {
        return;
    }

    /* Read capture value */
    uint16 captureValue = (uint16)Icu_Hw_GetCaptureValue(Channel);

    /* Clear flag */
    Icu_Hw_ClearFlag(Channel);

    /* Process based on measurement mode */
    if ((Icu_ConfigPtr->Channels[Channel].MeasurementMode == ICU_MODE_TIMESTAMP) &&
        Icu_ChannelRunning[Channel]) {
        Icu_ProcessTimestampCapture(Channel, captureValue);
    }
    else if ((Icu_ConfigPtr->Channels[Channel].MeasurementMode == ICU_MODE_SIGNAL_MEASUREMENT) &&
             Icu_SignalMeasurementRunning[Channel]) {
        /* Process signal measurement */
        Icu_ProcessSignalMeasurement(Channel, captureValue);

        /* Call notification if enabled */
        Icu_NotifyIfEnabled(Channel);
    }
    else if (Icu_ConfigPtr->Channels[Channel].MeasurementMode == ICU_MODE_SIGNAL_EDGE_DETECT) {
        /* Update input state */
        Icu_ChannelInputState[Channel] = ICU_ACTIVE;

        /* Call notification if enabled */
        Icu_NotifyIfEnabled(Channel);
    }
    else if (Icu_EdgeCountEnabled[Channel] != FALSE) {
        /* Edge counting - increment handled by hardware */
        /* Call notification if enabled */
        Icu_NotifyIfEnabled(Channel);
    }

    /* Handle wakeup */
    if (Icu_ChannelWakeupEnabled[Channel] && (Icu_DriverMode == ICU_MODE_SLEEP)) {
        /* Report wakeup to EcuM */
        #if (ICU_REPORT_WAKEUP_SOURCE == STD_ON)
        /* EcuM_SetWakeupEvent(ICU_WAKEUP_SOURCE); */
        #endif
    }
}

#ifdef ICU_UNIT_TEST
/**
 * @brief Clears all driver state (host unit tests only).
 *
 * The driver keeps its initialization state in file-static variables that
 * persist between test cases on the host.
 */
void Icu_TestReset(void)
{
    Icu_DriverInitialized = FALSE;
    Icu_DriverMode = ICU_MODE_NORMAL;
    Icu_ConfigPtr = NULL_PTR;

    for (uint8 i = 0U; i < ICU_NUM_CHANNELS; i++) {
        Icu_ChannelInputState[i] = ICU_IDLE;
        Icu_ChannelActivation[i] = ICU_RISING_EDGE;
        Icu_ChannelNotificationEnabled[i] = FALSE;
        Icu_ChannelRunning[i] = FALSE;
        Icu_ChannelWakeupEnabled[i] = FALSE;
        Icu_TimestampBuffer[i] = NULL_PTR;
        Icu_TimestampBufferSize[i] = 0U;
        Icu_TimestampIndex[i] = 0U;
        Icu_TimestampNotifyInterval[i] = 0U;
        Icu_TimestampCaptureCount[i] = 0U;
        Icu_EdgeCount[i] = 0U;
        Icu_EdgeCountEnabled[i] = FALSE;
        Icu_SignalPeriodTime[i] = 0U;
        Icu_SignalActiveTime[i] = 0U;
        Icu_SignalLastCapture[i] = 0U;
        Icu_SignalMeasurementRunning[i] = FALSE;
        Icu_SignalProperty[i] = ICU_PERIOD_TIME;
    }
}
#endif

#define ICU_STOP_SEC_CODE
#include "MemMap.h"
