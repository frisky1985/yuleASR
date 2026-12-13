/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Icu - hardware backend contract tests
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *================================================================================================*/

#include "unity.h"

#include "Icu.h"
#include "Icu_Hw.h"
#include "Icu_Hw_Mock.h"
#include "mock_det.h"

extern void Icu_TestReset(void);

static Icu_ChannelConfigType Channels[4];
static Icu_ConfigType        Config;

static uint32 TsBuffer[4];
static uint32 NotifyCount;

static void TestNotify(void)
{
    NotifyCount++;
}

static void FillChannel(uint8 Index, Icu_MeasurementModeType Mode,
                        Icu_ActivationType Activation, boolean NotifyEnabled)
{
    Channels[Index].ChannelId                = Index;
    Channels[Index].BaseAddress              = 0U;
    Channels[Index].MeasurementMode          = Mode;
    Channels[Index].DefaultActivation        = Activation;
    Channels[Index].SignalMeasurementProperty = ICU_PERIOD_TIME;
    Channels[Index].TimestampBufferType      = ICU_LINEAR_BUFFER;
    Channels[Index].BufferSize               = 4U;
    Channels[Index].BufferPtr                = NULL_PTR;
    Channels[Index].WakeupSupport            = FALSE;
    Channels[Index].NotificationEnabled      = NotifyEnabled;
    Channels[Index].NotificationFn           = (NotifyEnabled != FALSE) ? TestNotify : NULL_PTR;
    Channels[Index].ClockPrescaler           = 1U;
}

void setUp(void)
{
    Icu_TestReset();
    Icu_Hw_MockReset();
    Det_Mock_Reset();

    NotifyCount = 0U;

    FillChannel(0U, ICU_MODE_SIGNAL_EDGE_DETECT, ICU_RISING_EDGE, TRUE);
    FillChannel(1U, ICU_MODE_TIMESTAMP, ICU_BOTH_EDGES, TRUE);
    FillChannel(2U, ICU_MODE_SIGNAL_MEASUREMENT, ICU_RISING_EDGE, TRUE);
    FillChannel(3U, ICU_MODE_EDGE_COUNTER, ICU_RISING_EDGE, TRUE);

    Config.Channels                = Channels;
    Config.NumChannels             = 4U;
    Config.DevErrorDetect          = TRUE;
    Config.VersionInfoApi          = TRUE;
    Config.WakeupFunctionalityApi  = FALSE;
    Config.DeInitApi               = TRUE;
    Config.SetModeApi              = TRUE;
    Config.DisableWakeupApi        = TRUE;
    Config.EnableWakeupApi         = TRUE;
    Config.CheckWakeupApi          = TRUE;
    Config.TimestampApi            = TRUE;
    Config.EdgeCountApi            = TRUE;
    Config.SignalMeasurementApi    = TRUE;
    Config.DefaultMode             = ICU_MODE_NORMAL;
}

void tearDown(void)
{
}

static void InitDriver(void)
{
    Icu_Init(&Config);
}

/*--------------------------------------------------------------------------------------------------
 * Init / DeInit
 *------------------------------------------------------------------------------------------------*/
static void test_init_null_reports_det(void)
{
    Icu_Init(NULL_PTR);
    TEST_ASSERT_EQUAL_UINT8(ICU_E_PARAM_POINTER, Det_MockData.ErrorId);
}

static void test_init_configures_every_channel(void)
{
    uint8 i;

    InitDriver();

    TEST_ASSERT_EQUAL_UINT32(0U, Det_Mock_GetCallCount());
    TEST_ASSERT_EQUAL_UINT32(1U, Icu_Hw_MockGetInitCount());

    for (i = 0U; i < 4U; i++)
    {
        TEST_ASSERT_EQUAL_UINT32(1U, Icu_Hw_MockGetConfigureCount(i));
    }
}

