/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP S32K312
* Dependencies         : Icu_Hw.h, S32K312.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Icu_Hw.c
 * @brief Icu hardware backend for NXP S32K312 (eMIOS input capture).
 *
 * This file is the only place in the Icu module that knows about eMIOS
 * registers.  Adding a chip means adding a sibling directory with another
 * implementation of Icu_Hw.h; Icu.c is never touched.
 *
 * Mapping notes:
 *  - eMIOS instance 0 provides the capture channels: logical channels 0..7
 *    map 1:1 onto unified channels UC0..UC7.  Channels outside that range
 *    report "not available" so a mismatched configuration is rejected by the
 *    generic layer instead of silently programming the wrong channel.
 *  - UC23 is programmed as a modulus counter (MCB up, period 0xFFFF) and
 *    drives counter bus A.  All capture channels select bus A, so they share
 *    one free-running 16-bit time base; Icu_GetSysTimestamp() reads the same
 *    counter.  UC23 must therefore not be used as an AUTOSAR channel.
 *  - The eMIOS counter is 16 bits wide, which the capability descriptor
 *    reports as CounterWidthBits = 16.
 *  - A channel prescaler is expressed through UCPRE (divide by 1..4).  Larger
 *    prescalers are not representable in hardware and are rejected by the
 *    generic layer (MaxPrescaler = 4), never clamped silently.
 *  - Input capture modes are continuously armed in hardware: starting a
 *    capture (re)writes the mode and stopping it returns the UC to GPIO input
 *    mode, which is the only way to quiesce the channel.
 *  - eMIOS instance 1 is left untouched by this backend (it belongs to Ocu).
 */

#include "Icu_Hw.h"
#include "S32K312.h"

#define ICU_HW_CHANNELS             (8U)
#define ICU_HW_TIMEBASE_UC          (23U)
#define ICU_HW_COUNTER_MASK         (0x0000FFFFUL)

/** Per-channel programming shadow. The C register is composed from it so that
 *  activation / notification changes never re-derive mode or prescaler. */
typedef struct
{
    uint8   Mode;                   /**< eMIOS unified channel mode */
    uint32  Control;                /**< C value without FEN */
    boolean NotificationEnabled;    /**< Interrupt request state */
    boolean Armed;                  /**< TRUE while the UC produces capture events */
} Icu_Hw_ChannelStateType;

static Icu_Hw_ChannelStateType Icu_Hw_State[ICU_HW_CHANNELS];

static const Icu_Hw_CapabilitiesType Icu_Hw_Capabilities =
{
    ICU_HW_CHANNELS,
    TRUE,
    TRUE,
    TRUE,
    TRUE,
    TRUE,
    16U,
    4U
};

/**
 * @brief Maps a logical channel onto an eMIOS instance 0 unified channel.
 * @param[in] Channel Logical AUTOSAR channel
 * @return TRUE when the channel is routed on this chip
 */
static boolean Icu_Hw_MapChannel(Icu_ChannelType Channel)
{
    return ((Channel < ICU_HW_CHANNELS) && (Channel < EMIOS_HW_CHANNELS)) ? TRUE : FALSE;
}

/**
 * @brief Translates an AUTOSAR activation into eMIOS EDPOL / EDSEL bits.
 * @param[in] Activation Edge selection
 * @return C-register edge bits
 */
static uint32 Icu_Hw_EdgeBits(Icu_ActivationType Activation)
{
    uint32 bits;

    switch (Activation)
    {
        case ICU_FALLING_EDGE:
            bits = 0U;
            break;

        case ICU_BOTH_EDGES:
            bits = EMIOS_C_EDPOL | EMIOS_C_EDSEL;
            break;

        case ICU_RISING_EDGE:
        default:
            bits = EMIOS_C_EDPOL;
            break;
    }

    return bits;
}

/**
 * @brief Translates the configured prescaler into UCPREN / UCPRE bits.
 * @param[in] Prescaler Prescaler 1..4 (validated by the generic layer)
 * @return C-register prescaler bits
 */
static uint32 Icu_Hw_PrescalerBits(uint32 Prescaler)
{
    uint32 bits = 0U;

    if (Prescaler > 1U)
    {
        bits = EMIOS_C_UCPREN | (((Prescaler - 1U) << EMIOS_C_UCPRE_SHIFT) & EMIOS_C_UCPRE_MASK);
    }

    return bits;
}

/**
 * @brief Selects the eMIOS mode for an AUTOSAR measurement mode.
 * @param[in] Config Channel configuration
 * @return eMIOS unified channel mode
 */
