/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Mcu unavailable-provider tests (S32K312)
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "mock_det.h"
#include "Mcu.h"
#include "Mcu_Hw.h"

static const Mcu_PllConfigType Mcu_TestPllConfig =
{
    0x40000000U, 1U, 100U, 2U, 1U, TRUE
};

static const Mcu_ClockConfigType Mcu_TestClockConfig =
{
    0x40000000U, &Mcu_TestPllConfig, 1U, 1U, 2U, 3U, 4U
};

static const Mcu_ModeConfigType Mcu_TestModeConfigs[] =
{
    { MCU_MODE_RUN },
    { MCU_MODE_SLEEP }
};

static const Mcu_ConfigType Mcu_TestConfig =
{
    0U,
    160000000U,
    100U,
    1U,
    TRUE,
    NULL_PTR,
    0U,
    &Mcu_TestClockConfig,
    1U,
    Mcu_TestModeConfigs,
    2U
};

void setUp(void)
{
    Det_Mock_Reset();
}

void tearDown(void)
{
}

static void test_Mcu_S32K312WithoutVendorDriver_ShouldReportNoCapabilities(void)
{
    const Mcu_Hw_CapabilitiesType* capabilities = Mcu_Hw_GetCapabilities();

    TEST_ASSERT_NOT_NULL(capabilities);
    TEST_ASSERT_FALSE(capabilities->SupportsClockConfig);
    TEST_ASSERT_FALSE(capabilities->SupportsModeControl);
    TEST_ASSERT_FALSE(capabilities->SupportsRamInit);
}

static void test_Mcu_S32K312ProviderOperations_ShouldAllFail(void)
{
    const Mcu_RamSectionType ramSection = { 0x20000000U, 0x100U, 0x5AU };

    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_Hw_Init(&Mcu_TestConfig));
    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_Hw_InitClock(&Mcu_TestClockConfig));
    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_Hw_DistributePllClock());
    TEST_ASSERT_EQUAL(MCU_PLL_STATUS_UNDEFINED, Mcu_Hw_GetPllStatus());
    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_Hw_SetMode(MCU_MODE_SLEEP));
    TEST_ASSERT_EQUAL(MCU_RST_UNDEFINED, Mcu_Hw_GetResetReason());
    TEST_ASSERT_EQUAL_UINT32(0U, Mcu_Hw_GetResetRawValue());
    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_Hw_PerformReset());
    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_Hw_InitRamSection(&ramSection));
}

static void test_Mcu_S32K312Init_ShouldFailAndKeepDriverUninitialized(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_Init(&Mcu_TestConfig));

    TEST_ASSERT_TRUE(Det_MockData.LastCallValid);
    TEST_ASSERT_EQUAL_UINT(MCU_MODULE_ID, Det_MockData.ModuleId);
    TEST_ASSERT_EQUAL_UINT8(MCU_SID_INIT, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT8(MCU_E_INIT_FAILED, Det_MockData.ErrorId);

    /* Nothing may pretend to work after a failed initialization. */
    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_InitClock(0U));
    TEST_ASSERT_EQUAL_UINT8(MCU_SID_INIT_CLOCK, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT8(MCU_E_UNINIT, Det_MockData.ErrorId);

    Mcu_DistributePllClock();
    TEST_ASSERT_EQUAL_UINT8(MCU_SID_DISTRIBUTE_PLL_CLOCK, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT8(MCU_E_UNINIT, Det_MockData.ErrorId);

    TEST_ASSERT_EQUAL(MCU_PLL_STATUS_UNDEFINED, Mcu_GetPllStatus());
    TEST_ASSERT_EQUAL_UINT8(MCU_SID_GET_PLL_STATUS, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT8(MCU_E_UNINIT, Det_MockData.ErrorId);

    Mcu_SetMode(MCU_MODE_RUN);
    TEST_ASSERT_EQUAL_UINT8(MCU_SID_SET_MODE, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT8(MCU_E_UNINIT, Det_MockData.ErrorId);

    TEST_ASSERT_EQUAL(MCU_RST_UNDEFINED, Mcu_GetResetReason());
    TEST_ASSERT_EQUAL_UINT8(MCU_SID_GET_RESET_REASON, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT8(MCU_E_UNINIT, Det_MockData.ErrorId);

    TEST_ASSERT_EQUAL_UINT32(0U, Mcu_GetResetRawValue());
    TEST_ASSERT_EQUAL_UINT8(MCU_SID_GET_RESET_RAW_VALUE, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT8(MCU_E_UNINIT, Det_MockData.ErrorId);

    Mcu_PerformReset();
    TEST_ASSERT_EQUAL_UINT8(MCU_SID_PERFORM_RESET, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT8(MCU_E_UNINIT, Det_MockData.ErrorId);

    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_InitRamSection(0U));
    TEST_ASSERT_EQUAL_UINT8(MCU_SID_INIT_RAM_SECTION, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT8(MCU_E_UNINIT, Det_MockData.ErrorId);

    TEST_ASSERT_EQUAL(MCU_RAMSTATE_INVALID, Mcu_GetRamState());
    TEST_ASSERT_EQUAL_UINT8(MCU_SID_GET_RAM_STATE, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT8(MCU_E_UNINIT, Det_MockData.ErrorId);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_Mcu_S32K312WithoutVendorDriver_ShouldReportNoCapabilities);
    RUN_TEST(test_Mcu_S32K312ProviderOperations_ShouldAllFail);
    RUN_TEST(test_Mcu_S32K312Init_ShouldFailAndKeepDriverUninitialized);
    return UNITY_END();
}
