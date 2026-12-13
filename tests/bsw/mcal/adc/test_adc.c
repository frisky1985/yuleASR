/**
 * @file test_adc.c
 * @brief Adc hardware-backend contract tests.
 * @req SWS_Adc
 *
 * The real src/Adc.c is linked against hw/mock/Adc_Hw.c. Every test drives the
 * generic driver through the Adc_Hw.h contract; a new chip provider can reuse
 * this suite by replacing the mock with its own register model.
 */

#include "unity.h"

#include "Adc.h"
#include "Adc_Cfg.h"
#include "Adc_Hw_Mock.h"
#include "mock_det.h"

/* Test seam exposed by Adc.c when ADC_UNIT_TEST is defined. */
extern void Adc_TestReset(void);

/* Strong override of the weak default in Adc.c so errors are observable. */
static uint32 AdcTestErrorCount;
static uint8 AdcTestLastErrorCode;

void Adc_ErrorNotification(Adc_GroupType Group, uint8 ErrorCode)
{
    (void)Group;
    AdcTestErrorCount++;
    AdcTestLastErrorCode = ErrorCode;
}

static uint32 AdcTestNotificationCount;

static void TestGroupNotification(void)
{
    AdcTestNotificationCount++;
}

static Adc_HWUnitConfigType testHwUnits[ADC_NUM_HW_UNITS];
static Adc_ChannelType grp0Channels[2] = { 0U, 1U };
static Adc_ChannelType grp1Channels[1] = { 2U };
static Adc_GroupConfigType testGroups[ADC_NUM_GROUPS];
static Adc_ConfigType testConfig;

static void BuildTestConfig(void)
{
    uint8 i;

    testHwUnits[0].HwUnitId = 0U;
    testHwUnits[0].BaseAddress = 0U;
    testHwUnits[0].ClockFrequency = ADC_CLOCK_FREQUENCY_HZ;
    testHwUnits[0].DefaultResolution = ADC_RESOLUTION_12BIT;

    testHwUnits[1].HwUnitId = 1U;
    testHwUnits[1].BaseAddress = 0U;
    testHwUnits[1].ClockFrequency = ADC_CLOCK_FREQUENCY_HZ;
    testHwUnits[1].DefaultResolution = ADC_RESOLUTION_12BIT;

    for (i = 0U; i < (uint8)ADC_NUM_GROUPS; i++) {
        testGroups[i].GroupId = i;
        testGroups[i].HwUnit = (i == 1U) ? 1U : 0U;
        testGroups[i].Channels = (i == 1U) ? grp1Channels : grp0Channels;
        testGroups[i].NumChannels = (i == 1U) ? 1U : 2U;
        testGroups[i].TriggerSource = (i == 1U) ? ADC_TRIGG_SRC_HW : ADC_TRIGG_SRC_SW;
        testGroups[i].ConversionMode = ADC_CONV_MODE_ONESHOT;
        testGroups[i].AccessMode = ADC_ACCESS_MODE_SINGLE;
        testGroups[i].BufferMode = ADC_STREAM_BUFFER_LINEAR;
        testGroups[i].NumSamples = 1U;
        testGroups[i].Resolution = ADC_RESOLUTION_12BIT;
        testGroups[i].GroupNotification = (i == 0U) ? TRUE : FALSE;
        testGroups[i].NotificationFn = (i == 0U) ? TestGroupNotification : NULL_PTR;
    }

    testConfig.HwUnits = testHwUnits;
    testConfig.NumHwUnits = (uint8)ADC_NUM_HW_UNITS;
    testConfig.Groups = testGroups;
    testConfig.NumGroups = (uint8)ADC_NUM_GROUPS;
    testConfig.Channels = NULL_PTR;
    testConfig.NumChannels = 0U;
    testConfig.DevErrorDetect = TRUE;
    testConfig.VersionInfoApi = TRUE;
    testConfig.DeInitApi = TRUE;
    testConfig.PowerStateSupported = FALSE;
}