static uint8 Icu_Hw_SelectMode(const Icu_ChannelConfigType* Config)
{
    uint8 mode;

    switch (Config->MeasurementMode)
    {
        case ICU_MODE_SIGNAL_EDGE_DETECT:
            mode = EMIOS_UC_MODE_SAIC;
            break;

        case ICU_MODE_SIGNAL_MEASUREMENT:
            mode = (Config->SignalMeasurementProperty == ICU_DUTY_CYCLE) ? EMIOS_UC_MODE_IPWM
                                                                         : EMIOS_UC_MODE_IPM;
            break;

        case ICU_MODE_TIMESTAMP:
            mode = EMIOS_UC_MODE_SAIC;
            break;

        case ICU_MODE_EDGE_COUNTER:
            mode = EMIOS_UC_MODE_EMCB;
            break;

        default:
            mode = EMIOS_UC_MODE_GPIO;
            break;
    }

    return mode;
}

/**
 * @brief Writes the composed control value.
 *
 * eMIOS uses C[FEN] both as "raise the flag" and "request the interrupt"; the
 * flag must be raised for Icu_GetInputState()/Icu_CheckWakeup() polling even
 * when the notification callback is disabled. FEN therefore follows the armed
 * state, and the generic layer decides whether a callback is invoked.
 *
 * @param[in] Channel Logical AUTOSAR channel
 */
static void Icu_Hw_CommitControl(Icu_ChannelType Channel)
{
    uint32 value = Icu_Hw_State[Channel].Control;

    if (Icu_Hw_State[Channel].Armed != FALSE)
    {
        value |= EMIOS_C_FEN;
    }
    else
    {
        /* Disarmed channels are parked in GPIO input mode. */
        value &= ~EMIOS_C_MODE_MASK;
    }

    EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_C_OFF) = value;
}

void Icu_Hw_Init(void)
{
    uint32 mcr;

    /* Enable the module: clear MDIS/FRZ, enable the global prescaler and the
     * global time base so that counter bus A is distributed to all UCs. */
    mcr = S32K312_REG(S32K312_EMIOS0_BASE, EMIOS_MCR_OFF);
    mcr &= ~(EMIOS_MCR_MDIS | EMIOS_MCR_FRZ);
    mcr |= (EMIOS_MCR_GPREN | EMIOS_MCR_GTBE);
    S32K312_REG(S32K312_EMIOS0_BASE, EMIOS_MCR_OFF) = mcr;

    /* UC23: modulus counter, period 0xFFFF, drives counter bus A. */
    EMIOS_CH_REG(S32K312_EMIOS0_BASE, ICU_HW_TIMEBASE_UC, EMIOS_UC_C_OFF) = 0U;
    EMIOS_CH_REG(S32K312_EMIOS0_BASE, ICU_HW_TIMEBASE_UC, EMIOS_UC_CNT_OFF) = 0U;
    EMIOS_CH_REG(S32K312_EMIOS0_BASE, ICU_HW_TIMEBASE_UC, EMIOS_UC_A_OFF) = ICU_HW_COUNTER_MASK;
    EMIOS_CH_REG(S32K312_EMIOS0_BASE, ICU_HW_TIMEBASE_UC, EMIOS_UC_S_OFF) = EMIOS_S_FLAG;
    EMIOS_CH_REG(S32K312_EMIOS0_BASE, ICU_HW_TIMEBASE_UC, EMIOS_UC_C_OFF) =
        ((uint32)EMIOS_UC_MODE_MCB_UP);
}

void Icu_Hw_DeInit(void)
{
    uint32 mcr;

    EMIOS_CH_REG(S32K312_EMIOS0_BASE, ICU_HW_TIMEBASE_UC, EMIOS_UC_C_OFF) = 0U;

    mcr = S32K312_REG(S32K312_EMIOS0_BASE, EMIOS_MCR_OFF);
    mcr |= EMIOS_MCR_MDIS;
    S32K312_REG(S32K312_EMIOS0_BASE, EMIOS_MCR_OFF) = mcr;
}

const Icu_Hw_CapabilitiesType* Icu_Hw_GetCapabilities(void)
{
    return &Icu_Hw_Capabilities;
}

boolean Icu_Hw_IsChannelAvailable(Icu_ChannelType Channel)
{
    return Icu_Hw_MapChannel(Channel);
}

void Icu_Hw_ConfigureChannel(Icu_ChannelType Channel, const Icu_ChannelConfigType* Config)
{
    if ((Icu_Hw_MapChannel(Channel) == FALSE) || (Config == NULL_PTR))
    {
        return;
    }

    Icu_Hw_State[Channel].Mode = Icu_Hw_SelectMode(Config);
    Icu_Hw_State[Channel].NotificationEnabled = FALSE;
    /* Edge-detection channels are active as soon as the driver is initialized
     * (AUTOSAR has no start API for them); all other modes stay disarmed until
     * Icu_Hw_StartCapture() is called. */
    Icu_Hw_State[Channel].Armed =
        (Config->MeasurementMode == ICU_MODE_SIGNAL_EDGE_DETECT) ? TRUE : FALSE;
    Icu_Hw_State[Channel].Control =
        ((uint32)Icu_Hw_State[Channel].Mode) |
        Icu_Hw_EdgeBits(Config->DefaultActivation) |
        Icu_Hw_PrescalerBits(Config->ClockPrescaler) |
        ((uint32)EMIOS_BSL_BUS_A << EMIOS_C_BSL_SHIFT);

    /* Reset the channel before programming it. */
    EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_C_OFF) = 0U;
    EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_S_OFF) = EMIOS_S_FLAG;
    EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_A_OFF) = 0U;
    EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_B_OFF) = 0U;
    EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_CNT_OFF) = 0U;

    Icu_Hw_CommitControl(Channel);
}

