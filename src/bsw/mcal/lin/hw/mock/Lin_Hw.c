/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Lin in-memory backend
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "Lin_Hw.h"
#include "Lin_Hw_Mock.h"
#include "Lin_Cfg.h"

/* Defaults are valid so a host test that never calls Lin_Hw_MockReset() still
 * gets a working provider (same rule as the Eth/RamTst mock backends). */
static Lin_Hw_CapabilitiesType Lin_Hw_MockCapabilities =
{
    TRUE,
    TRUE,
    TRUE,
    TRUE,
    TRUE
};

static boolean Lin_Hw_MockInitialized[LIN_MAX_CHANNELS];
static boolean Lin_Hw_MockBusy[LIN_MAX_CHANNELS];

static Std_ReturnType Lin_Hw_MockInitResult = E_OK;
static Std_ReturnType Lin_Hw_MockSendResult = E_OK;
static Std_ReturnType Lin_Hw_MockWakeupResult = E_OK;
static Std_ReturnType Lin_Hw_MockSleepResult = E_OK;
static Std_ReturnType Lin_Hw_MockWakeupDetectionResult = E_OK;

static uint32 Lin_Hw_MockInitCount;
static uint32 Lin_Hw_MockDeInitCount;
static uint32 Lin_Hw_MockFrameCount;
static uint32 Lin_Hw_MockResponseCount;
static uint32 Lin_Hw_MockDisableResponseCount;
static uint32 Lin_Hw_MockWakeupCount;
static uint32 Lin_Hw_MockSleepCount;
static uint32 Lin_Hw_MockCheckWakeupCount;

static Lin_ChannelType Lin_Hw_MockLastChannel;
static uint8 Lin_Hw_MockLastPid;
static uint8 Lin_Hw_MockLastLength;

static boolean Lin_Hw_MockChannelValid(Lin_ChannelType Channel)
{
    return (Channel < LIN_MAX_CHANNELS) ? TRUE : FALSE;
}

/** Records the frame that reached the bus. */
static void Lin_Hw_MockRecordPdu(Lin_ChannelType Channel, const Lin_PduType* PduInfoPtr)
{
    Lin_Hw_MockLastChannel = Channel;

    if (PduInfoPtr != NULL_PTR)
    {
        Lin_Hw_MockLastPid = PduInfoPtr->Pid;
        Lin_Hw_MockLastLength = PduInfoPtr->Length;
    }
}

void Lin_Hw_MockReset(void)
{
    uint8 channel;

    Lin_Hw_MockCapabilities.SupportsChannelInit = TRUE;
    Lin_Hw_MockCapabilities.SupportsFrameTransmission = TRUE;
    Lin_Hw_MockCapabilities.SupportsWakeup = TRUE;
    Lin_Hw_MockCapabilities.SupportsSleep = TRUE;
    Lin_Hw_MockCapabilities.SupportsWakeupDetection = TRUE;

    Lin_Hw_MockInitResult = E_OK;
    Lin_Hw_MockSendResult = E_OK;
    Lin_Hw_MockWakeupResult = E_OK;
    Lin_Hw_MockSleepResult = E_OK;
    Lin_Hw_MockWakeupDetectionResult = E_OK;

    Lin_Hw_MockInitCount = 0U;
    Lin_Hw_MockDeInitCount = 0U;
    Lin_Hw_MockFrameCount = 0U;
    Lin_Hw_MockResponseCount = 0U;
    Lin_Hw_MockDisableResponseCount = 0U;
    Lin_Hw_MockWakeupCount = 0U;
    Lin_Hw_MockSleepCount = 0U;
    Lin_Hw_MockCheckWakeupCount = 0U;

    Lin_Hw_MockLastChannel = 0U;
    Lin_Hw_MockLastPid = 0U;
    Lin_Hw_MockLastLength = 0U;

    for (channel = 0U; channel < LIN_MAX_CHANNELS; channel++)
    {
        Lin_Hw_MockInitialized[channel] = FALSE;
        Lin_Hw_MockBusy[channel] = FALSE;
    }
}

