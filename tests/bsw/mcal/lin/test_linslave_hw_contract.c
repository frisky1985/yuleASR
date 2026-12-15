/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : LinSlave UART/break-detect backend contract tests (mock provider)
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include <string.h>

#include "unity.h"
#include "LinSlave.h"
#include "LinSlave_Hal.h"
#include "LinSlave_Hw_Mock.h"

static LinSlave_ConfigType LinTest_Cfg = { 5U, 0U, 3U, 0U, 1000U, 100U };

void setUp(void)
{
    LinSlave_DeInit();
    LinSlave_Hw_MockReset();
}

void tearDown(void)
{
}

/*----------------------------------------------------------------------------
 * Initialisation
 *---------------------------------------------------------------------------*/
static void test_linslave_Init_Success_ShouldBringUpBackendPort(void)
{
    TEST_ASSERT_EQUAL(LINSLAVE_OK, LinSlave_Init(&LinTest_Cfg));

    TEST_ASSERT_EQUAL(LINSLAVE_STATE_IDLE, LinSlave_GetState());
    TEST_ASSERT_EQUAL_UINT32(1U, LinSlave_Hw_MockGetInitCount());
    TEST_ASSERT_EQUAL_UINT32(9600U, LinSlave_Hw_MockGetBaudRate());
    /* Break detection and RX interrupts are armed only after the port is up. */
    TEST_ASSERT_EQUAL_UINT32(1U, LinSlave_Hw_MockGetBreakEnableCount());
    TEST_ASSERT_EQUAL_UINT32(1U, LinSlave_Hw_MockGetRxEnableCount());
}

static void test_linslave_Init_WithoutUartCapability_ShouldFailExplicitly(void)
{
    LinSlave_Hw_MockSetCapabilities(FALSE, TRUE, TRUE, TRUE, TRUE);

    TEST_ASSERT_EQUAL(LINSLAVE_NOT_OK, LinSlave_Init(&LinTest_Cfg));

    /* Nothing may pretend to work once the port was rejected. */
    TEST_ASSERT_EQUAL(LINSLAVE_STATE_UNINIT, LinSlave_GetState());
    TEST_ASSERT_EQUAL_UINT32(0U, LinSlave_Hw_MockGetInitCount());
    TEST_ASSERT_EQUAL_UINT32(0U, LinSlave_Hw_MockGetBreakEnableCount());
    TEST_ASSERT_EQUAL_UINT32(0U, LinSlave_Hw_MockGetRxEnableCount());
}

static void test_linslave_Init_BackendFailure_ShouldKeepModuleUninit(void)
{
    LinSlave_Hw_MockSetInitResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(LINSLAVE_NOT_OK, LinSlave_Init(&LinTest_Cfg));

    TEST_ASSERT_EQUAL(LINSLAVE_STATE_UNINIT, LinSlave_GetState());
    TEST_ASSERT_EQUAL_UINT32(1U, LinSlave_Hw_MockGetInitCount());
}

static void test_linslave_InitWithConfigTable_WithoutUartCapability_ShouldFailExplicitly(void)
{
    LinSlave_ConfigTableType table;

    (void)memset(&table, 0, sizeof(table));
    LinSlave_Hw_MockSetCapabilities(FALSE, TRUE, TRUE, TRUE, TRUE);

    TEST_ASSERT_EQUAL(LINSLAVE_NOT_OK, LinSlave_InitWithConfigTable(&table));
    TEST_ASSERT_EQUAL(LINSLAVE_STATE_UNINIT, LinSlave_GetState());
    TEST_ASSERT_EQUAL_UINT32(0U, LinSlave_Hw_MockGetInitCount());
}

/*----------------------------------------------------------------------------
 * Response transmission
 *---------------------------------------------------------------------------*/
static void test_linslave_HalUartSend_ShouldReachBackend(void)
{
    LinSlave_Hal_UartSend(0xA5U);

    TEST_ASSERT_EQUAL_UINT32(1U, LinSlave_Hw_MockGetTxCount());
    TEST_ASSERT_EQUAL_UINT8(0xA5U, LinSlave_Hw_MockGetLastByte());
}

static void test_linslave_HalUartSend_WithoutCapability_ShouldBeSkipped(void)
{
    LinSlave_Hw_MockSetCapabilities(TRUE, FALSE, TRUE, TRUE, TRUE);

    LinSlave_Hal_UartSend(0xA5U);

    TEST_ASSERT_EQUAL_UINT32(0U, LinSlave_Hw_MockGetTxCount());
}

