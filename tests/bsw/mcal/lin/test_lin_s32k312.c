/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Lin S32K312 provider tests (capability refusal)
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "Lin.h"
#include "Lin_Cfg.h"
#include "Lin_Hw.h"

/* No vendor LIN driver is bound on S32K312, so the provider must claim
 * nothing and the generic driver must refuse to initialize. */

static uint8 Lin_TestDetErrorId;
static uint32 Lin_TestDetCallCount;

static void Lin_TestDetReset(void)
{
    Lin_TestDetErrorId = 0xFFU;
    Lin_TestDetCallCount = 0U;
}

Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId)
{
    (void)ModuleId;
    (void)InstanceId;
    (void)ApiId;

    Lin_TestDetErrorId = ErrorId;
    Lin_TestDetCallCount++;

    return E_OK;
}

static Lin_ChannelConfigType Lin_TestChannelConfigs[LIN_MAX_CHANNELS];
static Lin_ConfigType Lin_TestConfig;
static uint8 Lin_TestSdu[LIN_MAX_FRAME_LENGTH];

void setUp(void)
{
    Lin_DeInit();
    Lin_TestDetReset();
}

void tearDown(void)
{
}

static void test_LinS32K312_Capabilities_ShouldClaimNothing(void)
{
    const Lin_Hw_CapabilitiesType* capabilities = Lin_Hw_GetCapabilities();

    TEST_ASSERT_NOT_NULL(capabilities);
    TEST_ASSERT_FALSE(capabilities->SupportsChannelInit);
    TEST_ASSERT_FALSE(capabilities->SupportsFrameTransmission);
    TEST_ASSERT_FALSE(capabilities->SupportsWakeup);
    TEST_ASSERT_FALSE(capabilities->SupportsSleep);
    TEST_ASSERT_FALSE(capabilities->SupportsWakeupDetection);
}

static void test_LinS32K312_BackendOperations_ShouldFail(void)
{
    Lin_PduType pdu;

    pdu.Pid = 0x2AU;
    pdu.FrameType = LIN_FRAMETYPE_UNCONDITIONAL;
    pdu.FrameResponse = LIN_MASTER_RESPONSE;
    pdu.Length = 2U;
    pdu.ChecksumType = LIN_ENHANCED_CS;
    pdu.SduPtr = Lin_TestSdu;

    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_Hw_Init(&Lin_TestConfig));
    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_Hw_SendFrame(0U, &pdu));
    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_Hw_SendResponse(0U, &pdu));
    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_Hw_DisableResponse(0U));
    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_Hw_WakeUp(0U));
    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_Hw_CheckWakeup(0U));
    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_Hw_GoToSleep(0U));
    TEST_ASSERT_EQUAL(E_NOT_OK, Lin_Hw_DeInit());
}

static void test_LinS32K312_GenericInit_ShouldReportHardwareUnavailable(void)
{
    uint8 channel;

    for (channel = 0U; channel < LIN_MAX_CHANNELS; channel++)
    {
        Lin_TestChannelConfigs[channel].LinChannelBaudRate = LIN_BAUDRATE_19200;
        Lin_TestChannelConfigs[channel].LinChannelId = channel;
        Lin_TestChannelConfigs[channel].LinChannelWakeupSupport = TRUE;
        Lin_TestChannelConfigs[channel].LinChannelSleepMode = 0U;
    }

    Lin_TestConfig.ChannelConfigPtr = Lin_TestChannelConfigs;
    Lin_TestConfig.NumChannels = LIN_MAX_CHANNELS;
    Lin_TestConfig.DevErrorDetect = TRUE;
    Lin_TestConfig.VersionInfoApi = TRUE;

    Lin_Init(&Lin_TestConfig);

    TEST_ASSERT_EQUAL_UINT32(1U, Lin_TestDetCallCount);
    TEST_ASSERT_EQUAL_UINT8(LIN_E_HW_UNAVAILABLE, Lin_TestDetErrorId);

    /* Module stays uninitialised: every API reports LIN_E_UNINIT. */
    Lin_TestDetReset();
    TEST_ASSERT_EQUAL(LIN_NOT_OK, Lin_GetStatus(0U, NULL_PTR));
    TEST_ASSERT_EQUAL_UINT8(LIN_E_UNINIT, Lin_TestDetErrorId);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_LinS32K312_Capabilities_ShouldClaimNothing);
    RUN_TEST(test_LinS32K312_BackendOperations_ShouldFail);
    RUN_TEST(test_LinS32K312_GenericInit_ShouldReportHardwareUnavailable);
    return UNITY_END();
}
