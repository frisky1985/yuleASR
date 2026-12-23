/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Module               : MCAL-CanIf Integration Test
*
* SW Version           : 1.0.0
* Build Date           : 2026-04-23
*
* (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
* All Rights Reserved.
==================================================================================================*/

/* 说明: 本文件按当前 Can / CanIf API (AUTOSAR 4.4 签名) 复活。
 * 构建时需把 Can 驱动源码 + mock 硬件后端直接编入测试目标（不要链接 mcal_can 库）:
 *   src/bsw/mcal/can/src/Can.c, src/bsw/mcal/can/src/Can_Lcfg.c,
 *   src/bsw/mcal/can/hw/mock/Can_Hw.c,
 *   src/bsw/ecual/canif/src/CanIf.c, src/bsw/ecual/canif/src/CanIf_Lcfg.c
 * 头文件搜索顺序必须让 tests/unit 位于 include/autosar 之前，
 * 否则 "test_framework.h" 会命中旧版 include/autosar/test_framework.h（无 TEST_CASE 等宏）。
 */

#include <string.h>

#include "test_framework.h"
#include "Can.h"
#include "Can_Hw_Mock.h"
#include "CanIf.h"
#include "CanTrcv.h"
#include "PduR.h"
#include "mock_mcal.h"
#include "mock_ecual.h"
#include "mock_det.h"

#define TEST_HTH 0
#define TEST_CONTROLLER 0

static PduInfoType g_testPdu;
static uint8_t g_testSdu[8] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};

/*==================================================================================================
*                        最小 stub（仅本文件内，避免链接 service_* / ecual 库导致符号冲突）
==================================================================================================*/
/* CanIf.c 直接外链的上层回调。CanIf.h 有意不包含 PduR.h / CanSm.h，此处按同样约定前置声明。 */
extern void CanSM_CheckTransceiverWakeFlagIndication(uint8 NetworkHandle);
extern Std_ReturnType CanSM_ClearTrcvWufFlagIndication(uint8 NetworkHandle);
extern void CanSM_TransceiverModeIndication(uint8 NetworkHandle, CanIf_TransceiverModeType TransceiverMode);
extern void CanSM_ControllerModeIndication(uint8 ControllerId, CanIf_ControllerModeType ControllerMode);

/* PduR 观测点：记录 CanIf 交付给上层的内容，供 Rx 指示用例断言 */
static uint32 g_pduRRxCount;
static PduIdType g_pduRLastRxPduId;
static PduLengthType g_pduRLastRxLength;
static uint8 g_pduRLastRxData[8];
static uint32 g_pduRTxConfCount;
static PduIdType g_pduRLastTxConfPduId;

void PduR_RxIndication(PduIdType RxPduId, const PduInfoType* PduInfoPtr)
{
    g_pduRRxCount++;
    g_pduRLastRxPduId = RxPduId;

    if (PduInfoPtr != NULL_PTR) {
        uint8 copyLen = 0U;

        g_pduRLastRxLength = PduInfoPtr->SduLength;
        if ((PduInfoPtr->SduDataPtr != NULL_PTR) && (PduInfoPtr->SduLength > 0U)) {
            copyLen = (uint8)((PduInfoPtr->SduLength > 8U) ? 8U : PduInfoPtr->SduLength);
            (void)memcpy(g_pduRLastRxData, PduInfoPtr->SduDataPtr, copyLen);
        }
    }
}

void PduR_TxConfirmation(PduIdType TxPduId, Std_ReturnType result)
{
    (void)result;
    g_pduRTxConfCount++;
    g_pduRLastTxConfPduId = TxPduId;
}

/* CanIf_SetTrcvMode 会调用收发器驱动；本集成测试不涉及收发器，直接应答成功 */
Std_ReturnType CanTrcv_SetOpMode(uint8 Transceiver, CanTrcv_TrcvModeType OpMode)
{
    (void)Transceiver;
    (void)OpMode;
    return E_OK;
}

/* CanSM 侧回调 stub：只验证 CanIf 会向上通知，不展开状态机 */
void CanSM_CheckTransceiverWakeFlagIndication(uint8 NetworkHandle)
{
    (void)NetworkHandle;
}

Std_ReturnType CanSM_ClearTrcvWufFlagIndication(uint8 NetworkHandle)
{
    (void)NetworkHandle;
    return E_OK;
}

