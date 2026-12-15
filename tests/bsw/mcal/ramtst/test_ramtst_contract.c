/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : RamTst hardware-backend contract tests (mock provider)
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "mock_det.h"
#include "RamTst.h"
#include "RamTst_Hw_Mock.h"

#define RAMTST_TEST_BASE        (0x20000000U)
#define RAMTST_TEST_CALL_LIMIT  (2000U)

/* March-C on a single word: M0 write, M1..M4 read/write, M5 read. The M5
 * verification of call index 5 is the only phase that reads the background
 * pattern back, so it is where a corrupted cell is observed. */
#define RAMTST_MARCH_M5_CALL    (5U)

static RamTst_ConfigType RamTst_TestConfig;

static void RamTst_SetupConfig(RamTst_AlgType Algorithm, uint32 Size, uint32 TimeoutMs,
                               boolean StopOnError)
{
    RamTst_TestConfig.StartAddress = RAMTST_TEST_BASE;
    RamTst_TestConfig.Size = Size;
    RamTst_TestConfig.Algorithm = Algorithm;
    RamTst_TestConfig.CallCycle = 10U;
    RamTst_TestConfig.TimeoutMs = TimeoutMs;
    RamTst_TestConfig.StopOnError = StopOnError;
    RamTst_TestConfig.PatternSeed = 0xA5A5A5A5U;
}

/** Runs MainFunction until the test leaves RUNNING; returns the call count. */
static uint32 RamTst_RunUntilDone(uint32 MaxCalls)
{
    uint32 calls = 0U;

    while ((calls < MaxCalls) && (RamTst_GetTestStatus() == RAMTST_STATUS_RUNNING))
    {
        RamTst_MainFunction();
        calls++;
    }

    return calls;
}

