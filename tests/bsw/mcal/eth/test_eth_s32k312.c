/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Eth S32K312 provider tests (capability refusal)
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "Eth.h"
#include "Eth_Private.h"
#include "Eth_Hw.h"

/* The S32K312 has no on-chip Ethernet MAC. The provider must therefore claim
 * no capability and fail every operation; these tests pin that down, and check
 * that the generic driver refuses to initialize instead of pretending. */

/* DET recorder; see test_eth_hw_contract.c for why mock_det.h is not used. */
static uint8 Eth_TestDetApiId;
static uint8 Eth_TestDetErrorId;
static uint32 Eth_TestDetCallCount;

static void Eth_TestDetReset(void)
{
    Eth_TestDetApiId = 0xFFU;
    Eth_TestDetErrorId = 0xFFU;
    Eth_TestDetCallCount = 0U;
}

Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId)
{
    (void)ModuleId;
    (void)InstanceId;

    Eth_TestDetApiId = ApiId;
    Eth_TestDetErrorId = ErrorId;
    Eth_TestDetCallCount++;

    return E_OK;
}

static Eth_ControllerConfigType Eth_TestCtrlConfig =
{
    0U,                                     /* CtrlIdx */
    { 0x02U, 0x00U, 0x00U, 0x12U, 0x34U, 0x56U },  /* MacAddr */
    ETH_RATE_100MBPS,                       /* Speed */
    TRUE,                                   /* FullDuplex */
    FALSE,                                  /* RxChecksumOffload */
    FALSE,                                  /* TxChecksumOffload */
    0x01U,                                  /* PhyAddress */
    ETH_MAX_TX_BUFS,                        /* TxBufCount */
    ETH_MAX_RX_BUFS,                        /* RxBufCount */
    ETH_DEFAULT_FRAME_SIZE                  /* BufSize */
};

static const Eth_ConfigType Eth_TestConfig =
{
    &Eth_TestCtrlConfig,                    /* CtrlConfig */
    1U,                                     /* NumControllers */
    TRUE,                                   /* DevErrorDetect */
    TRUE                                    /* VersionInfoApi */
};

void setUp(void)
{
    Eth_DeInit();
    Eth_TestDetReset();
}

void tearDown(void)
{
}

static void test_EthS32K312_Capabilities_ShouldClaimNothing(void)
{
    const Eth_Hw_CapabilitiesType* capabilities = Eth_Hw_GetCapabilities();

    TEST_ASSERT_NOT_NULL(capabilities);
    TEST_ASSERT_FALSE(capabilities->SupportsControllerInit);
    TEST_ASSERT_FALSE(capabilities->SupportsModeControl);
    TEST_ASSERT_FALSE(capabilities->SupportsMiiAccess);
    TEST_ASSERT_FALSE(capabilities->SupportsTransmit);
}

static void test_EthS32K312_BackendOperations_ShouldFail(void)
{
    Eth_DataType data = 0U;
    const uint8 frame[ETH_MIN_FRAME_SIZE] = { 0U };

    TEST_ASSERT_EQUAL(E_NOT_OK, Eth_Hw_Init(0U, &Eth_TestCtrlConfig));
    TEST_ASSERT_EQUAL(E_NOT_OK, Eth_Hw_SetMode(0U, ETH_MODE_ACTIVE));
    TEST_ASSERT_EQUAL(E_NOT_OK, Eth_Hw_WriteMii(0U, 0x01U, ETH_MII_REG_BMCR, 0x1140U));
    TEST_ASSERT_EQUAL(E_NOT_OK, Eth_Hw_ReadMii(0U, 0x01U, ETH_MII_REG_BMCR, &data));
    TEST_ASSERT_EQUAL(E_NOT_OK, Eth_Hw_Transmit(0U, 0U, frame, ETH_MIN_FRAME_SIZE));
    TEST_ASSERT_EQUAL(E_NOT_OK, Eth_Hw_DeInit(0U));
}

static void test_EthS32K312_GenericInit_ShouldReportHardwareUnavailable(void)
{
    Eth_Init(&Eth_TestConfig);

    TEST_ASSERT_EQUAL_UINT32(1U, Eth_TestDetCallCount);
    TEST_ASSERT_EQUAL_UINT8(ETH_INIT_SID, Eth_TestDetApiId);
    TEST_ASSERT_EQUAL_UINT8(ETH_E_HW_UNAVAILABLE, Eth_TestDetErrorId);
    TEST_ASSERT_EQUAL(ETH_STATE_UNINIT, Eth_InternalState.ModuleState);

    Eth_TestDetReset();
    Eth_ControllerInit(0U, &Eth_TestCtrlConfig);

    TEST_ASSERT_EQUAL_UINT32(1U, Eth_TestDetCallCount);
    TEST_ASSERT_EQUAL_UINT8(ETH_E_HW_UNAVAILABLE, Eth_TestDetErrorId);
    TEST_ASSERT_FALSE(Eth_CtrlState[0].InitDone);

    Eth_TestDetReset();
    TEST_ASSERT_EQUAL(E_NOT_OK, Eth_SetControllerMode(0U, ETH_MODE_ACTIVE));
    TEST_ASSERT_EQUAL_UINT8(ETH_E_NOT_INITIALIZED, Eth_TestDetErrorId);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_EthS32K312_Capabilities_ShouldClaimNothing);
    RUN_TEST(test_EthS32K312_BackendOperations_ShouldFail);
    RUN_TEST(test_EthS32K312_GenericInit_ShouldReportHardwareUnavailable);
    return UNITY_END();
}
