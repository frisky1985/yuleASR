/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Fls hardware-backend contract tests
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "mock_det.h"
#include "Fls.h"
#include "Fls_Hw_Mock.h"

#define FLS_TEST_BASE          (0x08000000U)
#define FLS_TEST_SECTOR_SIZE   (0x00010000U)

static const Fls_SectorType Fls_TestSectors[] =
{
    { FLS_TEST_BASE, FLS_TEST_SECTOR_SIZE, 4U, 0U, TRUE, TRUE },
    { FLS_TEST_BASE + FLS_TEST_SECTOR_SIZE, FLS_TEST_SECTOR_SIZE, 4U, 0U, TRUE, TRUE }
};

static const Fls_ConfigType Fls_TestConfig =
{
    Fls_TestSectors,
    2U,
    0U,
    64U,
    32U,
    64U,
    32U,
    TRUE,
    TRUE
};

static uint8 Fls_TestEndNotifications;
static uint8 Fls_TestErrorNotifications;

void Fls_JobEndNotification(void)
{
    Fls_TestEndNotifications++;
}

void Fls_JobErrorNotification(void)
{
    Fls_TestErrorNotifications++;
}

void setUp(void)
{
    Fls_Hw_MockReset();
    Det_Mock_Reset();
    Fls_TestEndNotifications = 0U;
    Fls_TestErrorNotifications = 0U;
    Fls_ConfigPtr = NULL_PTR;
    Fls_Status = FLS_UNINIT;
}

void tearDown(void)
{
}

static void test_Fls_Erase_ShouldClearPreviouslyWrittenBytes(void)
{
    const uint8 written[] = { 0x12U, 0x34U, 0x56U, 0x78U };
    uint8 readBack[sizeof(written)] = { 0U };

    Fls_Init(&Fls_TestConfig);
    TEST_ASSERT_EQUAL(E_OK, Fls_Write(FLS_TEST_BASE, written, sizeof(written)));
    Fls_MainFunction();
    TEST_ASSERT_EQUAL(MEMIF_JOB_OK, Fls_GetJobResult());

    TEST_ASSERT_EQUAL(E_OK, Fls_Erase(FLS_TEST_BASE, FLS_TEST_SECTOR_SIZE));
    Fls_MainFunction();
    TEST_ASSERT_EQUAL(MEMIF_JOB_OK, Fls_GetJobResult());

    TEST_ASSERT_EQUAL(E_OK, Fls_ReadSync(FLS_TEST_BASE, readBack, sizeof(readBack)));
    TEST_ASSERT_EQUAL_HEX8(0xFFU, readBack[0U]);
    TEST_ASSERT_EQUAL_HEX8(0xFFU, readBack[1U]);
    TEST_ASSERT_EQUAL_HEX8(0xFFU, readBack[2U]);
    TEST_ASSERT_EQUAL_HEX8(0xFFU, readBack[3U]);
}