static void RamTst_AssertDet(uint8 ApiId, uint8 ErrorId)
{
    TEST_ASSERT_TRUE(Det_MockData.LastCallValid);
    TEST_ASSERT_EQUAL_UINT(RAMTST_MODULE_ID, Det_MockData.ModuleId);
    TEST_ASSERT_EQUAL_UINT(RAMTST_INSTANCE_ID, Det_MockData.InstanceId);
    TEST_ASSERT_EQUAL_UINT8(ApiId, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT8(ErrorId, Det_MockData.ErrorId);
}

void setUp(void)
{
    RamTst_Hw_MockReset();
    Det_Mock_Reset();
    RamTst_DeInit();
}

void tearDown(void)
{
}

static void test_RamTst_Init_NullConfig_ShouldReportDetAndStayUninit(void)
{
    RamTst_Init(NULL_PTR);

    RamTst_AssertDet(RAMTST_SID_INIT, RAMTST_E_PARAM_POINTER);
    TEST_ASSERT_EQUAL(RAMTST_STATUS_UNINIT, RamTst_GetTestStatus());
}

static void test_RamTst_Init_WithoutMemoryAccessCapability_ShouldFailExplicitly(void)
{
    RamTst_Hw_MockSetCapabilities(FALSE);
    RamTst_SetupConfig(RAMTST_ALGORITHM_MARCH_C, 16U, 0U, FALSE);

    RamTst_Init(&RamTst_TestConfig);

    RamTst_AssertDet(RAMTST_SID_INIT, RAMTST_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL(RAMTST_STATUS_UNINIT, RamTst_GetTestStatus());

    /* Nothing may pretend to run once initialization was rejected. */
    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_Run());
    RamTst_AssertDet(RAMTST_SID_RUN, RAMTST_E_UNINIT);
    TEST_ASSERT_EQUAL(RAMTST_RESULT_NOT_TESTED, RamTst_GetTestResult());
    TEST_ASSERT_EQUAL_UINT32(0U, RamTst_Hw_MockGetReadCount());
    TEST_ASSERT_EQUAL_UINT32(0U, RamTst_Hw_MockGetWriteCount());
}

static void test_RamTst_Init_RegionOutsideBackend_ShouldFailExplicitly(void)
{
    /* The simulated store holds 64 words (256 bytes). */
    RamTst_SetupConfig(RAMTST_ALGORITHM_MARCH_C, 0x400U, 0U, FALSE);

    RamTst_Init(&RamTst_TestConfig);

    RamTst_AssertDet(RAMTST_SID_INIT, RAMTST_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL(RAMTST_STATUS_UNINIT, RamTst_GetTestStatus());
}

static void test_RamTst_Init_ZeroOrUnalignedSize_ShouldFailExplicitly(void)
{
    RamTst_SetupConfig(RAMTST_ALGORITHM_MARCH_C, 0U, 0U, FALSE);
    RamTst_Init(&RamTst_TestConfig);
    RamTst_AssertDet(RAMTST_SID_INIT, RAMTST_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL(RAMTST_STATUS_UNINIT, RamTst_GetTestStatus());

    Det_Mock_Reset();
    RamTst_SetupConfig(RAMTST_ALGORITHM_MARCH_C, 6U, 0U, FALSE);
    RamTst_Init(&RamTst_TestConfig);
    RamTst_AssertDet(RAMTST_SID_INIT, RAMTST_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL(RAMTST_STATUS_UNINIT, RamTst_GetTestStatus());
}

static void test_RamTst_Init_ValidConfig_ShouldEnterIdle(void)
{
    RamTst_SetupConfig(RAMTST_ALGORITHM_MARCH_C, 16U, 0U, FALSE);

    RamTst_Init(&RamTst_TestConfig);

    TEST_ASSERT_EQUAL_UINT32(0U, Det_Mock_GetCallCount());
    TEST_ASSERT_EQUAL(RAMTST_STATUS_IDLE, RamTst_GetTestStatus());
    TEST_ASSERT_EQUAL(RAMTST_RESULT_NOT_TESTED, RamTst_GetTestResult());
}

static void test_RamTst_GetVersionInfo_ShouldPopulateFields(void)
{
    Std_VersionInfoType info;

    RamTst_GetVersionInfo(&info);
    TEST_ASSERT_EQUAL_UINT16(RAMTST_VENDOR_ID, info.vendorID);
    TEST_ASSERT_EQUAL_UINT16(RAMTST_MODULE_ID, info.moduleID);
    TEST_ASSERT_EQUAL_UINT8(RAMTST_SW_MAJOR_VERSION, info.sw_major_version);

    RamTst_GetVersionInfo(NULL_PTR);
    RamTst_AssertDet(RAMTST_SID_GET_VERSION_INFO, RAMTST_E_PARAM_POINTER);
}

static void test_RamTst_Run_InvalidAlgorithm_ShouldReject(void)
{
    RamTst_SetupConfig((RamTst_AlgType)0x99U, 16U, 0U, FALSE);
    RamTst_Init(&RamTst_TestConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_Run());
    TEST_ASSERT_EQUAL(RAMTST_STATUS_IDLE, RamTst_GetTestStatus());
}

static void test_RamTst_Run_WhileRunning_ShouldReportBusy(void)
{
    RamTst_SetupConfig(RAMTST_ALGORITHM_GALPAT, 8U, 0U, FALSE);
    RamTst_Init(&RamTst_TestConfig);
    TEST_ASSERT_EQUAL(E_OK, RamTst_Run());

    RamTst_MainFunction();
    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_Run());
    RamTst_AssertDet(RAMTST_SID_RUN, RAMTST_E_BUSY);
    TEST_ASSERT_EQUAL(RAMTST_STATUS_RUNNING, RamTst_GetTestStatus());
}

static void test_RamTst_MarchC_ShouldCompleteAndWriteThroughBackend(void)
{
    RamTst_ErrorRecordType record;

    RamTst_SetupConfig(RAMTST_ALGORITHM_MARCH_C, 4U, 0U, FALSE);
    RamTst_Init(&RamTst_TestConfig);
    TEST_ASSERT_EQUAL(E_OK, RamTst_Run());

    (void)RamTst_RunUntilDone(RAMTST_TEST_CALL_LIMIT);

    TEST_ASSERT_EQUAL(RAMTST_STATUS_COMPLETED, RamTst_GetTestStatus());
    TEST_ASSERT_EQUAL(RAMTST_RESULT_OK, RamTst_GetTestResult());
    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_GetErrorRecord(&record));

    /* M4 leaves the background pattern (0x00000000) in the tested word. */
    TEST_ASSERT_TRUE(RamTst_Hw_MockGetWriteCount() > 0U);
    TEST_ASSERT_TRUE(RamTst_Hw_MockGetReadCount() > 0U);
    TEST_ASSERT_EQUAL_UINT32(0x00000000U, RamTst_Hw_MockReadDirect(RAMTST_TEST_BASE));
}

static void test_RamTst_March13N_ShouldShareMarchCExecution(void)
{
    RamTst_SetupConfig(RAMTST_ALGORITHM_MARCH_13N, 4U, 0U, FALSE);
    RamTst_Init(&RamTst_TestConfig);

    TEST_ASSERT_EQUAL(E_OK, RamTst_Run());
    (void)RamTst_RunUntilDone(RAMTST_TEST_CALL_LIMIT);

    TEST_ASSERT_EQUAL(RAMTST_STATUS_COMPLETED, RamTst_GetTestStatus());
    TEST_ASSERT_EQUAL(RAMTST_RESULT_OK, RamTst_GetTestResult());
}

static void test_RamTst_MarchC_CorruptedCell_ShouldRecordError(void)
{
    RamTst_ErrorRecordType record;
    uint32 call;

    RamTst_SetupConfig(RAMTST_ALGORITHM_MARCH_C, 4U, 0U, FALSE);
    RamTst_Init(&RamTst_TestConfig);
    TEST_ASSERT_EQUAL(E_OK, RamTst_Run());

    for (call = 0U; call < RAMTST_TEST_CALL_LIMIT; call++)
    {
        if (call == RAMTST_MARCH_M5_CALL)
        {
            RamTst_Hw_MockWriteDirect(RAMTST_TEST_BASE, 0xDEADBEEFU);
        }
        if (RamTst_GetTestStatus() != RAMTST_STATUS_RUNNING)
        {
            break;
        }
        RamTst_MainFunction();
    }

    TEST_ASSERT_EQUAL(RAMTST_STATUS_COMPLETED, RamTst_GetTestStatus());
    TEST_ASSERT_EQUAL(RAMTST_RESULT_FAILED, RamTst_GetTestResult());
    TEST_ASSERT_EQUAL(E_OK, RamTst_GetErrorRecord(&record));
    TEST_ASSERT_EQUAL_UINT32(RAMTST_TEST_BASE, record.FailedAddress);
    TEST_ASSERT_EQUAL_UINT32(0x00000000U, record.ExpectedValue);
    TEST_ASSERT_EQUAL_UINT32(0xDEADBEEFU, record.ActualValue);
    TEST_ASSERT_EQUAL_UINT8(5U, record.AlgorithmStep);
}

static void test_RamTst_MarchC_StopOnError_ShouldStopAtTheFailingRead(void)
{
    uint32 call;

    RamTst_SetupConfig(RAMTST_ALGORITHM_MARCH_C, 4U, 0U, TRUE);
    RamTst_Init(&RamTst_TestConfig);
    TEST_ASSERT_EQUAL(E_OK, RamTst_Run());

    for (call = 0U; call < RAMTST_TEST_CALL_LIMIT; call++)
    {
        if (call == RAMTST_MARCH_M5_CALL)
        {
            RamTst_Hw_MockWriteDirect(RAMTST_TEST_BASE, 0x12345678U);
        }
        if (RamTst_GetTestStatus() != RAMTST_STATUS_RUNNING)
        {
            break;
        }
        RamTst_MainFunction();
    }

    (void)RamTst_RunUntilDone(16U);
    TEST_ASSERT_EQUAL(RAMTST_RESULT_FAILED, RamTst_GetTestResult());
    TEST_ASSERT_EQUAL(RAMTST_STATUS_RUNNING, RamTst_GetTestStatus());

    RamTst_Stop();
    TEST_ASSERT_EQUAL(RAMTST_STATUS_IDLE, RamTst_GetTestStatus());
    TEST_ASSERT_EQUAL(RAMTST_RESULT_ABORTED, RamTst_GetTestResult());
}

static void test_RamTst_MarchC_Timeout_ShouldReportTimeout(void)
{
    RamTst_SetupConfig(RAMTST_ALGORITHM_MARCH_C, 4U, 2U, FALSE);
    RamTst_Init(&RamTst_TestConfig);
    TEST_ASSERT_EQUAL(E_OK, RamTst_Run());

    (void)RamTst_RunUntilDone(RAMTST_TEST_CALL_LIMIT);

    TEST_ASSERT_EQUAL(RAMTST_RESULT_TIMEOUT, RamTst_GetTestResult());
    TEST_ASSERT_EQUAL(RAMTST_STATUS_IDLE, RamTst_GetTestStatus());
}

static void test_RamTst_Checkerboard_ShouldComplete(void)
{
    RamTst_SetupConfig(RAMTST_ALGORITHM_CHECKERBOARD, 16U, 0U, FALSE);
    RamTst_Init(&RamTst_TestConfig);
    TEST_ASSERT_EQUAL(E_OK, RamTst_Run());

    (void)RamTst_RunUntilDone(RAMTST_TEST_CALL_LIMIT);

    TEST_ASSERT_EQUAL(RAMTST_STATUS_COMPLETED, RamTst_GetTestStatus());
    TEST_ASSERT_EQUAL(RAMTST_RESULT_OK, RamTst_GetTestResult());
}

static void test_RamTst_Galpat_ShouldComplete(void)
{
    RamTst_SetupConfig(RAMTST_ALGORITHM_GALPAT, 8U, 0U, FALSE);
    RamTst_Init(&RamTst_TestConfig);
    TEST_ASSERT_EQUAL(E_OK, RamTst_Run());

    (void)RamTst_RunUntilDone(RAMTST_TEST_CALL_LIMIT);

    TEST_ASSERT_EQUAL(RAMTST_STATUS_COMPLETED, RamTst_GetTestStatus());
    TEST_ASSERT_EQUAL(RAMTST_RESULT_OK, RamTst_GetTestResult());
}

static void test_RamTst_Walkpath_ShouldComplete(void)
{
    RamTst_SetupConfig(RAMTST_ALGORITHM_WALKPATH, 8U, 0U, FALSE);
    RamTst_Init(&RamTst_TestConfig);
    TEST_ASSERT_EQUAL(E_OK, RamTst_Run());

    (void)RamTst_RunUntilDone(RAMTST_TEST_CALL_LIMIT);

    TEST_ASSERT_EQUAL(RAMTST_STATUS_COMPLETED, RamTst_GetTestStatus());
    TEST_ASSERT_EQUAL(RAMTST_RESULT_OK, RamTst_GetTestResult());
}

static void test_RamTst_BackendReadFailure_ShouldAbortWithoutRamDefect(void)
{
    RamTst_ErrorRecordType record;

    RamTst_SetupConfig(RAMTST_ALGORITHM_MARCH_C, 4U, 0U, FALSE);
    RamTst_Init(&RamTst_TestConfig);
    TEST_ASSERT_EQUAL(E_OK, RamTst_Run());

    RamTst_Hw_MockSetReadFailure(TRUE);
    (void)RamTst_RunUntilDone(RAMTST_TEST_CALL_LIMIT);

    TEST_ASSERT_EQUAL(RAMTST_RESULT_ABORTED, RamTst_GetTestResult());
    TEST_ASSERT_EQUAL(RAMTST_STATUS_ERROR, RamTst_GetTestStatus());
    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_GetErrorRecord(&record));
}

static void test_RamTst_BackendWriteFailure_ShouldAbortWithoutRamDefect(void)
{
    RamTst_ErrorRecordType record;

    RamTst_SetupConfig(RAMTST_ALGORITHM_MARCH_C, 4U, 0U, FALSE);
    RamTst_Init(&RamTst_TestConfig);
    TEST_ASSERT_EQUAL(E_OK, RamTst_Run());

    RamTst_Hw_MockSetWriteFailure(TRUE);
    RamTst_MainFunction();

    TEST_ASSERT_EQUAL(RAMTST_RESULT_ABORTED, RamTst_GetTestResult());
    TEST_ASSERT_EQUAL(RAMTST_STATUS_ERROR, RamTst_GetTestStatus());
    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_GetErrorRecord(&record));
}

