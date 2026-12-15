/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : LinSlave S32K312 provider test
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include <string.h>

#include "unity.h"
#include "LinSlave.h"
#include "LinSlave_Hal.h"
#include "LinSlave_Hw.h"

static LinSlave_ConfigType LinTest_Cfg = { 5U, 0U, 3U, 0U, 1000U, 100U };

void setUp(void)
{
    LinSlave_DeInit();
}

void tearDown(void)
{
}

static void test_linslave_s32k312_Capabilities_ShouldClaimNothing(void)
{
    const LinSlave_Hw_CapabilitiesType* caps = LinSlave_Hw_GetCapabilities();

    TEST_ASSERT_NOT_NULL(caps);
    TEST_ASSERT_FALSE(caps->SupportsUartInit);
    TEST_ASSERT_FALSE(caps->SupportsByteTransmission);
    TEST_ASSERT_FALSE(caps->SupportsInterruptControl);
    TEST_ASSERT_FALSE(caps->SupportsBreakDetection);
    TEST_ASSERT_FALSE(caps->SupportsTimebase);
}

static void test_linslave_s32k312_Init_ShouldFailInsteadOfFakingSuccess(void)
{
    TEST_ASSERT_EQUAL(LINSLAVE_NOT_OK, LinSlave_Init(&LinTest_Cfg));

    TEST_ASSERT_EQUAL(LINSLAVE_STATE_UNINIT, LinSlave_GetState());

    {
        uint8 payload[2U] = { 1U, 2U };
        TEST_ASSERT_EQUAL(LINSLAVE_NOT_OK, LinSlave_SetResponseData(payload, 2U));
    }

    /* A header on the bus is ignored while the node is uninitialised. */
    LinSlave_BreakDetected();
    LinSlave_RxInterruptHandler(0x55U);
    TEST_ASSERT_EQUAL(LINSLAVE_STATE_UNINIT, LinSlave_GetState());
}

static void test_linslave_s32k312_InitWithConfigTable_ShouldFail(void)
{
    LinSlave_ConfigTableType table;

    (void)memset(&table, 0, sizeof(table));

    TEST_ASSERT_EQUAL(LINSLAVE_NOT_OK, LinSlave_InitWithConfigTable(&table));
    TEST_ASSERT_EQUAL(LINSLAVE_STATE_UNINIT, LinSlave_GetState());
}

static void test_linslave_s32k312_HalOperations_ShouldRefuse(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, LinSlave_Hal_UartInit(19200U));

    /* No bus traffic may be produced by an unbound port. */
    LinSlave_Hal_UartSend(0x55U);
    LinSlave_Hal_EnableRxInterrupt();
    LinSlave_Hal_DisableRxInterrupt();
    LinSlave_Hal_EnableBreakDetection();
    LinSlave_Hal_DisableBreakDetection();

    TEST_ASSERT_EQUAL_UINT32(0U, LinSlave_Hal_GetTimestampMs());
    LinSlave_Hal_DelayUs(10U);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_linslave_s32k312_Capabilities_ShouldClaimNothing);
    RUN_TEST(test_linslave_s32k312_Init_ShouldFailInsteadOfFakingSuccess);
    RUN_TEST(test_linslave_s32k312_InitWithConfigTable_ShouldFail);
    RUN_TEST(test_linslave_s32k312_HalOperations_ShouldRefuse);
    return UNITY_END();
}
