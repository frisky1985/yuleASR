/**
 * @file test_can.c
 * @brief Can hardware-backend contract tests.
 * @req SWS_Can
 *
 * The real src/Can.c is linked against hw/mock/Can_Hw.c. Every test drives the
 * generic driver through the Can_Hw.h contract; a new chip provider can reuse
 * this suite by replacing the mock with its own register model.
 */

#include "unity.h"

#include "Can.h"
#include "Can_Cfg.h"
#include "Can_Hw.h"
#include "Can_Hw_Mock.h"
#include "mock_det.h"

/* Test seam exposed by Can.c when CAN_UNIT_TEST is defined. */
extern void Can_TestReset(void);

static Can_BaudrateConfigType testBaud[2];
static Can_ControllerConfigType testControllers[2];
static Can_ConfigType testConfig;

static void BuildTestConfig(void)
{
    uint8 i;

    for (i = 0U; i < 2U; i++) {
        testBaud[i].BaudRate = 500000U;
        testBaud[i].PropSeg = 2U;
        testBaud[i].PhaseSeg1 = 2U;
        testBaud[i].PhaseSeg2 = 2U;
        testBaud[i].SyncJumpWidth = 1U;
        testBaud[i].Prescaler = 4U;
        testBaud[i].FdEnabled = TRUE;
        testBaud[i].FdDataBaudRate = 2000000U;
        testBaud[i].FdPropSeg = 1U;
        testBaud[i].FdPhaseSeg1 = 1U;
        testBaud[i].FdPhaseSeg2 = 1U;
        testBaud[i].FdSyncJumpWidth = 1U;
        testBaud[i].FdPrescaler = 1U;

        testControllers[i].ControllerId = i;
        testControllers[i].BaseAddress = 0U;
        testControllers[i].BaudrateConfigs = &testBaud[i];
        testControllers[i].NumBaudrateConfigs = 1U;
        testControllers[i].HardwareObjects = NULL_PTR;
        testControllers[i].NumHardwareObjects = 0U;
        testControllers[i].RxProcessing = TRUE;
        testControllers[i].TxProcessing = TRUE;
        testControllers[i].BusOffProcessing = (i == 0U) ? TRUE : FALSE;
        testControllers[i].WakeupProcessing = FALSE;
        testControllers[i].WakeupSupport = FALSE;
        testControllers[i].DefaultBaudrateIndex = 0U;
    }

    testConfig.Controllers = testControllers;
    testConfig.NumControllers = 2U;
    testConfig.DevErrorDetect = TRUE;
    testConfig.VersionInfoApi = TRUE;
}

void setUp(void)
{
    Can_TestReset();
    Can_Hw_MockReset();
    Det_Mock_Reset();
    BuildTestConfig();
}

void tearDown(void)
{
}

static void AssertNoDet(void)
{
    TEST_ASSERT_EQUAL_UINT32(0U, Det_MockData.CallCount);
}

/* --- Init ---------------------------------------------------------------- */

