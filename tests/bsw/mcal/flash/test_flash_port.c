/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Legacy Flash Fls-port contract tests
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "mock_det.h"
#include "Flash_LegacyPort.h"
#include "Fls.h"
#include "Fls_Hw_Mock.h"

#define FLASH_TEST_BASE          (0x08000000U)
#define FLASH_TEST_SECTOR_SIZE   (0x00010000U)

static const Flash_PortSectorType Flash_TestSectors[] =
{
    { FLASH_TEST_BASE, FLASH_TEST_SECTOR_SIZE, 4U, 0U, TRUE, TRUE }
};

static const Flash_PortConfigType Flash_TestConfig =
{
    Flash_TestSectors,
    1U,
    FLASH_PORT_MODE_NORMAL,
    64U,
    32U,
    64U,
    32U
};

void Fls_JobEndNotification(void)
{
}

void Fls_JobErrorNotification(void)
{
}

void setUp(void)
{
    Det_Mock_Reset();
    Fls_Hw_MockReset();
    Fls_ConfigPtr = NULL_PTR;
    Fls_Status = FLS_UNINIT;
    Flash_PortDeInit();
    Flash_PortInit(&Flash_TestConfig);
}

void tearDown(void)
{
    Flash_PortDeInit();
}

static void test_FlashPortWrite_LargeData_ShouldDriveFlsToCompletion(void)
{
    uint8 data[40];
    uint8 readBack[sizeof(data)];
    uint32 i;

    for (i = 0U; i < sizeof(data); i++)
    {
        data[i] = (uint8)(0x80U + i);
        readBack[i] = 0U;
    }

    TEST_ASSERT_EQUAL(E_OK, Flash_PortWrite(FLASH_TEST_BASE, data, sizeof(data)));
    TEST_ASSERT_EQUAL(FLS_IDLE, Fls_GetStatus());
    TEST_ASSERT_EQUAL(MEMIF_JOB_OK, Fls_GetJobResult());
    TEST_ASSERT_EQUAL_UINT32(2U, Fls_Hw_MockGetWriteCount());
    TEST_ASSERT_EQUAL_UINT32(8U, Fls_Hw_MockGetLastWriteLength());
    TEST_ASSERT_EQUAL(E_OK, Fls_ReadSync(FLASH_TEST_BASE, readBack, sizeof(readBack)));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(data, readBack, sizeof(data));
}

static void test_FlashPortWrite_BackendFailure_ShouldReturnNotOk(void)
{
    const uint8 data[] = { 1U, 2U, 3U, 4U };

    Fls_Hw_MockSetWriteResult(E_NOT_OK);
    TEST_ASSERT_EQUAL(E_NOT_OK, Flash_PortWrite(FLASH_TEST_BASE, data, sizeof(data)));
    TEST_ASSERT_EQUAL(FLS_IDLE, Fls_GetStatus());
    TEST_ASSERT_EQUAL(MEMIF_JOB_FAILED, Fls_GetJobResult());
}

static void test_FlashPortErase_BackendFailure_ShouldReturnNotOk(void)
{
    Fls_Hw_MockSetEraseResult(E_NOT_OK);
    TEST_ASSERT_EQUAL(E_NOT_OK,
                      Flash_PortErase(FLASH_TEST_BASE, FLASH_TEST_SECTOR_SIZE));
    TEST_ASSERT_EQUAL(FLS_IDLE, Fls_GetStatus());
    TEST_ASSERT_EQUAL(MEMIF_JOB_FAILED, Fls_GetJobResult());
}

static void test_FlashPortCompare_LargeData_ShouldDriveFlsToCompletion(void)
{
    uint8 data[300];
    uint32 i;

    for (i = 0U; i < sizeof(data); i++)
    {
        data[i] = (uint8)(i & 0x7FU);
    }

    TEST_ASSERT_EQUAL(E_OK, Flash_PortWrite(FLASH_TEST_BASE, data, sizeof(data)));
    TEST_ASSERT_EQUAL(E_OK, Flash_PortCompare(FLASH_TEST_BASE, data, sizeof(data)));
    TEST_ASSERT_EQUAL(FLS_IDLE, Fls_GetStatus());
    TEST_ASSERT_EQUAL(MEMIF_JOB_OK, Fls_GetJobResult());
}

static void test_FlashPortInit_BackendUnavailable_ShouldNotReportInitializedOrJobOk(void)
{
    Flash_PortDeInit();
    Fls_ConfigPtr = NULL_PTR;
    Fls_Status = FLS_UNINIT;
    Fls_Hw_MockSetInitResult(E_NOT_OK);

    Flash_PortInit(&Flash_TestConfig);

    TEST_ASSERT_EQUAL(FLASH_PORT_STATUS_UNINIT, Flash_PortGetStatus());
    TEST_ASSERT_EQUAL(FLASH_PORT_JOB_FAILED, Flash_PortGetJobResult());

    Det_Mock_Reset();
    Flash_PortSetMode(FLASH_PORT_MODE_FAST);
    TEST_ASSERT_EQUAL_UINT32(0U, Det_MockData.CallCount);
}

static void test_FlashPortCompare_WhileFlsBusy_ShouldRejectWithoutCompletingOtherJob(void)
{
    const uint8 data[] = { 0x11U, 0x22U, 0x33U, 0x44U };

    TEST_ASSERT_EQUAL(E_OK, Fls_Write(FLASH_TEST_BASE, data, sizeof(data)));
    TEST_ASSERT_EQUAL(FLS_BUSY, Fls_GetStatus());

    TEST_ASSERT_EQUAL(E_NOT_OK, Flash_PortCompare(FLASH_TEST_BASE, data, sizeof(data)));
    TEST_ASSERT_EQUAL(FLS_BUSY, Fls_GetStatus());

    Fls_MainFunction();
    TEST_ASSERT_EQUAL(MEMIF_JOB_OK, Fls_GetJobResult());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_FlashPortWrite_LargeData_ShouldDriveFlsToCompletion);
    RUN_TEST(test_FlashPortWrite_BackendFailure_ShouldReturnNotOk);
    RUN_TEST(test_FlashPortErase_BackendFailure_ShouldReturnNotOk);
    RUN_TEST(test_FlashPortCompare_LargeData_ShouldDriveFlsToCompletion);
    RUN_TEST(test_FlashPortInit_BackendUnavailable_ShouldNotReportInitializedOrJobOk);
    RUN_TEST(test_FlashPortCompare_WhileFlsBusy_ShouldRejectWithoutCompletingOtherJob);
    return UNITY_END();
}
