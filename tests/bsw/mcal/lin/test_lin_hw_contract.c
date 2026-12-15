/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Lin hardware-backend contract tests (mock provider)
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "Lin.h"
#include "Lin_Cfg.h"
#include "Lin_Hw_Mock.h"

#define LIN_TEST_CHANNEL        (0U)
#define LIN_TEST_INSTANCE_ID    (0x00U)

/* DET recorder: the Lin driver reports through Det_ReportError, and the
 * shared mock_det.h cannot be combined with Det.h in one translation unit. */
static uint16 Lin_TestDetModuleId;
static uint8 Lin_TestDetInstanceId;
static uint8 Lin_TestDetApiId;
static uint8 Lin_TestDetErrorId;
static uint32 Lin_TestDetCallCount;

static void Lin_TestDetReset(void)
{
    Lin_TestDetModuleId = 0xFFFFU;
    Lin_TestDetInstanceId = 0xFFU;
    Lin_TestDetApiId = 0xFFU;
    Lin_TestDetErrorId = 0xFFU;
    Lin_TestDetCallCount = 0U;
}

Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId)
{
    Lin_TestDetModuleId = ModuleId;
    Lin_TestDetInstanceId = InstanceId;
    Lin_TestDetApiId = ApiId;
    Lin_TestDetErrorId = ErrorId;
    Lin_TestDetCallCount++;

    return E_OK;
}

static Lin_ChannelConfigType Lin_TestChannelConfigs[LIN_MAX_CHANNELS];
static Lin_ConfigType Lin_TestConfig;

static uint8 Lin_TestSdu[LIN_MAX_FRAME_LENGTH] = { 1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U };

static void Lin_TestAssertDet(uint8 ApiId, uint8 ErrorId)
{
    TEST_ASSERT_EQUAL_UINT32(1U, Lin_TestDetCallCount);
    TEST_ASSERT_EQUAL_UINT(LIN_MODULE_ID, Lin_TestDetModuleId);
    TEST_ASSERT_EQUAL_UINT8(LIN_TEST_INSTANCE_ID, Lin_TestDetInstanceId);
    TEST_ASSERT_EQUAL_UINT8(ApiId, Lin_TestDetApiId);
    TEST_ASSERT_EQUAL_UINT8(ErrorId, Lin_TestDetErrorId);
}

static void Lin_TestSetupConfig(uint8 NumChannels)
{
    uint8 i;

    for (i = 0U; i < LIN_MAX_CHANNELS; i++)
    {
        Lin_TestChannelConfigs[i].LinChannelBaudRate = LIN_BAUDRATE_19200;
        Lin_TestChannelConfigs[i].LinChannelId = i;
        Lin_TestChannelConfigs[i].LinChannelWakeupSupport = TRUE;
        Lin_TestChannelConfigs[i].LinChannelSleepMode = 0U;
    }

    Lin_TestConfig.ChannelConfigPtr = Lin_TestChannelConfigs;
    Lin_TestConfig.NumChannels = NumChannels;
    Lin_TestConfig.DevErrorDetect = TRUE;
    Lin_TestConfig.VersionInfoApi = TRUE;
}

static void Lin_TestSetupPdu(Lin_PduType* PduPtr, Lin_FrameResponseType ResponseType, uint8 Length)
{
    PduPtr->Pid = 0x2AU;
    PduPtr->FrameType = LIN_FRAMETYPE_UNCONDITIONAL;
    PduPtr->FrameResponse = ResponseType;
    PduPtr->Length = Length;
    PduPtr->ChecksumType = LIN_ENHANCED_CS;
    PduPtr->SduPtr = Lin_TestSdu;
}

/** Init the module with both channels configured. */
static void Lin_TestModuleInit(void)
{
    Lin_TestSetupConfig(LIN_MAX_CHANNELS);
    Lin_Init(&Lin_TestConfig);
    Lin_TestDetReset();
}

void setUp(void)
{
    Lin_DeInit();
    Lin_Hw_MockReset();
    Lin_TestDetReset();
}

void tearDown(void)
{
}

static void test_Lin_Init_NullConfig_ShouldReportDetAndStayUninit(void)
{
    Lin_Init(NULL_PTR);

    Lin_TestAssertDet(LIN_INIT_SID, LIN_E_INVALID_POINTER);
    TEST_ASSERT_EQUAL(LIN_NOT_OK, Lin_GetStatus(LIN_TEST_CHANNEL, NULL_PTR));
}

