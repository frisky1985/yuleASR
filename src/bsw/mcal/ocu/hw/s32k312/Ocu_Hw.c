/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP S32K312
* Dependencies         : Ocu_Hw.h, S32K312.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Ocu_Hw.c
 * @brief Ocu hardware backend for NXP S32K312 (eMIOS output compare).
 *
 * This file is the only place in the Ocu module that knows about eMIOS
 * registers.  Adding a chip means adding a sibling directory with another
 * implementation of Ocu_Hw.h; Ocu.c is never touched.
 *
 * Mapping notes:
 *  - eMIOS instance 1 drives the compare outputs: logical channels 0..3 map
 *    1:1 onto unified channels UC0..UC3.  Channels outside that range report
 *    "not available" so a mismatched configuration is rejected by the generic
 *    layer instead of silently programming the wrong channel.
 *  - UC23 is programmed as a modulus counter (MCB up, period 0xFFFF) and
 *    drives counter bus A.  All compare channels select bus A, so they share
 *    one free-running 16-bit time base.  UC23 must not be used as an AUTOSAR
 *    channel.
 *  - Output compare runs in SAOC mode: a match drives the pin to C[EDPOL]. The
 *    desired level is programmed from the requested pin action, so SET_HIGH /
 *    SET_LOW / HOLD are a single register write and TOGGLE is real toggling:
 *    after every match the backend flips EDPOL to the opposite of the level
 *    the hardware just produced (see Ocu_Hw_ClearCompareEvent).
 *  - eMIOS instance 0 is left untouched by this backend (it belongs to Icu), so
 *    the two drivers never share a time base.
 */

#include "Ocu_Hw.h"
#include "S32K312.h"

#define OCU_HW_CHANNELS             (4U)
#define OCU_HW_TIMEBASE_UC          (23U)
#define OCU_HW_COUNTER_MASK         (0x0000FFFFUL)

/** Per-channel programming shadow: the C register is recomposed from it. */
typedef struct
{
    Ocu_PinActionType       Action;                 /**< Action applied at the next match */
    Ocu_OutputPinStateType  PinState;               /**< Last driven pin level */
    boolean                 Running;                /**< TRUE while the compare is armed */
    boolean                 NotificationEnabled;    /**< Interrupt request state */
} Ocu_Hw_ChannelStateType;

static Ocu_Hw_ChannelStateType Ocu_Hw_State[OCU_HW_CHANNELS];

static const Ocu_Hw_CapabilitiesType Ocu_Hw_Capabilities =
{
    OCU_HW_CHANNELS,
    TRUE,
    TRUE,
    (Ocu_ValueType)OCU_HW_COUNTER_MASK
};

/**
 * @brief Maps a logical channel onto an eMIOS instance 1 unified channel.
 * @param[in] Channel Logical AUTOSAR channel
 * @return TRUE when the channel is routed on this chip
 */
static boolean Ocu_Hw_MapChannel(Ocu_ChannelType Channel)
{
    return ((Channel < OCU_HW_CHANNELS) && (Channel < EMIOS_HW_CHANNELS)) ? TRUE : FALSE;
}

/**
 * @brief Translates a pin level into the eMIOS EDPOL bit value.
 * @param[in] PinState OCU_HIGH or OCU_LOW
 * @return 1 for high, 0 for low
 */
static uint32 Ocu_Hw_LevelBit(Ocu_OutputPinStateType PinState)
{
    return (PinState == OCU_HIGH) ? EMIOS_C_EDPOL : 0U;
}

/**
 * @brief Level the hardware drives at the next compare match.
 * @param[in] Action   Configured pin action
 * @param[in] PinState Current pin level (used for HOLD and TOGGLE)
 * @return Level bit to program into EDPOL
 */
