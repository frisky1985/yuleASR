/**
 * @file test_gpt.c
 * @brief Gpt hardware-backend contract tests.
 * @req SWS_Gpt
 *
 * The real src/Gpt.c is linked against hw/mock/Gpt_Hw.c. Every test drives the
 * generic driver through the Gpt_Hw.h contract; a new chip provider can reuse
 * this suite by replacing the mock with its own register model.
 */

#include "unity.h"

#include "Gpt.h"
#include "Gpt_Cfg.h"
#include "Gpt_Hw_Mock.h"
#include "mock_det.h"

/* Test seam exposed by Gpt.c when GPT_UNIT_TEST is defined. */
extern void Gpt_TestReset(void);

static Gpt_ChannelConfigType testChannels[GPT_NUM_CHANNELS];
static Gpt_ConfigType testConfig;

static void BuildTestConfig(void)
{
    uint8 i;

    for (i = 0U; i < (uint8)GPT_NUM_CHANNELS; i++) {
        testChannels[i].ChannelId = i;
        testChannels[i].BaseAddress = 0U; /* chip backend owns the mapping */
        testChannels[i].ChannelMode = GPT_CH_MODE_CONTINUOUS;
        testChannels[i].ClockPrescaler = GPT_CLOCK_PRESCALER_1;
        testChannels[i].MaxTickValue = 0xFFFFU;
        testChannels[i].ClockFrequency = 24000000U;
        testChannels[i].WakeupSupport = FALSE;
        testChannels[i].NotificationEnabled = FALSE;
        testChannels[i].NotificationFn = NULL_PTR;
    }

    testConfig.Channels = testChannels;
    testConfig.NumChannels = (uint8)GPT_NUM_CHANNELS;
    testConfig.DevErrorDetect = TRUE;
    testConfig.VersionInfoApi = TRUE;
    testConfig.WakeupFunctionalityApi = FALSE;
    testConfig.DeInitApi = TRUE;
    testConfig.TimeElapsedApi = TRUE;
    testConfig.TimeRemainingApi = TRUE;
    testConfig.EnableDisableNotificationApi = TRUE;
    testConfig.NotificationSupported = FALSE;
    testConfig.DefaultMode = GPT_MODE_NORMAL;
    testConfig.PredefTimer1usEnablingGrade = FALSE;
    testConfig.PredefTimer100us32bitEnable = FALSE;
}

void setUp(void)
{
    Gpt_TestReset();
    Gpt_Hw_MockReset();
    Det_Mock_Reset();
    BuildTestConfig();
}

void tearDown(void)
{
}

static void AssertNoDet(void)
{
    TEST_ASSERT_EQUAL_UINT32(0U, Det_MockData.CallCount);
}

/* --- Init ---------------------------------------------------------------- */