static void test_Lin_Init_WithoutChannelInitCapability_ShouldFailExplicitly(void)
{
    Lin_Hw_MockSetCapabilities(FALSE, TRUE, TRUE, TRUE, TRUE);

    Lin_TestSetupConfig(LIN_MAX_CHANNELS);
    Lin_Init(&Lin_TestConfig);

    Lin_TestAssertDet(LIN_INIT_SID, LIN_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL_UINT32(0U, Lin_Hw_MockGetInitCount());

    /* Nothing may pretend to work once initialization was rejected. */
    Lin_TestDetReset();
    TEST_ASSERT_EQUAL(LIN_NOT_OK, Lin_GetStatus(LIN_TEST_CHANNEL, NULL_PTR));
    Lin_TestAssertDet(LIN_GETSTATUS_SID, LIN_E_UNINIT);
}

static void test_Lin_Init_BackendFailure_ShouldKeepModuleUninit(void)
{
    uint8 sdu[2U] = { 0x11U, 0x22U };
    Lin_PduType pdu;

    Lin_TestSetupPdu(&pdu, LIN_MASTER_RESPONSE, 2U);
    pdu.SduPtr = sdu;

    Lin_Hw_MockSetInitResult(E_NOT_OK);
    Lin_TestSetupConfig(LIN_MAX_CHANNELS);
    Lin_Init(&Lin_TestConfig);

    Lin_TestAssertDet(LIN_INIT_SID, LIN_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL_UINT32(1U, Lin_Hw_MockGetInitCount());

    Lin_TestDetReset();
    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_SendFrame(LIN_TEST_CHANNEL, &pdu));
    Lin_TestAssertDet(LIN_SENDFRAME_SID, LIN_E_UNINIT);
    TEST_ASSERT_EQUAL_UINT32(0U, Lin_Hw_MockGetFrameCount());
}

static void test_Lin_Init_Success_ShouldInitBackendChannels(void)
{
    Lin_TestModuleInit();

    TEST_ASSERT_EQUAL_UINT32(1U, Lin_Hw_MockGetInitCount());
    TEST_ASSERT_TRUE(Lin_Hw_MockIsChannelInitialized(LIN_TEST_CHANNEL));
    TEST_ASSERT_EQUAL(LIN_CH_SLEEP, Lin_GetStatus(LIN_TEST_CHANNEL, NULL_PTR));
    TEST_ASSERT_EQUAL_UINT32(0U, Lin_TestDetCallCount);
}

static void test_Lin_DeInit_ShouldReleaseBackend(void)
{
    Lin_TestModuleInit();

    Lin_DeInit();

    TEST_ASSERT_EQUAL_UINT32(1U, Lin_Hw_MockGetDeInitCount());
    TEST_ASSERT_FALSE(Lin_Hw_MockIsChannelInitialized(LIN_TEST_CHANNEL));
}

static void test_Lin_SendFrame_WithoutTransmissionCapability_ShouldFailExplicitly(void)
{
    Lin_PduType pdu;

    Lin_TestSetupPdu(&pdu, LIN_MASTER_RESPONSE, LIN_MAX_FRAME_LENGTH);
    Lin_TestModuleInit();
    Lin_Hw_MockSetCapabilities(TRUE, FALSE, TRUE, TRUE, TRUE);

    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_SendFrame(LIN_TEST_CHANNEL, &pdu));

    Lin_TestAssertDet(LIN_SENDFRAME_SID, LIN_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL_UINT32(0U, Lin_Hw_MockGetFrameCount());
    /* A frame that was never handed to the controller must not look busy. */
    TEST_ASSERT_EQUAL(LIN_CH_SLEEP, Lin_GetStatus(LIN_TEST_CHANNEL, NULL_PTR));
}

static void test_Lin_SendFrame_BackendFailure_ShouldNotReportBusy(void)
{
    Lin_PduType pdu;

    Lin_TestSetupPdu(&pdu, LIN_MASTER_RESPONSE, LIN_MAX_FRAME_LENGTH);
    Lin_TestModuleInit();
    Lin_Hw_MockSetSendResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_SendFrame(LIN_TEST_CHANNEL, &pdu));

    Lin_TestAssertDet(LIN_SENDFRAME_SID, LIN_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL_UINT32(1U, Lin_Hw_MockGetFrameCount());
    TEST_ASSERT_EQUAL(LIN_CH_SLEEP, Lin_GetStatus(LIN_TEST_CHANNEL, NULL_PTR));
}

static void test_Lin_SendFrame_Success_ShouldReachBackendAndSetBusy(void)
{
    Lin_PduType pdu;

    Lin_TestSetupPdu(&pdu, LIN_MASTER_RESPONSE, LIN_MAX_FRAME_LENGTH);
    Lin_TestModuleInit();

    TEST_ASSERT_EQUAL(E_OK, Lin_SendFrame(LIN_TEST_CHANNEL, &pdu));

    TEST_ASSERT_EQUAL(LIN_TX_BUSY, Lin_GetStatus(LIN_TEST_CHANNEL, NULL_PTR));
    TEST_ASSERT_EQUAL_UINT32(1U, Lin_Hw_MockGetFrameCount());
    TEST_ASSERT_EQUAL_UINT8(LIN_TEST_CHANNEL, Lin_Hw_MockGetLastChannel());
    TEST_ASSERT_EQUAL_UINT8(pdu.Pid, Lin_Hw_MockGetLastPid());
    TEST_ASSERT_EQUAL_UINT8(LIN_MAX_FRAME_LENGTH, Lin_Hw_MockGetLastLength());
    TEST_ASSERT_FALSE(Lin_Hw_MockIsChannelBusy((Lin_ChannelType)(LIN_TEST_CHANNEL + 1U)));
}

static void test_Lin_SendResponse_ShouldReachBackend(void)
{
    Lin_PduType pdu;

    Lin_TestSetupPdu(&pdu, LIN_SLAVE_RESPONSE, 2U);
    Lin_TestModuleInit();

    TEST_ASSERT_EQUAL(E_OK, Lin_SendResponse(LIN_TEST_CHANNEL, &pdu));
    TEST_ASSERT_EQUAL_UINT32(1U, Lin_Hw_MockGetResponseCount());
}

static void test_Lin_SendResponse_WithoutCapability_ShouldFailExplicitly(void)
{
    Lin_PduType pdu;

    Lin_TestSetupPdu(&pdu, LIN_SLAVE_RESPONSE, 2U);
    Lin_TestModuleInit();
    Lin_Hw_MockSetCapabilities(TRUE, FALSE, TRUE, TRUE, TRUE);

    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_SendResponse(LIN_TEST_CHANNEL, &pdu));
    Lin_TestAssertDet(LIN_SENDRESPONSE_SID, LIN_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL_UINT32(0U, Lin_Hw_MockGetResponseCount());
}

static void test_Lin_DisableResponse_ShouldReachBackend(void)
{
    Lin_TestModuleInit();

    TEST_ASSERT_EQUAL(E_OK, Lin_DisableResponse(LIN_TEST_CHANNEL));
    TEST_ASSERT_EQUAL_UINT32(1U, Lin_Hw_MockGetDisableResponseCount());
}

static void test_Lin_WakeUp_WithoutCapability_ShouldFailExplicitly(void)
{
    Lin_TestModuleInit();
    Lin_Hw_MockSetCapabilities(TRUE, TRUE, FALSE, TRUE, TRUE);

    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_WakeUp(LIN_TEST_CHANNEL));

    Lin_TestAssertDet(LIN_WAKEUP_SID, LIN_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL_UINT32(0U, Lin_Hw_MockGetWakeupCount());
    TEST_ASSERT_EQUAL(LIN_CH_SLEEP, Lin_GetStatus(LIN_TEST_CHANNEL, NULL_PTR));
}

static void test_Lin_WakeUp_BackendFailure_ShouldNotReportOperational(void)
{
    Lin_TestModuleInit();
    Lin_Hw_MockSetWakeupResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_WakeUp(LIN_TEST_CHANNEL));

    TEST_ASSERT_EQUAL_UINT32(1U, Lin_Hw_MockGetWakeupCount());
    TEST_ASSERT_EQUAL(LIN_CH_SLEEP, Lin_GetStatus(LIN_TEST_CHANNEL, NULL_PTR));
}

