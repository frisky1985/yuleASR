/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Icu - mock hardware backend
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *================================================================================================*/

/**
 * @file Icu_Hw.c
 * @brief In-memory implementation of the Icu hardware contract.
 *
 * Used by the host contract tests. It models the parts of a capture unit the
 * generic layer depends on: configuration, arming, flag, capture value,
 * counter and input level. Capability limits mirror the S32K312 provider.
 */

#include "Icu_Hw.h"
#include "Icu_Hw_Mock.h"

#define ICU_MOCK_CHANNELS   (8U)

typedef struct
{
    uint8               MeasurementMode;
    Icu_ActivationType  Activation;
    uint32              Prescaler;
    boolean             NotificationEnabled;
    boolean             Armed;
    boolean             Flag;
    uint8               InputLevel;
    Icu_ValueType       CaptureValue;
    uint32              Counter;
    uint32              ConfigureCount;
    uint32              StartCount;
} Icu_MockChannelType;

static Icu_MockChannelType Icu_Mock[ICU_MOCK_CHANNELS];
static uint32 Icu_MockTimeBase;
static uint32 Icu_MockInitCount;

static const Icu_Hw_CapabilitiesType Icu_MockCapabilities =
{
    ICU_MOCK_CHANNELS,
    TRUE,
    TRUE,
    TRUE,
    TRUE,
    TRUE,
    16U,
    4U
};

static boolean Icu_MockIsValid(Icu_ChannelType Channel)
{
    return (Channel < ICU_MOCK_CHANNELS) ? TRUE : FALSE;
}

void Icu_Hw_MockReset(void)
{
    uint8 i;

    for (i = 0U; i < ICU_MOCK_CHANNELS; i++)
    {
        Icu_Mock[i].MeasurementMode      = (uint8)ICU_MODE_SIGNAL_EDGE_DETECT;
        Icu_Mock[i].Activation           = ICU_RISING_EDGE;
        Icu_Mock[i].Prescaler            = 1U;
        Icu_Mock[i].NotificationEnabled  = FALSE;
        Icu_Mock[i].Armed                = FALSE;
        Icu_Mock[i].Flag                 = FALSE;
        Icu_Mock[i].InputLevel           = 0U;
        Icu_Mock[i].CaptureValue         = 0U;
        Icu_Mock[i].Counter              = 0U;
        Icu_Mock[i].ConfigureCount       = 0U;
        Icu_Mock[i].StartCount           = 0U;
    }

    Icu_MockTimeBase    = 0U;
    Icu_MockInitCount   = 0U;
}

void Icu_Hw_Init(void)
{
    Icu_MockInitCount++;
}

void Icu_Hw_DeInit(void)
{
}

const Icu_Hw_CapabilitiesType* Icu_Hw_GetCapabilities(void)
{
    return &Icu_MockCapabilities;
}

boolean Icu_Hw_IsChannelAvailable(Icu_ChannelType Channel)
{
    return Icu_MockIsValid(Channel);
}

void Icu_Hw_ConfigureChannel(Icu_ChannelType Channel, const Icu_ChannelConfigType* Config)
{
    if ((Icu_MockIsValid(Channel) == FALSE) || (Config == NULL_PTR))
    {
        return;
    }

    Icu_Mock[Channel].MeasurementMode     = (uint8)Config->MeasurementMode;
    Icu_Mock[Channel].Activation          = Config->DefaultActivation;
    Icu_Mock[Channel].Prescaler           = Config->ClockPrescaler;
    Icu_Mock[Channel].NotificationEnabled = FALSE;
    Icu_Mock[Channel].Armed               = (Config->MeasurementMode == ICU_MODE_SIGNAL_EDGE_DETECT)
                                                ? TRUE : FALSE;
    Icu_Mock[Channel].Flag                = FALSE;
    Icu_Mock[Channel].CaptureValue        = 0U;
    Icu_Mock[Channel].Counter             = 0U;
    Icu_Mock[Channel].ConfigureCount++;
}

void Icu_Hw_SetActivation(Icu_ChannelType Channel, Icu_ActivationType Activation)
{
    if (Icu_MockIsValid(Channel) != FALSE)
    {
        Icu_Mock[Channel].Activation = Activation;
    }
}

void Icu_Hw_StartCapture(Icu_ChannelType Channel)
{
    if (Icu_MockIsValid(Channel) != FALSE)
    {
        Icu_Mock[Channel].Armed = TRUE;
        Icu_Mock[Channel].StartCount++;
    }
}

void Icu_Hw_StopCapture(Icu_ChannelType Channel)
{
    if (Icu_MockIsValid(Channel) != FALSE)
    {
        Icu_Mock[Channel].Armed = FALSE;
    }
}

void Icu_Hw_EnableNotification(Icu_ChannelType Channel, boolean Enable)
{
    if (Icu_MockIsValid(Channel) != FALSE)
    {
        Icu_Mock[Channel].NotificationEnabled = Enable;
    }
}

