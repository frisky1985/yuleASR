/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Ocu - hardware backend contract tests
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *================================================================================================*/

#include "unity.h"

#include "Ocu.h"
#include "Ocu_Hw.h"
#include "Ocu_Hw_Mock.h"
#include "mock_det.h"

extern void Ocu_TestReset(void);

static Ocu_ChannelConfigType Channels[4];
static Ocu_ConfigType        Config;

static uint32 NotifyCount;

static void TestNotify(void)
{
    NotifyCount++;
}

static void FillChannel(uint8 Index)
{
    Channels[Index].ChannelId           = Index;
    Channels[Index].DefaultPinState     = OCU_LOW;
    Channels[Index].DefaultThreshold    = 1000U;
    Channels[Index].Notification        = (Index == 0U) ? TestNotify : NULL_PTR;
    Channels[Index].RunningInBackground = FALSE;
    Channels[Index].BaseAddress         = 0U;
}

void setUp(void)
{
    Ocu_TestReset();
    Ocu_Hw_MockReset();
    Det_Mock_Reset();

    NotifyCount = 0U;

    FillChannel(0U);
    FillChannel(1U);
    FillChannel(2U);
    FillChannel(3U);

    Config.Channels              = Channels;
    Config.NumChannels           = 4U;
    Config.DevErrorDetect        = TRUE;
    Config.VersionInfoApi        = TRUE;
    Config.DeInitApi             = TRUE;
    Config.PinStateApi           = TRUE;
    Config.SetPinActionApi       = TRUE;
    Config.SetThresholdApi       = TRUE;
    Config.NotificationSupported = TRUE;
    Config.MaxCounterValue       = 0xFFFFFFFFU;
}

void tearDown(void)
{
}

static void InitDriver(void)
{
    Ocu_Init(&Config);
}

/*--------------------------------------------------------------------------------------------------
 * Init / DeInit
 *------------------------------------------------------------------------------------------------*/
static void test_init_null_uses_precompile_config(void)
{
    Ocu_Init(NULL_PTR);

    TEST_ASSERT_EQUAL_UINT32(0U, Det_Mock_GetCallCount());
    TEST_ASSERT_EQUAL_UINT32(1U, Ocu_Hw_MockGetConfigureCount(0U));
}

static void test_init_valid_config_configures_every_channel(void)
{
    uint8 i;

    InitDriver();

    TEST_ASSERT_EQUAL_UINT32(0U, Det_Mock_GetCallCount());
    for (i = 0U; i < 4U; i++)
    {
        TEST_ASSERT_EQUAL_UINT32(1U, Ocu_Hw_MockGetConfigureCount(i));
    }
}

static void test_init_twice_reports_already_initialized(void)
{
    InitDriver();
    Det_Mock_Reset();

    Ocu_Init(&Config);
    TEST_ASSERT_EQUAL_UINT8(OCU_E_ALREADY_INITIALIZED, Det_MockData.ErrorId);
}