static uint32 Ocu_Hw_ActionLevelBit(Ocu_PinActionType Action, Ocu_OutputPinStateType PinState)
{
    uint32 bit;

    switch (Action)
    {
        case OCU_SET_HIGH:
            bit = EMIOS_C_EDPOL;
            break;

        case OCU_SET_LOW:
            bit = 0U;
            break;

        case OCU_TOGGLE:
            bit = (PinState == OCU_HIGH) ? 0U : EMIOS_C_EDPOL;
            break;

        case OCU_HOLD:
        default:
            bit = Ocu_Hw_LevelBit(PinState);
            break;
    }

    return bit;
}

/**
 * @brief (Re)writes the channel control register from the shadow state.
 * @param[in] Channel Logical AUTOSAR channel
 */
static void Ocu_Hw_CommitControl(Ocu_ChannelType Channel)
{
    uint32 value;

    if (Ocu_Hw_State[Channel].Running != FALSE)
    {
        value = ((uint32)EMIOS_UC_MODE_SAOC) |
                ((uint32)EMIOS_BSL_BUS_A << EMIOS_C_BSL_SHIFT) |
                Ocu_Hw_ActionLevelBit(Ocu_Hw_State[Channel].Action,
                                      Ocu_Hw_State[Channel].PinState);

        if (Ocu_Hw_State[Channel].NotificationEnabled != FALSE)
        {
            value |= EMIOS_C_FEN;
        }
    }
    else
    {
        /* Stopped channels sit in GPIO output mode at their current level. */
        value = Ocu_Hw_LevelBit(Ocu_Hw_State[Channel].PinState);
    }

    EMIOS_CH_REG(S32K312_EMIOS1_BASE, Channel, EMIOS_UC_C_OFF) = value;
}

void Ocu_Hw_Init(void)
{
    uint32 mcr;

    /* Enable the module: clear MDIS/FRZ, enable the global prescaler and the
     * global time base so that counter bus A is distributed to all UCs. */
    mcr = S32K312_REG(S32K312_EMIOS1_BASE, EMIOS_MCR_OFF);
    mcr &= ~(EMIOS_MCR_MDIS | EMIOS_MCR_FRZ);
    mcr |= (EMIOS_MCR_GPREN | EMIOS_MCR_GTBE);
    S32K312_REG(S32K312_EMIOS1_BASE, EMIOS_MCR_OFF) = mcr;

    /* UC23: modulus counter, period 0xFFFF, drives counter bus A. */
    EMIOS_CH_REG(S32K312_EMIOS1_BASE, OCU_HW_TIMEBASE_UC, EMIOS_UC_C_OFF) = 0U;
    EMIOS_CH_REG(S32K312_EMIOS1_BASE, OCU_HW_TIMEBASE_UC, EMIOS_UC_CNT_OFF) = 0U;
    EMIOS_CH_REG(S32K312_EMIOS1_BASE, OCU_HW_TIMEBASE_UC, EMIOS_UC_A_OFF) = OCU_HW_COUNTER_MASK;
    EMIOS_CH_REG(S32K312_EMIOS1_BASE, OCU_HW_TIMEBASE_UC, EMIOS_UC_S_OFF) = EMIOS_S_FLAG;
    EMIOS_CH_REG(S32K312_EMIOS1_BASE, OCU_HW_TIMEBASE_UC, EMIOS_UC_C_OFF) =
        ((uint32)EMIOS_UC_MODE_MCB_UP);
}

void Ocu_Hw_DeInit(void)
{
    uint32 mcr;

    EMIOS_CH_REG(S32K312_EMIOS1_BASE, OCU_HW_TIMEBASE_UC, EMIOS_UC_C_OFF) = 0U;

    mcr = S32K312_REG(S32K312_EMIOS1_BASE, EMIOS_MCR_OFF);
    mcr |= EMIOS_MCR_MDIS;
    S32K312_REG(S32K312_EMIOS1_BASE, EMIOS_MCR_OFF) = mcr;
}

const Ocu_Hw_CapabilitiesType* Ocu_Hw_GetCapabilities(void)
{
    return &Ocu_Hw_Capabilities;
}