static void test_RamTst_Stop_WhileRunning_ShouldAbort(void)
{
    RamTst_SetupConfig(RAMTST_ALGORITHM_MARCH_C, 16U, 0U, FALSE);
    RamTst_Init(&RamTst_TestConfig);
    TEST_ASSERT_EQUAL(E_OK, RamTst_Run());
    RamTst_MainFunction();

    RamTst_Stop();

    TEST_ASSERT_EQUAL(RAMTST_STATUS_IDLE, RamTst_GetTestStatus());
    TEST_ASSERT_EQUAL(RAMTST_RESULT_ABORTED, RamTst_GetTestResult());

    RamTst_MainFunction();
    TEST_ASSERT_EQUAL(RAMTST_STATUS_IDLE, RamTst_GetTestStatus());
}

static void test_RamTst_ReInit_ShouldClearPreviousResult(void)
{
    RamTst_SetupConfig(RAMTST_ALGORITHM_MARCH_C, 4U, 0U, FALSE);
    RamTst_Init(&RamTst_TestConfig);
    TEST_ASSERT_EQUAL(E_OK, RamTst_Run());
    (void)RamTst_RunUntilDone(RAMTST_TEST_CALL_LIMIT);
    TEST_ASSERT_EQUAL(RAMTST_RESULT_OK, RamTst_GetTestResult());

    RamTst_Init(&RamTst_TestConfig);

    TEST_ASSERT_EQUAL(RAMTST_STATUS_IDLE, RamTst_GetTestStatus());
    TEST_ASSERT_EQUAL(RAMTST_RESULT_NOT_TESTED, RamTst_GetTestResult());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_RamTst_Init_NullConfig_ShouldReportDetAndStayUninit);
    RUN_TEST(test_RamTst_Init_WithoutMemoryAccessCapability_ShouldFailExplicitly);
    RUN_TEST(test_RamTst_Init_RegionOutsideBackend_ShouldFailExplicitly);
    RUN_TEST(test_RamTst_Init_ZeroOrUnalignedSize_ShouldFailExplicitly);
    RUN_TEST(test_RamTst_Init_ValidConfig_ShouldEnterIdle);
    RUN_TEST(test_RamTst_GetVersionInfo_ShouldPopulateFields);
    RUN_TEST(test_RamTst_Run_InvalidAlgorithm_ShouldReject);
    RUN_TEST(test_RamTst_Run_WhileRunning_ShouldReportBusy);
    RUN_TEST(test_RamTst_MarchC_ShouldCompleteAndWriteThroughBackend);
    RUN_TEST(test_RamTst_March13N_ShouldShareMarchCExecution);
    RUN_TEST(test_RamTst_MarchC_CorruptedCell_ShouldRecordError);
    RUN_TEST(test_RamTst_MarchC_StopOnError_ShouldStopAtTheFailingRead);
    RUN_TEST(test_RamTst_MarchC_Timeout_ShouldReportTimeout);
    RUN_TEST(test_RamTst_Checkerboard_ShouldComplete);
    RUN_TEST(test_RamTst_Galpat_ShouldComplete);
    RUN_TEST(test_RamTst_Walkpath_ShouldComplete);
    RUN_TEST(test_RamTst_BackendReadFailure_ShouldAbortWithoutRamDefect);
    RUN_TEST(test_RamTst_BackendWriteFailure_ShouldAbortWithoutRamDefect);
    RUN_TEST(test_RamTst_Stop_WhileRunning_ShouldAbort);
    RUN_TEST(test_RamTst_ReInit_ShouldClearPreviousResult);
    return UNITY_END();
}