/** @req SWS_Gpt_00001 */
void test_Init_NullConfig_ReportsDetAndSkipsHwInit(void)
{
    Gpt_Init(NULL_PTR);
    TEST_ASSERT_EQUAL(GPT_E_PARAM_POINTER, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(0U, Gpt_Hw_MockGetInitCount());
}

/** @req SWS_Gpt_00001 */
void test_Init_ConfiguresEveryAvailableChannel(void)
{
    Gpt_Init(&testConfig);

    TEST_ASSERT_EQUAL_UINT32(1U, Gpt_Hw_MockGetInitCount());
    TEST_ASSERT_TRUE(Gpt_Hw_MockIsConfigured(0U));
    TEST_ASSERT_TRUE(Gpt_Hw_MockIsConfigured(3U));
    TEST_ASSERT_TRUE(Gpt_Hw_MockIsConfigured(7U));
    TEST_ASSERT_FALSE(Gpt_Hw_MockIsRunning(0U));
    AssertNoDet();
}

/** @req SWS_Gpt_00001 */
void test_Init_SecondCall_ReportsAlreadyInitialized(void)
{
    Gpt_Init(&testConfig);
    Gpt_Init(&testConfig);
    TEST_ASSERT_EQUAL(GPT_E_ALREADY_INITIALIZED, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(1U, Gpt_Hw_MockGetInitCount());
}

/** @req SWS_Gpt_00001 */
void test_Init_UnmappedChannel_IsSkippedSilently(void)
{
    Gpt_Hw_MockSetChannelAvailable(5U, FALSE);

    Gpt_Init(&testConfig);

    TEST_ASSERT_FALSE(Gpt_Hw_MockIsConfigured(5U));
    TEST_ASSERT_TRUE(Gpt_Hw_MockIsConfigured(4U));
    AssertNoDet();
}

/* --- DeInit -------------------------------------------------------------- */

/** @req SWS_Gpt_00002 */
void test_DeInit_BeforeInit_ReportsUninit(void)
{
    Gpt_DeInit();
    TEST_ASSERT_EQUAL(GPT_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Gpt_00002 */
void test_DeInit_ReleasesChannelsAndReturnsToUninitialized(void)
{
    Gpt_Init(&testConfig);
    Gpt_StartTimer(0U, 1000U);
    Gpt_StopTimer(0U);

    Gpt_DeInit();
    TEST_ASSERT_FALSE(Gpt_Hw_MockIsConfigured(0U));

    Det_Mock_Reset();
    Gpt_StopTimer(0U);
    TEST_ASSERT_EQUAL(GPT_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Gpt_00002 */
void test_DeInit_RunningChannel_RefusesAndKeepsDriverInitialized(void)
{
    Gpt_Init(&testConfig);
    Gpt_StartTimer(0U, 1000U);
    Det_Mock_Reset();

    Gpt_DeInit();
    AssertNoDet();
    TEST_ASSERT_TRUE(Gpt_Hw_MockIsRunning(0U));

    /* Still initialized: StopTimer must not report GPT_E_UNINIT. */
    Gpt_StopTimer(0U);
    AssertNoDet();
}

/* --- StartTimer ---------------------------------------------------------- */

/** @req SWS_Gpt_00005 */
void test_StartTimer_BeforeInit_ReportsUninit(void)
{
    Gpt_StartTimer(0U, 1000U);
    TEST_ASSERT_EQUAL(GPT_E_UNINIT, Det_MockData.ErrorId);
    TEST_ASSERT_FALSE(Gpt_Hw_MockIsRunning(0U));
}

/** @req SWS_Gpt_00005 */
void test_StartTimer_LoadsTargetAndStartsChannel(void)
{
    Gpt_Init(&testConfig);
    Gpt_StartTimer(0U, 1000U);

    TEST_ASSERT_TRUE(Gpt_Hw_MockIsRunning(0U));
    TEST_ASSERT_EQUAL_UINT32(1000U, Gpt_Hw_MockGetTarget(0U));
    TEST_ASSERT_FALSE(Gpt_Hw_MockIsNotificationEnabled(0U));
    AssertNoDet();
}

/** @req SWS_Gpt_00005 */
void test_StartTimer_NotificationEnabled_IsForwardedToBackend(void)
{
    testChannels[2].NotificationEnabled = TRUE;

    Gpt_Init(&testConfig);
    Gpt_StartTimer(2U, 500U);

    TEST_ASSERT_TRUE(Gpt_Hw_MockIsNotificationEnabled(2U));
    AssertNoDet();
}

/** @req SWS_Gpt_00005 */
void test_StartTimer_ChannelBusy_ReportsDet(void)
{
    Gpt_Init(&testConfig);
    Gpt_StartTimer(0U, 500U);
    Det_Mock_Reset();

    Gpt_StartTimer(0U, 600U);
    TEST_ASSERT_EQUAL(GPT_E_CHANNEL_BUSY, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(500U, Gpt_Hw_MockGetTarget(0U));
}

/** @req SWS_Gpt_00005 */
void test_StartTimer_InvalidChannel_ReportsParamChannel(void)
{
    Gpt_Init(&testConfig);
    Gpt_StartTimer((Gpt_ChannelType)200U, 1000U);
    TEST_ASSERT_EQUAL(GPT_E_PARAM_CHANNEL, Det_MockData.ErrorId);
}

/** @req SWS_Gpt_00005 */
void test_StartTimer_ZeroValue_ReportsParamValue(void)
{
    Gpt_Init(&testConfig);
    Gpt_StartTimer(0U, 0U);
    TEST_ASSERT_EQUAL(GPT_E_PARAM_VALUE, Det_MockData.ErrorId);
}

/** @req SWS_Gpt_00005 */
void test_StartTimer_ValueAboveMax_ReportsParamValue(void)
{
    Gpt_Init(&testConfig);
    Gpt_StartTimer(0U, 0x10000U);
    TEST_ASSERT_EQUAL(GPT_E_PARAM_VALUE, Det_MockData.ErrorId);
}

/** @req SWS_Gpt_00005 */
void test_StartTimer_UnmappedChannel_ReportsParamConfig(void)
{
    Gpt_Hw_MockSetChannelAvailable(0U, FALSE);

    Gpt_Init(&testConfig);
    Gpt_StartTimer(0U, 1000U);

    TEST_ASSERT_EQUAL(GPT_E_PARAM_CONFIG, Det_MockData.ErrorId);
    TEST_ASSERT_FALSE(Gpt_Hw_MockIsRunning(0U));
}

/* --- StopTimer ----------------------------------------------------------- */

/** @req SWS_Gpt_00006 */
void test_StopTimer_BeforeInit_ReportsUninit(void)
{
    Gpt_StopTimer(0U);
    TEST_ASSERT_EQUAL(GPT_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Gpt_00006 */
void test_StopTimer_StopsBackendChannel(void)
{
    Gpt_Init(&testConfig);
    Gpt_StartTimer(0U, 1000U);

    Gpt_StopTimer(0U);

    TEST_ASSERT_FALSE(Gpt_Hw_MockIsRunning(0U));
    AssertNoDet();
}

/** @req SWS_Gpt_00006 */
void test_StopTimer_InvalidChannel_ReportsParamChannel(void)
{
    Gpt_Init(&testConfig);
    Gpt_StopTimer((Gpt_ChannelType)200U);
    TEST_ASSERT_EQUAL(GPT_E_PARAM_CHANNEL, Det_MockData.ErrorId);
}

/* --- GetTimeElapsed ------------------------------------------------------ */

/** @req SWS_Gpt_00003 */
void test_GetTimeElapsed_BeforeInit_ReportsUninit(void)
{
    Gpt_GetTimeElapsed(0U);
    TEST_ASSERT_EQUAL(GPT_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Gpt_00003 */
void test_GetTimeElapsed_ReturnsBackendCounter(void)
{
    Gpt_Init(&testConfig);
    Gpt_StartTimer(0U, 1000U);
    Gpt_Hw_MockSetCounter(0U, 250U);

    TEST_ASSERT_EQUAL_UINT32(250U, Gpt_GetTimeElapsed(0U));
    AssertNoDet();
}

/** @req SWS_Gpt_00003 */
void test_GetTimeElapsed_InvalidChannel_ReportsParamChannel(void)
{
    Gpt_Init(&testConfig);
    TEST_ASSERT_EQUAL_UINT32(0U, Gpt_GetTimeElapsed((Gpt_ChannelType)200U));
    TEST_ASSERT_EQUAL(GPT_E_PARAM_CHANNEL, Det_MockData.ErrorId);
}

/* --- GetTimeRemaining ---------------------------------------------------- */

/** @req SWS_Gpt_00004 */
void test_GetTimeRemaining_BeforeInit_ReportsUninit(void)
{
    TEST_ASSERT_EQUAL_UINT32(0U, Gpt_GetTimeRemaining(0U));
    TEST_ASSERT_EQUAL(GPT_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Gpt_00004 */
void test_GetTimeRemaining_RunningChannel_ReturnsDelta(void)
{
    Gpt_Init(&testConfig);
    Gpt_StartTimer(0U, 1000U);
    Gpt_Hw_MockSetCounter(0U, 300U);

    TEST_ASSERT_EQUAL_UINT32(700U, Gpt_GetTimeRemaining(0U));
    AssertNoDet();
}

/** @req SWS_Gpt_00004 */
void test_GetTimeRemaining_TargetReached_ReturnsZero(void)
{
    Gpt_Init(&testConfig);
    Gpt_StartTimer(0U, 1000U);
    Gpt_Hw_MockSetCounter(0U, 1000U);

    TEST_ASSERT_EQUAL_UINT32(0U, Gpt_GetTimeRemaining(0U));
}

/** @req SWS_Gpt_00004 */
void test_GetTimeRemaining_StoppedChannel_ReturnsZero(void)
{
    Gpt_Init(&testConfig);
    Gpt_Hw_MockSetCounter(0U, 300U);

    TEST_ASSERT_EQUAL_UINT32(0U, Gpt_GetTimeRemaining(0U));
}

/** @req SWS_Gpt_00004 */
void test_GetTimeRemaining_InvalidChannel_ReportsParamChannel(void)
{
    Gpt_Init(&testConfig);
    TEST_ASSERT_EQUAL_UINT32(0U, Gpt_GetTimeRemaining((Gpt_ChannelType)200U));
    TEST_ASSERT_EQUAL(GPT_E_PARAM_CHANNEL, Det_MockData.ErrorId);
}

/* --- SetMode ------------------------------------------------------------- */

/** @req SWS_Gpt_00010 */
void test_SetMode_Sleep_StopsAllRunningChannels(void)
{
    Gpt_Init(&testConfig);
    Gpt_StartTimer(0U, 1000U);
    Gpt_StartTimer(1U, 2000U);

    Gpt_SetMode(GPT_MODE_SLEEP);

    TEST_ASSERT_FALSE(Gpt_Hw_MockIsRunning(0U));
    TEST_ASSERT_FALSE(Gpt_Hw_MockIsRunning(1U));
    AssertNoDet();
}

/** @req SWS_Gpt_00010 */
void test_SetMode_Normal_KeepsTimersRunning(void)
{
    Gpt_Init(&testConfig);
    Gpt_StartTimer(0U, 1000U);

    Gpt_SetMode(GPT_MODE_NORMAL);

    TEST_ASSERT_TRUE(Gpt_Hw_MockIsRunning(0U));
    AssertNoDet();
}

/** @req SWS_Gpt_00010 */
void test_SetMode_BeforeInit_ReportsUninit(void)
{
    Gpt_SetMode(GPT_MODE_SLEEP);
    TEST_ASSERT_EQUAL(GPT_E_UNINIT, Det_MockData.ErrorId);
}

/* --- Notification -------------------------------------------------------- */

/** @req SWS_Gpt_00007 */
void test_EnableNotification_RunningChannel_SetsBackendFlag(void)
{
    Gpt_Init(&testConfig);
    Gpt_StartTimer(0U, 1000U);
    Gpt_Hw_SetNotification(0U, FALSE);

    Gpt_EnableNotification(0U);

    TEST_ASSERT_TRUE(Gpt_Hw_MockIsNotificationEnabled(0U));
    AssertNoDet();
}

/** @req SWS_Gpt_00007 */
void test_EnableNotification_StoppedChannel_LeavesBackendUntouched(void)
{
    Gpt_Init(&testConfig);

    Gpt_EnableNotification(0U);

    TEST_ASSERT_FALSE(Gpt_Hw_MockIsNotificationEnabled(0U));
    AssertNoDet();
}

/** @req SWS_Gpt_00007 */
void test_EnableNotification_BeforeInit_ReportsUninit(void)
{
    Gpt_EnableNotification(0U);
    TEST_ASSERT_EQUAL(GPT_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Gpt_00007 */
void test_EnableNotification_InvalidChannel_ReportsParamChannel(void)
{
    Gpt_Init(&testConfig);
    Gpt_EnableNotification((Gpt_ChannelType)200U);
    TEST_ASSERT_EQUAL(GPT_E_PARAM_CHANNEL, Det_MockData.ErrorId);
}

/** @req SWS_Gpt_00008 */
void test_DisableNotification_ClearsBackendFlag(void)
{
    Gpt_Init(&testConfig);
    Gpt_StartTimer(0U, 1000U);

    Gpt_DisableNotification(0U);

    TEST_ASSERT_FALSE(Gpt_Hw_MockIsNotificationEnabled(0U));
    AssertNoDet();
}

/** @req SWS_Gpt_00008 */
void test_DisableNotification_BeforeInit_ReportsUninit(void)
{
    Gpt_DisableNotification(0U);
    TEST_ASSERT_EQUAL(GPT_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Gpt_00008 */
void test_DisableNotification_InvalidChannel_ReportsParamChannel(void)
{
    Gpt_Init(&testConfig);
    Gpt_DisableNotification((Gpt_ChannelType)200U);
    TEST_ASSERT_EQUAL(GPT_E_PARAM_CHANNEL, Det_MockData.ErrorId);
}

/* --- Version info -------------------------------------------------------- */

/** @req SWS_Gpt_00009 */
void test_GetVersionInfo_FillsModuleIdentity(void)
{
    Std_VersionInfoType info;

    Gpt_GetVersionInfo(&info);
    TEST_ASSERT_EQUAL_UINT16(GPT_VENDOR_ID, info.vendorID);
    TEST_ASSERT_EQUAL_UINT16(GPT_MODULE_ID, info.moduleID);
    TEST_ASSERT_EQUAL_UINT8(GPT_SW_MAJOR_VERSION, info.sw_major_version);
    TEST_ASSERT_EQUAL_UINT8(GPT_SW_MINOR_VERSION, info.sw_minor_version);
    TEST_ASSERT_EQUAL_UINT8(GPT_SW_PATCH_VERSION, info.sw_patch_version);
    AssertNoDet();
}

/** @req SWS_Gpt_00009 */
void test_GetVersionInfo_NullPointer_ReportsDet(void)
{
    Gpt_GetVersionInfo(NULL_PTR);
    TEST_ASSERT_EQUAL(GPT_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/* --- Predefined timers --------------------------------------------------- */

/** @req SWS_Gpt_00014 */
void test_GetPredefTimerValue_ReturnsBackendValue(void)
{
    uint32 value = 0U;

    Gpt_Init(&testConfig);
    Gpt_Hw_MockSetPredefTimerValue(1234U);

    TEST_ASSERT_EQUAL(E_OK, Gpt_GetPredefTimerValue(GPT_PREDEF_TIMER_1US_16BIT, &value));
    TEST_ASSERT_EQUAL_UINT32(1234U, value);
    AssertNoDet();
}

/** @req SWS_Gpt_00014 */
void test_GetPredefTimerValue_BeforeInit_ReportsUninit(void)
{
    uint32 value = 0U;

    TEST_ASSERT_EQUAL(E_NOT_OK, Gpt_GetPredefTimerValue(GPT_PREDEF_TIMER_1US_16BIT, &value));
    TEST_ASSERT_EQUAL(GPT_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Gpt_00014 */
void test_GetPredefTimerValue_NullPointer_ReportsDet(void)
{
    Gpt_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Gpt_GetPredefTimerValue(GPT_PREDEF_TIMER_1US_16BIT, NULL_PTR));
    TEST_ASSERT_EQUAL(GPT_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/* --- Wakeup (API disabled) ----------------------------------------------- */

/** @req SWS_Gpt_00013 */
void test_CheckWakeup_ReturnsNotOk(void)
{
    Gpt_Init(&testConfig);
    TEST_ASSERT_EQUAL(E_NOT_OK, Gpt_CheckWakeup(0U));
    AssertNoDet();
}

/* --- Runner -------------------------------------------------------------- */

int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_Init_NullConfig_ReportsDetAndSkipsHwInit);
    RUN_TEST(test_Init_ConfiguresEveryAvailableChannel);
    RUN_TEST(test_Init_SecondCall_ReportsAlreadyInitialized);
    RUN_TEST(test_Init_UnmappedChannel_IsSkippedSilently);

    RUN_TEST(test_DeInit_BeforeInit_ReportsUninit);
    RUN_TEST(test_DeInit_ReleasesChannelsAndReturnsToUninitialized);
    RUN_TEST(test_DeInit_RunningChannel_RefusesAndKeepsDriverInitialized);

    RUN_TEST(test_StartTimer_BeforeInit_ReportsUninit);
    RUN_TEST(test_StartTimer_LoadsTargetAndStartsChannel);
    RUN_TEST(test_StartTimer_NotificationEnabled_IsForwardedToBackend);
    RUN_TEST(test_StartTimer_ChannelBusy_ReportsDet);
    RUN_TEST(test_StartTimer_InvalidChannel_ReportsParamChannel);
    RUN_TEST(test_StartTimer_ZeroValue_ReportsParamValue);
    RUN_TEST(test_StartTimer_ValueAboveMax_ReportsParamValue);
    RUN_TEST(test_StartTimer_UnmappedChannel_ReportsParamConfig);

    RUN_TEST(test_StopTimer_BeforeInit_ReportsUninit);
    RUN_TEST(test_StopTimer_StopsBackendChannel);
    RUN_TEST(test_StopTimer_InvalidChannel_ReportsParamChannel);

    RUN_TEST(test_GetTimeElapsed_BeforeInit_ReportsUninit);
    RUN_TEST(test_GetTimeElapsed_ReturnsBackendCounter);
    RUN_TEST(test_GetTimeElapsed_InvalidChannel_ReportsParamChannel);

    RUN_TEST(test_GetTimeRemaining_BeforeInit_ReportsUninit);
    RUN_TEST(test_GetTimeRemaining_RunningChannel_ReturnsDelta);
    RUN_TEST(test_GetTimeRemaining_TargetReached_ReturnsZero);
    RUN_TEST(test_GetTimeRemaining_StoppedChannel_ReturnsZero);
    RUN_TEST(test_GetTimeRemaining_InvalidChannel_ReportsParamChannel);

    RUN_TEST(test_SetMode_Sleep_StopsAllRunningChannels);
    RUN_TEST(test_SetMode_Normal_KeepsTimersRunning);
    RUN_TEST(test_SetMode_BeforeInit_ReportsUninit);

    RUN_TEST(test_EnableNotification_RunningChannel_SetsBackendFlag);
    RUN_TEST(test_EnableNotification_StoppedChannel_LeavesBackendUntouched);
    RUN_TEST(test_EnableNotification_BeforeInit_ReportsUninit);
    RUN_TEST(test_EnableNotification_InvalidChannel_ReportsParamChannel);

    RUN_TEST(test_DisableNotification_ClearsBackendFlag);
    RUN_TEST(test_DisableNotification_BeforeInit_ReportsUninit);
    RUN_TEST(test_DisableNotification_InvalidChannel_ReportsParamChannel);

    RUN_TEST(test_GetVersionInfo_FillsModuleIdentity);
    RUN_TEST(test_GetVersionInfo_NullPointer_ReportsDet);

    RUN_TEST(test_GetPredefTimerValue_ReturnsBackendValue);
    RUN_TEST(test_GetPredefTimerValue_BeforeInit_ReportsUninit);
    RUN_TEST(test_GetPredefTimerValue_NullPointer_ReportsDet);

    RUN_TEST(test_CheckWakeup_ReturnsNotOk);

    return UNITY_END();
}