const Lin_Hw_CapabilitiesType* Lin_Hw_GetCapabilities(void)
{
    return &Lin_Hw_MockCapabilities;
}

Std_ReturnType Lin_Hw_Init(const Lin_ConfigType* ConfigPtr)
{
    uint8 channel;

    if (ConfigPtr == NULL_PTR)
    {
        return E_NOT_OK;
    }

    Lin_Hw_MockInitCount++;
    if (Lin_Hw_MockInitResult != E_OK)
    {
        return Lin_Hw_MockInitResult;
    }

    for (channel = 0U; channel < LIN_MAX_CHANNELS; channel++)
    {
        Lin_Hw_MockInitialized[channel] = (channel < ConfigPtr->NumChannels) ? TRUE : FALSE;
    }

    return E_OK;
}

Std_ReturnType Lin_Hw_DeInit(void)
{
    uint8 channel;

    Lin_Hw_MockDeInitCount++;

    for (channel = 0U; channel < LIN_MAX_CHANNELS; channel++)
    {
        Lin_Hw_MockInitialized[channel] = FALSE;
        Lin_Hw_MockBusy[channel] = FALSE;
    }

    return E_OK;
}

Std_ReturnType Lin_Hw_SendFrame(Lin_ChannelType Channel, const Lin_PduType* PduInfoPtr)
{
    if ((Lin_Hw_MockChannelValid(Channel) == FALSE) || (PduInfoPtr == NULL_PTR))
    {
        return E_NOT_OK;
    }

    Lin_Hw_MockFrameCount++;
    if (Lin_Hw_MockSendResult != E_OK)
    {
        return Lin_Hw_MockSendResult;
    }

    Lin_Hw_MockRecordPdu(Channel, PduInfoPtr);
    Lin_Hw_MockBusy[Channel] = TRUE;

    return E_OK;
}

Std_ReturnType Lin_Hw_SendResponse(Lin_ChannelType Channel, const Lin_PduType* PduInfoPtr)
{
    if ((Lin_Hw_MockChannelValid(Channel) == FALSE) || (PduInfoPtr == NULL_PTR))
    {
        return E_NOT_OK;
    }

    Lin_Hw_MockResponseCount++;
    if (Lin_Hw_MockSendResult != E_OK)
    {
        return Lin_Hw_MockSendResult;
    }

    Lin_Hw_MockRecordPdu(Channel, PduInfoPtr);

    return E_OK;
}

Std_ReturnType Lin_Hw_DisableResponse(Lin_ChannelType Channel)
{
    if (Lin_Hw_MockChannelValid(Channel) == FALSE)
    {
        return E_NOT_OK;
    }

    Lin_Hw_MockDisableResponseCount++;

    return E_OK;
}

Std_ReturnType Lin_Hw_WakeUp(Lin_ChannelType Channel)
{
    if (Lin_Hw_MockChannelValid(Channel) == FALSE)
    {
        return E_NOT_OK;
    }

    Lin_Hw_MockWakeupCount++;
    if (Lin_Hw_MockWakeupResult != E_OK)
    {
        return Lin_Hw_MockWakeupResult;
    }

    Lin_Hw_MockBusy[Channel] = FALSE;
    Lin_Hw_MockLastChannel = Channel;

    return E_OK;
}

Std_ReturnType Lin_Hw_CheckWakeup(Lin_ChannelType Channel)
{
    if (Lin_Hw_MockChannelValid(Channel) == FALSE)
    {
        return E_NOT_OK;
    }

    Lin_Hw_MockCheckWakeupCount++;

    return Lin_Hw_MockWakeupDetectionResult;
}