static void test_Lin_WakeUp_Success_ShouldSetOperational(void)
{
    Lin_TestModuleInit();

    TEST_ASSERT_EQUAL(E_OK, Lin_WakeUp(LIN_TEST_CHANNEL));
    TEST_ASSERT_EQUAL(LIN_OPERATIONAL, Lin_GetStatus(LIN_TEST_CHANNEL, NULL_PTR));
    TEST_ASSERT_EQUAL_UINT32(1U, Lin_Hw_MockGetWakeupCount());
}

static void test_Lin_GoToSleep_WithoutCapability_ShouldFailExplicitly(void)
{
    Lin_TestModuleInit();
    Lin_Hw_MockSetCapabilities(TRUE, TRUE, TRUE, FALSE, TRUE);

    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_GoToSleep(LIN_TEST_CHANNEL));

    Lin_TestAssertDet(LIN_GOTOSLEEP_SID, LIN_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL_UINT32(0U, Lin_Hw_MockGetSleepCount());
}

static void test_Lin_GoToSleep_BackendFailure_ShouldNotReportSleep(void)
{
    Lin_TestModuleInit();
    TEST_ASSERT_EQUAL(E_OK, Lin_WakeUp(LIN_TEST_CHANNEL));
    Lin_Hw_MockSetSleepResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_GoToSleep(LIN_TEST_CHANNEL));
    TEST_ASSERT_EQUAL(LIN_OPERATIONAL, Lin_GetStatus(LIN_TEST_CHANNEL, NULL_PTR));
}

