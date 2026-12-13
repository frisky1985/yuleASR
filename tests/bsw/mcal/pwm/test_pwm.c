/**
 * @file test_pwm.c
 * @brief Pwm hardware-backend contract tests.
 * @req SWS_Pwm
 *
 * The real src/Pwm.c is linked against hw/mock/Pwm_Hw.c. Every test drives the
 * generic driver through the Pwm_Hw.h contract; a new chip provider can reuse
 * this suite by replacing the mock with its own register model.
 */

#include "unity.h"

#include "Pwm.h"
#include "Pwm_Cfg.h"
#include "Pwm_Hw_Mock.h"
#include "mock_det.h"

/* Test seam exposed by Pwm.c when PWM_UNIT_TEST is defined. */
extern void Pwm_TestReset(void);

static Pwm_ChannelConfigType testChannels[PWM_NUM_CHANNELS];
static Pwm_ConfigType testConfig;

static void BuildTestConfig(void)
{
    uint8 i;

    for (i = 0U; i < (uint8)PWM_NUM_CHANNELS; i++) {
        testChannels[i].ChannelId = i;
        testChannels[i].BaseAddress = 0U; /* chip backend owns the mapping */
        testChannels[i].ChannelClass = PWM_VARIABLE_PERIOD;
        testChannels[i].DefaultPeriod = 1000U;
        testChannels[i].DefaultDutyCycle = 16384U; /* 50 % of PWM_DUTY_CYCLE_RESOLUTION */
        testChannels[i].IdleState = PWM_IDLE_LOW;
        testChannels[i].Polarity = PWM_POLARITY_HIGH;
        testChannels[i].ClockSource = PWM_CLOCK_SYSTEM;
        testChannels[i].ClockPrescaler = 1U;
        testChannels[i].NotificationSupported = TRUE;
        testChannels[i].NotificationFn = NULL_PTR;
    }

    /* Channel 6 has a hardware-fixed period. */
    testChannels[6].ChannelClass = PWM_FIXED_PERIOD;

    testConfig.Channels = testChannels;
    testConfig.NumChannels = (uint8)PWM_NUM_CHANNELS;
    testConfig.DevErrorDetect = TRUE;
    testConfig.VersionInfoApi = TRUE;
    testConfig.DeInitApi = TRUE;
    testConfig.SetDutyCycleApi = TRUE;
    testConfig.SetPeriodAndDutyApi = TRUE;
    testConfig.SetOutputToIdleApi = TRUE;
    testConfig.GetOutputStateApi = TRUE;
    testConfig.NotificationSupported = TRUE;
    testConfig.PowerStateSupported = FALSE;
}