void setUp(void)
{
    Adc_TestReset();
    Adc_Hw_MockReset();
    Det_Mock_Reset();

    AdcTestErrorCount = 0U;
    AdcTestLastErrorCode = 0U;
    AdcTestNotificationCount = 0U;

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

/** @req SWS_Adc_00001 */
void test_Init_NullConfig_ReportsDet(void)
{
    Adc_Init(NULL_PTR);
    TEST_ASSERT_EQUAL(ADC_E_PARAM_CONFIG, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(0U, Adc_Hw_MockGetInitCount());
}

/** @req SWS_Adc_00001 */
void test_Init_ConfiguresAvailableHwUnitsOnly(void)
{
    Adc_Hw_MockSetHwUnitAvailable(1U, FALSE);

    Adc_Init(&testConfig);

    TEST_ASSERT_EQUAL_UINT32(1U, Adc_Hw_MockGetInitCount());
    TEST_ASSERT_TRUE(Adc_Hw_MockIsHwUnitConfigured(0U));
    TEST_ASSERT_FALSE(Adc_Hw_MockIsHwUnitConfigured(1U));
    TEST_ASSERT_EQUAL_UINT32(1U, Adc_Hw_MockGetHwUnitInitCount(0U));
    TEST_ASSERT_EQUAL_UINT32(0U, Adc_Hw_MockGetHwUnitInitCount(1U));
    TEST_ASSERT_EQUAL(ADC_IDLE, Adc_GetGroupStatus(0U));
    AssertNoDet();
}

/** @req SWS_Adc_00001 */
void test_Init_AlreadyInitialized_ReportsDet(void)
{
    Adc_Init(&testConfig);
    Adc_Init(&testConfig);

    TEST_ASSERT_EQUAL(ADC_E_ALREADY_INITIALIZED, Det_MockData.ErrorId);
}

/* --- DeInit -------------------------------------------------------------- */

/** @req SWS_Adc_00002 */
void test_DeInit_BeforeInit_ReportsUninit(void)
{
    Adc_DeInit();
    TEST_ASSERT_EQUAL(ADC_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00002 */
void test_DeInit_DisablesHwUnits(void)
{
    Adc_Init(&testConfig);

    Adc_DeInit();

    TEST_ASSERT_FALSE(Adc_Hw_MockIsHwUnitConfigured(0U));
    TEST_ASSERT_FALSE(Adc_Hw_MockIsHwUnitConfigured(1U));
    AssertNoDet();
}

/* --- StartGroupConversion ------------------------------------------------ */

/** @req SWS_Adc_00003 */
void test_StartGroupConversion_BeforeInit_ReportsUninit(void)
{
    Adc_StartGroupConversion(0U);
    TEST_ASSERT_EQUAL(ADC_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00003 */
void test_StartGroupConversion_InvalidGroup_ReportsDet(void)
{
    Adc_Init(&testConfig);

    Adc_StartGroupConversion((Adc_GroupType)ADC_NUM_GROUPS);

    TEST_ASSERT_EQUAL(ADC_E_PARAM_GROUP, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00003 */
void test_StartGroupConversion_HwUnitUnavailable_ReportsConfig(void)
{
    Adc_Hw_MockSetHwUnitAvailable(0U, FALSE);
    Adc_Init(&testConfig);

    Adc_StartGroupConversion(0U);

    TEST_ASSERT_EQUAL(ADC_E_PARAM_CONFIG, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00003 */
void test_StartGroupConversion_StoresResultsAndNotifies(void)
{
    Adc_ValueGroupType buffer[2] = { 0U, 0U };

    Adc_Hw_MockSetResult(0U, 0U, 0x0321U);
    Adc_Hw_MockSetResult(0U, 1U, 0x0456U);
    Adc_Init(&testConfig);

    Adc_StartGroupConversion(0U);

    TEST_ASSERT_EQUAL(ADC_STREAM_COMPLETED, Adc_GetGroupStatus(0U));
    TEST_ASSERT_EQUAL_UINT32(2U, Adc_Hw_MockGetStartCount(0U));
    TEST_ASSERT_EQUAL_UINT8(1U, Adc_Hw_MockGetLastChannel(0U));
    TEST_ASSERT_EQUAL_UINT32(1U, AdcTestNotificationCount);

    TEST_ASSERT_EQUAL(E_OK, Adc_ReadGroup(0U, buffer));
    TEST_ASSERT_EQUAL_HEX16(0x0321U, buffer[0]);
    TEST_ASSERT_EQUAL_HEX16(0x0456U, buffer[1]);
    AssertNoDet();
}

/** @req SWS_Adc_00003 */
void test_StartGroupConversion_ChannelUnavailable_ReportsChannel(void)
{
    Adc_Hw_MockSetChannelAvailable(0U, 1U, FALSE);
    Adc_Init(&testConfig);

    Adc_StartGroupConversion(0U);

    TEST_ASSERT_EQUAL(ADC_E_PARAM_CHANNEL, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL(ADC_IDLE, Adc_GetGroupStatus(0U));
}

/** @req SWS_Adc_00003 */
void test_StartGroupConversion_Timeout_StopsWithError(void)
{
    Adc_Hw_MockSetConversionComplete(0U, FALSE);
    Adc_Init(&testConfig);

    Adc_StartGroupConversion(0U);

    TEST_ASSERT_EQUAL(ADC_IDLE, Adc_GetGroupStatus(0U));
    TEST_ASSERT_EQUAL_UINT32(1U, AdcTestErrorCount);
    TEST_ASSERT_EQUAL_HEX8(0x02U, AdcTestLastErrorCode);
}

/** @req SWS_Adc_00003 */
void test_StartGroupConversion_OutOfRangeValue_ReportsDiagnostic(void)
{
    Adc_ValueGroupType buffer[2] = { 0U, 0U };

    Adc_Hw_MockSetResult(0U, 0U, 0x000U);
    Adc_Init(&testConfig);

    Adc_StartGroupConversion(0U);

    /* The value is still stored, but the plausibility check raised 0x04. */
    TEST_ASSERT_EQUAL_UINT32(1U, AdcTestErrorCount);
    TEST_ASSERT_EQUAL_HEX8(0x04U, AdcTestLastErrorCode);
    TEST_ASSERT_EQUAL(E_OK, Adc_ReadGroup(0U, buffer));
    TEST_ASSERT_EQUAL_HEX16(0x0000U, buffer[0]);
}

/* --- StopGroupConversion ------------------------------------------------- */

/** @req SWS_Adc_00004 */
void test_StopGroupConversion_BeforeInit_ReportsUninit(void)
{
    Adc_StopGroupConversion(0U);
    TEST_ASSERT_EQUAL(ADC_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00004 */
void test_StopGroupConversion_InvalidGroup_ReportsDet(void)
{
    Adc_Init(&testConfig);

    Adc_StopGroupConversion((Adc_GroupType)ADC_NUM_GROUPS);

    TEST_ASSERT_EQUAL(ADC_E_PARAM_GROUP, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00004 */
void test_StopGroupConversion_IdleGroup_IsNoOp(void)
{
    Adc_Init(&testConfig);

    Adc_StopGroupConversion(0U);

    TEST_ASSERT_EQUAL(ADC_IDLE, Adc_GetGroupStatus(0U));
    AssertNoDet();
}

/* --- ReadGroup ----------------------------------------------------------- */

/** @req SWS_Adc_00005 */
void test_ReadGroup_BeforeInit_ReportsUninit(void)
{
    Adc_ValueGroupType buffer[2] = { 0U, 0U };

    TEST_ASSERT_EQUAL(E_NOT_OK, Adc_ReadGroup(0U, buffer));
    TEST_ASSERT_EQUAL(ADC_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00005 */
void test_ReadGroup_InvalidGroup_ReportsDet(void)
{
    Adc_ValueGroupType buffer[2] = { 0U, 0U };

    Adc_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Adc_ReadGroup((Adc_GroupType)ADC_NUM_GROUPS, buffer));
    TEST_ASSERT_EQUAL(ADC_E_PARAM_GROUP, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00005 */
void test_ReadGroup_NullPointer_ReportsDet(void)
{
    Adc_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Adc_ReadGroup(0U, NULL_PTR));
    TEST_ASSERT_EQUAL(ADC_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/* --- Hardware trigger ---------------------------------------------------- */

/** @req SWS_Adc_00006 */
void test_EnableHardwareTrigger_BeforeInit_ReportsUninit(void)
{
    Adc_EnableHardwareTrigger(1U);
    TEST_ASSERT_EQUAL(ADC_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00006 */
void test_EnableHardwareTrigger_InvalidGroup_ReportsDet(void)
{
    Adc_Init(&testConfig);

    Adc_EnableHardwareTrigger((Adc_GroupType)ADC_NUM_GROUPS);

    TEST_ASSERT_EQUAL(ADC_E_PARAM_GROUP, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00006 */
void test_EnableHardwareTrigger_SwGroup_DoesNotTouchHw(void)
{
    Adc_Init(&testConfig);

    Adc_EnableHardwareTrigger(0U);

    TEST_ASSERT_FALSE(Adc_Hw_MockIsHardwareTriggerEnabled(0U));
    AssertNoDet();
}

/** @req SWS_Adc_00006 */
void test_EnableDisableHardwareTrigger_TogglesHwUnit(void)
{
    Adc_Init(&testConfig);

    Adc_EnableHardwareTrigger(1U);
    TEST_ASSERT_TRUE(Adc_Hw_MockIsHardwareTriggerEnabled(1U));

    Adc_DisableHardwareTrigger(1U);
    TEST_ASSERT_FALSE(Adc_Hw_MockIsHardwareTriggerEnabled(1U));
    AssertNoDet();
}

/* --- Group notification -------------------------------------------------- */

/** @req SWS_Adc_00008 */
void test_EnableGroupNotification_BeforeInit_ReportsUninit(void)
{
    Adc_EnableGroupNotification(0U);
    TEST_ASSERT_EQUAL(ADC_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00008 */
void test_EnableGroupNotification_InvalidGroup_ReportsDet(void)
{
    Adc_Init(&testConfig);

    Adc_EnableGroupNotification((Adc_GroupType)ADC_NUM_GROUPS);

    TEST_ASSERT_EQUAL(ADC_E_PARAM_GROUP, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00008 */
void test_EnableDisableGroupNotification_TogglesHwUnit(void)
{
    Adc_Init(&testConfig);

    Adc_EnableGroupNotification(0U);
    TEST_ASSERT_TRUE(Adc_Hw_MockIsNotificationEnabled(0U));

    Adc_DisableGroupNotification(0U);
    TEST_ASSERT_FALSE(Adc_Hw_MockIsNotificationEnabled(0U));
    AssertNoDet();
}

/* --- GetGroupStatus ------------------------------------------------------ */

/** @req SWS_Adc_00010 */
void test_GetGroupStatus_BeforeInit_ReportsUninit(void)
{
    TEST_ASSERT_EQUAL(ADC_IDLE, Adc_GetGroupStatus(0U));
    TEST_ASSERT_EQUAL(ADC_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00010 */
void test_GetGroupStatus_InvalidGroup_ReportsDet(void)
{
    Adc_Init(&testConfig);

    TEST_ASSERT_EQUAL(ADC_IDLE, Adc_GetGroupStatus((Adc_GroupType)ADC_NUM_GROUPS));
    TEST_ASSERT_EQUAL(ADC_E_PARAM_GROUP, Det_MockData.ErrorId);
}

/* --- GetVersionInfo ------------------------------------------------------ */

/** @req SWS_Adc_00011 */
void test_GetVersionInfo_FillsModuleIdentity(void)
{
    Std_VersionInfoType info;

    Adc_GetVersionInfo(&info);

    TEST_ASSERT_EQUAL_UINT16(ADC_VENDOR_ID, info.vendorID);
    TEST_ASSERT_EQUAL_UINT16(ADC_MODULE_ID, info.moduleID);
    TEST_ASSERT_EQUAL_UINT8(ADC_SW_MAJOR_VERSION, info.sw_major_version);
    TEST_ASSERT_EQUAL_UINT8(ADC_SW_MINOR_VERSION, info.sw_minor_version);
    TEST_ASSERT_EQUAL_UINT8(ADC_SW_PATCH_VERSION, info.sw_patch_version);
    AssertNoDet();
}

/** @req SWS_Adc_00011 */
void test_GetVersionInfo_NullPointer_ReportsDet(void)
{
    Adc_GetVersionInfo(NULL_PTR);
    TEST_ASSERT_EQUAL(ADC_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/* --- GetStreamLastPointer ------------------------------------------------ */

/** @req SWS_Adc_00012 */
void test_GetStreamLastPointer_BeforeInit_ReportsUninit(void)
{
    Adc_ValueGroupType* ptr = NULL_PTR;

    TEST_ASSERT_EQUAL_UINT8(0U, Adc_GetStreamLastPointer(0U, &ptr));
    TEST_ASSERT_EQUAL(ADC_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00012 */
void test_GetStreamLastPointer_InvalidGroup_ReportsDet(void)
{
    Adc_ValueGroupType* ptr = NULL_PTR;

    Adc_Init(&testConfig);

    TEST_ASSERT_EQUAL_UINT8(0U, Adc_GetStreamLastPointer((Adc_GroupType)ADC_NUM_GROUPS, &ptr));
    TEST_ASSERT_EQUAL(ADC_E_PARAM_GROUP, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00012 */
void test_GetStreamLastPointer_NullPointer_ReportsDet(void)
{
    Adc_Init(&testConfig);

    TEST_ASSERT_EQUAL_UINT8(0U, Adc_GetStreamLastPointer(0U, NULL_PTR));
    TEST_ASSERT_EQUAL(ADC_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00012 */
void test_GetStreamLastPointer_ReturnsConvertedSamples(void)
{
    Adc_ValueGroupType* ptr = NULL_PTR;

    Adc_Hw_MockSetResult(0U, 0U, 0x0123U);
    Adc_Hw_MockSetResult(0U, 1U, 0x0456U);
    Adc_Init(&testConfig);
    Adc_StartGroupConversion(0U);

    TEST_ASSERT_EQUAL_UINT8(2U, Adc_GetStreamLastPointer(0U, &ptr));
    TEST_ASSERT_NOT_NULL(ptr);
    TEST_ASSERT_EQUAL_HEX16(0x0123U, ptr[0]);
    TEST_ASSERT_EQUAL_HEX16(0x0456U, ptr[1]);
    AssertNoDet();
}

/* --- SetupResultBuffer --------------------------------------------------- */

/** @req SWS_Adc_00013 */
void test_SetupResultBuffer_BeforeInit_ReportsUninit(void)
{
    Adc_ValueGroupType buffer[2];

    TEST_ASSERT_EQUAL(E_NOT_OK, Adc_SetupResultBuffer(0U, buffer));
    TEST_ASSERT_EQUAL(ADC_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00013 */
void test_SetupResultBuffer_InvalidGroup_ReportsDet(void)
{
    Adc_ValueGroupType buffer[2];

    Adc_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Adc_SetupResultBuffer((Adc_GroupType)ADC_NUM_GROUPS, buffer));
    TEST_ASSERT_EQUAL(ADC_E_PARAM_GROUP, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00013 */
void test_SetupResultBuffer_NullPointer_ReportsDet(void)
{
    Adc_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Adc_SetupResultBuffer(0U, NULL_PTR));
    TEST_ASSERT_EQUAL(ADC_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00013 */
void test_SetupResultBuffer_ValidBuffer_ReturnsOk(void)
{
    Adc_ValueGroupType buffer[2];

    Adc_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_OK, Adc_SetupResultBuffer(0U, buffer));
    AssertNoDet();
}

/* --- SelfGroupCheck ------------------------------------------------------ */

/** @req SWS_Adc_00018 */
void test_SelfGroupCheck_BeforeInit_ReportsUninit(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, Adc_SelfGroupCheck(0U));
    TEST_ASSERT_EQUAL(ADC_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00018 */
void test_SelfGroupCheck_InvalidGroup_ReportsDet(void)
{
    Adc_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Adc_SelfGroupCheck((Adc_GroupType)ADC_NUM_GROUPS));
    TEST_ASSERT_EQUAL(ADC_E_PARAM_GROUP, Det_MockData.ErrorId);
}

/** @req SWS_Adc_00018 */
void test_SelfGroupCheck_CalibrationFailed_ReportsError(void)
{
    Adc_Hw_MockSetCalibrationFailed(0U, TRUE);
    Adc_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Adc_SelfGroupCheck(0U));
    TEST_ASSERT_EQUAL_UINT32(1U, AdcTestErrorCount);
    TEST_ASSERT_EQUAL_HEX8(0x01U, AdcTestLastErrorCode);
}

/** @req SWS_Adc_00018 */
void test_SelfGroupCheck_ValidValue_ReturnsOk(void)
{
    Adc_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_OK, Adc_SelfGroupCheck(0U));
    TEST_ASSERT_EQUAL_UINT32(0U, AdcTestErrorCount);
}

/** @req SWS_Adc_00018 */
void test_SelfGroupCheck_OutOfRangeValue_ReportsBistFailure(void)
{
    Adc_Hw_MockSetResult(0U, 0U, 0xFFFU);
    Adc_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Adc_SelfGroupCheck(0U));
    TEST_ASSERT_EQUAL_HEX8(0x08U, AdcTestLastErrorCode);
}

/** @req SWS_Adc_00018 */
void test_SelfGroupCheck_Timeout_ReportsTimeout(void)
{
    Adc_Hw_MockSetConversionComplete(0U, FALSE);
    Adc_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Adc_SelfGroupCheck(0U));
    TEST_ASSERT_EQUAL_HEX8(0x02U, AdcTestLastErrorCode);
}

/* --- Runner -------------------------------------------------------------- */

int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_Init_NullConfig_ReportsDet);
    RUN_TEST(test_Init_ConfiguresAvailableHwUnitsOnly);
    RUN_TEST(test_Init_AlreadyInitialized_ReportsDet);

    RUN_TEST(test_DeInit_BeforeInit_ReportsUninit);
    RUN_TEST(test_DeInit_DisablesHwUnits);

    RUN_TEST(test_StartGroupConversion_BeforeInit_ReportsUninit);
    RUN_TEST(test_StartGroupConversion_InvalidGroup_ReportsDet);
    RUN_TEST(test_StartGroupConversion_HwUnitUnavailable_ReportsConfig);
    RUN_TEST(test_StartGroupConversion_StoresResultsAndNotifies);
    RUN_TEST(test_StartGroupConversion_ChannelUnavailable_ReportsChannel);
    RUN_TEST(test_StartGroupConversion_Timeout_StopsWithError);
    RUN_TEST(test_StartGroupConversion_OutOfRangeValue_ReportsDiagnostic);

    RUN_TEST(test_StopGroupConversion_BeforeInit_ReportsUninit);
    RUN_TEST(test_StopGroupConversion_InvalidGroup_ReportsDet);
    RUN_TEST(test_StopGroupConversion_IdleGroup_IsNoOp);

    RUN_TEST(test_ReadGroup_BeforeInit_ReportsUninit);
    RUN_TEST(test_ReadGroup_InvalidGroup_ReportsDet);
    RUN_TEST(test_ReadGroup_NullPointer_ReportsDet);

    RUN_TEST(test_EnableHardwareTrigger_BeforeInit_ReportsUninit);
    RUN_TEST(test_EnableHardwareTrigger_InvalidGroup_ReportsDet);
    RUN_TEST(test_EnableHardwareTrigger_SwGroup_DoesNotTouchHw);
    RUN_TEST(test_EnableDisableHardwareTrigger_TogglesHwUnit);

    RUN_TEST(test_EnableGroupNotification_BeforeInit_ReportsUninit);
    RUN_TEST(test_EnableGroupNotification_InvalidGroup_ReportsDet);
    RUN_TEST(test_EnableDisableGroupNotification_TogglesHwUnit);

    RUN_TEST(test_GetGroupStatus_BeforeInit_ReportsUninit);
    RUN_TEST(test_GetGroupStatus_InvalidGroup_ReportsDet);

    RUN_TEST(test_GetVersionInfo_FillsModuleIdentity);
    RUN_TEST(test_GetVersionInfo_NullPointer_ReportsDet);

    RUN_TEST(test_GetStreamLastPointer_BeforeInit_ReportsUninit);
    RUN_TEST(test_GetStreamLastPointer_InvalidGroup_ReportsDet);
    RUN_TEST(test_GetStreamLastPointer_NullPointer_ReportsDet);
    RUN_TEST(test_GetStreamLastPointer_ReturnsConvertedSamples);

    RUN_TEST(test_SetupResultBuffer_BeforeInit_ReportsUninit);
    RUN_TEST(test_SetupResultBuffer_InvalidGroup_ReportsDet);
    RUN_TEST(test_SetupResultBuffer_NullPointer_ReportsDet);
    RUN_TEST(test_SetupResultBuffer_ValidBuffer_ReturnsOk);

    RUN_TEST(test_SelfGroupCheck_BeforeInit_ReportsUninit);
    RUN_TEST(test_SelfGroupCheck_InvalidGroup_ReportsDet);
    RUN_TEST(test_SelfGroupCheck_CalibrationFailed_ReportsError);
    RUN_TEST(test_SelfGroupCheck_ValidValue_ReturnsOk);
    RUN_TEST(test_SelfGroupCheck_OutOfRangeValue_ReportsBistFailure);
    RUN_TEST(test_SelfGroupCheck_Timeout_ReportsTimeout);

    return UNITY_END();
}
