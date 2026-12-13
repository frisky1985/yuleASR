/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Eep Fls-backed error-propagation tests
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "mock_det.h"
#include "Eep.h"
#include "Fls.h"
#include "Fls_Hw_Mock.h"

#define EEP_TEST_BASE          (0x08000000U)
#define EEP_TEST_SECTOR_SIZE   (0x00010000U)

static const Fls_SectorType Eep_FlsSectors[] =
{
    { EEP_TEST_BASE, EEP_TEST_SECTOR_SIZE, 4U, 0U, TRUE, TRUE }
};

static const Fls_ConfigType Eep_FlsConfig =
{
    Eep_FlsSectors,
    1U,
    0U,
    64U,
    32U,
    64U,
    32U,
    TRUE,
    TRUE
};

static const Eep_ConfigType Eep_TestConfig =
{
    EEP_TEST_BASE,
    4096U,
    10U,
    8U,
    5U,
    10U,
    TRUE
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
    Eep_DeInit();
    Fls_Init(&Eep_FlsConfig);
    Eep_Init(&Eep_TestConfig);
}

void tearDown(void)
{
    Eep_DeInit();
}

static void test_EepWrite_LargePollingJob_ShouldCompleteBeforeReturning(void)
{
    uint8 data[40];
    uint8 readBack[sizeof(data)];
    uint32 i;

    for (i = 0U; i < sizeof(data); i++)
    {
        data[i] = (uint8)(0x40U + i);
        readBack[i] = 0U;
    }

    TEST_ASSERT_EQUAL(E_OK, Eep_Write(0U, data, sizeof(data)));
    TEST_ASSERT_EQUAL(EEP_JOB_OK, Eep_GetJobResult());
    TEST_ASSERT_EQUAL(FLS_IDLE, Fls_GetStatus());
    TEST_ASSERT_EQUAL(E_OK, Eep_Read(0U, readBack, sizeof(readBack)));
    TEST_ASSERT_EQUAL(EEP_JOB_OK, Eep_GetJobResult());
    TEST_ASSERT_EQUAL_UINT8_ARRAY(data, readBack, sizeof(data));
}

static void test_EepWrite_BackendFailure_ShouldReturnNotOkAndFailJob(void)
{
    const uint8 data[] = { 0xAAU, 0xBBU, 0xCCU, 0xDDU };

    Fls_Hw_MockSetWriteResult(E_NOT_OK);
    TEST_ASSERT_EQUAL(E_NOT_OK, Eep_Write(0U, data, sizeof(data)));
    TEST_ASSERT_EQUAL(EEP_IDLE, Eep_GetStatus());
    TEST_ASSERT_EQUAL(EEP_JOB_FAILED, Eep_GetJobResult());
}

static void test_EepRead_BackendFailure_ShouldReturnNotOkAndFailJob(void)
{
    uint8 data[4] = { 0U };

    Fls_Hw_MockSetReadResult(E_NOT_OK);
    TEST_ASSERT_EQUAL(E_NOT_OK, Eep_Read(0U, data, sizeof(data)));
    TEST_ASSERT_EQUAL(EEP_IDLE, Eep_GetStatus());
    TEST_ASSERT_EQUAL(EEP_JOB_FAILED, Eep_GetJobResult());
}

static void test_EepErase_BackendFailure_ShouldReturnNotOkAndFailJob(void)
{
    Fls_Hw_MockSetEraseResult(E_NOT_OK);
    TEST_ASSERT_EQUAL(E_NOT_OK, Eep_Erase(0U, 64U));
    TEST_ASSERT_EQUAL(EEP_IDLE, Eep_GetStatus());
    TEST_ASSERT_EQUAL(EEP_JOB_FAILED, Eep_GetJobResult());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_EepWrite_LargePollingJob_ShouldCompleteBeforeReturning);
    RUN_TEST(test_EepWrite_BackendFailure_ShouldReturnNotOkAndFailJob);
    RUN_TEST(test_EepRead_BackendFailure_ShouldReturnNotOkAndFailJob);
    RUN_TEST(test_EepErase_BackendFailure_ShouldReturnNotOkAndFailJob);
    return UNITY_END();
}