static void test_init_too_many_channels_reports_config_error(void)
{
    Config.NumChannels = (uint8)(OCU_NUM_CHANNELS + 1U);

    Ocu_Init(&Config);

    TEST_ASSERT_EQUAL_UINT8(OCU_E_PARAM_CONFIG, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(0U, Ocu_Hw_MockGetConfigureCount(0U));
}

static void test_init_channel_id_out_of_range_reports_config_error(void)
{
    Channels[0].ChannelId = (Ocu_ChannelType)OCU_NUM_CHANNELS;

    Ocu_Init(&Config);

    TEST_ASSERT_EQUAL_UINT8(OCU_E_PARAM_CONFIG, Det_MockData.ErrorId);
}

static void test_deinit_before_init_reports_uninit(void)
{
    Ocu_DeInit();
    TEST_ASSERT_EQUAL_UINT8(OCU_E_UNINIT, Det_MockData.ErrorId);
}

static void test_deinit_after_init_stops_channels(void)
{
    InitDriver();
    Ocu_StartChannel(0U);

    Ocu_DeInit();

    TEST_ASSERT_EQUAL(FALSE, Ocu_Hw_MockIsRunning(0U));
    TEST_ASSERT_EQUAL(FALSE, Ocu_Hw_MockIsNotificationEnabled(0U));
}

/*--------------------------------------------------------------------------------------------------
 * Channel control
 *------------------------------------------------------------------------------------------------*/
static void test_start_channel_before_init_reports_uninit(void)
{
    Ocu_StartChannel(0U);
    TEST_ASSERT_EQUAL_UINT8(OCU_E_UNINIT, Det_MockData.ErrorId);
}

static void test_start_channel_reaches_backend(void)
{
    InitDriver();

    Ocu_StartChannel(0U);

    TEST_ASSERT_EQUAL_UINT32(0U, Det_Mock_GetCallCount());
    TEST_ASSERT_EQUAL(TRUE, Ocu_Hw_MockIsRunning(0U));
    TEST_ASSERT_EQUAL_UINT32(1U, Ocu_Hw_MockGetStartCount(0U));
}

static void test_start_channel_twice_reports_busy(void)
{
    InitDriver();
    Ocu_StartChannel(0U);
    Det_Mock_Reset();

    Ocu_StartChannel(0U);
    TEST_ASSERT_EQUAL_UINT8(OCU_E_CHANNEL_BUSY, Det_MockData.ErrorId);
}

static void test_start_channel_invalid_reports_det(void)
{
    InitDriver();
    Det_Mock_Reset();

    Ocu_StartChannel((Ocu_ChannelType)OCU_NUM_CHANNELS);
    TEST_ASSERT_EQUAL_UINT8(OCU_E_PARAM_CHANNEL, Det_MockData.ErrorId);
}

static void test_stop_channel_reaches_backend(void)
{
    InitDriver();
    Ocu_StartChannel(0U);

    Ocu_StopChannel(0U);

    TEST_ASSERT_EQUAL(FALSE, Ocu_Hw_MockIsRunning(0U));
}

/*--------------------------------------------------------------------------------------------------
 * Pin state / action
 *------------------------------------------------------------------------------------------------*/
static void test_set_pin_state_reaches_the_pin(void)
{
    InitDriver();
    Det_Mock_Reset();

    Ocu_SetPinState(0U, OCU_HIGH);

    TEST_ASSERT_EQUAL_UINT32(0U, Det_Mock_GetCallCount());
    TEST_ASSERT_EQUAL(OCU_HIGH, Ocu_Hw_MockGetPinState(0U));
    /* One write at init (default state) plus the one from this call. */
    TEST_ASSERT_EQUAL_UINT32(2U, Ocu_Hw_MockGetSetPinStateCount(0U));
}

static void test_set_pin_state_while_running_reports_det(void)
{
    InitDriver();
    Ocu_StartChannel(0U);
    Det_Mock_Reset();

    Ocu_SetPinState(0U, OCU_HIGH);

    TEST_ASSERT_EQUAL_UINT8(OCU_E_PARAM_INVALID_STATE, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL(OCU_LOW, Ocu_Hw_MockGetPinState(0U));
}

static void test_set_pin_state_invalid_value_reports_det(void)
{
    InitDriver();
    Det_Mock_Reset();

    Ocu_SetPinState(0U, (Ocu_OutputPinStateType)0x7FU);
    TEST_ASSERT_EQUAL_UINT8(OCU_E_PARAM_PIN_STATE, Det_MockData.ErrorId);
}

static void test_set_pin_action_reaches_backend(void)
{
    InitDriver();
    Det_Mock_Reset();

    Ocu_SetPinAction(0U, OCU_SET_HIGH);

    TEST_ASSERT_EQUAL_UINT32(0U, Det_Mock_GetCallCount());
    TEST_ASSERT_EQUAL(OCU_SET_HIGH, Ocu_Hw_MockGetPinAction(0U));
}

static void test_set_pin_action_invalid_reports_det(void)
{
    InitDriver();
    Det_Mock_Reset();

    Ocu_SetPinAction(0U, (Ocu_PinActionType)0x7FU);
    TEST_ASSERT_EQUAL_UINT8(OCU_E_PARAM_ACTION, Det_MockData.ErrorId);
}

/*--------------------------------------------------------------------------------------------------
 * Thresholds / counter
 *------------------------------------------------------------------------------------------------*/
static void test_set_absolute_threshold_reaches_backend(void)
{
    InitDriver();
    Det_Mock_Reset();

    TEST_ASSERT_EQUAL(E_OK, Ocu_SetAbsoluteThreshold(0U, 100U, 2000U));

    TEST_ASSERT_EQUAL_UINT32(0U, Det_Mock_GetCallCount());
    TEST_ASSERT_EQUAL_UINT32(2000U, Ocu_Hw_MockGetCompareValue(0U));
}

static void test_set_absolute_threshold_beyond_hardware_width_is_rejected(void)
{
    InitDriver();
    Det_Mock_Reset();

    /* The counter is 16 bits wide: 0x10000 cannot be represented. */
    TEST_ASSERT_EQUAL(E_NOT_OK, Ocu_SetAbsoluteThreshold(0U, 100U, 0x10000U));

    TEST_ASSERT_EQUAL_UINT8(OCU_E_PARAM_THRESHOLD_VALUE, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(1000U, Ocu_Hw_MockGetCompareValue(0U));
}

static void test_set_absolute_threshold_invalid_channel_reports_det(void)
{
    InitDriver();
    Det_Mock_Reset();

    TEST_ASSERT_EQUAL(E_NOT_OK,
                      Ocu_SetAbsoluteThreshold((Ocu_ChannelType)OCU_NUM_CHANNELS, 0U, 10U));
    TEST_ASSERT_EQUAL_UINT8(OCU_E_PARAM_CHANNEL, Det_MockData.ErrorId);
}

static void test_set_relative_threshold_adds_to_the_counter(void)
{
    InitDriver();
    Ocu_Hw_MockSetCounter(0U, 100U);

    TEST_ASSERT_EQUAL(E_OK, Ocu_SetRelativeThreshold(0U, 50U));

    TEST_ASSERT_EQUAL_UINT32(150U, Ocu_Hw_MockGetCompareValue(0U));
}

static void test_set_relative_threshold_zero_is_rejected(void)
{
    InitDriver();
    Det_Mock_Reset();

    TEST_ASSERT_EQUAL(E_NOT_OK, Ocu_SetRelativeThreshold(0U, 0U));
    TEST_ASSERT_EQUAL_UINT8(OCU_E_PARAM_THRESHOLD_VALUE, Det_MockData.ErrorId);
}

static void test_set_relative_threshold_wraps_at_counter_width(void)
{
    InitDriver();
    Ocu_Hw_MockSetCounter(0U, 0xFFF0U);

    TEST_ASSERT_EQUAL(E_OK, Ocu_SetRelativeThreshold(0U, 0x20U));

    TEST_ASSERT_EQUAL_UINT32(0x0010U, Ocu_Hw_MockGetCompareValue(0U));
}

static void test_get_counter_reads_backend(void)
{
    InitDriver();
    Ocu_Hw_MockSetCounter(0U, 0xABCDU);

    TEST_ASSERT_EQUAL_UINT32(0xABCDU, Ocu_GetCounter(0U));
}

/*--------------------------------------------------------------------------------------------------
 * Notification / compare events
 *------------------------------------------------------------------------------------------------*/
static void test_enable_notification_requires_a_callback(void)
{
    InitDriver();
    Det_Mock_Reset();

    Ocu_EnableNotification(1U);
    TEST_ASSERT_EQUAL_UINT8(OCU_E_PARAM_CHANNEL, Det_MockData.ErrorId);
}

static void test_enable_disable_notification_reaches_backend(void)
{
    InitDriver();

    Ocu_EnableNotification(0U);
    TEST_ASSERT_EQUAL(TRUE, Ocu_Hw_MockIsNotificationEnabled(0U));

    Ocu_DisableNotification(0U);
    TEST_ASSERT_EQUAL(FALSE, Ocu_Hw_MockIsNotificationEnabled(0U));
}

static void test_compare_event_drives_the_pin_and_notifies(void)
{
    InitDriver();
    Ocu_SetPinAction(0U, OCU_SET_HIGH);
    Ocu_EnableNotification(0U);
    Ocu_StartChannel(0U);

    Ocu_Hw_MockRaiseCompareEvent(0U);
    Ocu_Channel0_IrqHandler();

    TEST_ASSERT_EQUAL(OCU_HIGH, Ocu_Hw_MockGetPinState(0U));
    TEST_ASSERT_EQUAL_UINT32(1U, NotifyCount);
    TEST_ASSERT_EQUAL(FALSE, Ocu_Hw_IsCompareEventPending(0U));
}

static void test_toggle_action_flips_the_pin_on_each_match(void)
{
    InitDriver();
    Ocu_SetPinAction(0U, OCU_TOGGLE);
    Ocu_StartChannel(0U);

    Ocu_Hw_MockRaiseCompareEvent(0U);
    Ocu_Channel0_IrqHandler();
    TEST_ASSERT_EQUAL(OCU_HIGH, Ocu_Hw_MockGetPinState(0U));

    Ocu_Hw_MockRaiseCompareEvent(0U);
    Ocu_Channel0_IrqHandler();
    TEST_ASSERT_EQUAL(OCU_LOW, Ocu_Hw_MockGetPinState(0U));
}

static void test_irq_without_pending_event_does_not_notify(void)
{
    InitDriver();
    Ocu_EnableNotification(0U);
    Ocu_StartChannel(0U);

    Ocu_Channel0_IrqHandler();

    TEST_ASSERT_EQUAL_UINT32(0U, NotifyCount);
}

/*--------------------------------------------------------------------------------------------------
 * Version info
 *------------------------------------------------------------------------------------------------*/
static void test_get_version_info(void)
{
    Std_VersionInfoType info;

    Ocu_GetVersionInfo(&info);
    TEST_ASSERT_EQUAL_UINT16(OCU_VENDOR_ID, info.vendorID);
    TEST_ASSERT_EQUAL_UINT16(OCU_MODULE_ID, info.moduleID);
    TEST_ASSERT_EQUAL_UINT8(OCU_SW_MAJOR_VERSION, info.sw_major_version);
}

/*--------------------------------------------------------------------------------------------------
 * Runner
 *------------------------------------------------------------------------------------------------*/
int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_init_null_uses_precompile_config);
    RUN_TEST(test_init_valid_config_configures_every_channel);
    RUN_TEST(test_init_twice_reports_already_initialized);
    RUN_TEST(test_init_too_many_channels_reports_config_error);
    RUN_TEST(test_init_channel_id_out_of_range_reports_config_error);
    RUN_TEST(test_deinit_before_init_reports_uninit);
    RUN_TEST(test_deinit_after_init_stops_channels);

    RUN_TEST(test_start_channel_before_init_reports_uninit);
    RUN_TEST(test_start_channel_reaches_backend);
    RUN_TEST(test_start_channel_twice_reports_busy);
    RUN_TEST(test_start_channel_invalid_reports_det);
    RUN_TEST(test_stop_channel_reaches_backend);

    RUN_TEST(test_set_pin_state_reaches_the_pin);
    RUN_TEST(test_set_pin_state_while_running_reports_det);
    RUN_TEST(test_set_pin_state_invalid_value_reports_det);
    RUN_TEST(test_set_pin_action_reaches_backend);
    RUN_TEST(test_set_pin_action_invalid_reports_det);

    RUN_TEST(test_set_absolute_threshold_reaches_backend);
    RUN_TEST(test_set_absolute_threshold_beyond_hardware_width_is_rejected);
    RUN_TEST(test_set_absolute_threshold_invalid_channel_reports_det);
    RUN_TEST(test_set_relative_threshold_adds_to_the_counter);
    RUN_TEST(test_set_relative_threshold_zero_is_rejected);
    RUN_TEST(test_set_relative_threshold_wraps_at_counter_width);
    RUN_TEST(test_get_counter_reads_backend);

    RUN_TEST(test_enable_notification_requires_a_callback);
    RUN_TEST(test_enable_disable_notification_reaches_backend);
    RUN_TEST(test_compare_event_drives_the_pin_and_notifies);
    RUN_TEST(test_toggle_action_flips_the_pin_on_each_match);
    RUN_TEST(test_irq_without_pending_event_does_not_notify);

    RUN_TEST(test_get_version_info);

    return UNITY_END();
}