void setUp(void)
{
    Pwm_TestReset();
    Pwm_Hw_MockReset();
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

/** @req SWS_Pwm_00001 */
void test_Init_NullConfig_ReportsDetAndSkipsHwInit(void)
{
    Pwm_Init(NULL_PTR);
    TEST_ASSERT_EQUAL(PWM_E_PARAM_CONFIG, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(0U, Pwm_Hw_MockGetInitCount());
}

/** @req SWS_Pwm_00001 */
void test_Init_ConfiguresAllChannelsWithDefaultDuty(void)
{
    Pwm_Init(&testConfig);

    TEST_ASSERT_EQUAL_UINT32(1U, Pwm_Hw_MockGetInitCount());
    TEST_ASSERT_TRUE(Pwm_Hw_MockIsConfigured(0U));
    TEST_ASSERT_TRUE(Pwm_Hw_MockIsConfigured(7U));
    /* 16384 / 32768 of a 1000 tick period -> 500 ticks */
    TEST_ASSERT_EQUAL_UINT32(500U, Pwm_Hw_MockGetSample(0U));
    TEST_ASSERT_EQUAL_UINT32(1000U, Pwm_Hw_GetPeriod(3U));
    AssertNoDet();
}

/** @req SWS_Pwm_00001 */
void test_Init_SecondCall_ReportsAlreadyInitialized(void)
{
    Pwm_Init(&testConfig);
    Pwm_Init(&testConfig);
    TEST_ASSERT_EQUAL(PWM_E_ALREADY_INITIALIZED, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(1U, Pwm_Hw_MockGetInitCount());
}

/** @req SWS_Pwm_00001 */
void test_Init_UnmappedChannel_IsSkippedSilently(void)
{
    Pwm_Hw_MockSetChannelAvailable(5U, FALSE);

    Pwm_Init(&testConfig);

    TEST_ASSERT_FALSE(Pwm_Hw_MockIsConfigured(5U));
    TEST_ASSERT_TRUE(Pwm_Hw_MockIsConfigured(4U));
    AssertNoDet();
}

/* --- DeInit -------------------------------------------------------------- */

/** @req SWS_Pwm_00002 */
void test_DeInit_BeforeInit_ReportsUninit(void)
{
    Pwm_DeInit();
    TEST_ASSERT_EQUAL(PWM_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Pwm_00002 */
void test_DeInit_ReleasesChannelsAndReturnsToUninitialized(void)
{
    Pwm_Init(&testConfig);

    Pwm_DeInit();

    TEST_ASSERT_FALSE(Pwm_Hw_MockIsConfigured(0U));
    TEST_ASSERT_EQUAL_UINT32(0U, Pwm_Hw_MockGetSample(0U));

    Det_Mock_Reset();
    Pwm_SetDutyCycle(0U, 100U);
    TEST_ASSERT_EQUAL(PWM_E_UNINIT, Det_MockData.ErrorId);
}

/* --- SetDutyCycle -------------------------------------------------------- */

/** @req SWS_Pwm_00003 */
void test_SetDutyCycle_BeforeInit_ReportsUninit(void)
{
    Pwm_SetDutyCycle(0U, 100U);
    TEST_ASSERT_EQUAL(PWM_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Pwm_00003 */
void test_SetDutyCycle_ScalesAgainstActivePeriod(void)
{
    Pwm_Init(&testConfig);

    /* 8192 / 32768 of 1000 ticks -> 250 ticks */
    Pwm_SetDutyCycle(0U, 8192U);

    TEST_ASSERT_EQUAL_UINT32(250U, Pwm_Hw_MockGetSample(0U));
    TEST_ASSERT_EQUAL_UINT32(1000U, Pwm_Hw_GetPeriod(0U));
    AssertNoDet();
}

/** @req SWS_Pwm_00003 */
void test_SetDutyCycle_InvalidChannel_ReportsParamChannel(void)
{
    Pwm_Init(&testConfig);
    Pwm_SetDutyCycle((Pwm_ChannelType)200U, 100U);
    TEST_ASSERT_EQUAL(PWM_E_PARAM_CHANNEL, Det_MockData.ErrorId);
}

/** @req SWS_Pwm_00003 */
void test_SetDutyCycle_UnmappedChannel_ReportsParamConfig(void)
{
    Pwm_Hw_MockSetChannelAvailable(0U, FALSE);
    Pwm_Init(&testConfig);

    Pwm_SetDutyCycle(0U, 100U);

    TEST_ASSERT_EQUAL(PWM_E_PARAM_CONFIG, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(0U, Pwm_Hw_MockGetSample(0U));
}

/* --- SetPeriodAndDuty ---------------------------------------------------- */

/** @req SWS_Pwm_00004 */
void test_SetPeriodAndDuty_VariableChannel_AppliesBoth(void)
{
    Pwm_Init(&testConfig);

    Pwm_SetPeriodAndDuty(0U, 2000U, 16384U);

    TEST_ASSERT_EQUAL_UINT32(2000U, Pwm_Hw_GetPeriod(0U));
    TEST_ASSERT_EQUAL_UINT32(1000U, Pwm_Hw_MockGetSample(0U));
    AssertNoDet();
}

/** @req SWS_Pwm_00004 */
void test_SetPeriodAndDuty_FixedPeriodChannel_ReportsDet(void)
{
    Pwm_Init(&testConfig);

    Pwm_SetPeriodAndDuty(6U, 2000U, 16384U);

    TEST_ASSERT_EQUAL(PWM_E_PERIOD_UNCHANGEABLE, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(1000U, Pwm_Hw_GetPeriod(6U));
}

/** @req SWS_Pwm_00004 */
void test_SetPeriodAndDuty_BeforeInit_ReportsUninit(void)
{
    Pwm_SetPeriodAndDuty(0U, 2000U, 16384U);
    TEST_ASSERT_EQUAL(PWM_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Pwm_00004 */
void test_SetPeriodAndDuty_InvalidChannel_ReportsParamChannel(void)
{
    Pwm_Init(&testConfig);
    Pwm_SetPeriodAndDuty((Pwm_ChannelType)200U, 2000U, 16384U);
    TEST_ASSERT_EQUAL(PWM_E_PARAM_CHANNEL, Det_MockData.ErrorId);
}

/* --- SetOutputToIdle ----------------------------------------------------- */

/** @req SWS_Pwm_00005 */
void test_SetOutputToIdle_ZeroesSample(void)
{
    Pwm_Init(&testConfig);

    Pwm_SetOutputToIdle(1U);

    TEST_ASSERT_EQUAL_UINT32(0U, Pwm_Hw_MockGetSample(1U));
    AssertNoDet();
}

/** @req SWS_Pwm_00005 */
void test_SetOutputToIdle_BeforeInit_ReportsUninit(void)
{
    Pwm_SetOutputToIdle(0U);
    TEST_ASSERT_EQUAL(PWM_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Pwm_00005 */
void test_SetOutputToIdle_InvalidChannel_ReportsParamChannel(void)
{
    Pwm_Init(&testConfig);
    Pwm_SetOutputToIdle((Pwm_ChannelType)200U);
    TEST_ASSERT_EQUAL(PWM_E_PARAM_CHANNEL, Det_MockData.ErrorId);
}

/* --- GetOutputState ------------------------------------------------------ */

/** @req SWS_Pwm_00006 */
void test_GetOutputState_BeforeInit_ReportsUninit(void)
{
    TEST_ASSERT_EQUAL(PWM_LOW, Pwm_GetOutputState(0U));
    TEST_ASSERT_EQUAL(PWM_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Pwm_00006 */
void test_GetOutputState_FollowsCounterAgainstSample(void)
{
    Pwm_Init(&testConfig);
    /* Sample is 500 ticks after Init. */
    Pwm_Hw_MockSetCounter(0U, 100U);
    TEST_ASSERT_EQUAL(PWM_HIGH, Pwm_GetOutputState(0U));

    Pwm_Hw_MockSetCounter(0U, 600U);
    TEST_ASSERT_EQUAL(PWM_LOW, Pwm_GetOutputState(0U));
    AssertNoDet();
}

/** @req SWS_Pwm_00006 */
void test_GetOutputState_InvalidChannel_ReportsParamChannel(void)
{
    Pwm_Init(&testConfig);
    TEST_ASSERT_EQUAL(PWM_LOW, Pwm_GetOutputState((Pwm_ChannelType)200U));
    TEST_ASSERT_EQUAL(PWM_E_PARAM_CHANNEL, Det_MockData.ErrorId);
}

/* --- Notification -------------------------------------------------------- */

/** @req SWS_Pwm_00008 */
void test_EnableNotification_ForwardsEdgeToBackend(void)
{
    Pwm_Init(&testConfig);

    Pwm_EnableNotification(0U, PWM_BOTH_EDGES);

    TEST_ASSERT_TRUE(Pwm_Hw_MockIsNotificationEnabled(0U));
    TEST_ASSERT_EQUAL(PWM_BOTH_EDGES, Pwm_Hw_MockGetNotificationEdge(0U));
    AssertNoDet();
}

/** @req SWS_Pwm_00008 */
void test_EnableNotification_BeforeInit_ReportsUninit(void)
{
    Pwm_EnableNotification(0U, PWM_RISING_EDGE);
    TEST_ASSERT_EQUAL(PWM_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Pwm_00008 */
void test_EnableNotification_InvalidChannel_ReportsParamChannel(void)
{
    Pwm_Init(&testConfig);
    Pwm_EnableNotification((Pwm_ChannelType)200U, PWM_RISING_EDGE);
    TEST_ASSERT_EQUAL(PWM_E_PARAM_CHANNEL, Det_MockData.ErrorId);
}

/** @req SWS_Pwm_00007 */
void test_DisableNotification_ClearsBackendFlag(void)
{
    Pwm_Init(&testConfig);
    Pwm_EnableNotification(0U, PWM_RISING_EDGE);

    Pwm_DisableNotification(0U);

    TEST_ASSERT_FALSE(Pwm_Hw_MockIsNotificationEnabled(0U));
    AssertNoDet();
}

/** @req SWS_Pwm_00007 */
void test_DisableNotification_BeforeInit_ReportsUninit(void)
{
    Pwm_DisableNotification(0U);
    TEST_ASSERT_EQUAL(PWM_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Pwm_00007 */
void test_DisableNotification_InvalidChannel_ReportsParamChannel(void)
{
    Pwm_Init(&testConfig);
    Pwm_DisableNotification((Pwm_ChannelType)200U);
    TEST_ASSERT_EQUAL(PWM_E_PARAM_CHANNEL, Det_MockData.ErrorId);
}

/* --- Version info -------------------------------------------------------- */

/** @req SWS_Pwm_00009 */
void test_GetVersionInfo_FillsModuleIdentity(void)
{
    Std_VersionInfoType info;

    Pwm_GetVersionInfo(&info);
    TEST_ASSERT_EQUAL_UINT16(PWM_VENDOR_ID, info.vendorID);
    TEST_ASSERT_EQUAL_UINT16(PWM_MODULE_ID, info.moduleID);
    TEST_ASSERT_EQUAL_UINT8(PWM_SW_MAJOR_VERSION, info.sw_major_version);
    TEST_ASSERT_EQUAL_UINT8(PWM_SW_MINOR_VERSION, info.sw_minor_version);
    TEST_ASSERT_EQUAL_UINT8(PWM_SW_PATCH_VERSION, info.sw_patch_version);
    AssertNoDet();
}

/** @req SWS_Pwm_00009 */
void test_GetVersionInfo_NullPointer_ReportsDet(void)
{
    Pwm_GetVersionInfo(NULL_PTR);
    TEST_ASSERT_EQUAL(PWM_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/* --- Runner -------------------------------------------------------------- */

int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_Init_NullConfig_ReportsDetAndSkipsHwInit);
    RUN_TEST(test_Init_ConfiguresAllChannelsWithDefaultDuty);
    RUN_TEST(test_Init_SecondCall_ReportsAlreadyInitialized);
    RUN_TEST(test_Init_UnmappedChannel_IsSkippedSilently);

    RUN_TEST(test_DeInit_BeforeInit_ReportsUninit);
    RUN_TEST(test_DeInit_ReleasesChannelsAndReturnsToUninitialized);

    RUN_TEST(test_SetDutyCycle_BeforeInit_ReportsUninit);
    RUN_TEST(test_SetDutyCycle_ScalesAgainstActivePeriod);
    RUN_TEST(test_SetDutyCycle_InvalidChannel_ReportsParamChannel);
    RUN_TEST(test_SetDutyCycle_UnmappedChannel_ReportsParamConfig);

    RUN_TEST(test_SetPeriodAndDuty_VariableChannel_AppliesBoth);
    RUN_TEST(test_SetPeriodAndDuty_FixedPeriodChannel_ReportsDet);
    RUN_TEST(test_SetPeriodAndDuty_BeforeInit_ReportsUninit);
    RUN_TEST(test_SetPeriodAndDuty_InvalidChannel_ReportsParamChannel);

    RUN_TEST(test_SetOutputToIdle_ZeroesSample);
    RUN_TEST(test_SetOutputToIdle_BeforeInit_ReportsUninit);
    RUN_TEST(test_SetOutputToIdle_InvalidChannel_ReportsParamChannel);

    RUN_TEST(test_GetOutputState_BeforeInit_ReportsUninit);
    RUN_TEST(test_GetOutputState_FollowsCounterAgainstSample);
    RUN_TEST(test_GetOutputState_InvalidChannel_ReportsParamChannel);

    RUN_TEST(test_EnableNotification_ForwardsEdgeToBackend);
    RUN_TEST(test_EnableNotification_BeforeInit_ReportsUninit);
    RUN_TEST(test_EnableNotification_InvalidChannel_ReportsParamChannel);

    RUN_TEST(test_DisableNotification_ClearsBackendFlag);
    RUN_TEST(test_DisableNotification_BeforeInit_ReportsUninit);
    RUN_TEST(test_DisableNotification_InvalidChannel_ReportsParamChannel);

    RUN_TEST(test_GetVersionInfo_FillsModuleIdentity);
    RUN_TEST(test_GetVersionInfo_NullPointer_ReportsDet);

    return UNITY_END();
}
