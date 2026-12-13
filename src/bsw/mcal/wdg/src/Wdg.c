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
 * @file Wdg.c
 * @brief WDG Driver implementation for i.MX8M Mini (WDOG)
 * @version 1.0.0
 * @date 2026-04-14
 * @author Shanghai Yule Electronics Technology Co., Ltd.
 */

#include "Wdg.h"
#include "Wdg_Cfg.h"
#include "Det.h"
#include <stdint.h>

/* Hardware access is provided by the selected hw/<chip> backend. */
#include "Wdg_Hw.h"

#define WDG_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

static boolean Wdg_DriverInitialized = FALSE;
static WdgIf_ModeType Wdg_CurrentMode = WDGIF_OFF_MODE;
static Wdg_TimeoutType Wdg_CurrentTimeout = 0U;
static const Wdg_ConfigType* Wdg_ConfigPtr = NULL_PTR;
static Wdg_StateType Wdg_ModuleState = WDG_STATE_UNINIT;  /* 新增状态机 */
static uint32 Wdg_TriggerCounter = 0U;  /* 触发计数器 */
static uint32 Wdg_LastTriggerTime = 0U;  /* 上次触发时间戳 */

#define WDG_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

/** @req SWS_Wdg_00101 */
uint32 Wdg_GetBaseAddr(void)
{
    /* Deprecated: base addresses belong to the provider. */
    return 0U;
}

/** @req SWS_Wdg_00102 */
void Wdg_EnableClock(void)
{
}

/** @req SWS_Wdg_00103 */
void Wdg_DisableClock(void)
{
}

/** @req SWS_Wdg_00104 */
uint16 Wdg_CalculateTimeoutValue(Wdg_TimeoutType timeoutMs)
{
    uint16 ticks = 0U;

    if (Wdg_Hw_ConvertTimeout(timeoutMs, &ticks) != E_OK) {
        return 0U;
    }
    return ticks;
}

/**
 * @brief 验证窗口模式触发是否合法
 * @param currentTime 当前时间戳(ms)
 * @param modeSettings 当前模式配置
 * @return Wdg_TriggerResultType 触发结果
 */
/** @req SWS_Wdg_00105 */
Wdg_TriggerResultType Wdg_ValidateWindowTrigger(
    uint32 currentTime,
    const Wdg_ModeSettingsType* modeSettings)
{
    if (modeSettings->WindowModeEnabled == FALSE) {
        return WDG_TRIGGER_OK;  /* 非窗口模式，直接允许 */
    }
    
    uint32 timeSinceLastTrigger = currentTime - Wdg_LastTriggerTime;
    
    /* 检查是否在窗口期前 */
    if (timeSinceLastTrigger < modeSettings->WindowStart) {
        return WDG_TRIGGER_WINDOW_EARLY;
    }
    
    /* 检查是否在窗口期后 */
    if (timeSinceLastTrigger > modeSettings->WindowEnd) {
        return WDG_TRIGGER_WINDOW_LATE;
    }
    
    return WDG_TRIGGER_OK;  /* 在窗口期内 */
}

/**
 * @brief 获取当前系统时间戳
 * @return 当前时间戳(ms)
 */
/** @req SWS_Wdg_00106 */
uint32 Wdg_GetCurrentTimeMs(void)
{
    /* 时间戳获取 - 依赖系统定时器集成 (可用 GPT 定时器或系统计数器) */
    return 0U;
}

/**
 * @brief 调用超时前预警回调
 */
/** @req SWS_Wdg_00107 */
void Wdg_InvokePreWarningCallback(uint32 TimeRemainingUs)
{
    if ((Wdg_ConfigPtr != NULL_PTR) && 
        (Wdg_ConfigPtr->PreWarningCallback != NULL_PTR)) {
        Wdg_ConfigPtr->PreWarningCallback(TimeRemainingUs);
    }
}

/**
 * @brief 调用窗口违规回调
 */
