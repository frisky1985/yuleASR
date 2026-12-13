/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Wdg - mock hardware backend
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *================================================================================================*/

#include "Wdg_Hw.h"
#include "Wdg_Hw_Mock.h"

typedef struct
{
    boolean Configured;
    boolean ConfigureFails;
    boolean Enabled;
    uint16  TimeoutMs;
    boolean WindowEnabled;
    uint16  WindowStart;
    uint16  WindowEnd;
    boolean InterruptEnabled;
    uint32  TriggerCount;
    uint32  Counter;
    Wdg_Hw_ResetReasonType ResetReason;
} Wdg_MockStateType;

static Wdg_MockStateType Wdg_MockState;

static const Wdg_Hw_CapabilitiesType Wdg_MockCapabilities =
{
    1U,
    TRUE,
    TRUE,
    TRUE,
    TRUE,
    1U,
    65535U
};

void Wdg_Hw_MockReset(void)
{
    Wdg_MockState.Configured        = FALSE;
    Wdg_MockState.ConfigureFails    = FALSE;
    Wdg_MockState.Enabled           = FALSE;
    Wdg_MockState.TimeoutMs         = 0U;
    Wdg_MockState.WindowEnabled     = FALSE;
    Wdg_MockState.WindowStart       = 0U;
    Wdg_MockState.WindowEnd         = 0U;
    Wdg_MockState.InterruptEnabled  = FALSE;
    Wdg_MockState.TriggerCount      = 0U;
    Wdg_MockState.Counter           = 0U;
    Wdg_MockState.ResetReason       = WDG_HW_RESET_NONE;
}

void Wdg_Hw_Init(void)
{
    /* Tests call Wdg_Hw_MockReset() in setUp. */
}

const Wdg_Hw_CapabilitiesType* Wdg_Hw_GetCapabilities(void)
{
    return &Wdg_MockCapabilities;
}

Std_ReturnType Wdg_Hw_ConvertTimeout(uint16 TimeoutMs, uint16* TickValue)
{
    uint32 ticks;

    if ((TimeoutMs == 0U) || (TickValue == NULL_PTR))
    {
        return E_NOT_OK;
    }

    ticks = ((uint32)TimeoutMs * 32768U) / 1000U;
    if (ticks > 0xFFFFU)
    {
        ticks = 0xFFFFU;
    }
    *TickValue = (uint16)ticks;
    return E_OK;
}

Std_ReturnType Wdg_Hw_Configure(const Wdg_ModeSettingsType* Settings)
{
    if ((Settings == NULL_PTR) || (Wdg_MockState.ConfigureFails != FALSE))
    {
        return E_NOT_OK;
    }
    if ((Settings->TimeoutPeriod == 0U) ||
        (Settings->TimeoutPeriod > Wdg_MockCapabilities.MaxTimeoutMs))
    {
        return E_NOT_OK;
    }

    Wdg_MockState.Configured       = TRUE;
    Wdg_MockState.TimeoutMs        = Settings->TimeoutPeriod;
    Wdg_MockState.WindowEnabled    = Settings->WindowModeEnabled;
    Wdg_MockState.WindowStart      = Settings->WindowStart;
    Wdg_MockState.WindowEnd        = Settings->WindowEnd;
    Wdg_MockState.InterruptEnabled = Settings->InterruptMode;
    Wdg_MockState.Counter          = Settings->TimeoutPeriod;
    return E_OK;
}

Std_ReturnType Wdg_Hw_SetEnabled(boolean Enable)
{
    if ((Enable != FALSE) && (Wdg_MockState.Configured == FALSE))
    {
        return E_NOT_OK;
    }
    Wdg_MockState.Enabled = Enable;
    return E_OK;
}

Std_ReturnType Wdg_Hw_SetTimeout(uint16 TimeoutMs)
{
    if ((TimeoutMs == 0U) || (TimeoutMs > Wdg_MockCapabilities.MaxTimeoutMs))
    {
        return E_NOT_OK;
    }
    Wdg_MockState.TimeoutMs = TimeoutMs;
    return E_OK;
}

Std_ReturnType Wdg_Hw_Trigger(void)
{
    if (Wdg_MockState.Enabled == FALSE)
    {
        return E_NOT_OK;
    }
    Wdg_MockState.TriggerCount++;
    Wdg_MockState.Counter = Wdg_MockState.TimeoutMs;
    return E_OK;
}

boolean Wdg_Hw_IsEnabled(void)
{
    return Wdg_MockState.Enabled;
}

uint32 Wdg_Hw_GetCounter(void)
{
    return Wdg_MockState.Counter;
}

Wdg_Hw_ResetReasonType Wdg_Hw_GetResetReason(void)
{
    return Wdg_MockState.ResetReason;
}

void Wdg_Hw_ClearResetReason(void)
{
    Wdg_MockState.ResetReason = WDG_HW_RESET_NONE;
}

void Wdg_Hw_ClearInterruptFlag(void)
{
    /* No separate flag in the mock. */
}

/*--------------------------------------------------------------------------------------------------
 * Test control / observation
 *------------------------------------------------------------------------------------------------*/
void Wdg_Hw_MockSetResetReason(Wdg_Hw_ResetReasonType Reason)
{
    Wdg_MockState.ResetReason = Reason;
}

void Wdg_Hw_MockSetConfigureFails(boolean Fail)
{
    Wdg_MockState.ConfigureFails = Fail;
}

uint32 Wdg_Hw_MockGetTriggerCount(void)
{
    return Wdg_MockState.TriggerCount;
}

uint16 Wdg_Hw_MockGetTimeout(void)
{
    return Wdg_MockState.TimeoutMs;
}

boolean Wdg_Hw_MockIsConfigured(void)
{
    return Wdg_MockState.Configured;
}

boolean Wdg_Hw_MockIsWindowEnabled(void)
{
    return Wdg_MockState.WindowEnabled;
}

uint16 Wdg_Hw_MockGetWindowStart(void)
{
    return Wdg_MockState.WindowStart;
}

uint16 Wdg_Hw_MockGetWindowEnd(void)
{
    return Wdg_MockState.WindowEnd;
}

boolean Wdg_Hw_MockIsInterruptEnabled(void)
{
    return Wdg_MockState.InterruptEnabled;
}
