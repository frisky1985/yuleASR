/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : LinMaster UART/bus backend contract tests (mock provider)
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "LinMaster.h"
#include "LinMaster_Hal.h"
#include "LinMaster_Hw_Mock.h"

static LinMaster_ConfigType LinTest_Config = { 1U, 0U, 728U, 1U, 100U };

void setUp(void)
{
    LinMaster_DeInit();
    LinMaster_Hw_MockReset();
}

void tearDown(void)
{
}

static void LinTest_AssertInitState(void)
{
    TEST_ASSERT_EQUAL(LINMASTER_STATE_IDLE, LinMaster_GetState());
    TEST_ASSERT_EQUAL_UINT32(1U, LinMaster_Hw_MockGetInitCount());
}

/*----------------------------------------------------------------------------
 * Initialisation
 *---------------------------------------------------------------------------*/
static void test_linmaster_Init_Success_ShouldBringUpBackendPort(void)
{
    TEST_ASSERT_EQUAL(LINMASTER_OK, LinMaster_Init(&LinTest_Config));

    LinTest_AssertInitState();
    TEST_ASSERT_EQUAL_UINT16(19200U, LinMaster_Hw_MockGetBaudRate());
}

static void test_linmaster_Init_WithoutUartCapability_ShouldFailExplicitly(void)
{
    LinMaster_Hw_MockSetCapabilities(FALSE, TRUE, TRUE, TRUE, TRUE);

    TEST_ASSERT_EQUAL(LINMASTER_NOT_OK, LinMaster_Init(&LinTest_Config));

    /* A module that never reached the port must not look initialised. */
    TEST_ASSERT_EQUAL(LINMASTER_STATE_UNINIT, LinMaster_GetState());
    TEST_ASSERT_EQUAL_UINT32(0U, LinMaster_Hw_MockGetInitCount());
    TEST_ASSERT_EQUAL(LINMASTER_NOT_OK, LinMaster_SendBreak());
}

static void test_linmaster_Init_BackendFailure_ShouldKeepModuleUninit(void)
{
    LinMaster_Hw_MockSetInitResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(LINMASTER_NOT_OK, LinMaster_Init(&LinTest_Config));

    TEST_ASSERT_EQUAL(LINMASTER_STATE_UNINIT, LinMaster_GetState());
    TEST_ASSERT_EQUAL_UINT32(1U, LinMaster_Hw_MockGetInitCount());
}

/*----------------------------------------------------------------------------
 * Byte / break transmission
 *---------------------------------------------------------------------------*/
static void test_linmaster_HalSendByte_ShouldReachBackend(void)
{
    TEST_ASSERT_EQUAL(LINMASTER_OK, LinMaster_Hal_SendByte(0x55U));

    TEST_ASSERT_EQUAL_UINT32(1U, LinMaster_Hw_MockGetByteCount());
    TEST_ASSERT_EQUAL_UINT8(0x55U, LinMaster_Hw_MockGetLastByte());
}

static void test_linmaster_HalSendByte_WithoutCapability_ShouldFailExplicitly(void)
{
    LinMaster_Hw_MockSetCapabilities(TRUE, FALSE, TRUE, TRUE, TRUE);

    TEST_ASSERT_EQUAL(LINMASTER_NOT_OK, LinMaster_Hal_SendByte(0x55U));
    TEST_ASSERT_EQUAL_UINT32(0U, LinMaster_Hw_MockGetByteCount());
}

static void test_linmaster_HalSendBreak_ShouldReachBackendAndLeaveBusRecessive(void)
{
    TEST_ASSERT_EQUAL(LINMASTER_OK, LinMaster_Hal_SendBreak());

    TEST_ASSERT_EQUAL_UINT32(1U, LinMaster_Hw_MockGetBreakCount());
    TEST_ASSERT_EQUAL_UINT8(1U, LinMaster_Hal_GetBusState());
}

static void test_linmaster_HalSendBreak_WithoutCapability_ShouldFailExplicitly(void)
{
    LinMaster_Hw_MockSetCapabilities(TRUE, TRUE, FALSE, TRUE, TRUE);

    TEST_ASSERT_EQUAL(LINMASTER_NOT_OK, LinMaster_Hal_SendBreak());
    TEST_ASSERT_EQUAL_UINT32(0U, LinMaster_Hw_MockGetBreakCount());
}

static void test_linmaster_HalSendBlock_ShouldForwardEveryByte(void)
{
    const uint8 data[3U] = { 0x11U, 0x22U, 0x33U };

    TEST_ASSERT_EQUAL(LINMASTER_OK, LinMaster_Hal_SendBlock(data, 3U));
    TEST_ASSERT_EQUAL_UINT32(3U, LinMaster_Hw_MockGetByteCount());
    TEST_ASSERT_EQUAL_UINT8(0x33U, LinMaster_Hw_MockGetLastByte());
}