/** @req SWS_Can_00001 */
void test_Init_NullConfig_ReportsDet(void)
{
    Can_Init(NULL_PTR);
    TEST_ASSERT_EQUAL(CAN_E_PARAM_POINTER, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(0U, Can_Hw_MockGetInitCount());
}

/** @req SWS_Can_00001 */
void test_Init_ConfiguresAvailableControllersOnly(void)
{
    Can_Hw_MockSetControllerAvailable(1U, FALSE);

    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL_UINT32(1U, Can_Hw_MockGetInitCount());
    TEST_ASSERT_TRUE(Can_Hw_MockIsConfigured(0U));
    TEST_ASSERT_FALSE(Can_Hw_MockIsConfigured(1U));
    AssertNoDet();
}

/** @req SWS_Can_00001 */
void test_Init_AlreadyInitialized_ReportsTransition(void)
{
    Can_Init(&testConfig);
    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(CAN_E_TRANSITION, Det_MockData.ErrorId);
}

/** @req SWS_Can_00001 */
void test_Init_ControllerInitFailure_LeavesUninit(void)
{
    Can_Hw_MockSetInitFails(0U, TRUE);

    Can_Init(&testConfig);

    TEST_ASSERT_FALSE(Can_Hw_MockIsConfigured(0U));
    TEST_ASSERT_EQUAL(CAN_NOT_OK, Can_SetControllerMode(0U, CAN_CS_STARTED));
}

/* --- SetControllerMode --------------------------------------------------- */

/** @req SWS_Can_00003 */
void test_SetControllerMode_BeforeInit_ReportsUninit(void)
{
    TEST_ASSERT_EQUAL(CAN_NOT_OK, Can_SetControllerMode(0U, CAN_CS_STARTED));
    TEST_ASSERT_EQUAL(CAN_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Can_00003 */
void test_SetControllerMode_InvalidController_ReportsDet(void)
{
    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(CAN_NOT_OK, Can_SetControllerMode((uint8)CAN_NUM_CONTROLLERS, CAN_CS_STARTED));
    TEST_ASSERT_EQUAL(CAN_E_PARAM_CONTROLLER, Det_MockData.ErrorId);
}

/** @req SWS_Can_00003 */
void test_SetControllerMode_StartThenStop(void)
{
    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(CAN_OK, Can_SetControllerMode(0U, CAN_CS_STARTED));
    TEST_ASSERT_TRUE(Can_Hw_MockIsStarted(0U));

    TEST_ASSERT_EQUAL(CAN_OK, Can_SetControllerMode(0U, CAN_CS_STOPPED));
    TEST_ASSERT_FALSE(Can_Hw_MockIsStarted(0U));
    AssertNoDet();
}

/** @req SWS_Can_00003 */
void test_SetControllerMode_StartWhenStarted_ReturnsNotOk(void)
{
    Can_Init(&testConfig);
    TEST_ASSERT_EQUAL(CAN_OK, Can_SetControllerMode(0U, CAN_CS_STARTED));

    TEST_ASSERT_EQUAL(CAN_NOT_OK, Can_SetControllerMode(0U, CAN_CS_STARTED));
}

/** @req SWS_Can_00003 */
void test_SetControllerMode_BackendFailure_KeepsStopped(void)
{
    Can_Init(&testConfig);
    Can_Hw_MockSetModeFails(0U, TRUE);

    TEST_ASSERT_EQUAL(CAN_NOT_OK, Can_SetControllerMode(0U, CAN_CS_STARTED));
    TEST_ASSERT_FALSE(Can_Hw_MockIsStarted(0U));
}

/** @req SWS_Can_00003 */
void test_SetControllerMode_Sleep_NotSupported(void)
{
    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(CAN_NOT_OK, Can_SetControllerMode(0U, CAN_CS_SLEEP));
}

/** @req SWS_Can_00003 */
void test_SetControllerMode_InvalidTransition_ReturnsNotOk(void)
{
    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(CAN_NOT_OK, Can_SetControllerMode(0U, (Can_ControllerStateType)0x7FU));
}

/* --- Interrupts ---------------------------------------------------------- */

/** @req SWS_Can_00004 */
void test_DisableInterrupts_BeforeInit_ReportsUninit(void)
{
    Can_DisableControllerInterrupts(0U);
    TEST_ASSERT_EQUAL(CAN_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Can_00004 */
void test_DisableInterrupts_InvalidController_ReportsDet(void)
{
    Can_Init(&testConfig);

    Can_DisableControllerInterrupts((uint8)CAN_NUM_CONTROLLERS);

    TEST_ASSERT_EQUAL(CAN_E_PARAM_CONTROLLER, Det_MockData.ErrorId);
}

/** @req SWS_Can_00005 */
void test_EnableInterrupts_SetsMasksAndBusOffFlag(void)
{
    Can_Init(&testConfig);

    Can_EnableControllerInterrupts(0U);

    TEST_ASSERT_TRUE(Can_Hw_MockIsInterruptsEnabled(0U));
    TEST_ASSERT_TRUE(Can_Hw_MockIsBusOffInterruptEnabled(0U));
    AssertNoDet();
}

/** @req SWS_Can_00004 */
void test_DisableInterrupts_ClearsMask(void)
{
    Can_Init(&testConfig);
    Can_EnableControllerInterrupts(0U);

    Can_DisableControllerInterrupts(0U);

    TEST_ASSERT_FALSE(Can_Hw_MockIsInterruptsEnabled(0U));
    AssertNoDet();
}

/* --- Write --------------------------------------------------------------- */

/** @req SWS_Can_00006 */
void test_Write_BeforeInit_ReportsUninit(void)
{
    Can_PduType pdu = { .idType = CAN_ID_TYPE_STANDARD, .CanId = 0U, .CanDlc = 8U, .SduPtr = NULL_PTR, .FdFrame = FALSE };

    TEST_ASSERT_EQUAL(CAN_NOT_OK, Can_Write(0U, &pdu));
    TEST_ASSERT_EQUAL(CAN_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Can_00006 */
void test_Write_NullPdu_ReportsDet(void)
{
    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(CAN_NOT_OK, Can_Write(0U, NULL_PTR));
    TEST_ASSERT_EQUAL(CAN_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/** @req SWS_Can_00006 */
void test_Write_InvalidHandle_ReportsDet(void)
{
    uint8 data[8] = { 0U };
    Can_PduType pdu = { .idType = CAN_ID_TYPE_STANDARD, .CanId = 0x0A01U, .CanDlc = 8U, .SduPtr = data, .FdFrame = FALSE };

    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(CAN_NOT_OK, Can_Write((Can_HwHandleType)CAN_NUM_HOH, &pdu));
    TEST_ASSERT_EQUAL(CAN_E_PARAM_HANDLE, Det_MockData.ErrorId);
}

/** @req SWS_Can_00006 */
void test_Write_ClassicFrame_WritesMailbox(void)
{
    uint8 data[8] = { 0x11U, 0x22U, 0x33U, 0x44U, 0x55U, 0x66U, 0x77U, 0x88U };
    Can_PduType pdu = { .idType = CAN_ID_TYPE_STANDARD, .CanId = 0x0A01U, .CanDlc = 8U, .SduPtr = data, .FdFrame = FALSE };

    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(CAN_OK, Can_Write(4U, &pdu));
    TEST_ASSERT_EQUAL_UINT32(1U, Can_Hw_MockGetWriteCount(0U));
    TEST_ASSERT_EQUAL_UINT8(4U, Can_Hw_MockGetLastMailbox(0U));
    TEST_ASSERT_EQUAL_HEX32(0x0A01U, Can_Hw_MockGetLastId(0U));
    TEST_ASSERT_EQUAL_UINT8(8U, Can_Hw_MockGetLastDlc(0U));
    TEST_ASSERT_EQUAL_HEX8(0x11U, Can_Hw_MockGetLastPayloadByte(0U, 0U));
    TEST_ASSERT_EQUAL_HEX8(0x88U, Can_Hw_MockGetLastPayloadByte(0U, 7U));
    AssertNoDet();
}

/** @req SWS_Can_00006 */
void test_Write_MailboxBusy_ReturnsBusy(void)
{
    uint8 data[8] = { 0U };
    Can_PduType pdu = { .idType = CAN_ID_TYPE_STANDARD, .CanId = 0x0A01U, .CanDlc = 8U, .SduPtr = data, .FdFrame = FALSE };

    Can_Init(&testConfig);
    Can_Hw_MockSetTxMailboxFree(0U, 4U, FALSE);

    TEST_ASSERT_EQUAL(CAN_BUSY, Can_Write(4U, &pdu));
    TEST_ASSERT_EQUAL_UINT32(0U, Can_Hw_MockGetWriteCount(0U));
}

/** @req SWS_Can_00006 */
void test_Write_ClassicDlcTooLong_ReportsDlc(void)
{
    uint8 data[16] = { 0U };
    Can_PduType pdu = { .idType = CAN_ID_TYPE_STANDARD, .CanId = 0x0A01U, .CanDlc = 9U, .SduPtr = data, .FdFrame = FALSE };

    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(CAN_NOT_OK, Can_Write(4U, &pdu));
    TEST_ASSERT_EQUAL(CAN_E_PARAM_DLC, Det_MockData.ErrorId);
}

/** @req SWS_Can_00006 */
void test_Write_FdFrame_WritesPayload(void)
{
    uint8 data[12] = { 1U, 0U };
    Can_PduType pdu = { .idType = CAN_ID_TYPE_EXTENDED, .CanId = 0x1ABCDEFU, .CanDlc = 12U, .SduPtr = data, .FdFrame = TRUE };

    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(CAN_OK, Can_Write(2U, &pdu));
    TEST_ASSERT_TRUE(Can_Hw_MockGetLastFd(0U));
    TEST_ASSERT_EQUAL_UINT8(12U, Can_Hw_MockGetLastDlc(0U));
    TEST_ASSERT_EQUAL_HEX8(1U, Can_Hw_MockGetLastPayloadByte(0U, 0U));
    AssertNoDet();
}

/** @req SWS_Can_00006 */
void test_Write_FdFrame_InvalidLength_ReportsDlc(void)
{
    uint8 data[16] = { 0U };
    Can_PduType pdu = { .idType = CAN_ID_TYPE_STANDARD, .CanId = 0x0A01U, .CanDlc = 10U, .SduPtr = data, .FdFrame = TRUE };

    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(CAN_NOT_OK, Can_Write(4U, &pdu));
    TEST_ASSERT_EQUAL(CAN_E_PARAM_DLC, Det_MockData.ErrorId);
}

/** @req SWS_Can_00006 */
void test_Write_FdFrame_WhenFdDisabled_ReportsDlc(void)
{
    uint8 data[12] = { 0U };
    Can_PduType pdu = { .idType = CAN_ID_TYPE_STANDARD, .CanId = 0x0A01U, .CanDlc = 12U, .SduPtr = data, .FdFrame = TRUE };

    testBaud[0].FdEnabled = FALSE;
    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(CAN_NOT_OK, Can_Write(4U, &pdu));
    TEST_ASSERT_EQUAL(CAN_E_PARAM_DLC, Det_MockData.ErrorId);
}

/* --- Main functions ------------------------------------------------------ */

/** @req SWS_Can_00007 */
void test_MainFunction_Write_ClearsTxFlags(void)
{
    Can_Init(&testConfig);
    TEST_ASSERT_EQUAL(CAN_OK, Can_SetControllerMode(0U, CAN_CS_STARTED));
    Can_Hw_MockSetTxFlags(0U, 0x00000003U);

    Can_MainFunction_Write();

    TEST_ASSERT_EQUAL_HEX32(0U, Can_Hw_GetTxCompleteFlags(0U, 0U, 8U));
}

/** @req SWS_Can_00008 */
void test_MainFunction_Read_ClearsRxFlags(void)
{
    Can_Init(&testConfig);
    TEST_ASSERT_EQUAL(CAN_OK, Can_SetControllerMode(0U, CAN_CS_STARTED));
    Can_Hw_MockSetRxFlags(0U, 0x00000300U);

    Can_MainFunction_Read();

    TEST_ASSERT_EQUAL_HEX32(0U, Can_Hw_GetRxPendingFlags(0U, 8U, 8U));
}

/** @req SWS_Can_00009 */
void test_MainFunction_BusOff_ReportsBusOffState(void)
{
    Can_ErrorStateType state = CAN_ERRORSTATE_ACTIVE;
    uint8 txCounter = 0U;
    uint8 rxCounter = 0U;

    Can_Init(&testConfig);
    TEST_ASSERT_EQUAL(CAN_OK, Can_SetControllerMode(0U, CAN_CS_STARTED));
    Can_Hw_MockSetErrorCounters(0U, 10U, 20U);
    Can_Hw_MockSetBusOff(0U, TRUE);

    Can_MainFunction_BusOff();

    TEST_ASSERT_TRUE(Can_Hw_MockIsBusOffCleared(0U));
    TEST_ASSERT_EQUAL(E_OK, Can_GetControllerErrorState(0U, &state));
    TEST_ASSERT_EQUAL(CAN_ERRORSTATE_BUSOFF, state);
    TEST_ASSERT_EQUAL(E_OK, Can_GetControllerTxErrorCounter(0U, &txCounter));
    TEST_ASSERT_EQUAL_UINT8(10U, txCounter);
    TEST_ASSERT_EQUAL(E_OK, Can_GetControllerRxErrorCounter(0U, &rxCounter));
    TEST_ASSERT_EQUAL_UINT8(20U, rxCounter);
    AssertNoDet();
}

/** @req SWS_Can_00009 */
void test_MainFunction_BusOff_HighCounters_ReportsPassive(void)
{
    Can_ErrorStateType state = CAN_ERRORSTATE_ACTIVE;

    Can_Init(&testConfig);
    TEST_ASSERT_EQUAL(CAN_OK, Can_SetControllerMode(0U, CAN_CS_STARTED));
    Can_Hw_MockSetErrorCounters(0U, 130U, 5U);

    Can_MainFunction_BusOff();

    TEST_ASSERT_EQUAL(E_OK, Can_GetControllerErrorState(0U, &state));
    TEST_ASSERT_EQUAL(CAN_ERRORSTATE_PASSIVE, state);
}

/* --- CheckWakeup --------------------------------------------------------- */

/** @req SWS_Can_00012 */
void test_CheckWakeup_BeforeInit_ReportsUninit(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, Can_CheckWakeup(0U));
    TEST_ASSERT_EQUAL(CAN_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Can_00012 */
void test_CheckWakeup_InvalidController_ReportsDet(void)
{
    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Can_CheckWakeup((uint8)CAN_NUM_CONTROLLERS));
    TEST_ASSERT_EQUAL(CAN_E_PARAM_CONTROLLER, Det_MockData.ErrorId);
}

/** @req SWS_Can_00012 */
void test_CheckWakeup_ReturnsBackendResult(void)
{
    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Can_CheckWakeup(0U));

    Can_Hw_MockSetWakeup(0U, TRUE);
    TEST_ASSERT_EQUAL(E_OK, Can_CheckWakeup(0U));
    AssertNoDet();
}

/* --- Error state / counters --------------------------------------------- */

/** @req SWS_Can_00013 */
void test_GetControllerErrorState_BeforeInit_ReportsUninit(void)
{
    Can_ErrorStateType state = CAN_ERRORSTATE_ACTIVE;

    TEST_ASSERT_EQUAL(E_NOT_OK, Can_GetControllerErrorState(0U, &state));
    TEST_ASSERT_EQUAL(CAN_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Can_00013 */
void test_GetControllerErrorState_NullPointer_ReportsDet(void)
{
    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Can_GetControllerErrorState(0U, NULL_PTR));
    TEST_ASSERT_EQUAL(CAN_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/** @req SWS_Can_00013 */
void test_GetControllerErrorState_DefaultsToActive(void)
{
    Can_ErrorStateType state = CAN_ERRORSTATE_BUSOFF;

    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_OK, Can_GetControllerErrorState(0U, &state));
    TEST_ASSERT_EQUAL(CAN_ERRORSTATE_ACTIVE, state);
}

/** @req SWS_Can_00014 */
void test_GetControllerRxErrorCounter_BeforeInit_ReportsUninit(void)
{
    uint8 counter = 0U;

    TEST_ASSERT_EQUAL(E_NOT_OK, Can_GetControllerRxErrorCounter(0U, &counter));
    TEST_ASSERT_EQUAL(CAN_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Can_00014 */
void test_GetControllerRxErrorCounter_NullPointer_ReportsDet(void)
{
    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Can_GetControllerRxErrorCounter(0U, NULL_PTR));
    TEST_ASSERT_EQUAL(CAN_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/** @req SWS_Can_00015 */
void test_GetControllerTxErrorCounter_BeforeInit_ReportsUninit(void)
{
    uint8 counter = 0U;

    TEST_ASSERT_EQUAL(E_NOT_OK, Can_GetControllerTxErrorCounter(0U, &counter));
    TEST_ASSERT_EQUAL(CAN_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Can_00015 */
void test_GetControllerTxErrorCounter_NullPointer_ReportsDet(void)
{
    Can_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Can_GetControllerTxErrorCounter(0U, NULL_PTR));
    TEST_ASSERT_EQUAL(CAN_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/* --- Version ------------------------------------------------------------- */

/** @req SWS_Can_00002 */
void test_GetVersionInfo_FillsModuleIdentity(void)
{
    Std_VersionInfoType info;

    Can_GetVersionInfo(&info);

    TEST_ASSERT_EQUAL_UINT16(CAN_VENDOR_ID, info.vendorID);
    TEST_ASSERT_EQUAL_UINT16(CAN_MODULE_ID, info.moduleID);
    AssertNoDet();
}

/** @req SWS_Can_00002 */
void test_GetVersionInfo_NullPointer_ReportsDet(void)
{
    Can_GetVersionInfo(NULL_PTR);
    TEST_ASSERT_EQUAL(CAN_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/* --- Runner -------------------------------------------------------------- */

int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_Init_NullConfig_ReportsDet);
    RUN_TEST(test_Init_ConfiguresAvailableControllersOnly);
    RUN_TEST(test_Init_AlreadyInitialized_ReportsTransition);
    RUN_TEST(test_Init_ControllerInitFailure_LeavesUninit);

    RUN_TEST(test_SetControllerMode_BeforeInit_ReportsUninit);
    RUN_TEST(test_SetControllerMode_InvalidController_ReportsDet);
    RUN_TEST(test_SetControllerMode_StartThenStop);
    RUN_TEST(test_SetControllerMode_StartWhenStarted_ReturnsNotOk);
    RUN_TEST(test_SetControllerMode_BackendFailure_KeepsStopped);
    RUN_TEST(test_SetControllerMode_Sleep_NotSupported);
    RUN_TEST(test_SetControllerMode_InvalidTransition_ReturnsNotOk);

    RUN_TEST(test_DisableInterrupts_BeforeInit_ReportsUninit);
    RUN_TEST(test_DisableInterrupts_InvalidController_ReportsDet);
    RUN_TEST(test_EnableInterrupts_SetsMasksAndBusOffFlag);
    RUN_TEST(test_DisableInterrupts_ClearsMask);

    RUN_TEST(test_Write_BeforeInit_ReportsUninit);
    RUN_TEST(test_Write_NullPdu_ReportsDet);
    RUN_TEST(test_Write_InvalidHandle_ReportsDet);
    RUN_TEST(test_Write_ClassicFrame_WritesMailbox);
    RUN_TEST(test_Write_MailboxBusy_ReturnsBusy);
    RUN_TEST(test_Write_ClassicDlcTooLong_ReportsDlc);
    RUN_TEST(test_Write_FdFrame_WritesPayload);
    RUN_TEST(test_Write_FdFrame_InvalidLength_ReportsDlc);
    RUN_TEST(test_Write_FdFrame_WhenFdDisabled_ReportsDlc);

    RUN_TEST(test_MainFunction_Write_ClearsTxFlags);
    RUN_TEST(test_MainFunction_Read_ClearsRxFlags);
    RUN_TEST(test_MainFunction_BusOff_ReportsBusOffState);
    RUN_TEST(test_MainFunction_BusOff_HighCounters_ReportsPassive);

    RUN_TEST(test_CheckWakeup_BeforeInit_ReportsUninit);
    RUN_TEST(test_CheckWakeup_InvalidController_ReportsDet);
    RUN_TEST(test_CheckWakeup_ReturnsBackendResult);

    RUN_TEST(test_GetControllerErrorState_BeforeInit_ReportsUninit);
    RUN_TEST(test_GetControllerErrorState_NullPointer_ReportsDet);
    RUN_TEST(test_GetControllerErrorState_DefaultsToActive);
    RUN_TEST(test_GetControllerRxErrorCounter_BeforeInit_ReportsUninit);
    RUN_TEST(test_GetControllerRxErrorCounter_NullPointer_ReportsDet);
    RUN_TEST(test_GetControllerTxErrorCounter_BeforeInit_ReportsUninit);
    RUN_TEST(test_GetControllerTxErrorCounter_NullPointer_ReportsDet);

    RUN_TEST(test_GetVersionInfo_FillsModuleIdentity);
    RUN_TEST(test_GetVersionInfo_NullPointer_ReportsDet);

    return UNITY_END();
}