/** @req SWS_Wdg_00108 */
void Wdg_InvokeWindowViolationCallback(void)
{
    if ((Wdg_ConfigPtr != NULL_PTR) && 
        (Wdg_ConfigPtr->WindowViolationCallback != NULL_PTR)) {
        Wdg_ConfigPtr->WindowViolationCallback();
    }
}

#define WDG_START_SEC_CODE
#include "MemMap.h"

/** @req SWS_Wdg_00001 */
void Wdg_Init(const Wdg_ConfigType* ConfigPtr)
{
    #if (WDG_DEV_ERROR_DETECT == STD_ON)
    if (ConfigPtr == NULL_PTR) {
        (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_INIT, WDG_E_PARAM_CONFIG);
        return;
    }
    if (Wdg_DriverInitialized == TRUE) {
        (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_INIT, WDG_E_ALREADY_INITIALIZED);
        return;
    }
    #endif

    Wdg_ConfigPtr = ConfigPtr;

    Wdg_Hw_Init();

    const Wdg_ModeSettingsType* modeSettings;
    Wdg_TimeoutType timeout;

    if (ConfigPtr->InitialMode == WDGIF_FAST_MODE) {
        modeSettings = &ConfigPtr->FastModeSettings;
    } else if (ConfigPtr->InitialMode == WDGIF_SLOW_MODE) {
        modeSettings = &ConfigPtr->SlowModeSettings;
    } else {
        modeSettings = NULL_PTR;  /* OFF mode */
    }

    if (modeSettings != NULL_PTR) {
        timeout = modeSettings->TimeoutPeriod;
        if (Wdg_Hw_Configure(modeSettings) != E_OK) {
            #if (WDG_DEV_ERROR_DETECT == STD_ON)
            (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_INIT, WDG_E_PARAM_TIMEOUT);
            #endif
            Wdg_ModuleState = WDG_STATE_ERROR;
            return;
        }
        (void)Wdg_Hw_SetEnabled(TRUE);
        Wdg_ModuleState = WDG_STATE_RUNNING;
    } else {
        timeout = 0U;
        (void)Wdg_Hw_SetEnabled(FALSE);
        Wdg_ModuleState = WDG_STATE_IDLE;
    }

    Wdg_CurrentMode = ConfigPtr->InitialMode;
    Wdg_CurrentTimeout = timeout;
    Wdg_TriggerCounter = 0U;
    Wdg_LastTriggerTime = Wdg_GetCurrentTimeMs();
    Wdg_DriverInitialized = TRUE;
}

/** @req SWS_Wdg_00002 */
Std_ReturnType Wdg_SetMode(WdgIf_ModeType Mode)
{
    #if (WDG_DEV_ERROR_DETECT == STD_ON)
    if (Wdg_DriverInitialized == FALSE) {
        (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_SETMODE, WDG_E_UNINIT);
        return E_NOT_OK;
    }
    
    /* 检查模式转换合法性 */
    if ((Wdg_CurrentMode == WDGIF_OFF_MODE) && 
        (Mode != WDGIF_FAST_MODE) && (Mode != WDGIF_SLOW_MODE)) {
        (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_SETMODE, WDG_E_MODE_TRANSITION);
        return E_NOT_OK;
    }
    #endif

    #if (WDG_DISABLE_ALLOWED == STD_OFF)
    if (Mode == WDGIF_OFF_MODE) {
        (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_SETMODE, WDG_E_DISABLE_NOT_ALLOWED);
        return E_NOT_OK;
    }
    #endif

    const Wdg_ModeSettingsType* modeSettings;

    switch (Mode) {
        case WDGIF_OFF_MODE:
            /* Disable watchdog */
            (void)Wdg_Hw_SetEnabled(FALSE);
            Wdg_ModuleState = WDG_STATE_IDLE;
            modeSettings = NULL_PTR;
            break;

        case WDGIF_SLOW_MODE:
            modeSettings = &Wdg_ConfigPtr->SlowModeSettings;
            break;

        case WDGIF_FAST_MODE:
            modeSettings = &Wdg_ConfigPtr->FastModeSettings;
            break;

        default:
            #if (WDG_DEV_ERROR_DETECT == STD_ON)
            (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_SETMODE, WDG_E_PARAM_MODE);
            #endif
            return E_NOT_OK;
    }
    
    /* 配置新的模式 */
    if (modeSettings != NULL_PTR) {
        if (Wdg_Hw_Configure(modeSettings) != E_OK) {
            #if (WDG_DEV_ERROR_DETECT == STD_ON)
            (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_SETMODE, WDG_E_PARAM_TIMEOUT);
            #endif
            Wdg_ModuleState = WDG_STATE_ERROR;
            return E_NOT_OK;
        }
        (void)Wdg_Hw_SetEnabled(TRUE);

        Wdg_CurrentTimeout = modeSettings->TimeoutPeriod;
        Wdg_ModuleState = WDG_STATE_RUNNING;
    }

    Wdg_CurrentMode = Mode;
    Wdg_LastTriggerTime = Wdg_GetCurrentTimeMs();  /* 重置触发时间 */
    return E_OK;
}

