/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : RamTst S32K312 provider tests (address qualification)
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "RamTst.h"
#include "RamTst_Hw.h"
#include "S32K312.h"

/* A RAM test destroys what it touches, so the only acceptance rule of this
 * provider is "the whole region is SRAM". These tests only exercise rejected
 * and accepted ranges; no test may actually reach SRAM on the host. */
#define RAMTST_TEST_FLASH_BASE  (0x00400000U)

static RamTst_ConfigType RamTst_TestConfig;

static void RamTst_SetupConfig(uint32 StartAddress, uint32 Size)
{
    RamTst_TestConfig.StartAddress = StartAddress;
    RamTst_TestConfig.Size = Size;
    RamTst_TestConfig.Algorithm = RAMTST_ALGORITHM_MARCH_C;
    RamTst_TestConfig.CallCycle = 10U;
    RamTst_TestConfig.TimeoutMs = 0U;
    RamTst_TestConfig.StopOnError = FALSE;
    RamTst_TestConfig.PatternSeed = 0xA5A5A5A5U;
}

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_RamTstS32K312_Capabilities_ShouldAllowMemoryAccess(void)
{
    const RamTst_Hw_CapabilitiesType* capabilities = RamTst_Hw_GetCapabilities();

    TEST_ASSERT_NOT_NULL(capabilities);
    TEST_ASSERT_TRUE(capabilities->SupportsMemoryAccess);
}

static void test_RamTstS32K312_Init_ShouldRejectNonRamRegions(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_Hw_Init(NULL_PTR));

    /* Flash is never a legal target for a destructive RAM test. */
    RamTst_SetupConfig(RAMTST_TEST_FLASH_BASE, 0x100U);
    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_Hw_Init(&RamTst_TestConfig));

    /* Range running past the end of SRAM_U. */
    RamTst_SetupConfig(S32K312_SRAM_U_BASE + S32K312_SRAM_U_SIZE - 0x1000U, 0x2000U);
    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_Hw_Init(&RamTst_TestConfig));

    /* Misaligned start address. */
    RamTst_SetupConfig(S32K312_SRAM_U_BASE + 2U, 0x100U);
    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_Hw_Init(&RamTst_TestConfig));

    /* Zero size and a size that is not a whole number of words. */
    RamTst_SetupConfig(S32K312_SRAM_U_BASE, 0U);
    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_Hw_Init(&RamTst_TestConfig));
    RamTst_SetupConfig(S32K312_SRAM_U_BASE, 6U);
    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_Hw_Init(&RamTst_TestConfig));
}

static void test_RamTstS32K312_Init_ShouldAcceptBothSramWindows(void)
{
    RamTst_SetupConfig(S32K312_SRAM_U_BASE, 0x1000U);
    TEST_ASSERT_EQUAL(E_OK, RamTst_Hw_Init(&RamTst_TestConfig));

    RamTst_SetupConfig(S32K312_SRAM_L_BASE, S32K312_SRAM_L_SIZE);
    TEST_ASSERT_EQUAL(E_OK, RamTst_Hw_Init(&RamTst_TestConfig));
}

static void test_RamTstS32K312_AccessOutsideSram_ShouldFailWithoutTouchingIt(void)
{
    uint32 value = 0U;

    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_Hw_Read32(RAMTST_TEST_FLASH_BASE, &value));
    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_Hw_Write32(RAMTST_TEST_FLASH_BASE, 0xFFFFFFFFU));

    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_Hw_Read32(S32K312_SRAM_U_BASE + 2U, &value));
    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_Hw_Write32(S32K312_SRAM_U_BASE + 2U, 0xFFFFFFFFU));

    TEST_ASSERT_EQUAL(E_NOT_OK, RamTst_Hw_Read32(S32K312_SRAM_U_BASE, NULL_PTR));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_RamTstS32K312_Capabilities_ShouldAllowMemoryAccess);
    RUN_TEST(test_RamTstS32K312_Init_ShouldRejectNonRamRegions);
    RUN_TEST(test_RamTstS32K312_Init_ShouldAcceptBothSramWindows);
    RUN_TEST(test_RamTstS32K312_AccessOutsideSram_ShouldFailWithoutTouchingIt);
    return UNITY_END();
}