void Icu_Hw_SetActivation(Icu_ChannelType Channel, Icu_ActivationType Activation)
{
    if (Icu_Hw_MapChannel(Channel) == FALSE)
    {
        return;
    }

    Icu_Hw_State[Channel].Control &= ~(EMIOS_C_EDPOL | EMIOS_C_EDSEL);
    Icu_Hw_State[Channel].Control |= Icu_Hw_EdgeBits(Activation);

    Icu_Hw_CommitControl(Channel);
}

void Icu_Hw_StartCapture(Icu_ChannelType Channel)
{
    if (Icu_Hw_MapChannel(Channel) == FALSE)
    {
        return;
    }

    Icu_Hw_State[Channel].Armed = TRUE;
    EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_S_OFF) = EMIOS_S_FLAG;
    Icu_Hw_CommitControl(Channel);
}

void Icu_Hw_StopCapture(Icu_ChannelType Channel)
{
    if (Icu_Hw_MapChannel(Channel) == FALSE)
    {
        return;
    }

    /* eMIOS has no capture enable bit: parking the UC in GPIO input mode is
     * the only way to stop it from producing further capture events. */
    Icu_Hw_State[Channel].Armed = FALSE;
    Icu_Hw_State[Channel].NotificationEnabled = FALSE;
    EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_C_OFF) = 0U;
}

void Icu_Hw_EnableNotification(Icu_ChannelType Channel, boolean Enable)
{
    if (Icu_Hw_MapChannel(Channel) == FALSE)
    {
        return;
    }

    Icu_Hw_State[Channel].NotificationEnabled = Enable;
    Icu_Hw_CommitControl(Channel);
}

void Icu_Hw_DeInitChannel(Icu_ChannelType Channel)
{
    if (Icu_Hw_MapChannel(Channel) == FALSE)
    {
        return;
    }

    Icu_Hw_State[Channel].Mode = (uint8)EMIOS_UC_MODE_GPIO;
    Icu_Hw_State[Channel].Control = 0U;
    Icu_Hw_State[Channel].NotificationEnabled = FALSE;
    Icu_Hw_State[Channel].Armed = FALSE;

    EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_C_OFF) = 0U;
    EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_S_OFF) = EMIOS_S_FLAG;
    EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_A_OFF) = 0U;
    EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_CNT_OFF) = 0U;
}

boolean Icu_Hw_IsFlagSet(Icu_ChannelType Channel)
{
    boolean set = FALSE;

    if (Icu_Hw_MapChannel(Channel) != FALSE)
    {
        set = ((EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_S_OFF) & EMIOS_S_FLAG) != 0U)
                  ? TRUE
                  : FALSE;
    }

    return set;
}

void Icu_Hw_ClearFlag(Icu_ChannelType Channel)
{
    if (Icu_Hw_MapChannel(Channel) != FALSE)
    {
        EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_S_OFF) = EMIOS_S_FLAG;
    }
}

Icu_ValueType Icu_Hw_GetCaptureValue(Icu_ChannelType Channel)
{
    Icu_ValueType value = 0U;

    if (Icu_Hw_MapChannel(Channel) != FALSE)
    {
        value = (Icu_ValueType)(EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_A_OFF) &
                                ICU_HW_COUNTER_MASK);
    }

    return value;
}

uint32 Icu_Hw_GetCounter(Icu_ChannelType Channel)
{
    uint32 value = 0U;

    if (Icu_Hw_MapChannel(Channel) != FALSE)
    {
        value = EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_CNT_OFF) & ICU_HW_COUNTER_MASK;
    }

    return value;
}

void Icu_Hw_ResetCounter(Icu_ChannelType Channel)
{
    if (Icu_Hw_MapChannel(Channel) != FALSE)
    {
        EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_CNT_OFF) = 0U;
    }
}

uint8 Icu_Hw_GetInputLevel(Icu_ChannelType Channel)
{
    uint8 level = 0U;

    if (Icu_Hw_MapChannel(Channel) != FALSE)
    {
        level = ((EMIOS_CH_REG(S32K312_EMIOS0_BASE, Channel, EMIOS_UC_S_OFF) & EMIOS_S_UCIN) != 0U)
                    ? 1U
                    : 0U;
    }

    return level;
}

uint32 Icu_Hw_GetTimeBase(void)
{
    return EMIOS_CH_REG(S32K312_EMIOS0_BASE, ICU_HW_TIMEBASE_UC, EMIOS_UC_CNT_OFF) & ICU_HW_COUNTER_MASK;
}