/** @req SWS_Wdg_00003 */
void Wdg_Trigger(void)
{
    #if (WDG_DEV_ERROR_DETECT == STD_ON)
    if (Wdg_DriverInitialized == FALSE) {
        (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_TRIGGER, WDG_E_UNINIT);
        return;
    }
    #endif

    if (Wdg_CurrentMode == WDGIF_OFF_MODE) {
        #if (WDG_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_TRIGGER, WDG_E_FORBIDDEN_INVOCATION);
        #endif
        return;
    }
    
    if (Wdg_ModuleState != WDG_STATE_RUNNING) {
        return;  /* 不在运行状态，忽略触发 */
    }

    uint32 currentTime = Wdg_GetCurrentTimeMs();
    
    /* 窗口模式验证 */
    const Wdg_ModeSettingsType* modeSettings;
    if (Wdg_CurrentMode == WDGIF_FAST_MODE) {
        modeSettings = &Wdg_ConfigPtr->FastModeSettings;
    } else {
        modeSettings = &Wdg_ConfigPtr->SlowModeSettings;
    }
    
    #if (WDG_VALIDATE_WINDOW_MODE == STD_ON)
    Wdg_TriggerResultType triggerResult = Wdg_ValidateWindowTrigger(currentTime, modeSettings);
    
    if (triggerResult != WDG_TRIGGER_OK) {
        /* 窗口违规 */
        #if (WDG_DEV_ERROR_DETECT == STD_ON)
        if (triggerResult == WDG_TRIGGER_WINDOW_EARLY) {
            (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_TRIGGER, WDG_E_WINDOW_VIOLATION);
        } else if (triggerResult == WDG_TRIGGER_WINDOW_LATE) {
            (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_TRIGGER, WDG_E_WINDOW_VIOLATION);
        }
        #endif
        
        /* 调用窗口违规回调 */
        Wdg_InvokeWindowViolationCallback();
        
        /* 根据配置决定是否执行复位 */
        #if (WDG_WINDOW_ERROR_ACTION == WDG_WINDOW_ERROR_RESET)
        /* 触发系统复位 - 复位功能通过平台 Wdg_Platform_Reset() 实现 */
        #endif
        
        return;
    }
    #endif
    
    /* 检查是否接近超时，调用预警回调 */
    #if (WDG_TIMEOUT_PRE_WARNING == STD_ON)
    if (modeSettings->InterruptMode && (modeSettings->TimeoutPreWarningUs > 0U)) {
        uint32 timeSinceLastTrigger = currentTime - Wdg_LastTriggerTime;
        uint32 timeoutRemaining = modeSettings->TimeoutPeriod - timeSinceLastTrigger;
        
        /* 如果剩余时间小于预警时间，调用回调 */
        uint32 timeoutRemainingUs = timeoutRemaining * 1000U;
        if (timeoutRemainingUs <= modeSettings->TimeoutPreWarningUs) {
            Wdg_InvokePreWarningCallback(timeoutRemainingUs);
        }
    }
    #endif

    /* Service sequence handled by the hardware backend. */
    (void)Wdg_Hw_Trigger();
    
    /* 更新触发记录 */
    Wdg_TriggerCounter++;
    Wdg_LastTriggerTime = currentTime;
}

