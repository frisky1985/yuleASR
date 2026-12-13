/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Wdg - hardware backend contract tests
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *================================================================================================*/

#include "unity.h"

#include "Wdg.h"
#include "Wdg_Hw.h"
#include "Wdg_Hw_Mock.h"

extern void Wdg_TestReset(void);

static Wdg_ModeSettingsType FastSettings;
static Wdg_ModeSettingsType SlowSettings;
static Wdg_ConfigType       TestConfig;

void setUp(void)
{
    Wdg_TestReset();
    Wdg_Hw_MockReset();

    FastSettings.TimeoutPeriod      = 500U;
    FastSettings.ClockPrescaler     = WDG_PRESCALER_1;
    FastSettings.WindowModeEnabled  = FALSE;
    FastSettings.WindowStart        = 0U;
    FastSettings.WindowEnd          = 500U;
    FastSettings.InterruptMode      = FALSE;
    FastSettings.TimeoutPreWarningUs = 0U;

    SlowSettings = FastSettings;
    SlowSettings.TimeoutPeriod = 1000U;

    TestConfig.BaseAddress              = 0U;
    TestConfig.FastModeSettings         = FastSettings;
    TestConfig.SlowModeSettings         = SlowSettings;
    TestConfig.InitialMode              = WDGIF_FAST_MODE;
    TestConfig.DefaultTimeout           = 500U;
    TestConfig.DevErrorDetect           = TRUE;
    TestConfig.VersionInfoApi           = TRUE;
    TestConfig.DisableAllowed           = TRUE;
    TestConfig.PreWarningCallback       = NULL_PTR;
    TestConfig.WindowViolationCallback  = NULL_PTR;
}

void tearDown(void)
{
}

static void InitDefault(void)
{
    Wdg_Init(&TestConfig);
}

/*--------------------------------------------------------------------------------------------------
 * Initialisation
 *------------------------------------------------------------------------------------------------*/
static void test_init_fast_mode_enables_watchdog(void)
{
    InitDefault();

    TEST_ASSERT_EQUAL(WDG_STATE_RUNNING, Wdg_GetStatus());
    TEST_ASSERT_TRUE(Wdg_Hw_IsEnabled());
    TEST_ASSERT_TRUE(Wdg_Hw_MockIsConfigured());
    TEST_ASSERT_EQUAL_UINT16(500U, Wdg_Hw_MockGetTimeout());
}

static void test_init_off_mode_stays_idle(void)
{
    TestConfig.InitialMode = WDGIF_OFF_MODE;
    InitDefault();

    TEST_ASSERT_EQUAL(WDG_STATE_IDLE, Wdg_GetStatus());
    TEST_ASSERT_FALSE(Wdg_Hw_IsEnabled());
    TEST_ASSERT_FALSE(Wdg_Hw_MockIsConfigured());
}

static void test_init_null_config_is_ignored(void)
{
    Wdg_Init(NULL_PTR);
    TEST_ASSERT_EQUAL(WDG_STATE_UNINIT, Wdg_GetStatus());
}

static void test_second_init_is_ignored(void)
{
    InitDefault();

    TestConfig.FastModeSettings.TimeoutPeriod = 100U;
    Wdg_Init(&TestConfig);

    TEST_ASSERT_EQUAL_UINT16(500U, Wdg_Hw_MockGetTimeout());
}

static void test_init_rejects_zero_timeout(void)
{
    TestConfig.FastModeSettings.TimeoutPeriod = 0U;
    InitDefault();

    TEST_ASSERT_EQUAL(WDG_STATE_ERROR, Wdg_GetStatus());
    TEST_ASSERT_FALSE(Wdg_Hw_IsEnabled());
}

static void test_init_reports_configure_failure(void)
{
    Wdg_Hw_MockSetConfigureFails(TRUE);
    InitDefault();

    TEST_ASSERT_EQUAL(WDG_STATE_ERROR, Wdg_GetStatus());
    TEST_ASSERT_FALSE(Wdg_Hw_IsEnabled());
}

static void test_init_slow_mode_uses_slow_settings(void)
{
    TestConfig.InitialMode = WDGIF_SLOW_MODE;
    InitDefault();

    TEST_ASSERT_EQUAL_UINT16(1000U, Wdg_Hw_MockGetTimeout());
    TEST_ASSERT_EQUAL(WDG_STATE_RUNNING, Wdg_GetStatus());
}