static void test_Lin_GoToSleep_Success_ShouldSetSleep(void)
{
    Lin_TestModuleInit();
    TEST_ASSERT_EQUAL(E_OK, Lin_WakeUp(LIN_TEST_CHANNEL));

    TEST_ASSERT_EQUAL(E_OK, Lin_GoToSleep(LIN_TEST_CHANNEL));
    TEST_ASSERT_EQUAL(LIN_CH_SLEEP, Lin_GetStatus(LIN_TEST_CHANNEL, NULL_PTR));
    TEST_ASSERT_EQUAL_UINT32(1U, Lin_Hw_MockGetSleepCount());
}

static void test_Lin_CheckWakeup_WithoutCapability_ShouldFailExplicitly(void)
{
    Lin_TestModuleInit();
    Lin_Hw_MockSetCapabilities(TRUE, TRUE, TRUE, TRUE, FALSE);

    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_CheckWakeup(LIN_TEST_CHANNEL));

    Lin_TestAssertDet(LIN_CHECKWAKEUP_SID, LIN_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL_UINT32(0U, Lin_Hw_MockGetCheckWakeupCount());
}

static void test_Lin_CheckWakeup_ShouldReturnBackendResult(void)
{
    Lin_TestModuleInit();

    TEST_ASSERT_EQUAL(E_OK, Lin_CheckWakeup(LIN_TEST_CHANNEL));
    TEST_ASSERT_EQUAL_UINT32(1U, Lin_Hw_MockGetCheckWakeupCount());

    Lin_Hw_MockSetWakeupDetectionResult(E_NOT_OK);
    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_CheckWakeup(LIN_TEST_CHANNEL));
}

static void test_Lin_WakeUpInternal_ShouldNotTouchBackend(void)
{
    Lin_TestModuleInit();

    /* Internal wake-up is a local state transition: no bus traffic. */
    TEST_ASSERT_EQUAL(E_OK, Lin_WakeUpInternal(LIN_TEST_CHANNEL));
    TEST_ASSERT_EQUAL(LIN_OPERATIONAL, Lin_GetStatus(LIN_TEST_CHANNEL, NULL_PTR));
    TEST_ASSERT_EQUAL_UINT32(0U, Lin_Hw_MockGetWakeupCount());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_Lin_Init_NullConfig_ShouldReportDetAndStayUninit);
    RUN_TEST(test_Lin_Init_WithoutChannelInitCapability_ShouldFailExplicitly);
    RUN_TEST(test_Lin_Init_BackendFailure_ShouldKeepModuleUninit);
    RUN_TEST(test_Lin_Init_Success_ShouldInitBackendChannels);
    RUN_TEST(test_Lin_DeInit_ShouldReleaseBackend);
    RUN_TEST(test_Lin_SendFrame_WithoutTransmissionCapability_ShouldFailExplicitly);
    RUN_TEST(test_Lin_SendFrame_BackendFailure_ShouldNotReportBusy);
    RUN_TEST(test_Lin_SendFrame_Success_ShouldReachBackendAndSetBusy);
    RUN_TEST(test_Lin_SendResponse_ShouldReachBackend);
    RUN_TEST(test_Lin_SendResponse_WithoutCapability_ShouldFailExplicitly);
    RUN_TEST(test_Lin_DisableResponse_ShouldReachBackend);
    RUN_TEST(test_Lin_WakeUp_WithoutCapability_ShouldFailExplicitly);
    RUN_TEST(test_Lin_WakeUp_BackendFailure_ShouldNotReportOperational);
    RUN_TEST(test_Lin_WakeUp_Success_ShouldSetOperational);
    RUN_TEST(test_Lin_GoToSleep_WithoutCapability_ShouldFailExplicitly);
    RUN_TEST(test_Lin_GoToSleep_BackendFailure_ShouldNotReportSleep);
    RUN_TEST(test_Lin_GoToSleep_Success_ShouldSetSleep);
    RUN_TEST(test_Lin_CheckWakeup_WithoutCapability_ShouldFailExplicitly);
    RUN_TEST(test_Lin_CheckWakeup_ShouldReturnBackendResult);
    RUN_TEST(test_Lin_WakeUpInternal_ShouldNotTouchBackend);
    return UNITY_END();
}