Std_ReturnType Lin_Hw_GoToSleep(Lin_ChannelType Channel)
{
    if (Lin_Hw_MockChannelValid(Channel) == FALSE)
    {
        return E_NOT_OK;
    }

    Lin_Hw_MockSleepCount++;
    if (Lin_Hw_MockSleepResult != E_OK)
    {
        return Lin_Hw_MockSleepResult;
    }

    Lin_Hw_MockBusy[Channel] = FALSE;
    Lin_Hw_MockLastChannel = Channel;

    return E_OK;
}

void Lin_Hw_MockSetCapabilities(boolean SupportsChannelInit, boolean SupportsFrameTransmission,
                                boolean SupportsWakeup, boolean SupportsSleep,
                                boolean SupportsWakeupDetection)
{
    Lin_Hw_MockCapabilities.SupportsChannelInit = SupportsChannelInit;
    Lin_Hw_MockCapabilities.SupportsFrameTransmission = SupportsFrameTransmission;
    Lin_Hw_MockCapabilities.SupportsWakeup = SupportsWakeup;
    Lin_Hw_MockCapabilities.SupportsSleep = SupportsSleep;
    Lin_Hw_MockCapabilities.SupportsWakeupDetection = SupportsWakeupDetection;
}

void Lin_Hw_MockSetInitResult(Std_ReturnType Result)
{
    Lin_Hw_MockInitResult = Result;
}

void Lin_Hw_MockSetSendResult(Std_ReturnType Result)
{
    Lin_Hw_MockSendResult = Result;
}

void Lin_Hw_MockSetWakeupResult(Std_ReturnType Result)
{
    Lin_Hw_MockWakeupResult = Result;
}

void Lin_Hw_MockSetSleepResult(Std_ReturnType Result)
{
    Lin_Hw_MockSleepResult = Result;
}

void Lin_Hw_MockSetWakeupDetectionResult(Std_ReturnType Result)
{
    Lin_Hw_MockWakeupDetectionResult = Result;
}

void Lin_Hw_MockSetChannelBusy(Lin_ChannelType Channel, boolean Busy)
{
    if (Lin_Hw_MockChannelValid(Channel) == FALSE)
    {
        return;
    }

    Lin_Hw_MockBusy[Channel] = Busy;
}

boolean Lin_Hw_MockIsChannelInitialized(Lin_ChannelType Channel)
{
    if (Lin_Hw_MockChannelValid(Channel) == FALSE)
    {
        return FALSE;
    }
    return Lin_Hw_MockInitialized[Channel];
}

boolean Lin_Hw_MockIsChannelBusy(Lin_ChannelType Channel)
{
    if (Lin_Hw_MockChannelValid(Channel) == FALSE)
    {
        return FALSE;
    }
    return Lin_Hw_MockBusy[Channel];
}

uint32 Lin_Hw_MockGetInitCount(void)
{
    return Lin_Hw_MockInitCount;
}

uint32 Lin_Hw_MockGetDeInitCount(void)
{
    return Lin_Hw_MockDeInitCount;
}

uint32 Lin_Hw_MockGetFrameCount(void)
{
    return Lin_Hw_MockFrameCount;
}

uint32 Lin_Hw_MockGetResponseCount(void)
{
    return Lin_Hw_MockResponseCount;
}

uint32 Lin_Hw_MockGetDisableResponseCount(void)
{
    return Lin_Hw_MockDisableResponseCount;
}

uint32 Lin_Hw_MockGetWakeupCount(void)
{
    return Lin_Hw_MockWakeupCount;
}

uint32 Lin_Hw_MockGetSleepCount(void)
{
    return Lin_Hw_MockSleepCount;
}

uint32 Lin_Hw_MockGetCheckWakeupCount(void)
{
    return Lin_Hw_MockCheckWakeupCount;
}

Lin_ChannelType Lin_Hw_MockGetLastChannel(void)
{
    return Lin_Hw_MockLastChannel;
}

uint8 Lin_Hw_MockGetLastPid(void)
{
    return Lin_Hw_MockLastPid;
}

uint8 Lin_Hw_MockGetLastLength(void)
{
    return Lin_Hw_MockLastLength;
}