boolean Ocu_Hw_IsChannelAvailable(Ocu_ChannelType Channel)
{
    return Ocu_Hw_MapChannel(Channel);
}

void Ocu_Hw_ConfigureChannel(Ocu_ChannelType Channel, const Ocu_ChannelConfigType* Config)
{
    if ((Ocu_Hw_MapChannel(Channel) == FALSE) || (Config == NULL_PTR))
    {
        return;
    }

    /* Default action is HOLD: the application selects the real action through
     * Ocu_SetPinAction(), and no unexpected edge appears before it does. */
    Ocu_Hw_State[Channel].Action = OCU_HOLD;
    Ocu_Hw_State[Channel].PinState = Config->DefaultPinState;
    Ocu_Hw_State[Channel].Running = FALSE;
    Ocu_Hw_State[Channel].NotificationEnabled = FALSE;

    EMIOS_CH_REG(S32K312_EMIOS1_BASE, Channel, EMIOS_UC_C_OFF) = 0U;
    EMIOS_CH_REG(S32K312_EMIOS1_BASE, Channel, EMIOS_UC_S_OFF) = EMIOS_S_FLAG;
    EMIOS_CH_REG(S32K312_EMIOS1_BASE, Channel, EMIOS_UC_A_OFF) =
        ((uint32)Config->DefaultThreshold & OCU_HW_COUNTER_MASK);
    EMIOS_CH_REG(S32K312_EMIOS1_BASE, Channel, EMIOS_UC_B_OFF) = 0U;

    Ocu_Hw_CommitControl(Channel);
}

void Ocu_Hw_DeInitChannel(Ocu_ChannelType Channel)
{
    if (Ocu_Hw_MapChannel(Channel) == FALSE)
    {
        return;
    }

    Ocu_Hw_State[Channel].Action = OCU_HOLD;
    Ocu_Hw_State[Channel].Running = FALSE;
    Ocu_Hw_State[Channel].NotificationEnabled = FALSE;

    EMIOS_CH_REG(S32K312_EMIOS1_BASE, Channel, EMIOS_UC_C_OFF) = 0U;
    EMIOS_CH_REG(S32K312_EMIOS1_BASE, Channel, EMIOS_UC_S_OFF) = EMIOS_S_FLAG;
    EMIOS_CH_REG(S32K312_EMIOS1_BASE, Channel, EMIOS_UC_A_OFF) = 0U;
}

void Ocu_Hw_StartChannel(Ocu_ChannelType Channel)
{
    if (Ocu_Hw_MapChannel(Channel) == FALSE)
    {
        return;
    }

    Ocu_Hw_State[Channel].Running = TRUE;
    EMIOS_CH_REG(S32K312_EMIOS1_BASE, Channel, EMIOS_UC_S_OFF) = EMIOS_S_FLAG;
    Ocu_Hw_CommitControl(Channel);
}

void Ocu_Hw_StopChannel(Ocu_ChannelType Channel)
{
    if (Ocu_Hw_MapChannel(Channel) == FALSE)
    {
        return;
    }

    Ocu_Hw_State[Channel].Running = FALSE;
    Ocu_Hw_State[Channel].NotificationEnabled = FALSE;
    Ocu_Hw_CommitControl(Channel);
}

void Ocu_Hw_SetPinState(Ocu_ChannelType Channel, Ocu_OutputPinStateType PinState)
{
    if (Ocu_Hw_MapChannel(Channel) == FALSE)
    {
        return;
    }

    /* Forcing a level is a GPIO operation: it is only accepted while the
     * compare is stopped, otherwise it would silently abort the waveform. */
    if (Ocu_Hw_State[Channel].Running != FALSE)
    {
        return;
    }

    Ocu_Hw_State[Channel].PinState = PinState;
    Ocu_Hw_CommitControl(Channel);
}

void Ocu_Hw_SetPinAction(Ocu_ChannelType Channel, Ocu_PinActionType PinAction)
{
    if (Ocu_Hw_MapChannel(Channel) == FALSE)
    {
        return;
    }

    Ocu_Hw_State[Channel].Action = PinAction;
    Ocu_Hw_CommitControl(Channel);
}