void CanSM_TransceiverModeIndication(uint8 NetworkHandle, CanIf_TransceiverModeType TransceiverMode)
{
    (void)NetworkHandle;
    (void)TransceiverMode;
}

void CanSM_ControllerModeIndication(uint8 ControllerId, CanIf_ControllerModeType ControllerMode)
{
    (void)ControllerId;
    (void)ControllerMode;
}

/*==================================================================================================
*                                      HELPER FUNCTIONS
==================================================================================================*/
static void setup_test_pdu(void)
{
    g_testPdu.SduDataPtr = g_testSdu;
    g_testPdu.SduLength = 8;
    g_testPdu.MetaDataPtr = NULL_PTR;
}

/*==================================================================================================
*                                      TEST CASES
==================================================================================================*/

/* Test: Full CAN transmission path from CanIf to CAN driver */
TEST_CASE(canif_transmit_calls_can_write)
{
    Std_ReturnType result;
    uint32 writeCountBefore;
    uint8 i;

    setup_test_pdu();
    writeCountBefore = Can_Hw_MockGetWriteCount(TEST_CONTROLLER);

    /* Can_Init 仅在 mock 后端报告控制器可用时才会配置控制器（否则停在 CAN_CS_UNINIT） */
    ASSERT_TRUE(Can_Hw_MockIsConfigured(TEST_CONTROLLER));

    /* 通过 CanIf 启动控制器：内部映射为 Can_SetControllerMode(STOPPED -> STARTED) */
    result = CanIf_SetControllerMode(TEST_CONTROLLER, CANIF_CS_STARTED);
    ASSERT_EQ(E_OK, result);

    /* Transmit through CanIf (TxPduId 0 -> Hth 0 / CanId 0x100，见 CanIf_Lcfg.c) */
    result = CanIf_Transmit(0, &g_testPdu);

    /* Should succeed or be queued */
    ASSERT_TRUE(result == E_OK || result == CAN_BUSY);

    /* 帧必须真正下到 Can 驱动并写入硬件抽象层（原用例只断言返回值，这里补齐链路证据） */
    ASSERT_EQ((uint32)(writeCountBefore + 1U), Can_Hw_MockGetWriteCount(TEST_CONTROLLER));
    ASSERT_EQ(256U, Can_Hw_MockGetLastId(TEST_CONTROLLER));
    ASSERT_EQ(8U, Can_Hw_MockGetLastDlc(TEST_CONTROLLER));
    for (i = 0U; i < 8U; i++) {
        ASSERT_EQ(g_testSdu[i], Can_Hw_MockGetLastPayloadByte(TEST_CONTROLLER, i));
    }
    /* Can_Write 成功 -> CanIf 记录该 Tx L-PDU 待确认 */
    ASSERT_EQ(CANIF_TXCONF_PENDING, CanIf_GetTxConfirmationState(0U));
}

/* Test: RX indication path */
TEST_CASE(canif_rx_indication_processes_pdu)
{
    /* 当前 API：CanIf_RxIndication(const Can_HwType* Mailbox, const PduInfoType* PduInfoPtr) */
    Can_HwType mailbox;
    PduInfoType rxPduInfo;
    uint8 canSdu[8] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};
    uint32 rxCountBefore = g_pduRRxCount;
    uint8 i;

    /* 匹配 CanIf_Config 中的 Rx L-PDU 0: Hrh 0 / CanId 336 (0x150) */
    mailbox.CanId = 336U;
    mailbox.Hoh = 0U;
    mailbox.ControllerId = TEST_CONTROLLER;

    rxPduInfo.SduDataPtr = canSdu;
    rxPduInfo.SduLength = 8U;
    rxPduInfo.MetaDataPtr = NULL_PTR;

    /* Simulate RX indication from CAN driver */
    CanIf_RxIndication(&mailbox, &rxPduInfo);

    /* Verify PDU was processed: 命中的 Rx L-PDU 必须转发给 PduR（等价于原用例的
     * "上层回调会被调用"意图，这里用 PduR 观测点做真实断言） */
    ASSERT_EQ((uint32)(rxCountBefore + 1U), g_pduRRxCount);
    ASSERT_EQ(0U, (uint32)g_pduRLastRxPduId);
    ASSERT_EQ(8U, (uint32)g_pduRLastRxLength);
    for (i = 0U; i < 8U; i++) {
        ASSERT_EQ(canSdu[i], g_pduRLastRxData[i]);
    }
}

