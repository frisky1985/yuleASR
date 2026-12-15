/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Eth hardware-backend contract tests (mock provider)
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "Eth.h"
#include "Eth_Private.h"
#include "Eth_Hw_Mock.h"

#define ETH_TEST_CTRL_IDX       (0U)
#define ETH_TEST_FRAME_LEN      (64U)

/* DET recorder. Eth_Private.h includes the production Det.h, so the shared
 * tests/mocks/mock_det.h (which re-declares Det_Init with another prototype)
 * cannot be used here; this recorder implements the single DET entry point
 * that Eth.c calls. */
static uint16 Eth_TestDetModuleId;
static uint8 Eth_TestDetApiId;
static uint8 Eth_TestDetErrorId;
static uint32 Eth_TestDetCallCount;

static void Eth_TestDetReset(void)
{
    Eth_TestDetModuleId = 0xFFFFU;
    Eth_TestDetApiId = 0xFFU;
    Eth_TestDetErrorId = 0xFFU;
    Eth_TestDetCallCount = 0U;
}

Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId)
{
    (void)InstanceId;

    Eth_TestDetModuleId = ModuleId;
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

static void Eth_AssertDet(uint8 ApiId, uint8 ErrorId)
{
    TEST_ASSERT_EQUAL_UINT32(1U, Eth_TestDetCallCount);
    TEST_ASSERT_EQUAL_UINT(ETH_MODULE_ID, Eth_TestDetModuleId);
    TEST_ASSERT_EQUAL_UINT8(ApiId, Eth_TestDetApiId);
    TEST_ASSERT_EQUAL_UINT8(ErrorId, Eth_TestDetErrorId);
}

/** Init + ControllerInit, the only sequence that makes a controller usable. */
static void Eth_TestModuleInit(void)
{
    Eth_Init(&Eth_TestConfig);
    Eth_ControllerInit(ETH_TEST_CTRL_IDX, &Eth_TestCtrlConfig);
}

static void Eth_TestModuleInitActive(void)
{
    Eth_TestModuleInit();
    TEST_ASSERT_EQUAL(E_OK, Eth_SetControllerMode(ETH_TEST_CTRL_IDX, ETH_MODE_ACTIVE));
}

/** Provides one TX buffer and returns its index. */
static Eth_BufIdxType Eth_TestProvideTxBuffer(void)
{
    Eth_BufIdxType bufIdx = ETH_INVALID_BUF_INDEX;
    uint8* bufPtr = NULL_PTR;
    uint16 len = ETH_TEST_FRAME_LEN;

    TEST_ASSERT_EQUAL(BUFREQ_E_OK,
                      Eth_ProvideTxBuffer(ETH_TEST_CTRL_IDX, 0x0800U, 0U, &bufIdx, &bufPtr, &len));

    return bufIdx;
}

void setUp(void)
{
    /* Deinit first (it may report DET when uninit), then reset the provider
     * and the DET recorder so every test starts from a known state. */
    Eth_DeInit();
    Eth_Hw_MockReset();
    Eth_TestDetReset();
}

void tearDown(void)
{
}

static void test_Eth_Init_NullConfig_ShouldReportDetAndStayUninit(void)
{
    Eth_Init(NULL_PTR);

    Eth_AssertDet(ETH_INIT_SID, ETH_E_INV_POINTER);
    TEST_ASSERT_EQUAL(ETH_STATE_UNINIT, Eth_InternalState.ModuleState);
}

static void test_Eth_Init_WithoutControllerInitCapability_ShouldFailExplicitly(void)
{
    Eth_Hw_MockSetCapabilities(FALSE, TRUE, TRUE, TRUE);

    Eth_Init(&Eth_TestConfig);

    Eth_AssertDet(ETH_INIT_SID, ETH_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL(ETH_STATE_UNINIT, Eth_InternalState.ModuleState);
    TEST_ASSERT_EQUAL_UINT32(0U, Eth_Hw_MockGetInitCount());

    /* Nothing may pretend to work once initialization was rejected. */
    Eth_TestDetReset();
    Eth_ControllerInit(ETH_TEST_CTRL_IDX, &Eth_TestCtrlConfig);
    Eth_AssertDet(ETH_INIT_SID, ETH_E_HW_UNAVAILABLE);
    TEST_ASSERT_FALSE(Eth_CtrlState[ETH_TEST_CTRL_IDX].InitDone);
    TEST_ASSERT_EQUAL_UINT32(0U, Eth_Hw_MockGetInitCount());
    TEST_ASSERT_EQUAL(E_NOT_OK, Eth_SetControllerMode(ETH_TEST_CTRL_IDX, ETH_MODE_ACTIVE));
}

static void test_Eth_ControllerInit_BackendFailure_ShouldKeepControllerUnusable(void)
{
    Eth_Hw_MockSetInitResult(E_NOT_OK);

    Eth_TestModuleInit();

    Eth_AssertDet(ETH_INIT_SID, ETH_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL_UINT32(1U, Eth_Hw_MockGetInitCount());
    TEST_ASSERT_FALSE(Eth_CtrlState[ETH_TEST_CTRL_IDX].InitDone);
    TEST_ASSERT_FALSE(Eth_Hw_MockIsControllerInitialized(ETH_TEST_CTRL_IDX));

    Eth_TestDetReset();
    TEST_ASSERT_EQUAL(E_NOT_OK, Eth_SetControllerMode(ETH_TEST_CTRL_IDX, ETH_MODE_ACTIVE));
    Eth_AssertDet(ETH_SETCONTROLLERMODE_SID, ETH_E_NOT_INITIALIZED);
}

static void test_Eth_ControllerInit_Success_ShouldProgramController(void)
{
    Eth_TestModuleInit();

    TEST_ASSERT_EQUAL_UINT32(0U, Eth_TestDetCallCount);
    TEST_ASSERT_TRUE(Eth_CtrlState[ETH_TEST_CTRL_IDX].InitDone);
    TEST_ASSERT_TRUE(Eth_Hw_MockIsControllerInitialized(ETH_TEST_CTRL_IDX));
    TEST_ASSERT_EQUAL_UINT32(1U, Eth_Hw_MockGetInitCount());
}

static void test_Eth_SetControllerMode_WithoutModeCapability_ShouldFailExplicitly(void)
{
    Eth_TestModuleInit();
    Eth_Hw_MockSetCapabilities(TRUE, FALSE, TRUE, TRUE);

    TEST_ASSERT_EQUAL(E_NOT_OK, Eth_SetControllerMode(ETH_TEST_CTRL_IDX, ETH_MODE_ACTIVE));

    Eth_AssertDet(ETH_SETCONTROLLERMODE_SID, ETH_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL_UINT32(0U, Eth_Hw_MockGetModeCount());
    TEST_ASSERT_EQUAL(ETH_MODE_DOWN, Eth_CtrlState[ETH_TEST_CTRL_IDX].Mode);
    TEST_ASSERT_EQUAL(ETH_MODE_DOWN, Eth_Hw_MockGetMode(ETH_TEST_CTRL_IDX));
}

static void test_Eth_SetControllerMode_BackendFailure_ShouldNotReportActive(void)
{
    Eth_TestModuleInit();
    Eth_Hw_MockSetModeResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(E_NOT_OK, Eth_SetControllerMode(ETH_TEST_CTRL_IDX, ETH_MODE_ACTIVE));

    TEST_ASSERT_EQUAL_UINT32(1U, Eth_Hw_MockGetModeCount());
    TEST_ASSERT_EQUAL(ETH_MODE_DOWN, Eth_CtrlState[ETH_TEST_CTRL_IDX].Mode);
    TEST_ASSERT_EQUAL(ETH_MODE_DOWN, Eth_Hw_MockGetMode(ETH_TEST_CTRL_IDX));
}

static void test_Eth_SetControllerMode_Success_ShouldReachBackend(void)
{
    Eth_TestModuleInit();

    TEST_ASSERT_EQUAL(E_OK, Eth_SetControllerMode(ETH_TEST_CTRL_IDX, ETH_MODE_ACTIVE));

    TEST_ASSERT_EQUAL(ETH_MODE_ACTIVE, Eth_CtrlState[ETH_TEST_CTRL_IDX].Mode);
    TEST_ASSERT_EQUAL(ETH_MODE_ACTIVE, Eth_Hw_MockGetMode(ETH_TEST_CTRL_IDX));
    TEST_ASSERT_EQUAL_UINT32(1U, Eth_Hw_MockGetModeCount());
}

static void test_Eth_Mii_WithoutMiiCapability_ShouldFailExplicitly(void)
{
    Eth_DataType data = 0U;

    Eth_TestModuleInit();
    Eth_Hw_MockSetCapabilities(TRUE, TRUE, FALSE, TRUE);

    TEST_ASSERT_EQUAL(E_NOT_OK,
                      Eth_WriteMii(ETH_TEST_CTRL_IDX, 0x01U, ETH_MII_REG_BMCR, 0x1140U));
    Eth_AssertDet(ETH_WRITEMII_SID, ETH_E_HW_UNAVAILABLE);

    Eth_TestDetReset();
    TEST_ASSERT_EQUAL(E_NOT_OK,
                      Eth_ReadMii(ETH_TEST_CTRL_IDX, 0x01U, ETH_MII_REG_BMSR, &data));
    Eth_AssertDet(ETH_READMII_SID, ETH_E_HW_UNAVAILABLE);

    TEST_ASSERT_EQUAL_UINT32(0U, Eth_Hw_MockGetMiiWriteCount());
    TEST_ASSERT_EQUAL_UINT32(0U, Eth_Hw_MockGetMiiReadCount());
}

static void test_Eth_Mii_ShouldReachBackendRegisters(void)
{
    Eth_DataType data = 0U;

    Eth_TestModuleInit();

    TEST_ASSERT_EQUAL(E_OK,
                      Eth_WriteMii(ETH_TEST_CTRL_IDX, 0x01U, ETH_MII_REG_BMCR, 0x1140U));
    TEST_ASSERT_EQUAL(E_OK,
                      Eth_ReadMii(ETH_TEST_CTRL_IDX, 0x01U, ETH_MII_REG_BMCR, &data));

    TEST_ASSERT_EQUAL_UINT16(0x1140U, data);
    TEST_ASSERT_EQUAL_UINT32(1U, Eth_Hw_MockGetMiiWriteCount());
    TEST_ASSERT_EQUAL_UINT32(1U, Eth_Hw_MockGetMiiReadCount());
}

static void test_Eth_Transmit_WithoutTransmitCapability_ShouldFailExplicitly(void)
{
    Eth_BufIdxType bufIdx;

    Eth_TestModuleInitActive();
    bufIdx = Eth_TestProvideTxBuffer();
    Eth_Hw_MockSetCapabilities(TRUE, TRUE, TRUE, FALSE);

    TEST_ASSERT_EQUAL(E_NOT_OK,
                      Eth_Transmit(ETH_TEST_CTRL_IDX, bufIdx, 0x0800U, TRUE,
                                   ETH_TEST_FRAME_LEN, NULL_PTR));

    Eth_AssertDet(ETH_TRANSMIT_SID, ETH_E_HW_UNAVAILABLE);
    TEST_ASSERT_EQUAL(ETH_BUF_STATE_BUSY, Eth_TxDesc[ETH_TEST_CTRL_IDX][bufIdx].State);
    TEST_ASSERT_EQUAL_UINT32(0U, Eth_Hw_MockGetTransmitCount());
}

static void test_Eth_Transmit_BackendFailure_ShouldKeepBufferBusy(void)
{
    Eth_BufIdxType bufIdx;

    Eth_TestModuleInitActive();
    bufIdx = Eth_TestProvideTxBuffer();
    Eth_Hw_MockSetTransmitResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(E_NOT_OK,
                      Eth_Transmit(ETH_TEST_CTRL_IDX, bufIdx, 0x0800U, TRUE,
                                   ETH_TEST_FRAME_LEN, NULL_PTR));

    TEST_ASSERT_EQUAL(ETH_BUF_STATE_BUSY, Eth_TxDesc[ETH_TEST_CTRL_IDX][bufIdx].State);
    TEST_ASSERT_EQUAL_UINT32(1U, Eth_Hw_MockGetTransmitCount());
}

static void test_Eth_Transmit_Success_ShouldHandFrameToBackend(void)
{
    const uint8 dstMac[6] = { 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU };
    Eth_BufIdxType bufIdx;

    Eth_TestModuleInitActive();
    bufIdx = Eth_TestProvideTxBuffer();

    TEST_ASSERT_EQUAL(E_OK,
                      Eth_Transmit(ETH_TEST_CTRL_IDX, bufIdx, 0x0800U, TRUE,
                                   ETH_TEST_FRAME_LEN, dstMac));

    TEST_ASSERT_EQUAL(ETH_BUF_STATE_TRANSMITTING, Eth_TxDesc[ETH_TEST_CTRL_IDX][bufIdx].State);
    TEST_ASSERT_EQUAL_UINT32(1U, Eth_Hw_MockGetTransmitCount());
    TEST_ASSERT_EQUAL_UINT8(bufIdx, Eth_Hw_MockGetLastTransmitBufIdx());
    TEST_ASSERT_EQUAL_UINT16(ETH_TEST_FRAME_LEN, Eth_Hw_MockGetLastTransmitLen());
}

static void test_Eth_DeInit_ShouldReleaseBackend(void)
{
    Eth_TestModuleInit();

    Eth_DeInit();

    TEST_ASSERT_EQUAL_UINT32(1U, Eth_Hw_MockGetDeInitCount());
    TEST_ASSERT_FALSE(Eth_Hw_MockIsControllerInitialized(ETH_TEST_CTRL_IDX));
    TEST_ASSERT_EQUAL(ETH_STATE_UNINIT, Eth_InternalState.ModuleState);
}

static void test_Eth_Receive_ShouldConsumeReadyDescriptor(void)
{
    uint8 rxStatus = 0U;
    Eth_BufIdxType bufIdx = ETH_INVALID_BUF_INDEX;
    Eth_FrameStructType* framePtr = NULL_PTR;

    Eth_TestModuleInit();

    /* The RX ring is owned by this layer: a provider only publishes frames. */
    Eth_RxDesc[ETH_TEST_CTRL_IDX][2U].State = ETH_BUF_STATE_READY;
    Eth_RxDesc[ETH_TEST_CTRL_IDX][2U].Len = ETH_TEST_FRAME_LEN;

    TEST_ASSERT_EQUAL(E_OK,
                      Eth_Receive(ETH_TEST_CTRL_IDX, &rxStatus, &bufIdx, &framePtr));

    TEST_ASSERT_EQUAL_UINT8(0x01U, rxStatus);
    TEST_ASSERT_EQUAL_UINT8(2U, bufIdx);
}

static void test_Eth_Receive_WithoutReadyDescriptor_ShouldReportEmpty(void)
{
    uint8 rxStatus = 0xFFU;
    Eth_BufIdxType bufIdx = ETH_INVALID_BUF_INDEX;
    Eth_FrameStructType* framePtr = NULL_PTR;

    Eth_TestModuleInit();

    TEST_ASSERT_EQUAL(E_NOT_OK,
                      Eth_Receive(ETH_TEST_CTRL_IDX, &rxStatus, &bufIdx, &framePtr));

    TEST_ASSERT_EQUAL_UINT8(0x00U, rxStatus);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_Eth_Init_NullConfig_ShouldReportDetAndStayUninit);
    RUN_TEST(test_Eth_Init_WithoutControllerInitCapability_ShouldFailExplicitly);
    RUN_TEST(test_Eth_ControllerInit_BackendFailure_ShouldKeepControllerUnusable);
    RUN_TEST(test_Eth_ControllerInit_Success_ShouldProgramController);
    RUN_TEST(test_Eth_SetControllerMode_WithoutModeCapability_ShouldFailExplicitly);
    RUN_TEST(test_Eth_SetControllerMode_BackendFailure_ShouldNotReportActive);
    RUN_TEST(test_Eth_SetControllerMode_Success_ShouldReachBackend);
    RUN_TEST(test_Eth_Mii_WithoutMiiCapability_ShouldFailExplicitly);
    RUN_TEST(test_Eth_Mii_ShouldReachBackendRegisters);
    RUN_TEST(test_Eth_Transmit_WithoutTransmitCapability_ShouldFailExplicitly);
    RUN_TEST(test_Eth_Transmit_BackendFailure_ShouldKeepBufferBusy);
    RUN_TEST(test_Eth_Transmit_Success_ShouldHandFrameToBackend);
    RUN_TEST(test_Eth_DeInit_ShouldReleaseBackend);
    RUN_TEST(test_Eth_Receive_ShouldConsumeReadyDescriptor);
    RUN_TEST(test_Eth_Receive_WithoutReadyDescriptor_ShouldReportEmpty);
    return UNITY_END();
}