void Ocu_Hw_SetCompareValue(Ocu_ChannelType Channel, Ocu_ValueType Value)
{
    if (Ocu_Hw_MapChannel(Channel) == FALSE)
    {
        return;
    }

    EMIOS_CH_REG(S32K312_EMIOS1_BASE, Channel, EMIOS_UC_A_OFF) = (Value & OCU_HW_COUNTER_MASK);
}

Ocu_ValueType Ocu_Hw_GetCompareValue(Ocu_ChannelType Channel)
{
    Ocu_ValueType value = 0U;

    if (Ocu_Hw_MapChannel(Channel) != FALSE)
    {
        value = (Ocu_ValueType)(EMIOS_CH_REG(S32K312_EMIOS1_BASE, Channel, EMIOS_UC_A_OFF) &
                                OCU_HW_COUNTER_MASK);
    }

    return value;
}

Ocu_ValueType Ocu_Hw_GetCounter(Ocu_ChannelType Channel)
{
    Ocu_ValueType value = 0U;

    if (Ocu_Hw_MapChannel(Channel) != FALSE)
    {
        /* All compare channels run off counter bus A, so the shared time base
         * is the counter each channel is compared against. */
        value = (Ocu_ValueType)(EMIOS_CH_REG(S32K312_EMIOS1_BASE, OCU_HW_TIMEBASE_UC,
                                             EMIOS_UC_CNT_OFF) & OCU_HW_COUNTER_MASK);
    }

    return value;
}

Ocu_OutputPinStateType Ocu_Hw_GetPinState(Ocu_ChannelType Channel)
{
    Ocu_OutputPinStateType state = OCU_LOW;

    if (Ocu_Hw_MapChannel(Channel) != FALSE)
    {
        state = ((EMIOS_CH_REG(S32K312_EMIOS1_BASE, Channel, EMIOS_UC_S_OFF) & EMIOS_S_UCOUT) != 0U)
                    ? OCU_HIGH
                    : OCU_LOW;
    }

    return state;
}

void Ocu_Hw_EnableNotification(Ocu_ChannelType Channel, boolean Enable)
{
    if (Ocu_Hw_MapChannel(Channel) == FALSE)
    {
        return;
    }

    Ocu_Hw_State[Channel].NotificationEnabled = Enable;
    Ocu_Hw_CommitControl(Channel);
}

boolean Ocu_Hw_IsCompareEventPending(Ocu_ChannelType Channel)
{
    boolean pending = FALSE;

    if (Ocu_Hw_MapChannel(Channel) != FALSE)
    {
        pending = ((EMIOS_CH_REG(S32K312_EMIOS1_BASE, Channel, EMIOS_UC_S_OFF) & EMIOS_S_FLAG) != 0U)
                      ? TRUE
                      : FALSE;
    }

    return pending;
}

void Ocu_Hw_ClearCompareEvent(Ocu_ChannelType Channel)
{
    uint32 level;

    if (Ocu_Hw_MapChannel(Channel) == FALSE)
    {
        return;
    }

    EMIOS_CH_REG(S32K312_EMIOS1_BASE, Channel, EMIOS_UC_S_OFF) = EMIOS_S_FLAG;

    /* The match just drove the pin: resynchronise the shadow with the level the
     * hardware produced, and for TOGGLE aim EDPOL at the opposite level so the
     * next match flips it again. */
    level = EMIOS_CH_REG(S32K312_EMIOS1_BASE, Channel, EMIOS_UC_S_OFF) & EMIOS_S_UCOUT;
    Ocu_Hw_State[Channel].PinState = (level != 0U) ? OCU_HIGH : OCU_LOW;

    if (Ocu_Hw_State[Channel].Action == OCU_TOGGLE)
    {
        Ocu_Hw_CommitControl(Channel);
    }
}
