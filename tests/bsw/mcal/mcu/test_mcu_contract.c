/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Mcu hardware-backend contract tests
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "mock_det.h"
#include "Mcu.h"
#include "Mcu_Hw_Mock.h"

static const Mcu_RamSectionType Mcu_TestRamSections[] =
{
    { 0x20000000U, 0x100U, 0x5AU }
};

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
    { MCU_MODE_SLEEP },
    { MCU_MODE_DEEP_SLEEP },
    { MCU_MODE_RESET }
};

static const Mcu_ConfigType Mcu_TestConfig =
{
    0U,
    160000000U,
    100U,
    1U,
    TRUE,
    Mcu_TestRamSections,
    1U,
    &Mcu_TestClockConfig,
    1U,
    Mcu_TestModeConfigs,
    4U
};

/* Mcu.c keeps its driver state in file-scope statics and has no DeInit API.
 * The driver is therefore initialized once (test order matters) and later
 * tests build on that state, observing it through the public getters. */

static void Mcu_AssertDet(uint8 ApiId, uint8 ErrorId)
{
    TEST_ASSERT_TRUE(Det_MockData.LastCallValid);
    TEST_ASSERT_EQUAL_UINT(MCU_MODULE_ID, Det_MockData.ModuleId);
    TEST_ASSERT_EQUAL_UINT(MCU_INSTANCE_ID, Det_MockData.InstanceId);
    TEST_ASSERT_EQUAL_UINT(ApiId, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT(ErrorId, Det_MockData.ErrorId);
}

void setUp(void)
{
    Mcu_Hw_MockReset();
    Det_Mock_Reset();
}

void tearDown(void)
{
}

static void test_Mcu_UninitializedApis_ShouldReportUninit(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_InitClock(0U));
    Mcu_AssertDet(MCU_SID_INIT_CLOCK, MCU_E_UNINIT);

    Mcu_DistributePllClock();
    Mcu_AssertDet(MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_UNINIT);

    TEST_ASSERT_EQUAL(MCU_PLL_STATUS_UNDEFINED, Mcu_GetPllStatus());
    Mcu_AssertDet(MCU_SID_GET_PLL_STATUS, MCU_E_UNINIT);

    Mcu_SetMode(MCU_MODE_RUN);
    Mcu_AssertDet(MCU_SID_SET_MODE, MCU_E_UNINIT);

    TEST_ASSERT_EQUAL(MCU_RST_UNDEFINED, Mcu_GetResetReason());
    Mcu_AssertDet(MCU_SID_GET_RESET_REASON, MCU_E_UNINIT);

    TEST_ASSERT_EQUAL_UINT32(0U, Mcu_GetResetRawValue());
    Mcu_AssertDet(MCU_SID_GET_RESET_RAW_VALUE, MCU_E_UNINIT);

    Mcu_PerformReset();
    Mcu_AssertDet(MCU_SID_PERFORM_RESET, MCU_E_UNINIT);

    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_InitRamSection(0U));
    Mcu_AssertDet(MCU_SID_INIT_RAM_SECTION, MCU_E_UNINIT);

    TEST_ASSERT_EQUAL(MCU_RAMSTATE_INVALID, Mcu_GetRamState());
    Mcu_AssertDet(MCU_SID_GET_RAM_STATE, MCU_E_UNINIT);
}

static void test_Mcu_Init_NullConfig_ShouldReportParamConfig(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_Init(NULL_PTR));
    Mcu_AssertDet(MCU_SID_INIT, MCU_E_PARAM_CONFIG);

    TEST_ASSERT_EQUAL_UINT32(0U, Mcu_Hw_MockGetInitCount());
}

static void test_Mcu_Init_BackendFailure_ShouldStayUninitialized(void)
{
    Mcu_Hw_MockSetInitResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_Init(&Mcu_TestConfig));
    Mcu_AssertDet(MCU_SID_INIT, MCU_E_INIT_FAILED);

    TEST_ASSERT_EQUAL_UINT32(1U, Mcu_Hw_MockGetInitCount());
    TEST_ASSERT_EQUAL(MCU_PLL_STATUS_UNDEFINED, Mcu_GetPllStatus());
    Mcu_AssertDet(MCU_SID_GET_PLL_STATUS, MCU_E_UNINIT);
}

