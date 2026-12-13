/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Ocu - mock hardware backend
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *================================================================================================*/

/**
 * @file Ocu_Hw.c
 * @brief In-memory implementation of the Ocu hardware contract.
 *
 * Models the parts of an output compare unit the generic layer depends on:
 * compare value, action applied on match, counter, pin level and event flag.
 * Capability limits mirror the S32K312 provider.
 */

#include "Ocu_Hw.h"
#include "Ocu_Hw_Mock.h"

#define OCU_MOCK_CHANNELS   (4U)

typedef struct
{
    Ocu_PinActionType       Action;
    Ocu_OutputPinStateType  PinState;
    Ocu_ValueType           CompareValue;
    Ocu_ValueType           Counter;
    boolean                 Running;
    boolean                 NotificationEnabled;
    boolean                 Flag;
    uint32                  ConfigureCount;
    uint32                  StartCount;
    uint32                  SetPinStateCount;
} Ocu_MockChannelType;

static Ocu_MockChannelType Ocu_Mock[OCU_MOCK_CHANNELS];

static const Ocu_Hw_CapabilitiesType Ocu_MockCapabilities =
{
    OCU_MOCK_CHANNELS,
    TRUE,
    TRUE,
    (Ocu_ValueType)0xFFFFU
};

static boolean Ocu_MockIsValid(Ocu_ChannelType Channel)
{
    return (Channel < OCU_MOCK_CHANNELS) ? TRUE : FALSE;
}

void Ocu_Hw_MockReset(void)
{
    uint8 i;

    for (i = 0U; i < OCU_MOCK_CHANNELS; i++)
    {
        Ocu_Mock[i].Action               = OCU_HOLD;
        Ocu_Mock[i].PinState             = OCU_LOW;
        Ocu_Mock[i].CompareValue         = 0U;
        Ocu_Mock[i].Counter              = 0U;
        Ocu_Mock[i].Running              = FALSE;
        Ocu_Mock[i].NotificationEnabled  = FALSE;
        Ocu_Mock[i].Flag                 = FALSE;
        Ocu_Mock[i].ConfigureCount       = 0U;
        Ocu_Mock[i].StartCount           = 0U;
        Ocu_Mock[i].SetPinStateCount     = 0U;
    }
}

void Ocu_Hw_Init(void)
{
}

void Ocu_Hw_DeInit(void)
{
}

const Ocu_Hw_CapabilitiesType* Ocu_Hw_GetCapabilities(void)
{
    return &Ocu_MockCapabilities;
}

boolean Ocu_Hw_IsChannelAvailable(Ocu_ChannelType Channel)
{
    return Ocu_MockIsValid(Channel);
}

void Ocu_Hw_ConfigureChannel(Ocu_ChannelType Channel, const Ocu_ChannelConfigType* Config)
{
    if ((Ocu_MockIsValid(Channel) == FALSE) || (Config == NULL_PTR))
    {
        return;
    }

    Ocu_Mock[Channel].Action              = OCU_HOLD;
    Ocu_Mock[Channel].PinState            = Config->DefaultPinState;
    Ocu_Mock[Channel].CompareValue        = Config->DefaultThreshold;
    Ocu_Mock[Channel].Counter             = 0U;
    Ocu_Mock[Channel].Running             = FALSE;
    Ocu_Mock[Channel].NotificationEnabled = FALSE;
    Ocu_Mock[Channel].Flag                = FALSE;
    Ocu_Mock[Channel].ConfigureCount++;
}

void Ocu_Hw_DeInitChannel(Ocu_ChannelType Channel)
{
    if (Ocu_MockIsValid(Channel) != FALSE)
    {
        Ocu_Mock[Channel].Action              = OCU_HOLD;
        Ocu_Mock[Channel].Running             = FALSE;
        Ocu_Mock[Channel].NotificationEnabled = FALSE;
        Ocu_Mock[Channel].Flag                = FALSE;
    }
}

void Ocu_Hw_StartChannel(Ocu_ChannelType Channel)
{
    if (Ocu_MockIsValid(Channel) != FALSE)
    {
        Ocu_Mock[Channel].Running = TRUE;
        Ocu_Mock[Channel].Flag    = FALSE;
        Ocu_Mock[Channel].StartCount++;
    }
}

void Ocu_Hw_StopChannel(Ocu_ChannelType Channel)
{
    if (Ocu_MockIsValid(Channel) != FALSE)
    {
        Ocu_Mock[Channel].Running             = FALSE;
        Ocu_Mock[Channel].NotificationEnabled = FALSE;
    }
}

void Ocu_Hw_SetPinState(Ocu_ChannelType Channel, Ocu_OutputPinStateType PinState)
{
    if (Ocu_MockIsValid(Channel) == FALSE)
    {
        return;
    }

    /* Mirrors the S32K312 backend: forcing a level is only accepted while the
     * compare is stopped. */
    if (Ocu_Mock[Channel].Running != FALSE)
    {
        return;
    }

    Ocu_Mock[Channel].PinState = PinState;
    Ocu_Mock[Channel].SetPinStateCount++;
}