static void test_linmaster_HalSendBlock_WithoutCapability_ShouldFailExplicitly(void)
{
    const uint8 data[3U] = { 0x11U, 0x22U, 0x33U };

    LinMaster_Hw_MockSetCapabilities(TRUE, FALSE, TRUE, TRUE, TRUE);

    TEST_ASSERT_EQUAL(LINMASTER_NOT_OK, LinMaster_Hal_SendBlock(data, 3U));
    TEST_ASSERT_EQUAL_UINT32(0U, LinMaster_Hw_MockGetByteCount());
}

/*----------------------------------------------------------------------------
 * Interrupt gating and bus monitoring
 *---------------------------------------------------------------------------*/
static void test_linmaster_HalInterrupts_ShouldReachBackend(void)
{
    LinMaster_Hal_EnableRxInterrupt();
    LinMaster_Hal_DisableRxInterrupt();
    LinMaster_Hal_EnableTxInterrupt();
    LinMaster_Hal_DisableTxInterrupt();

    TEST_ASSERT_EQUAL_UINT32(1U, LinMaster_Hw_MockGetRxEnableCount());
    TEST_ASSERT_EQUAL_UINT32(1U, LinMaster_Hw_MockGetRxDisableCount());
    TEST_ASSERT_EQUAL_UINT32(1U, LinMaster_Hw_MockGetTxEnableCount());
    TEST_ASSERT_EQUAL_UINT32(1U, LinMaster_Hw_MockGetTxDisableCount());
}

static void test_linmaster_HalInterrupts_WithoutCapability_ShouldBeSkipped(void)
{
    LinMaster_Hw_MockSetCapabilities(TRUE, TRUE, TRUE, FALSE, TRUE);

    LinMaster_Hal_EnableRxInterrupt();
    LinMaster_Hal_DisableRxInterrupt();
    LinMaster_Hal_EnableTxInterrupt();
    LinMaster_Hal_DisableTxInterrupt();

    TEST_ASSERT_EQUAL_UINT32(0U, LinMaster_Hw_MockGetRxEnableCount());
    TEST_ASSERT_EQUAL_UINT32(0U, LinMaster_Hw_MockGetRxDisableCount());
    TEST_ASSERT_EQUAL_UINT32(0U, LinMaster_Hw_MockGetTxEnableCount());
    TEST_ASSERT_EQUAL_UINT32(0U, LinMaster_Hw_MockGetTxDisableCount());
}

static void test_linmaster_HalGetBusState_WithoutCapability_ShouldReportUnknown(void)
{
    LinMaster_Hw_MockSetCapabilities(TRUE, TRUE, TRUE, TRUE, FALSE);

    TEST_ASSERT_EQUAL_UINT8(0xFFU, LinMaster_Hal_GetBusState());
}

/*----------------------------------------------------------------------------
 * State machine must stop on a refused break
 *---------------------------------------------------------------------------*/
static void test_linmaster_SendHeader_BackendBreakFailure_ShouldRaiseBreakError(void)
{
    TEST_ASSERT_EQUAL(LINMASTER_OK, LinMaster_Init(&LinTest_Config));
    LinMaster_Hw_MockSetBreakResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(LINMASTER_OK, LinMaster_SendHeader(LinMaster_CalculateProtectedId(0x05U)));
    TEST_ASSERT_EQUAL(LINMASTER_STATE_SEND_BREAK, LinMaster_GetState());

    LinMaster_MainFunction();

    TEST_ASSERT_EQUAL(LINMASTER_ERROR_BREAK, LinMaster_GetLastError());
    TEST_ASSERT_EQUAL(LINMASTER_STATE_IDLE, LinMaster_GetState());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_linmaster_Init_Success_ShouldBringUpBackendPort);
    RUN_TEST(test_linmaster_Init_WithoutUartCapability_ShouldFailExplicitly);
    RUN_TEST(test_linmaster_Init_BackendFailure_ShouldKeepModuleUninit);
    RUN_TEST(test_linmaster_HalSendByte_ShouldReachBackend);
    RUN_TEST(test_linmaster_HalSendByte_WithoutCapability_ShouldFailExplicitly);
    RUN_TEST(test_linmaster_HalSendBreak_ShouldReachBackendAndLeaveBusRecessive);
    RUN_TEST(test_linmaster_HalSendBreak_WithoutCapability_ShouldFailExplicitly);
    RUN_TEST(test_linmaster_HalSendBlock_ShouldForwardEveryByte);
    RUN_TEST(test_linmaster_HalSendBlock_WithoutCapability_ShouldFailExplicitly);
    RUN_TEST(test_linmaster_HalInterrupts_ShouldReachBackend);
    RUN_TEST(test_linmaster_HalInterrupts_WithoutCapability_ShouldBeSkipped);
    RUN_TEST(test_linmaster_HalGetBusState_WithoutCapability_ShouldReportUnknown);
    RUN_TEST(test_linmaster_SendHeader_BackendBreakFailure_ShouldRaiseBreakError);
    return UNITY_END();
}