static void test_Mcu_Init_RamCapabilityMissing_ShouldFailAndStayUninitialized(void)
{
    Mcu_Hw_MockSetCapabilities(TRUE, TRUE, FALSE);

    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_Init(&Mcu_TestConfig));
    Mcu_AssertDet(MCU_SID_INIT, MCU_E_INIT_FAILED);

    TEST_ASSERT_EQUAL_UINT32(0U, Mcu_Hw_MockGetRamInitCount());
    TEST_ASSERT_EQUAL(MCU_PLL_STATUS_UNDEFINED, Mcu_GetPllStatus());
    Mcu_AssertDet(MCU_SID_GET_PLL_STATUS, MCU_E_UNINIT);
}

static void test_Mcu_Init_ShouldInitializeConfiguredRamSections(void)
{
    TEST_ASSERT_EQUAL(E_OK, Mcu_Init(&Mcu_TestConfig));
    TEST_ASSERT_FALSE(Det_MockData.LastCallValid);

    TEST_ASSERT_EQUAL_UINT32(1U, Mcu_Hw_MockGetInitCount());
    TEST_ASSERT_EQUAL_UINT32(1U, Mcu_Hw_MockGetRamInitCount());
    TEST_ASSERT_EQUAL_UINT32(0x20000000U, Mcu_Hw_MockGetLastRamBaseAddr());
    TEST_ASSERT_EQUAL_UINT32(0x100U, Mcu_Hw_MockGetLastRamSize());
    TEST_ASSERT_EQUAL(MCU_RAMSTATE_INITIALIZED, Mcu_GetRamState());
}

static void test_Mcu_Init_SecondCall_ShouldReportAlreadyInitialized(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_Init(&Mcu_TestConfig));
    Mcu_AssertDet(MCU_SID_INIT, MCU_E_ALREADY_INITIALIZED);
}

static void test_Mcu_InitClock_InvalidSetting_ShouldReportParamClock(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_InitClock(1U));
    Mcu_AssertDet(MCU_SID_INIT_CLOCK, MCU_E_PARAM_CLOCK);
    TEST_ASSERT_EQUAL_UINT32(0U, Mcu_Hw_MockGetClockCount());
}

static void test_Mcu_InitClock_BackendFailure_ShouldLeaveClockUnconfigured(void)
{
    Mcu_Hw_MockSetClockResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_InitClock(0U));
    TEST_ASSERT_EQUAL_UINT32(1U, Mcu_Hw_MockGetClockCount());

    /* No clock was accepted, so distribution must be refused as unlocked. */
    Mcu_DistributePllClock();
    Mcu_AssertDet(MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_PLL_NOT_LOCKED);
}

static void test_Mcu_InitClock_ShouldDelegateToBackend(void)
{
    TEST_ASSERT_EQUAL(E_OK, Mcu_InitClock(0U));

    TEST_ASSERT_EQUAL_UINT32(1U, Mcu_Hw_MockGetClockCount());
    TEST_ASSERT_EQUAL_UINT32(2U, Mcu_Hw_MockGetLastArmDiv());
}

static void test_Mcu_InitClock_BackendUnsupported_ShouldReportInitFailed(void)
{
    Mcu_Hw_MockSetCapabilities(FALSE, TRUE, TRUE);

    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_InitClock(0U));
    Mcu_AssertDet(MCU_SID_INIT_CLOCK, MCU_E_INIT_FAILED);
    TEST_ASSERT_EQUAL_UINT32(0U, Mcu_Hw_MockGetClockCount());
}

static void test_Mcu_DistributePllClock_BackendFailure_ShouldReportPllNotLocked(void)
{
    Mcu_Hw_MockSetDistributeResult(E_NOT_OK);

    Mcu_DistributePllClock();
    Mcu_AssertDet(MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_PLL_NOT_LOCKED);
}

static void test_Mcu_DistributePllClock_ShouldDelegateToBackend(void)
{
    Mcu_DistributePllClock();

    TEST_ASSERT_EQUAL_UINT32(1U, Mcu_Hw_MockGetDistributeCount());
    TEST_ASSERT_FALSE(Det_MockData.LastCallValid);
}

static void test_Mcu_DistributePllClock_BackendUnsupported_ShouldReportInitFailed(void)
{
    Mcu_Hw_MockSetCapabilities(FALSE, TRUE, TRUE);

    Mcu_DistributePllClock();
    Mcu_AssertDet(MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_INIT_FAILED);
    TEST_ASSERT_EQUAL_UINT32(0U, Mcu_Hw_MockGetDistributeCount());
}