/* Test: Controller mode change */
TEST_CASE(controller_mode_change_propagates)
{
    Std_ReturnType result;
    /* 当前 API：输出参数为 CanIf_ControllerModeType（不是 Can_ControllerStateType） */
    CanIf_ControllerModeType mode = CANIF_CS_UNINIT;

    /* 上一条用例结束时 CanIf/Can 均为 STARTED，先向下切到 STOPPED */
    result = CanIf_SetControllerMode(TEST_CONTROLLER, CANIF_CS_STOPPED);
    ASSERT_EQ(E_OK, result);

    /* Verify CanIf reports correct mode */
    result = CanIf_GetControllerMode(TEST_CONTROLLER, &mode);
    ASSERT_EQ(E_OK, result);
    ASSERT_EQ(CANIF_CS_STOPPED, (uint32)mode);
    /* 模式确实传播到 Can 驱动后端的"启动"标志 */
    ASSERT_FALSE(Can_Hw_MockIsStarted(TEST_CONTROLLER));

    /* 再向上切回 STARTED，验证 STARTED 方向同样可传播 */
    result = CanIf_SetControllerMode(TEST_CONTROLLER, CANIF_CS_STARTED);
    ASSERT_EQ(E_OK, result);

    result = CanIf_GetControllerMode(TEST_CONTROLLER, &mode);
    ASSERT_EQ(E_OK, result);
    ASSERT_EQ(CANIF_CS_STARTED, (uint32)mode);
    ASSERT_TRUE(Can_Hw_MockIsStarted(TEST_CONTROLLER));
}

/*==================================================================================================
*                                      TEST SUITE
==================================================================================================*/
/* 套件级初始化只执行一次: Can_Init / CanIf_Init 均受 DET 保护，重复调用会被判定为开发错误
 * (CAN_E_TRANSITION / CANIF_E_ALREADY_INITIALIZED)，因此整条测试链共用这一次初始化。 */
TEST_SUITE_SETUP(mcal_canif_integration)
{
    /* 1) mock 硬件后端复位: 控制器置为可用、所有 Tx mailbox 置为空闲 */
    Can_Hw_MockReset();
    /* 2) 显式再声明控制器可用: 必须在 Can_Init 之前，否则控制器不会被初始化 */
    Can_Hw_MockSetControllerAvailable(TEST_CONTROLLER, TRUE);
    /* 3) DET mock 清零（放在初始化之前，避免初始化期间的事件污染后续断言） */
    Det_Mock_Reset();

    Can_Init(&Can_Config);
    CanIf_Init(&CanIf_Config);

    /* 4) CanIf 初始化后 PDU mode 为 CANIF_OFFLINE，CanIf_Transmit 会直接拒绝请求；
     *    置为 CANIF_ONLINE 才能让 Tx 请求真正下到 Can_Write */
    (void)CanIf_SetPduMode(TEST_CONTROLLER, CANIF_ONLINE);

    /* 5) 观测点复位 */
    g_pduRRxCount = 0U;
    g_pduRLastRxPduId = 0U;
    g_pduRLastRxLength = 0U;
    (void)memset(g_pduRLastRxData, 0, sizeof(g_pduRLastRxData));
    g_pduRTxConfCount = 0U;
    g_pduRLastTxConfPduId = 0U;

    setup_test_pdu();
}

TEST_SUITE_TEARDOWN(mcal_canif_integration)
{
}

/*==================================================================================================
*                                      MAIN
==================================================================================================*/
/* 不使用 TEST_MAIN_BEGIN/RUN_TEST_SUITE 组合: 前者恒 return 0（失败不反映到退出码），
 * 后者引用从未定义的 g_test_stats。此处用 Unity 原生 runner，既保留失败保护(setjmp)
 * 又能输出真实 PASS/FAIL 统计。 */
int main(void)
{
    int exitCode;

    UnityBegin();

    test_suite_mcal_canif_integration_setup();

    UnityRunTest(test_canif_transmit_calls_can_write,
                 "canif_transmit_calls_can_write", __LINE__);
    UnityRunTest(test_canif_rx_indication_processes_pdu,
                 "canif_rx_indication_processes_pdu", __LINE__);
    UnityRunTest(test_controller_mode_change_propagates,
                 "controller_mode_change_propagates", __LINE__);

    test_suite_mcal_canif_integration_teardown();

    exitCode = UnityEnd();

    return exitCode;
}