static void test_Fls_AssertDet(uint8 ApiId, uint8 ErrorId)
{
    TEST_ASSERT_TRUE(Det_MockData.LastCallValid);
    TEST_ASSERT_EQUAL_UINT(FLS_MODULE_ID, Det_MockData.ModuleId);
    TEST_ASSERT_EQUAL_UINT(FLS_INSTANCE_ID, Det_MockData.InstanceId);
    TEST_ASSERT_EQUAL_UINT(ApiId, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT(ErrorId, Det_MockData.ErrorId);
}

static void test_Fls_Erase_BackendFailure_ShouldFailJobAndReportRuntimeError(void)
{
    Fls_Init(&Fls_TestConfig);
    Fls_Hw_MockSetEraseResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(E_OK, Fls_Erase(FLS_TEST_BASE, FLS_TEST_SECTOR_SIZE));
    Fls_MainFunction();

    TEST_ASSERT_EQUAL(FLS_IDLE, Fls_GetStatus());
    TEST_ASSERT_EQUAL(MEMIF_JOB_FAILED, Fls_GetJobResult());
    TEST_ASSERT_EQUAL_UINT8(1U, Fls_TestErrorNotifications);
    test_Fls_AssertDet(FLS_SID_ERASE, FLS_E_ERASE_FAILED);
}

static void test_Fls_Write_BackendFailure_ShouldFailJobAndReportRuntimeError(void)
{
    const uint8 data[] = { 0xA5U, 0x5AU, 0x00U, 0xFFU };

    Fls_Init(&Fls_TestConfig);
    Fls_Hw_MockSetWriteResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(E_OK, Fls_Write(FLS_TEST_BASE, data, sizeof(data)));
    Fls_MainFunction();

    TEST_ASSERT_EQUAL(FLS_IDLE, Fls_GetStatus());
    TEST_ASSERT_EQUAL(MEMIF_JOB_FAILED, Fls_GetJobResult());
    TEST_ASSERT_EQUAL_UINT8(1U, Fls_TestErrorNotifications);
    test_Fls_AssertDet(FLS_SID_WRITE, FLS_E_WRITE_FAILED);
}

static void test_Fls_ReadSync_BackendFailure_ShouldReturnNotOkAndReportRuntimeError(void)
{
    uint8 data[4] = { 0U };

    Fls_Init(&Fls_TestConfig);
    Fls_Hw_MockSetReadResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(E_NOT_OK, Fls_ReadSync(FLS_TEST_BASE, data, sizeof(data)));
    test_Fls_AssertDet(FLS_SID_READ, FLS_E_READ_FAILED);
}

static void test_Fls_Read_BackendFailure_ShouldFailJobAndReportRuntimeError(void)
{
    uint8 data[4] = { 0U };

    Fls_Init(&Fls_TestConfig);
    Fls_Hw_MockSetReadResult(E_NOT_OK);

    Fls_Read(FLS_TEST_BASE, data, sizeof(data));
    TEST_ASSERT_EQUAL(FLS_BUSY, Fls_GetStatus());
    Fls_MainFunction();

    TEST_ASSERT_EQUAL(FLS_IDLE, Fls_GetStatus());
    TEST_ASSERT_EQUAL(MEMIF_JOB_FAILED, Fls_GetJobResult());
    TEST_ASSERT_EQUAL_UINT8(1U, Fls_TestErrorNotifications);
    test_Fls_AssertDet(FLS_SID_READ, FLS_E_READ_FAILED);
}

static void test_Fls_Compare_BackendReadFailure_ShouldFailJobAndReportRuntimeError(void)
{
    const uint8 expected[] = { 0U, 0U, 0U, 0U };

    Fls_Init(&Fls_TestConfig);
    Fls_Hw_MockSetReadResult(E_NOT_OK);

    Fls_Compare(FLS_TEST_BASE, expected, sizeof(expected));
    Fls_MainFunction();

    TEST_ASSERT_EQUAL(FLS_IDLE, Fls_GetStatus());
    TEST_ASSERT_EQUAL(MEMIF_JOB_FAILED, Fls_GetJobResult());
    TEST_ASSERT_EQUAL_UINT8(1U, Fls_TestErrorNotifications);
    test_Fls_AssertDet(FLS_SID_COMPARE, FLS_E_READ_FAILED);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_Fls_Erase_ShouldClearPreviouslyWrittenBytes);
    RUN_TEST(test_Fls_Erase_BackendFailure_ShouldFailJobAndReportRuntimeError);
    RUN_TEST(test_Fls_Write_BackendFailure_ShouldFailJobAndReportRuntimeError);
    RUN_TEST(test_Fls_ReadSync_BackendFailure_ShouldReturnNotOkAndReportRuntimeError);
    RUN_TEST(test_Fls_Read_BackendFailure_ShouldFailJobAndReportRuntimeError);
    RUN_TEST(test_Fls_Compare_BackendReadFailure_ShouldFailJobAndReportRuntimeError);
    return UNITY_END();
}