static void test_init_twice_reports_already_initialized(void)
{
    InitDriver();
    Det_Mock_Reset();

    Icu_Init(&Config);
    TEST_ASSERT_EQUAL_UINT8(ICU_E_ALREADY_INITIALIZED, Det_MockData.ErrorId);
}

static void test_init_too_many_channels_reports_config_error(void)
{
    Config.NumChannels = (uint8)(ICU_NUM_CHANNELS + 1U);

    Icu_Init(&Config);

    TEST_ASSERT_EQUAL_UINT8(ICU_E_PARAM_CONFIG, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(0U, Icu_Hw_MockGetInitCount());
}

static void test_init_rejects_prescaler_above_capability(void)
{
    Channels[0].ClockPrescaler = 8U;

    InitDriver();

    /* The backend only divides by up to 4: reject, do not clamp. */
    TEST_ASSERT_EQUAL_UINT8(ICU_E_PARAM_CONFIG, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(0U, Icu_Hw_MockGetConfigureCount(0U));
    TEST_ASSERT_EQUAL_UINT32(1U, Icu_Hw_MockGetConfigureCount(1U));
}

static void test_deinit_before_init_reports_uninit(void)
{
    Icu_DeInit();
    TEST_ASSERT_EQUAL_UINT8(ICU_E_UNINIT, Det_MockData.ErrorId);
}

static void test_deinit_after_init_disarms_channels(void)
{
    InitDriver();
    Icu_DeInit();

    TEST_ASSERT_EQUAL(FALSE, Icu_Hw_MockIsArmed(0U));
    TEST_ASSERT_EQUAL(FALSE, Icu_Hw_MockIsNotificationEnabled(0U));
}

/*--------------------------------------------------------------------------------------------------
 * Configuration / activation
 *------------------------------------------------------------------------------------------------*/
static void test_edge_detection_channel_is_armed_at_init(void)
{
    InitDriver();
    TEST_ASSERT_EQUAL(TRUE, Icu_Hw_MockIsArmed(0U));
}

static void test_timestamp_channel_is_not_armed_at_init(void)
{
    InitDriver();
    TEST_ASSERT_EQUAL(FALSE, Icu_Hw_MockIsArmed(1U));
}

static void test_set_activation_programs_backend(void)
{
    InitDriver();

    Icu_SetActivationCondition(0U, ICU_BOTH_EDGES);

    TEST_ASSERT_EQUAL(ICU_BOTH_EDGES, Icu_Hw_MockGetActivation(0U));
}

static void test_set_activation_invalid_reports_det(void)
{
    InitDriver();
    Det_Mock_Reset();

    Icu_SetActivationCondition(0U, (Icu_ActivationType)0x7FU);
    TEST_ASSERT_EQUAL_UINT8(ICU_E_PARAM_ACTIVATION, Det_MockData.ErrorId);
}

static void test_enable_disable_notification_reaches_backend(void)
{
    InitDriver();

    Icu_DisableNotification(0U);
    TEST_ASSERT_EQUAL(FALSE, Icu_Hw_MockIsNotificationEnabled(0U));

    Icu_EnableNotification(0U);
    TEST_ASSERT_EQUAL(TRUE, Icu_Hw_MockIsNotificationEnabled(0U));
}

static void test_set_mode_sleep_disables_running_notifications(void)
{
    uint32 buffer[4];

    InitDriver();
    Icu_StartTimestamp(1U, buffer, 4U, 0U);
    TEST_ASSERT_EQUAL(TRUE, Icu_Hw_MockIsNotificationEnabled(1U));

    Icu_SetMode(ICU_MODE_SLEEP);

    TEST_ASSERT_EQUAL(FALSE, Icu_Hw_MockIsNotificationEnabled(1U));
}

/*--------------------------------------------------------------------------------------------------
 * Input state / level / timestamp source
 *------------------------------------------------------------------------------------------------*/
static void test_get_input_state_consumes_the_flag(void)
{
    InitDriver();

    Icu_Hw_MockSetFlag(0U, TRUE);
    TEST_ASSERT_EQUAL(ICU_ACTIVE, Icu_GetInputState(0U));
    TEST_ASSERT_EQUAL(ICU_IDLE, Icu_GetInputState(0U));
}

static void test_get_input_level_reads_the_pin(void)
{
    InitDriver();

    Icu_Hw_MockSetInputLevel(0U, 1U);
    TEST_ASSERT_EQUAL_UINT8(1U, Icu_GetInputLevel(0U));

    Icu_Hw_MockSetInputLevel(0U, 0U);
    TEST_ASSERT_EQUAL_UINT8(0U, Icu_GetInputLevel(0U));
}

static void test_get_sys_timestamp_reads_the_time_base(void)
{
    InitDriver();

    Icu_Hw_MockSetTimeBase(0x12345678U);
    TEST_ASSERT_EQUAL_UINT32(0x12345678U, Icu_GetSysTimestamp());
}

static void test_check_wakeup_uses_the_channel_flag(void)
{
    InitDriver();
    Icu_EnableWakeup(0U);

    TEST_ASSERT_EQUAL(E_NOT_OK, Icu_CheckWakeup(0U));

    Icu_Hw_MockSetFlag(0U, TRUE);
    TEST_ASSERT_EQUAL(E_OK, Icu_CheckWakeup(0U));
}

/*--------------------------------------------------------------------------------------------------
 * Timestamp
 *------------------------------------------------------------------------------------------------*/
static void test_start_timestamp_null_buffer_reports_det(void)
{
    InitDriver();
    Det_Mock_Reset();

    Icu_StartTimestamp(1U, NULL_PTR, 4U, 0U);
    TEST_ASSERT_EQUAL_UINT8(ICU_E_PARAM_POINTER, Det_MockData.ErrorId);
}

static void test_start_timestamp_zero_size_reports_det(void)
{
    uint32 buffer[4];

    InitDriver();
    Det_Mock_Reset();

    Icu_StartTimestamp(1U, buffer, 0U, 0U);
    TEST_ASSERT_EQUAL_UINT8(ICU_E_PARAM_BUFFER_SIZE, Det_MockData.ErrorId);
}

static void test_start_timestamp_arms_the_channel(void)
{
    InitDriver();

    Icu_StartTimestamp(1U, TsBuffer, 4U, 0U);

    TEST_ASSERT_EQUAL(TRUE, Icu_Hw_MockIsArmed(1U));
    TEST_ASSERT_EQUAL_UINT8((uint8)ICU_MODE_TIMESTAMP, Icu_Hw_MockGetMeasurementMode(1U));
    TEST_ASSERT_EQUAL_UINT16(0U, Icu_GetTimestampIndex(1U));
}

static void test_start_timestamp_twice_reports_busy(void)
{
    InitDriver();
    Icu_StartTimestamp(1U, TsBuffer, 4U, 0U);
    Det_Mock_Reset();

    Icu_StartTimestamp(1U, TsBuffer, 4U, 0U);
    TEST_ASSERT_EQUAL_UINT8(ICU_E_BUSY, Det_MockData.ErrorId);
}

static void test_stop_timestamp_disarms_the_channel(void)
{
    InitDriver();
    Icu_StartTimestamp(1U, TsBuffer, 4U, 0U);

    Icu_StopTimestamp(1U);

    TEST_ASSERT_EQUAL(FALSE, Icu_Hw_MockIsArmed(1U));
    Det_Mock_Reset();
    TEST_ASSERT_EQUAL_UINT16(0U, Icu_GetTimestampIndex(1U));
    TEST_ASSERT_EQUAL_UINT8(ICU_E_STAMP_NOT_RUNNING, Det_MockData.ErrorId);
}

static void test_process_interrupt_stores_timestamp(void)
{
    InitDriver();
    Icu_StartTimestamp(1U, TsBuffer, 4U, 0U);

    Icu_Hw_MockSetCaptureValue(1U, 0x1234U);
    Icu_ProcessInterrupt(1U);

    TEST_ASSERT_EQUAL_UINT16(1U, Icu_GetTimestampIndex(1U));
    TEST_ASSERT_EQUAL_UINT32(0x1234U, TsBuffer[0]);
}

static void test_process_interrupt_linear_buffer_stops_when_full(void)
{
    InitDriver();
    Icu_StartTimestamp(1U, TsBuffer, 2U, 0U);

    Icu_ProcessInterrupt(1U);
    Icu_ProcessInterrupt(1U);

    TEST_ASSERT_EQUAL(FALSE, Icu_Hw_MockIsArmed(1U));
}

static void test_process_interrupt_circular_buffer_wraps(void)
{
    Channels[1].TimestampBufferType = ICU_CIRCULAR_BUFFER;
    InitDriver();
    Icu_StartTimestamp(1U, TsBuffer, 2U, 0U);

    Icu_ProcessInterrupt(1U);
    Icu_ProcessInterrupt(1U);

    TEST_ASSERT_EQUAL(TRUE, Icu_Hw_MockIsArmed(1U));
    TEST_ASSERT_EQUAL_UINT16(0U, Icu_GetTimestampIndex(1U));
}

static void test_process_interrupt_notifies_on_interval(void)
{
    InitDriver();
    Icu_StartTimestamp(1U, TsBuffer, 4U, 2U);

    Icu_ProcessInterrupt(1U);
    TEST_ASSERT_EQUAL_UINT32(0U, NotifyCount);

    Icu_ProcessInterrupt(1U);
    TEST_ASSERT_EQUAL_UINT32(1U, NotifyCount);
}

/*--------------------------------------------------------------------------------------------------
 * Signal measurement
 *------------------------------------------------------------------------------------------------*/
static void test_start_signal_measurement_arms_the_channel(void)
{
    InitDriver();

    Icu_StartSignalMeasurement(2U, ICU_PERIOD_TIME);

    TEST_ASSERT_EQUAL(TRUE, Icu_Hw_MockIsArmed(2U));
    TEST_ASSERT_EQUAL_UINT8((uint8)ICU_MODE_SIGNAL_MEASUREMENT, Icu_Hw_MockGetMeasurementMode(2U));
    TEST_ASSERT_EQUAL_UINT16(0U, Icu_GetTimeElapsed(2U));
}

static void test_process_interrupt_computes_period(void)
{
    InitDriver();
    Icu_StartSignalMeasurement(2U, ICU_PERIOD_TIME);

    Icu_Hw_MockSetCaptureValue(2U, 100U);
    Icu_ProcessInterrupt(2U);
    Icu_Hw_MockSetCaptureValue(2U, 300U);
    Icu_ProcessInterrupt(2U);

    TEST_ASSERT_EQUAL_UINT16(200U, Icu_GetTimeElapsed(2U));
}

static void test_process_interrupt_period_handles_counter_wraparound(void)
{
    InitDriver();
    Icu_StartSignalMeasurement(2U, ICU_PERIOD_TIME);

    Icu_Hw_MockSetCaptureValue(2U, 0xFF00U);
    Icu_ProcessInterrupt(2U);
    Icu_Hw_MockSetCaptureValue(2U, 0x0100U);
    Icu_ProcessInterrupt(2U);

    TEST_ASSERT_EQUAL_UINT16(0x0200U, Icu_GetTimeElapsed(2U));
}

static void test_get_duty_cycle_values_reports_measurements(void)
{
    Icu_DutyCycleType duty;

    InitDriver();
    Icu_StartSignalMeasurement(2U, ICU_DUTY_CYCLE);

    Icu_Hw_MockSetCaptureValue(2U, 200U);
    Icu_ProcessInterrupt(2U);
    Icu_Hw_MockSetCaptureValue(2U, 600U);
    Icu_ProcessInterrupt(2U);

    Icu_GetDutyCycleValues(2U, &duty);

    TEST_ASSERT_EQUAL_UINT16(400U, duty.PeriodTime);
    TEST_ASSERT_EQUAL_UINT16(200U, duty.ActiveTime);
}

static void test_get_duty_cycle_values_null_reports_det(void)
{
    InitDriver();
    Det_Mock_Reset();

    Icu_GetDutyCycleValues(2U, NULL_PTR);
    TEST_ASSERT_EQUAL_UINT8(ICU_E_PARAM_POINTER, Det_MockData.ErrorId);
}

static void test_stop_signal_measurement_disarms_the_channel(void)
{
    InitDriver();
    Icu_StartSignalMeasurement(2U, ICU_PERIOD_TIME);

    Icu_StopSignalMeasurement(2U);

    TEST_ASSERT_EQUAL(FALSE, Icu_Hw_MockIsArmed(2U));
}

/*--------------------------------------------------------------------------------------------------
 * Edge counting
 *------------------------------------------------------------------------------------------------*/
static void test_get_edge_numbers_before_enable_reports_det(void)
{
    InitDriver();
    Det_Mock_Reset();

    TEST_ASSERT_EQUAL_UINT16(0U, Icu_GetEdgeNumbers(3U));
    TEST_ASSERT_EQUAL_UINT8(ICU_E_EDGE_COUNTING_NOT_RUNNING, Det_MockData.ErrorId);
}

static void test_enable_edge_count_reads_the_hardware_counter(void)
{
    InitDriver();

    Icu_EnableEdgeCount(3U);
    TEST_ASSERT_EQUAL(TRUE, Icu_Hw_MockIsArmed(3U));

    Icu_Hw_MockSetCounter(3U, 42U);
    TEST_ASSERT_EQUAL_UINT16(42U, Icu_GetEdgeNumbers(3U));
}

static void test_reset_edge_count_clears_the_hardware_counter(void)
{
    InitDriver();
    Icu_EnableEdgeCount(3U);
    Icu_Hw_MockSetCounter(3U, 99U);

    Icu_ResetEdgeCount(3U);

    TEST_ASSERT_EQUAL_UINT32(0U, Icu_Hw_MockGetCounter(3U));
    TEST_ASSERT_EQUAL_UINT16(0U, Icu_GetEdgeNumbers(3U));
}

static void test_disable_edge_count_disarms_the_channel(void)
{
    InitDriver();
    Icu_EnableEdgeCount(3U);

    Icu_DisableEdgeCount(3U);

    TEST_ASSERT_EQUAL(FALSE, Icu_Hw_MockIsArmed(3U));
}

/*--------------------------------------------------------------------------------------------------
 * Interrupt dispatch
 *------------------------------------------------------------------------------------------------*/
static void test_process_interrupt_edge_detect_notifies(void)
{
    InitDriver();
    Icu_EnableNotification(0U);

    Icu_ProcessInterrupt(0U);

    TEST_ASSERT_EQUAL_UINT32(1U, NotifyCount);

    /* The interrupt consumed the flag; a new edge must be reported by polling. */
    Icu_Hw_MockSetFlag(0U, TRUE);
    TEST_ASSERT_EQUAL(ICU_ACTIVE, Icu_GetInputState(0U));
}

static void test_process_interrupt_edge_count_notifies(void)
{
    InitDriver();
    Icu_EnableEdgeCount(3U);

    Icu_ProcessInterrupt(3U);

    TEST_ASSERT_EQUAL_UINT32(1U, NotifyCount);
}

static void test_process_interrupt_invalid_channel_is_ignored(void)
{
    InitDriver();

    Icu_ProcessInterrupt(ICU_NUM_CHANNELS);

    TEST_ASSERT_EQUAL_UINT32(0U, NotifyCount);
}

static void test_process_interrupt_before_init_is_ignored(void)
{
    Icu_ProcessInterrupt(0U);

    TEST_ASSERT_EQUAL_UINT32(0U, NotifyCount);
}

/*--------------------------------------------------------------------------------------------------
 * Version info
 *------------------------------------------------------------------------------------------------*/
static void test_get_version_info(void)
{
    Std_VersionInfoType info;

    Icu_GetVersionInfo(&info);
    TEST_ASSERT_EQUAL_UINT16(ICU_VENDOR_ID, info.vendorID);
    TEST_ASSERT_EQUAL_UINT16(ICU_MODULE_ID, info.moduleID);
    TEST_ASSERT_EQUAL_UINT8(ICU_SW_MAJOR_VERSION, info.sw_major_version);
}

/*--------------------------------------------------------------------------------------------------
 * Runner
 *------------------------------------------------------------------------------------------------*/
int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_init_null_reports_det);
    RUN_TEST(test_init_configures_every_channel);
    RUN_TEST(test_init_twice_reports_already_initialized);
    RUN_TEST(test_init_too_many_channels_reports_config_error);
    RUN_TEST(test_init_rejects_prescaler_above_capability);
    RUN_TEST(test_deinit_before_init_reports_uninit);
    RUN_TEST(test_deinit_after_init_disarms_channels);

    RUN_TEST(test_edge_detection_channel_is_armed_at_init);
    RUN_TEST(test_timestamp_channel_is_not_armed_at_init);
    RUN_TEST(test_set_activation_programs_backend);
    RUN_TEST(test_set_activation_invalid_reports_det);
    RUN_TEST(test_enable_disable_notification_reaches_backend);
    RUN_TEST(test_set_mode_sleep_disables_running_notifications);

    RUN_TEST(test_get_input_state_consumes_the_flag);
    RUN_TEST(test_get_input_level_reads_the_pin);
    RUN_TEST(test_get_sys_timestamp_reads_the_time_base);
    RUN_TEST(test_check_wakeup_uses_the_channel_flag);

    RUN_TEST(test_start_timestamp_null_buffer_reports_det);
    RUN_TEST(test_start_timestamp_zero_size_reports_det);
    RUN_TEST(test_start_timestamp_arms_the_channel);
    RUN_TEST(test_start_timestamp_twice_reports_busy);
    RUN_TEST(test_stop_timestamp_disarms_the_channel);
    RUN_TEST(test_process_interrupt_stores_timestamp);
    RUN_TEST(test_process_interrupt_linear_buffer_stops_when_full);
    RUN_TEST(test_process_interrupt_circular_buffer_wraps);
    RUN_TEST(test_process_interrupt_notifies_on_interval);

    RUN_TEST(test_start_signal_measurement_arms_the_channel);
    RUN_TEST(test_process_interrupt_computes_period);
    RUN_TEST(test_process_interrupt_period_handles_counter_wraparound);
    RUN_TEST(test_get_duty_cycle_values_reports_measurements);
    RUN_TEST(test_get_duty_cycle_values_null_reports_det);
    RUN_TEST(test_stop_signal_measurement_disarms_the_channel);

    RUN_TEST(test_get_edge_numbers_before_enable_reports_det);
    RUN_TEST(test_enable_edge_count_reads_the_hardware_counter);
    RUN_TEST(test_reset_edge_count_clears_the_hardware_counter);
    RUN_TEST(test_disable_edge_count_disarms_the_channel);

    RUN_TEST(test_process_interrupt_edge_detect_notifies);
    RUN_TEST(test_process_interrupt_edge_count_notifies);
    RUN_TEST(test_process_interrupt_invalid_channel_is_ignored);
    RUN_TEST(test_process_interrupt_before_init_is_ignored);

    RUN_TEST(test_get_version_info);

    return UNITY_END();
}