static void test_Mcu_GetPllStatus_ShouldReturnBackendStatus(void)
{
    Mcu_Hw_MockSetPllStatus(MCU_PLL_STATUS_LOCKED);
    TEST_ASSERT_EQUAL(MCU_PLL_STATUS_LOCKED, Mcu_GetPllStatus());

    Mcu_Hw_MockSetPllStatus(MCU_PLL_STATUS_UNLOCKED);
    TEST_ASSERT_EQUAL(MCU_PLL_STATUS_UNLOCKED, Mcu_GetPllStatus());
}

static void test_Mcu_GetPllStatus_BackendUnsupported_ShouldReturnUndefined(void)
{
    Mcu_Hw_MockSetCapabilities(FALSE, TRUE, TRUE);

    TEST_ASSERT_EQUAL(MCU_PLL_STATUS_UNDEFINED, Mcu_GetPllStatus());
}

static void test_Mcu_SetMode_InvalidMode_ShouldReportParamMode(void)
{
    Mcu_SetMode(4U);
    Mcu_AssertDet(MCU_SID_SET_MODE, MCU_E_PARAM_MODE);
    TEST_ASSERT_EQUAL_UINT32(0U, Mcu_Hw_MockGetModeCount());
}

static void test_Mcu_SetMode_ShouldDelegateToBackend(void)
{
    Mcu_SetMode(MCU_MODE_SLEEP);

    TEST_ASSERT_EQUAL_UINT32(1U, Mcu_Hw_MockGetModeCount());
    TEST_ASSERT_EQUAL_UINT8(MCU_MODE_SLEEP, Mcu_Hw_MockGetLastMode());
}

static void test_Mcu_SetMode_BackendUnsupported_ShouldReportInitFailed(void)
{
    Mcu_Hw_MockSetCapabilities(TRUE, FALSE, TRUE);

    Mcu_SetMode(MCU_MODE_RUN);
    Mcu_AssertDet(MCU_SID_SET_MODE, MCU_E_INIT_FAILED);
    TEST_ASSERT_EQUAL_UINT32(0U, Mcu_Hw_MockGetModeCount());
}

static void test_Mcu_GetResetReason_And_RawValue_ShouldComeFromBackend(void)
{
    Mcu_Hw_MockSetResetReason(MCU_RST_WATCHDOG);
    Mcu_Hw_MockSetResetRawValue(0x00000010U);

    TEST_ASSERT_EQUAL(MCU_RST_WATCHDOG, Mcu_GetResetReason());
    TEST_ASSERT_EQUAL_UINT32(0x00000010U, Mcu_GetResetRawValue());
}

static void test_Mcu_InitRamSection_InvalidIndex_ShouldReportParamRamSection(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_InitRamSection(1U));
    Mcu_AssertDet(MCU_SID_INIT_RAM_SECTION, MCU_E_PARAM_RAMSECTION);
}

static void test_Mcu_InitRamSection_BackendFailure_ShouldReturnNotOk(void)
{
    Mcu_Hw_MockSetRamInitResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_InitRamSection(0U));
    TEST_ASSERT_EQUAL_UINT32(1U, Mcu_Hw_MockGetRamInitCount());
}

static void test_Mcu_InitRamSection_ShouldDelegateToBackend(void)
{
    TEST_ASSERT_EQUAL(E_OK, Mcu_InitRamSection(0U));

    TEST_ASSERT_EQUAL_UINT32(1U, Mcu_Hw_MockGetRamInitCount());
    TEST_ASSERT_EQUAL(MCU_RAMSTATE_INITIALIZED, Mcu_GetRamState());
}

static void test_Mcu_InitRamSection_BackendUnsupported_ShouldReportInitFailed(void)
{
    Mcu_Hw_MockSetCapabilities(TRUE, TRUE, FALSE);

    TEST_ASSERT_EQUAL(E_NOT_OK, Mcu_InitRamSection(0U));
    Mcu_AssertDet(MCU_SID_INIT_RAM_SECTION, MCU_E_INIT_FAILED);
    TEST_ASSERT_EQUAL_UINT32(0U, Mcu_Hw_MockGetRamInitCount());
}

static void test_Mcu_PerformReset_BackendFailure_ShouldReportInitFailed(void)
{
    Mcu_Hw_MockSetResetResult(E_NOT_OK);

    Mcu_PerformReset();
    Mcu_AssertDet(MCU_SID_PERFORM_RESET, MCU_E_INIT_FAILED);
}