/** @req SWS_Wdg_00004 */
void Wdg_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
    #if (WDG_DEV_ERROR_DETECT == STD_ON)
    if (versioninfo == NULL_PTR) {
        (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_GETVERSIONINFO, WDG_E_PARAM_POINTER);
        return;
    }
    #endif
    versioninfo->vendorID = WDG_VENDOR_ID;
    versioninfo->moduleID = WDG_MODULE_ID;
    versioninfo->sw_major_version = WDG_SW_MAJOR_VERSION;
    versioninfo->sw_minor_version = WDG_SW_MINOR_VERSION;
    versioninfo->sw_patch_version = WDG_SW_PATCH_VERSION;
}

/** @req SWS_Wdg_00005 */
Std_ReturnType Wdg_SetTriggerCondition(uint16 timeout)
{
    #if (WDG_DEV_ERROR_DETECT == STD_ON)
    if (Wdg_DriverInitialized == FALSE) {
        (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_SETTRIGGERCONDITION, WDG_E_UNINIT);
        return E_NOT_OK;
    }
    #endif

    if (Wdg_CurrentMode == WDGIF_OFF_MODE) {
        return E_NOT_OK;
    }

    /* Validate timeout */
    if (timeout > WDG_MAX_TIMEOUT) {
        #if (WDG_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_SETTRIGGERCONDITION, WDG_E_PARAM_TIMEOUT);
        #endif
        return E_NOT_OK;
    }
    if (timeout < WDG_MIN_TIMEOUT) {
        #if (WDG_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(WDG_MODULE_ID, 0U, WDG_SID_SETTRIGGERCONDITION, WDG_E_PARAM_TIMEOUT);
        #endif
        return E_NOT_OK;
    }

    (void)Wdg_Hw_SetTimeout(timeout);

    /* Trigger watchdog */
/** @req SWS_Wdg_00003 */
    /** @req SWS_Wdg_00003 */
    Wdg_Trigger();

    Wdg_CurrentTimeout = timeout;
    return E_OK;
}

/**
 * @brief 获取看门狗当前状态
 * @return Wdg_StateType 当前状态
 */
/** @req SWS_Wdg_00006 */
Wdg_StateType Wdg_GetStatus(void)
{
    return Wdg_ModuleState;
}

/**
 * @brief 获取触发计数器值
 * @return uint32 触发次数
 */
/** @req SWS_Wdg_00007 */
uint32 Wdg_GetTriggerCounter(void)
{
    return Wdg_TriggerCounter;
}

/**
 * @brief 获取上次触发时间
 * @return uint32 上次触发时间戳(ms)
 */
/** @req SWS_Wdg_00008 */
uint32 Wdg_GetLastTriggerTime(void)
{
    return Wdg_LastTriggerTime;
}

#if defined(WDG_ENABLE_TEST_HOOKS) || defined(WDG_UNIT_TEST)
void Wdg_TestReset(void)
{
    Wdg_DriverInitialized = FALSE;
    Wdg_CurrentMode = WDGIF_OFF_MODE;
    Wdg_CurrentTimeout = 0U;
    Wdg_ConfigPtr = NULL_PTR;
    Wdg_ModuleState = WDG_STATE_UNINIT;
    Wdg_TriggerCounter = 0U;
    Wdg_LastTriggerTime = 0U;
}
#endif

#define WDG_STOP_SEC_CODE
#include "MemMap.h"
