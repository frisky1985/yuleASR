/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Fls unavailable-provider tests
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "mock_det.h"
#include "Fls.h"
#include "Fls_Hw.h"

#define FLS_TEST_BASE          (0x08000000U)
#define FLS_TEST_SECTOR_SIZE   (0x00010000U)

static const Fls_SectorType Fls_TestSector =
{
    FLS_TEST_BASE, FLS_TEST_SECTOR_SIZE, 4U, 0U, TRUE, TRUE
};

static const Fls_ConfigType Fls_TestConfig =
{
    &Fls_TestSector,
    1U,
    0U,
    64U,
    32U,
    64U,
    32U,
    FALSE,
    FALSE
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
    Fls_ConfigPtr = NULL_PTR;
    Fls_Status = FLS_UNINIT;
}

void tearDown(void)
{
}

static void test_Fls_S32K312WithoutVendorDriver_ShouldStayUninitialized(void)
{
    const uint8 data[] = { 0x12U, 0x34U, 0x56U, 0x78U };
    uint8 readBack[sizeof(data)] = { 0U };
    const Fls_Hw_CapabilitiesType* capabilities = Fls_Hw_GetCapabilities();

    TEST_ASSERT_NOT_NULL(capabilities);
    TEST_ASSERT_FALSE(capabilities->SupportsRead);
    TEST_ASSERT_FALSE(capabilities->SupportsWrite);
    TEST_ASSERT_FALSE(capabilities->SupportsErase);

    Fls_Init(&Fls_TestConfig);

    TEST_ASSERT_EQUAL(FLS_UNINIT, Fls_GetStatus());
    TEST_ASSERT_NULL(Fls_ConfigPtr);
    TEST_ASSERT_TRUE(Det_MockData.LastCallValid);
    TEST_ASSERT_EQUAL_UINT8(FLS_SID_INIT, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT8(FLS_E_PARAM_CONFIG, Det_MockData.ErrorId);

    TEST_ASSERT_EQUAL(E_NOT_OK, Fls_Erase(FLS_TEST_BASE, FLS_TEST_SECTOR_SIZE));
    TEST_ASSERT_EQUAL(E_NOT_OK, Fls_Write(FLS_TEST_BASE, data, sizeof(data)));
    Fls_Read(FLS_TEST_BASE, readBack, sizeof(readBack));
    TEST_ASSERT_EQUAL(FLS_UNINIT, Fls_GetStatus());
    TEST_ASSERT_EQUAL_UINT8(FLS_SID_READ, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT8(FLS_E_UNINIT, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL(E_NOT_OK, Fls_ReadSync(FLS_TEST_BASE, readBack, sizeof(readBack)));
    Fls_Compare(FLS_TEST_BASE, data, sizeof(data));
    TEST_ASSERT_EQUAL(FLS_UNINIT, Fls_GetStatus());
    TEST_ASSERT_EQUAL_UINT8(FLS_SID_COMPARE, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL_UINT8(FLS_E_UNINIT, Det_MockData.ErrorId);
}

static void test_Fls_S32K312ProviderOperations_ShouldAllFail(void)
{
    const uint8 data[] = { 0x12U, 0x34U, 0x56U, 0x78U };
    uint8 readBack[sizeof(data)] = { 0U };

    TEST_ASSERT_EQUAL(E_NOT_OK, Fls_Hw_Init(&Fls_TestConfig));
    TEST_ASSERT_EQUAL(E_NOT_OK, Fls_Hw_Erase(FLS_TEST_BASE, FLS_TEST_SECTOR_SIZE));
    TEST_ASSERT_EQUAL(E_NOT_OK, Fls_Hw_Write(FLS_TEST_BASE, data, sizeof(data)));
    TEST_ASSERT_EQUAL(E_NOT_OK, Fls_Hw_Read(FLS_TEST_BASE, readBack, sizeof(readBack)));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_Fls_S32K312WithoutVendorDriver_ShouldStayUninitialized);
    RUN_TEST(test_Fls_S32K312ProviderOperations_ShouldAllFail);
    return UNITY_END();
}