static void test_Mcu_PerformReset_ShouldDelegateToBackend(void)
{
    Mcu_PerformReset();

    TEST_ASSERT_EQUAL_UINT32(1U, Mcu_Hw_MockGetResetCount());
    TEST_ASSERT_FALSE(Det_MockData.LastCallValid);
}

static void test_Mcu_GetVersionInfo_ShouldFillVersionInfo(void)
{
    Std_VersionInfoType versionInfo;

    Mcu_GetVersionInfo(&versionInfo);

    TEST_ASSERT_EQUAL_UINT16(MCU_VENDOR_ID, versionInfo.vendorID);
    TEST_ASSERT_EQUAL_UINT16(MCU_MODULE_ID, versionInfo.moduleID);
    TEST_ASSERT_EQUAL_UINT8(MCU_SW_MAJOR_VERSION, versionInfo.sw_major_version);
    TEST_ASSERT_EQUAL_UINT8(MCU_SW_MINOR_VERSION, versionInfo.sw_minor_version);
    TEST_ASSERT_EQUAL_UINT8(MCU_SW_PATCH_VERSION, versionInfo.sw_patch_version);
}

static void test_Mcu_GetVersionInfo_NullPointer_ShouldReportParamPointer(void)
{
    Mcu_GetVersionInfo(NULL_PTR);
    Mcu_AssertDet(MCU_SID_GET_VERSION_INFO, MCU_E_PARAM_POINTER);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_Mcu_UninitializedApis_ShouldReportUninit);
    RUN_TEST(test_Mcu_Init_NullConfig_ShouldReportParamConfig);
    RUN_TEST(test_Mcu_Init_BackendFailure_ShouldStayUninitialized);
    RUN_TEST(test_Mcu_Init_RamCapabilityMissing_ShouldFailAndStayUninitialized);
    RUN_TEST(test_Mcu_Init_ShouldInitializeConfiguredRamSections);
    RUN_TEST(test_Mcu_Init_SecondCall_ShouldReportAlreadyInitialized);
    RUN_TEST(test_Mcu_InitClock_InvalidSetting_ShouldReportParamClock);
    RUN_TEST(test_Mcu_InitClock_BackendFailure_ShouldLeaveClockUnconfigured);
    RUN_TEST(test_Mcu_InitClock_ShouldDelegateToBackend);
    RUN_TEST(test_Mcu_InitClock_BackendUnsupported_ShouldReportInitFailed);
    RUN_TEST(test_Mcu_DistributePllClock_BackendFailure_ShouldReportPllNotLocked);
    RUN_TEST(test_Mcu_DistributePllClock_ShouldDelegateToBackend);
    RUN_TEST(test_Mcu_DistributePllClock_BackendUnsupported_ShouldReportInitFailed);
    RUN_TEST(test_Mcu_GetPllStatus_ShouldReturnBackendStatus);
    RUN_TEST(test_Mcu_GetPllStatus_BackendUnsupported_ShouldReturnUndefined);
    RUN_TEST(test_Mcu_SetMode_InvalidMode_ShouldReportParamMode);
    RUN_TEST(test_Mcu_SetMode_ShouldDelegateToBackend);
    RUN_TEST(test_Mcu_SetMode_BackendUnsupported_ShouldReportInitFailed);
    RUN_TEST(test_Mcu_GetResetReason_And_RawValue_ShouldComeFromBackend);
    RUN_TEST(test_Mcu_InitRamSection_InvalidIndex_ShouldReportParamRamSection);
    RUN_TEST(test_Mcu_InitRamSection_BackendFailure_ShouldReturnNotOk);
    RUN_TEST(test_Mcu_InitRamSection_ShouldDelegateToBackend);
    RUN_TEST(test_Mcu_InitRamSection_BackendUnsupported_ShouldReportInitFailed);
    RUN_TEST(test_Mcu_PerformReset_BackendFailure_ShouldReportInitFailed);
    RUN_TEST(test_Mcu_PerformReset_ShouldDelegateToBackend);
    RUN_TEST(test_Mcu_GetVersionInfo_ShouldFillVersionInfo);
    RUN_TEST(test_Mcu_GetVersionInfo_NullPointer_ShouldReportParamPointer);
    return UNITY_END();
}