void Ocu_Hw_SetPinAction(Ocu_ChannelType Channel, Ocu_PinActionType PinAction)
{
    if (Ocu_MockIsValid(Channel) != FALSE)
    {
        Ocu_Mock[Channel].Action = PinAction;
    }
}

void Ocu_Hw_SetCompareValue(Ocu_ChannelType Channel, Ocu_ValueType Value)
{
    if (Ocu_MockIsValid(Channel) != FALSE)
    {
        Ocu_Mock[Channel].CompareValue = Value;
    }
}

Ocu_ValueType Ocu_Hw_GetCompareValue(Ocu_ChannelType Channel)
{
    return (Ocu_MockIsValid(Channel) != FALSE) ? Ocu_Mock[Channel].CompareValue : 0U;
}

Ocu_ValueType Ocu_Hw_GetCounter(Ocu_ChannelType Channel)
{
    return (Ocu_MockIsValid(Channel) != FALSE) ? Ocu_Mock[Channel].Counter : 0U;
}

Ocu_OutputPinStateType Ocu_Hw_GetPinState(Ocu_ChannelType Channel)
{
    return (Ocu_MockIsValid(Channel) != FALSE) ? Ocu_Mock[Channel].PinState : OCU_LOW;
}

void Ocu_Hw_EnableNotification(Ocu_ChannelType Channel, boolean Enable)
{
    if (Ocu_MockIsValid(Channel) != FALSE)
    {
        Ocu_Mock[Channel].NotificationEnabled = Enable;
    }
}

boolean Ocu_Hw_IsCompareEventPending(Ocu_ChannelType Channel)
{
    return (Ocu_MockIsValid(Channel) != FALSE) ? Ocu_Mock[Channel].Flag : FALSE;
}

void Ocu_Hw_ClearCompareEvent(Ocu_ChannelType Channel)
{
    if (Ocu_MockIsValid(Channel) != FALSE)
    {
        Ocu_Mock[Channel].Flag = FALSE;
    }
}

/*--------------------------------------------------------------------------------------------------
 * Test control / observation
 *------------------------------------------------------------------------------------------------*/
void Ocu_Hw_MockRaiseCompareEvent(Ocu_ChannelType Channel)
{
    if ((Ocu_MockIsValid(Channel) == FALSE) || (Ocu_Mock[Channel].Running == FALSE))
    {
        return;
    }

    switch (Ocu_Mock[Channel].Action)
    {
        case OCU_SET_HIGH:
            Ocu_Mock[Channel].PinState = OCU_HIGH;
            break;

        case OCU_SET_LOW:
            Ocu_Mock[Channel].PinState = OCU_LOW;
            break;

        case OCU_TOGGLE:
            Ocu_Mock[Channel].PinState = (Ocu_Mock[Channel].PinState == OCU_HIGH) ? OCU_LOW
                                                                                  : OCU_HIGH;
            break;

        case OCU_HOLD:
        default:
            break;
    }

    Ocu_Mock[Channel].Flag = TRUE;
}

void Ocu_Hw_MockSetCounter(Ocu_ChannelType Channel, Ocu_ValueType Value)
{
    if (Ocu_MockIsValid(Channel) != FALSE)
    {
        Ocu_Mock[Channel].Counter = Value;
    }
}

Ocu_ValueType Ocu_Hw_MockGetCounter(Ocu_ChannelType Channel)
{
    return Ocu_Hw_GetCounter(Channel);
}

Ocu_ValueType Ocu_Hw_MockGetCompareValue(Ocu_ChannelType Channel)
{
    return Ocu_Hw_GetCompareValue(Channel);
}

Ocu_PinActionType Ocu_Hw_MockGetPinAction(Ocu_ChannelType Channel)
{
    return (Ocu_MockIsValid(Channel) != FALSE) ? Ocu_Mock[Channel].Action : OCU_HOLD;
}

Ocu_OutputPinStateType Ocu_Hw_MockGetPinState(Ocu_ChannelType Channel)
{
    return Ocu_Hw_GetPinState(Channel);
}

boolean Ocu_Hw_MockIsRunning(Ocu_ChannelType Channel)
{
    return (Ocu_MockIsValid(Channel) != FALSE) ? Ocu_Mock[Channel].Running : FALSE;
}

boolean Ocu_Hw_MockIsNotificationEnabled(Ocu_ChannelType Channel)
{
    return (Ocu_MockIsValid(Channel) != FALSE) ? Ocu_Mock[Channel].NotificationEnabled : FALSE;
}

uint32 Ocu_Hw_MockGetSetPinStateCount(Ocu_ChannelType Channel)
{
    return (Ocu_MockIsValid(Channel) != FALSE) ? Ocu_Mock[Channel].SetPinStateCount : 0U;
}

uint32 Ocu_Hw_MockGetConfigureCount(Ocu_ChannelType Channel)
{
    return (Ocu_MockIsValid(Channel) != FALSE) ? Ocu_Mock[Channel].ConfigureCount : 0U;
}

uint32 Ocu_Hw_MockGetStartCount(Ocu_ChannelType Channel)
{
    return (Ocu_MockIsValid(Channel) != FALSE) ? Ocu_Mock[Channel].StartCount : 0U;
}
