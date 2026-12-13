/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Wdg - hardware backend contract
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *
 * @file    Wdg_Hw.h
 * @brief   Chip-independent contract between the generic WDG driver and a
 *          chip-specific provider.
 *
 * Providers must not call Wdg_* APIs and must not report DET. The generic
 * driver owns the state machine, window validation and DET.
 *================================================================================================*/

#ifndef WDG_HW_H
#define WDG_HW_H

#include "Std_Types.h"
#include "Wdg.h"

typedef enum
{
    WDG_HW_RESET_NONE = 0,
    WDG_HW_RESET_WATCHDOG,
    WDG_HW_RESET_SOFTWARE,
    WDG_HW_RESET_POWER_ON,
    WDG_HW_RESET_EXTERNAL
} Wdg_Hw_ResetReasonType;

typedef struct
{
    uint8   ChannelCount;
    boolean SupportsWindowMode;
    boolean SupportsInterrupt;
    boolean SupportsDisable;
    boolean SupportsResetReason;
    uint16  MinTimeoutMs;
    uint16  MaxTimeoutMs;
} Wdg_Hw_CapabilitiesType;

void                            Wdg_Hw_Init(void);
const Wdg_Hw_CapabilitiesType*  Wdg_Hw_GetCapabilities(void);

/* Program timeout / window / interrupt for the selected mode. */
Std_ReturnType                  Wdg_Hw_Configure(const Wdg_ModeSettingsType* Settings);
Std_ReturnType                  Wdg_Hw_SetEnabled(boolean Enable);
Std_ReturnType                  Wdg_Hw_SetTimeout(uint16 TimeoutMs);
Std_ReturnType                  Wdg_Hw_ConvertTimeout(uint16 TimeoutMs, uint16* TickValue);

Std_ReturnType                  Wdg_Hw_Trigger(void);
boolean                         Wdg_Hw_IsEnabled(void);
uint32                          Wdg_Hw_GetCounter(void);

Wdg_Hw_ResetReasonType          Wdg_Hw_GetResetReason(void);
void                            Wdg_Hw_ClearResetReason(void);
void                            Wdg_Hw_ClearInterruptFlag(void);

#endif /* WDG_HW_H */
