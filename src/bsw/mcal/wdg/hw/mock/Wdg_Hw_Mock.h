/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Wdg - mock backend test control
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *================================================================================================*/

#ifndef WDG_HW_MOCK_H
#define WDG_HW_MOCK_H

#include "Std_Types.h"
#include "Wdg_Hw.h"

void                     Wdg_Hw_MockReset(void);
void                     Wdg_Hw_MockSetResetReason(Wdg_Hw_ResetReasonType Reason);
void                     Wdg_Hw_MockSetConfigureFails(boolean Fail);

uint32                   Wdg_Hw_MockGetTriggerCount(void);
uint16                   Wdg_Hw_MockGetTimeout(void);
boolean                  Wdg_Hw_MockIsConfigured(void);
boolean                  Wdg_Hw_MockIsWindowEnabled(void);
uint16                   Wdg_Hw_MockGetWindowStart(void);
uint16                   Wdg_Hw_MockGetWindowEnd(void);
boolean                  Wdg_Hw_MockIsInterruptEnabled(void);

#endif /* WDG_HW_MOCK_H */