/*--------------------------------------------------------------------------------------------------
 * Mode switching
 *------------------------------------------------------------------------------------------------*/
static void test_set_mode_before_init_returns_not_ok(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, Wdg_SetMode(WDGIF_SLOW_MODE));
}

static void test_set_mode_slow_updates_timeout(void)
{
    InitDefault();
    TEST_ASSERT_EQUAL(E_OK, Wdg_SetMode(WDGIF_SLOW_MODE));

    TEST_ASSERT_EQUAL_UINT16(1000U, Wdg_Hw_MockGetTimeout());
    TEST_ASSERT_EQUAL(WDG_STATE_RUNNING, Wdg_GetStatus());
}

static void test_set_mode_off_rejected_by_default(void)
{
    InitDefault();
    TEST_ASSERT_EQUAL(E_NOT_OK, Wdg_SetMode(WDGIF_OFF_MODE));
}

static void test_set_mode_invalid_value_returns_not_ok(void)
{
    InitDefault();
    TEST_ASSERT_EQUAL(E_NOT_OK, Wdg_SetMode((WdgIf_ModeType)7));
}

static void test_set_mode_from_off_starts_watchdog(void)
{
    TestConfig.InitialMode = WDGIF_OFF_MODE;
    InitDefault();
    TEST_ASSERT_EQUAL(WDG_STATE_IDLE, Wdg_GetStatus());

    TEST_ASSERT_EQUAL(E_OK, Wdg_SetMode(WDGIF_FAST_MODE));
    TEST_ASSERT_EQUAL(WDG_STATE_RUNNING, Wdg_GetStatus());
    TEST_ASSERT_TRUE(Wdg_Hw_IsEnabled());
}

/*--------------------------------------------------------------------------------------------------
 * Triggering
 *------------------------------------------------------------------------------------------------*/
static void test_trigger_before_init_is_ignored(void)
{
    Wdg_Trigger();
    TEST_ASSERT_EQUAL_UINT32(0U, Wdg_Hw_MockGetTriggerCount());
}

static void test_trigger_in_off_mode_is_ignored(void)
{
    TestConfig.InitialMode = WDGIF_OFF_MODE;
    InitDefault();

    Wdg_Trigger();
    TEST_ASSERT_EQUAL_UINT32(0U, Wdg_Hw_MockGetTriggerCount());
}

static void test_trigger_in_running_mode_reaches_backend(void)
{
    InitDefault();
    Wdg_Trigger();

    TEST_ASSERT_EQUAL_UINT32(1U, Wdg_Hw_MockGetTriggerCount());
    TEST_ASSERT_EQUAL_UINT32(1U, Wdg_GetTriggerCounter());
}

static void test_trigger_outside_window_is_rejected(void)
{
    FastSettings.WindowModeEnabled = TRUE;
    FastSettings.WindowStart = 10U;
    FastSettings.WindowEnd   = 400U;
    TestConfig.FastModeSettings = FastSettings;
    InitDefault();

    Wdg_Trigger();
    TEST_ASSERT_EQUAL_UINT32(0U, Wdg_Hw_MockGetTriggerCount());
    TEST_ASSERT_EQUAL_UINT32(0U, Wdg_GetTriggerCounter());
}

static void test_trigger_inside_window_is_accepted(void)
{
    FastSettings.WindowModeEnabled = TRUE;
    FastSettings.WindowStart = 0U;
    FastSettings.WindowEnd   = 400U;
    TestConfig.FastModeSettings = FastSettings;
    InitDefault();

    Wdg_Trigger();
    TEST_ASSERT_EQUAL_UINT32(1U, Wdg_Hw_MockGetTriggerCount());
}

/*--------------------------------------------------------------------------------------------------
 * Trigger condition
 *------------------------------------------------------------------------------------------------*/
static void test_set_trigger_condition_before_init_returns_not_ok(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, Wdg_SetTriggerCondition(100U));
}

static void test_set_trigger_condition_updates_timeout(void)
{
    InitDefault();
    TEST_ASSERT_EQUAL(E_OK, Wdg_SetTriggerCondition(800U));

    TEST_ASSERT_EQUAL_UINT16(800U, Wdg_Hw_MockGetTimeout());
    TEST_ASSERT_EQUAL_UINT32(1U, Wdg_Hw_MockGetTriggerCount());
}