static void test_linslave_HalUartSendBuffer_ShouldForwardEveryByte(void)
{
    const uint8 data[3U] = { 0x11U, 0x22U, 0x33U };

    LinSlave_Hal_UartSendBuffer(data, 3U);

    TEST_ASSERT_EQUAL_UINT32(3U, LinSlave_Hw_MockGetTxCount());
    TEST_ASSERT_EQUAL_UINT8(0x33U, LinSlave_Hw_MockGetLastByte());
}

static void test_linslave_HalUartSendBuffer_NullPointer_ShouldBeIgnored(void)
{
    LinSlave_Hal_UartSendBuffer(NULL_PTR, 3U);

    TEST_ASSERT_EQUAL_UINT32(0U, LinSlave_Hw_MockGetTxCount());
}

/*----------------------------------------------------------------------------
 * Interrupt / break-detection gating
 *---------------------------------------------------------------------------*/
static void test_linslave_HalInterruptAndBreakControl_ShouldReachBackend(void)
{
    LinSlave_Hal_EnableRxInterrupt();
    LinSlave_Hal_DisableRxInterrupt();
    LinSlave_Hal_EnableBreakDetection();
    LinSlave_Hal_DisableBreakDetection();

    TEST_ASSERT_EQUAL_UINT32(1U, LinSlave_Hw_MockGetRxEnableCount());
    TEST_ASSERT_EQUAL_UINT32(1U, LinSlave_Hw_MockGetRxDisableCount());
    TEST_ASSERT_EQUAL_UINT32(1U, LinSlave_Hw_MockGetBreakEnableCount());
    TEST_ASSERT_EQUAL_UINT32(1U, LinSlave_Hw_MockGetBreakDisableCount());
}

static void test_linslave_HalBreakControl_WithoutCapability_ShouldBeSkipped(void)
{
    LinSlave_Hw_MockSetCapabilities(TRUE, TRUE, TRUE, FALSE, TRUE);

    LinSlave_Hal_EnableBreakDetection();
    LinSlave_Hal_DisableBreakDetection();

    TEST_ASSERT_EQUAL_UINT32(0U, LinSlave_Hw_MockGetBreakEnableCount());
    TEST_ASSERT_EQUAL_UINT32(0U, LinSlave_Hw_MockGetBreakDisableCount());
}

/*----------------------------------------------------------------------------
 * Time base and delays
 *---------------------------------------------------------------------------*/
static void test_linslave_HalTimestamp_ShouldComeFromBackend(void)
{
    uint32_t t1 = LinSlave_Hal_GetTimestampMs();
    uint32_t t2 = LinSlave_Hal_GetTimestampMs();

    TEST_ASSERT_EQUAL_UINT32(t1 + 1U, t2);
}

static void test_linslave_HalDelayUs_ShouldReachBackend(void)
{
    LinSlave_Hal_DelayUs(10U);

    TEST_ASSERT_EQUAL_UINT32(1U, LinSlave_Hw_MockGetDelayCount());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_linslave_Init_Success_ShouldBringUpBackendPort);
    RUN_TEST(test_linslave_Init_WithoutUartCapability_ShouldFailExplicitly);
    RUN_TEST(test_linslave_Init_BackendFailure_ShouldKeepModuleUninit);
    RUN_TEST(test_linslave_InitWithConfigTable_WithoutUartCapability_ShouldFailExplicitly);
    RUN_TEST(test_linslave_HalUartSend_ShouldReachBackend);
    RUN_TEST(test_linslave_HalUartSend_WithoutCapability_ShouldBeSkipped);
    RUN_TEST(test_linslave_HalUartSendBuffer_ShouldForwardEveryByte);
    RUN_TEST(test_linslave_HalUartSendBuffer_NullPointer_ShouldBeIgnored);
    RUN_TEST(test_linslave_HalInterruptAndBreakControl_ShouldReachBackend);
    RUN_TEST(test_linslave_HalBreakControl_WithoutCapability_ShouldBeSkipped);
    RUN_TEST(test_linslave_HalTimestamp_ShouldComeFromBackend);
    RUN_TEST(test_linslave_HalDelayUs_ShouldReachBackend);
    return UNITY_END();
}
