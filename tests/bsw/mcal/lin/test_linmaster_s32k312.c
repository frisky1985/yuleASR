/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : LinMaster S32K312 provider test
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "LinMaster.h"
#include "LinMaster_Hal.h"
#include "LinMaster_Hw.h"

static LinMaster_ConfigType LinTest_Config = { 0U, 0U, 728U, 1U, 100U };

void setUp(void)
{
    LinMaster_DeInit();
}

void tearDown(void)
{
}

static void test_linmaster_s32k312_Capabilities_ShouldClaimNothing(void)
{
    const LinMaster_Hw_CapabilitiesType* caps = LinMaster_Hw_GetCapabilities();

    TEST_ASSERT_NOT_NULL(caps);
    TEST_ASSERT_FALSE(caps->SupportsUartInit);
    TEST_ASSERT_FALSE(caps->SupportsByteTransmission);
    TEST_ASSERT_FALSE(caps->SupportsBreakGeneration);
    TEST_ASSERT_FALSE(caps->SupportsInterruptControl);
    TEST_ASSERT_FALSE(caps->SupportsBusStateMonitoring);
}

static void test_linmaster_s32k312_Init_ShouldFailInsteadOfFakingSuccess(void)
{
    TEST_ASSERT_EQUAL(LINMASTER_NOT_OK, LinMaster_Init(&LinTest_Config));

    TEST_ASSERT_EQUAL(LINMASTER_STATE_UNINIT, LinMaster_GetState());
    /* Every public entry point stays blocked while uninitialised. */
    TEST_ASSERT_EQUAL(LINMASTER_NOT_OK, LinMaster_SendHeader(LinMaster_CalculateProtectedId(0x05U)));
    TEST_ASSERT_EQUAL(LINMASTER_NOT_OK, LinMaster_SendBreak());
    TEST_ASSERT_EQUAL(LINMASTER_NOT_OK, LinMaster_SendWakeup());
    TEST_ASSERT_EQUAL(LINMASTER_NOT_OK, LinMaster_GoToSleep());
}

static void test_linmaster_s32k312_HalOperations_ShouldRefuse(void)
{
    TEST_ASSERT_EQUAL(LINMASTER_NOT_OK, LinMaster_Hal_UartInit(9600U));
    TEST_ASSERT_EQUAL(LINMASTER_NOT_OK, LinMaster_Hal_SendByte(0x55U));
    TEST_ASSERT_EQUAL(LINMASTER_NOT_OK, LinMaster_Hal_SendBreak());

    {
        const uint8 data[2U] = { 0x01U, 0x02U };
        TEST_ASSERT_EQUAL(LINMASTER_NOT_OK, LinMaster_Hal_SendBlock(data, 2U));
    }

    /* No bus-level input is routed to this backend. */
    TEST_ASSERT_EQUAL_UINT8(0xFFU, LinMaster_Hal_GetBusState());
}

static void test_linmaster_s32k312_Timebase_ShouldStayNeutral(void)
{
    TEST_ASSERT_EQUAL_UINT32(0U, LinMaster_Hal_GetCurrentTimeMs());
    LinMaster_Hal_DelayMs(1U);
    LinMaster_Hal_EnableRxInterrupt();
    LinMaster_Hal_DisableRxInterrupt();
    LinMaster_Hal_EnableTxInterrupt();
    LinMaster_Hal_DisableTxInterrupt();
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_linmaster_s32k312_Capabilities_ShouldClaimNothing);
    RUN_TEST(test_linmaster_s32k312_Init_ShouldFailInsteadOfFakingSuccess);
    RUN_TEST(test_linmaster_s32k312_HalOperations_ShouldRefuse);
    RUN_TEST(test_linmaster_s32k312_Timebase_ShouldStayNeutral);
    return UNITY_END();
}