static void test_set_trigger_condition_zero_returns_not_ok(void)
{
    InitDefault();
    TEST_ASSERT_EQUAL(E_NOT_OK, Wdg_SetTriggerCondition(0U));
}

static void test_set_trigger_condition_above_max_returns_not_ok(void)
{
    InitDefault();
    TEST_ASSERT_EQUAL(E_NOT_OK, Wdg_SetTriggerCondition((uint16)(WDG_MAX_TIMEOUT + 1U)));
}

/*--------------------------------------------------------------------------------------------------
 * Timeout conversion / misc
 *------------------------------------------------------------------------------------------------*/
static void test_calculate_timeout_value(void)
{
    TEST_ASSERT_EQUAL_UINT16(3276U, Wdg_CalculateTimeoutValue(100U));
}

static void test_calculate_timeout_zero_is_zero(void)
{
    TEST_ASSERT_EQUAL_UINT16(0U, Wdg_CalculateTimeoutValue(0U));
}

static void test_calculate_timeout_saturates(void)
{
    TEST_ASSERT_EQUAL_UINT16(0xFFFFU, Wdg_CalculateTimeoutValue(65535U));
}

static void test_get_base_addr_is_deprecated(void)
{
    TEST_ASSERT_EQUAL_UINT32(0U, Wdg_GetBaseAddr());
}

static void test_get_last_trigger_time(void)
{
    InitDefault();
    TEST_ASSERT_EQUAL_UINT32(0U, Wdg_GetLastTriggerTime());
}

static void test_get_version_info(void)
{
    Std_VersionInfoType info;

    Wdg_GetVersionInfo(&info);
    TEST_ASSERT_EQUAL(WDG_VENDOR_ID, info.vendorID);
    TEST_ASSERT_EQUAL(WDG_MODULE_ID, info.moduleID);
    TEST_ASSERT_EQUAL(WDG_SW_MAJOR_VERSION, info.sw_major_version);
    TEST_ASSERT_EQUAL(WDG_SW_MINOR_VERSION, info.sw_minor_version);
    TEST_ASSERT_EQUAL(WDG_SW_PATCH_VERSION, info.sw_patch_version);
}

static void test_get_version_info_null_is_ignored(void)
{
    Wdg_GetVersionInfo(NULL_PTR);
    TEST_ASSERT_TRUE(TRUE);
}

/*--------------------------------------------------------------------------------------------------
 * Runner
 *------------------------------------------------------------------------------------------------*/
int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_init_fast_mode_enables_watchdog);
    RUN_TEST(test_init_off_mode_stays_idle);
    RUN_TEST(test_init_null_config_is_ignored);
    RUN_TEST(test_second_init_is_ignored);
    RUN_TEST(test_init_rejects_zero_timeout);
    RUN_TEST(test_init_reports_configure_failure);
    RUN_TEST(test_init_slow_mode_uses_slow_settings);

    RUN_TEST(test_set_mode_before_init_returns_not_ok);
    RUN_TEST(test_set_mode_slow_updates_timeout);
    RUN_TEST(test_set_mode_off_rejected_by_default);
    RUN_TEST(test_set_mode_invalid_value_returns_not_ok);
    RUN_TEST(test_set_mode_from_off_starts_watchdog);

    RUN_TEST(test_trigger_before_init_is_ignored);
    RUN_TEST(test_trigger_in_off_mode_is_ignored);
    RUN_TEST(test_trigger_in_running_mode_reaches_backend);
    RUN_TEST(test_trigger_outside_window_is_rejected);
    RUN_TEST(test_trigger_inside_window_is_accepted);

    RUN_TEST(test_set_trigger_condition_before_init_returns_not_ok);
    RUN_TEST(test_set_trigger_condition_updates_timeout);
    RUN_TEST(test_set_trigger_condition_zero_returns_not_ok);
    RUN_TEST(test_set_trigger_condition_above_max_returns_not_ok);

    RUN_TEST(test_calculate_timeout_value);
    RUN_TEST(test_calculate_timeout_zero_is_zero);
    RUN_TEST(test_calculate_timeout_saturates);
    RUN_TEST(test_get_base_addr_is_deprecated);
    RUN_TEST(test_get_last_trigger_time);
    RUN_TEST(test_get_version_info);
    RUN_TEST(test_get_version_info_null_is_ignored);

    return UNITY_END();
}