void Icu_Hw_DeInitChannel(Icu_ChannelType Channel)
{
    if (Icu_MockIsValid(Channel) != FALSE)
    {
        Icu_Mock[Channel].Armed               = FALSE;
        Icu_Mock[Channel].NotificationEnabled = FALSE;
        Icu_Mock[Channel].Flag                = FALSE;
        Icu_Mock[Channel].Counter             = 0U;
    }
}

boolean Icu_Hw_IsFlagSet(Icu_ChannelType Channel)
{
    return (Icu_MockIsValid(Channel) != FALSE) ? Icu_Mock[Channel].Flag : FALSE;
}

void Icu_Hw_ClearFlag(Icu_ChannelType Channel)
{
    if (Icu_MockIsValid(Channel) != FALSE)
    {
        Icu_Mock[Channel].Flag = FALSE;
    }
}

Icu_ValueType Icu_Hw_GetCaptureValue(Icu_ChannelType Channel)
{
    return (Icu_MockIsValid(Channel) != FALSE) ? Icu_Mock[Channel].CaptureValue : 0U;
}

uint32 Icu_Hw_GetCounter(Icu_ChannelType Channel)
{
    return (Icu_MockIsValid(Channel) != FALSE) ? Icu_Mock[Channel].Counter : 0U;
}

void Icu_Hw_ResetCounter(Icu_ChannelType Channel)
{
    if (Icu_MockIsValid(Channel) != FALSE)
    {
        Icu_Mock[Channel].Counter = 0U;
    }
}

uint8 Icu_Hw_GetInputLevel(Icu_ChannelType Channel)
{
    return (Icu_MockIsValid(Channel) != FALSE) ? Icu_Mock[Channel].InputLevel : 0U;
}

uint32 Icu_Hw_GetTimeBase(void)
{
    return Icu_MockTimeBase;
}

/*--------------------------------------------------------------------------------------------------
 * Test control / observation
 *------------------------------------------------------------------------------------------------*/
void Icu_Hw_MockSetCaptureValue(Icu_ChannelType Channel, Icu_ValueType Value)
{
    if (Icu_MockIsValid(Channel) != FALSE)
    {
        Icu_Mock[Channel].CaptureValue = Value;
    }
}

void Icu_Hw_MockSetFlag(Icu_ChannelType Channel, boolean Set)
{
    if (Icu_MockIsValid(Channel) != FALSE)
    {
        Icu_Mock[Channel].Flag = Set;
    }
}

void Icu_Hw_MockSetInputLevel(Icu_ChannelType Channel, uint8 Level)
{
    if (Icu_MockIsValid(Channel) != FALSE)
    {
        Icu_Mock[Channel].InputLevel = Level;
    }
}

void Icu_Hw_MockSetCounter(Icu_ChannelType Channel, uint32 Value)
{
    if (Icu_MockIsValid(Channel) != FALSE)
    {
        Icu_Mock[Channel].Counter = Value;
    }
}

uint32 Icu_Hw_MockGetCounter(Icu_ChannelType Channel)
{
    return Icu_Hw_GetCounter(Channel);
}

void Icu_Hw_MockSetTimeBase(uint32 Value)
{
    Icu_MockTimeBase = Value;
}

uint8 Icu_Hw_MockGetMeasurementMode(Icu_ChannelType Channel)
{
    return (Icu_MockIsValid(Channel) != FALSE) ? Icu_Mock[Channel].MeasurementMode : 0xFFU;
}

Icu_ActivationType Icu_Hw_MockGetActivation(Icu_ChannelType Channel)
{
    return (Icu_MockIsValid(Channel) != FALSE) ? Icu_Mock[Channel].Activation : ICU_FALLING_EDGE;
}

uint32 Icu_Hw_MockGetPrescaler(Icu_ChannelType Channel)
{
    return (Icu_MockIsValid(Channel) != FALSE) ? Icu_Mock[Channel].Prescaler : 0U;
}

boolean Icu_Hw_MockIsArmed(Icu_ChannelType Channel)
{
    return (Icu_MockIsValid(Channel) != FALSE) ? Icu_Mock[Channel].Armed : FALSE;
}

boolean Icu_Hw_MockIsNotificationEnabled(Icu_ChannelType Channel)
{
    return (Icu_MockIsValid(Channel) != FALSE) ? Icu_Mock[Channel].NotificationEnabled : FALSE;
}

uint32 Icu_Hw_MockGetConfigureCount(Icu_ChannelType Channel)
{
    return (Icu_MockIsValid(Channel) != FALSE) ? Icu_Mock[Channel].ConfigureCount : 0U;
}

uint32 Icu_Hw_MockGetStartCount(Icu_ChannelType Channel)
{
    return (Icu_MockIsValid(Channel) != FALSE) ? Icu_Mock[Channel].StartCount : 0U;
}

uint32 Icu_Hw_MockGetInitCount(void)
{
    return Icu_MockInitCount;
}
