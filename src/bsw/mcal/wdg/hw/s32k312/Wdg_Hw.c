/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Wdg - S32K312 WDOG backend
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *
 * @file    Wdg_Hw.c
 * @brief   S32K312 WDOG provider (single instance).
 *
 * S32K3 WDOG register model:
 *   CS   0x00  control/status (EN, INT, UPDATE, CLK, RCS)
 *   CNT  0x04  counter + unlock/refresh sequence target
 *   TOVAL 0x08 timeout value in ticks
 *   WIN  0x0C window start in ticks (0 disables window mode)
 *
 * Unlock: write 0xD928 then 0xC520 to CNT. Refresh: write 0xA602 then 0xB480.
 * Clock is assumed to be the 32 kHz LPO (CS[CLK]=10); PCC clock gating belongs
 * to Mcu. Verify the clock selection against the board before silicon bring-up.
 *================================================================================================*/

#include "Wdg_Hw.h"
#include "S32K312.h"

#define WDG_HW_CLOCK_HZ         (32768U)
#define WDG_HW_TICKS_PER_MS     (WDG_HW_CLOCK_HZ / 1000U)

static const Wdg_Hw_CapabilitiesType Wdg_HwCapabilities =
{
    1U,
    TRUE,
    TRUE,
    FALSE,      /* CS[EN] is write-once after the first enable on S32K3 */
    TRUE,
    1U,
    65535U
};

static void Wdg_HwUnlock(void)
{
    REG_WRITE32(WDOG_REG(WDOG_CNT_OFF), WDOG_UNLOCK_SEQ1);
    REG_WRITE32(WDOG_REG(WDOG_CNT_OFF), WDOG_UNLOCK_SEQ2);
}

static void Wdg_HwLock(void)
{
    uint32 cs = REG_READ32(WDOG_REG(WDOG_CS_OFF));
    cs &= (uint32)~WDOG_CS_UPDATE;
    REG_WRITE32(WDOG_REG(WDOG_CS_OFF), cs);
}

static void Wdg_HwRefresh(void)
{
    REG_WRITE32(WDOG_REG(WDOG_CNT_OFF), WDOG_REFRESH_SEQ1);
    REG_WRITE32(WDOG_REG(WDOG_CNT_OFF), WDOG_REFRESH_SEQ2);
}

static uint32 Wdg_HwTicks(uint16 TimeoutMs)
{
    return ((uint32)TimeoutMs * WDG_HW_CLOCK_HZ) / 1000U;
}

void Wdg_Hw_Init(void)
{
    /* Clock gating and reset release are owned by Mcu. */
}

const Wdg_Hw_CapabilitiesType* Wdg_Hw_GetCapabilities(void)
{
    return &Wdg_HwCapabilities;
}

Std_ReturnType Wdg_Hw_ConvertTimeout(uint16 TimeoutMs, uint16* TickValue)
{
    uint32 ticks;

    if ((TimeoutMs == 0U) || (TickValue == NULL_PTR))
    {
        return E_NOT_OK;
    }

    ticks = Wdg_HwTicks(TimeoutMs);
    if (ticks > 0xFFFFU)
    {
        ticks = 0xFFFFU;
    }
    *TickValue = (uint16)ticks;
    return E_OK;
}

Std_ReturnType Wdg_Hw_Configure(const Wdg_ModeSettingsType* Settings)
{
    uint32 cs;
    uint32 ticks;

    if (Settings == NULL_PTR)
    {
        return E_NOT_OK;
    }
    if ((Settings->TimeoutPeriod == 0U) ||
        (Settings->TimeoutPeriod > Wdg_HwCapabilities.MaxTimeoutMs))
    {
        return E_NOT_OK;
    }

    ticks = Wdg_HwTicks(Settings->TimeoutPeriod);

    Wdg_HwUnlock();

    cs = REG_READ32(WDOG_REG(WDOG_CS_OFF));
    cs &= (uint32)~(WDOG_CS_EN | WDOG_CS_INT | WDOG_CS_CLK_MASK);
    cs |= WDOG_CS_CLK_LPO | WDOG_CS_UPDATE;
    if (Settings->InterruptMode != FALSE)
    {
        cs |= WDOG_CS_INT;
    }
    REG_WRITE32(WDOG_REG(WDOG_CS_OFF), cs);

    REG_WRITE32(WDOG_REG(WDOG_TOVAL_OFF), ticks);

    if (Settings->WindowModeEnabled != FALSE)
    {
        REG_WRITE32(WDOG_REG(WDOG_WIN_OFF), Wdg_HwTicks(Settings->WindowStart));
    }
    else
    {
        REG_WRITE32(WDOG_REG(WDOG_WIN_OFF), 0U);
    }

    Wdg_HwLock();
    return E_OK;
}

Std_ReturnType Wdg_Hw_SetEnabled(boolean Enable)
{
    uint32 cs;

    Wdg_HwUnlock();
    cs = REG_READ32(WDOG_REG(WDOG_CS_OFF));
    cs |= WDOG_CS_UPDATE;
    if (Enable != FALSE)
    {
        cs |= WDOG_CS_EN;
    }
    else
    {
        cs &= (uint32)~WDOG_CS_EN;
    }
    REG_WRITE32(WDOG_REG(WDOG_CS_OFF), cs);
    Wdg_HwLock();
    return E_OK;
}

Std_ReturnType Wdg_Hw_SetTimeout(uint16 TimeoutMs)
{
    if ((TimeoutMs == 0U) || (TimeoutMs > Wdg_HwCapabilities.MaxTimeoutMs))
    {
        return E_NOT_OK;
    }

    Wdg_HwUnlock();
    REG_WRITE32(WDOG_REG(WDOG_TOVAL_OFF), Wdg_HwTicks(TimeoutMs));
    Wdg_HwLock();
    return E_OK;
}

Std_ReturnType Wdg_Hw_Trigger(void)
{
    if (Wdg_Hw_IsEnabled() == FALSE)
    {
        return E_NOT_OK;
    }

    Wdg_HwRefresh();
    return E_OK;
}

boolean Wdg_Hw_IsEnabled(void)
{
    return ((REG_READ32(WDOG_REG(WDOG_CS_OFF)) & WDOG_CS_EN) != 0U) ? TRUE : FALSE;
}

uint32 Wdg_Hw_GetCounter(void)
{
    return REG_READ32(WDOG_REG(WDOG_CNT_OFF));
}

Wdg_Hw_ResetReasonType Wdg_Hw_GetResetReason(void)
{
    if ((REG_READ32(WDOG_REG(WDOG_CS_OFF)) & WDOG_CS_RCS) != 0U)
    {
        return WDG_HW_RESET_WATCHDOG;
    }
    return WDG_HW_RESET_NONE;
}

void Wdg_Hw_ClearResetReason(void)
{
    uint32 cs;

    Wdg_HwUnlock();
    cs = REG_READ32(WDOG_REG(WDOG_CS_OFF));
    /* RCS is write-one-to-clear. */
    cs |= WDOG_CS_RCS | WDOG_CS_UPDATE;
    REG_WRITE32(WDOG_REG(WDOG_CS_OFF), cs);
    Wdg_HwLock();
}

void Wdg_Hw_ClearInterruptFlag(void)
{
    /* The S32K3 WDOG has no separate interrupt flag; a refresh clears it. */
}
