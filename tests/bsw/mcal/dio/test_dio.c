/**
 * @file test_dio.c
 * @brief Dio hardware-backend contract tests.
 * @req SWS_Dio
 *
 * The real src/Dio.c is linked against hw/mock/Dio_Hw.c. Every test exercises
 * the generic driver through the Dio_Hw.h contract, so the same suite can be
 * reused to validate any new chip backend (replace the mock with the chip
 * provider and drive its register model).
 */

#include "unity.h"

#include "Dio.h"
#include "Dio_Cfg.h"
#include "Dio_Hw_Mock.h"
#include "mock_det.h"

/* Test seam exposed by Dio.c when DIO_UNIT_TEST is defined. */
extern void Dio_TestReset(void);

static Dio_ConfigType testConfig;

void setUp(void)
{
    Dio_TestReset();
    Dio_Hw_MockReset();
    Det_Mock_Reset();
}

void tearDown(void)
{
}

static void Dio_InitDriver(void)
{
    Dio_Init(&testConfig);
}

static void AssertNoDet(void)
{
    TEST_ASSERT_EQUAL_UINT32(0U, Det_MockData.CallCount);
}

/* --- Init ---------------------------------------------------------------- */

/** @req SWS_Dio_00001 */
void test_Init_NullConfig_ReportsDetAndSkipsHwInit(void)
{
    Dio_Init(NULL_PTR);
    TEST_ASSERT_TRUE(Det_MockData.LastCallValid);
    TEST_ASSERT_EQUAL(DIO_MODULE_ID, Det_MockData.ModuleId);
    TEST_ASSERT_EQUAL(DIO_SID_INIT, Det_MockData.ApiId);
    TEST_ASSERT_EQUAL(DIO_E_PARAM_CONFIG, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(0U, Dio_Hw_MockGetInitCount());
}

/** @req SWS_Dio_00001 */
void test_Init_ValidConfig_InvokesBackendInitOnce(void)
{
    Dio_InitDriver();
    TEST_ASSERT_EQUAL_UINT32(1U, Dio_Hw_MockGetInitCount());
    AssertNoDet();
}

/* --- ReadChannel --------------------------------------------------------- */

/** @req SWS_Dio_00002 */
void test_ReadChannel_BeforeInit_ReportsUninit(void)
{
    (void)Dio_ReadChannel(DIO_CHANNEL_A0);
    TEST_ASSERT_TRUE(Det_MockData.LastCallValid);
    TEST_ASSERT_EQUAL(DIO_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Dio_00002 */
void test_ReadChannel_ReadsInputRegister(void)
{
    Dio_InitDriver();
    Dio_Hw_MockSetInputPort(DIO_PORT_A, 0x04U); /* pin 2 high */

    TEST_ASSERT_EQUAL(STD_HIGH, Dio_ReadChannel(DIO_CHANNEL_A2));
    TEST_ASSERT_EQUAL(STD_LOW, Dio_ReadChannel(DIO_CHANNEL_A1));
    AssertNoDet();
}

/** @req SWS_Dio_00002 */
void test_ReadChannel_PortB_IsAddressable(void)
{
    Dio_InitDriver();
    Dio_Hw_MockSetInputPort(DIO_PORT_B, 0x08U); /* pin 3 high */

    TEST_ASSERT_EQUAL(STD_HIGH, Dio_ReadChannel(DIO_CHANNEL_B3));
    AssertNoDet();
}

/** @req SWS_Dio_00002 */
void test_ReadChannel_PinOutOfRange_ReportsDet(void)
{
    Dio_InitDriver();
    (void)Dio_ReadChannel((Dio_ChannelType)(DIO_CHANNEL_A0 + DIO_NUM_CHANNELS_PER_PORT));
    TEST_ASSERT_EQUAL(DIO_E_PARAM_INVALID_CHANNEL_ID, Det_MockData.ErrorId);
}

/** @req SWS_Dio_00002 */
void test_ReadChannel_PortOutOfRange_ReportsDet(void)
{
    Dio_InitDriver();
    (void)Dio_ReadChannel((Dio_ChannelType)(DIO_NUM_PORTS << 8));
    TEST_ASSERT_EQUAL(DIO_E_PARAM_INVALID_CHANNEL_ID, Det_MockData.ErrorId);
}

/* --- WriteChannel -------------------------------------------------------- */

/** @req SWS_Dio_00003 */
void test_WriteChannel_BeforeInit_ReportsUninit(void)
{
    Dio_WriteChannel(DIO_CHANNEL_A0, STD_HIGH);
    TEST_ASSERT_EQUAL(DIO_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Dio_00003 */
void test_WriteChannel_DrivesOutputRegister(void)
{
    Dio_InitDriver();

    Dio_WriteChannel(DIO_CHANNEL_A3, STD_HIGH);
    TEST_ASSERT_EQUAL_UINT32(0x08U, Dio_Hw_MockGetOutputPort(DIO_PORT_A));

    Dio_WriteChannel(DIO_CHANNEL_A3, STD_LOW);
    TEST_ASSERT_EQUAL_UINT32(0x00U, Dio_Hw_MockGetOutputPort(DIO_PORT_A));

    Dio_WriteChannel(DIO_CHANNEL_B0, STD_HIGH);
    TEST_ASSERT_EQUAL_UINT32(0x01U, Dio_Hw_MockGetOutputPort(DIO_PORT_B));
    AssertNoDet();
}

/* --- Port APIs ----------------------------------------------------------- */

/** @req SWS_Dio_00004 */
void test_ReadPort_ReturnsInputRegister(void)
{
    Dio_InitDriver();
    Dio_Hw_MockSetInputPort(DIO_PORT_A, 0xA5U);

    TEST_ASSERT_EQUAL_UINT32(0xA5U, Dio_ReadPort(DIO_PORT_A));
    AssertNoDet();
}

/** @req SWS_Dio_00004 */
void test_ReadPort_UnroutedPort_ReportsDet(void)
{
    Dio_InitDriver();
    TEST_ASSERT_EQUAL_UINT32(0U, Dio_ReadPort((Dio_PortType)5U));
    TEST_ASSERT_EQUAL(DIO_E_PARAM_INVALID_PORT_ID, Det_MockData.ErrorId);
}

/** @req SWS_Dio_00005 */
void test_WritePort_WritesOutputRegister(void)
{
    Dio_InitDriver();
    Dio_WritePort(DIO_PORT_A, 0x5AU);
    TEST_ASSERT_EQUAL_UINT32(0x5AU, Dio_Hw_MockGetOutputPort(DIO_PORT_A));
    AssertNoDet();
}

/** @req SWS_Dio_00005 */
void test_WritePort_UnroutedPort_ReportsDet(void)
{
    Dio_InitDriver();
    Dio_WritePort((Dio_PortType)5U, 0xFFU);
    TEST_ASSERT_EQUAL(DIO_E_PARAM_INVALID_PORT_ID, Det_MockData.ErrorId);
}

/* --- Channel groups ------------------------------------------------------ */

/** @req SWS_Dio_00006 */
void test_ReadChannelGroup_ExtractsMaskedBits(void)
{
    Dio_ChannelGroupType group = { DIO_PORT_A, 2U, 0x3CU };
    Dio_InitDriver();
    Dio_Hw_MockSetInputPort(DIO_PORT_A, 0x3CU);

    TEST_ASSERT_EQUAL_UINT32(0x0FU, Dio_ReadChannelGroup(&group));
    AssertNoDet();
}

/** @req SWS_Dio_00006 */
void test_ReadChannelGroup_NullPointer_ReportsDet(void)
{
    Dio_InitDriver();
    (void)Dio_ReadChannelGroup(NULL_PTR);
    TEST_ASSERT_EQUAL(DIO_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/** @req SWS_Dio_00007 */
void test_WriteChannelGroup_PreservesUnrelatedBits(void)
{
    Dio_ChannelGroupType group = { DIO_PORT_A, 2U, 0x0CU };
    Dio_InitDriver();
    Dio_Hw_MockSetOutputPort(DIO_PORT_A, 0xF0U);

    Dio_WriteChannelGroup(&group, 0x02U);
    TEST_ASSERT_EQUAL_UINT32(0xF8U, Dio_Hw_MockGetOutputPort(DIO_PORT_A));
    AssertNoDet();
}

/** @req SWS_Dio_00007 */
void test_WriteChannelGroup_NullPointer_ReportsDet(void)
{
    Dio_InitDriver();
    Dio_WriteChannelGroup(NULL_PTR, 0x00U);
    TEST_ASSERT_EQUAL(DIO_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/* --- Masked write / flip ------------------------------------------------- */

/** @req SWS_Dio_00010 */
void test_MaskedWritePort_PreservesUnmaskedBits(void)
{
    Dio_InitDriver();
    Dio_Hw_MockSetOutputPort(DIO_PORT_A, 0xF0U);

    Dio_MaskedWritePort(DIO_PORT_A, 0x0AU, 0x0FU);
    TEST_ASSERT_EQUAL_UINT32(0xFAU, Dio_Hw_MockGetOutputPort(DIO_PORT_A));
    AssertNoDet();
}

/** @req SWS_Dio_00009 */
void test_FlipChannel_TogglesAndReturnsNewLevel(void)
{
    Dio_InitDriver();
    Dio_Hw_MockSetOutputPort(DIO_PORT_A, 0x08U);

    TEST_ASSERT_EQUAL(STD_LOW, Dio_FlipChannel(DIO_CHANNEL_A3));
    TEST_ASSERT_EQUAL_UINT32(0x00U, Dio_Hw_MockGetOutputPort(DIO_PORT_A));

    TEST_ASSERT_EQUAL(STD_HIGH, Dio_FlipChannel(DIO_CHANNEL_A3));
    TEST_ASSERT_EQUAL_UINT32(0x08U, Dio_Hw_MockGetOutputPort(DIO_PORT_A));
    AssertNoDet();
}

/** @req SWS_Dio_00009 */
void test_FlipChannel_BeforeInit_ReportsUninit(void)
{
    (void)Dio_FlipChannel(DIO_CHANNEL_A0);
    TEST_ASSERT_EQUAL(DIO_E_UNINIT, Det_MockData.ErrorId);
}

/* --- Version info -------------------------------------------------------- */

/** @req SWS_Dio_00008 */
void test_GetVersionInfo_FillsModuleIdentity(void)
{
    Std_VersionInfoType info;

    Dio_GetVersionInfo(&info);
    TEST_ASSERT_EQUAL_UINT16(DIO_VENDOR_ID, info.vendorID);
    TEST_ASSERT_EQUAL_UINT16(DIO_MODULE_ID, info.moduleID);
    TEST_ASSERT_EQUAL_UINT8(DIO_SW_MAJOR_VERSION, info.sw_major_version);
    TEST_ASSERT_EQUAL_UINT8(DIO_SW_MINOR_VERSION, info.sw_minor_version);
    TEST_ASSERT_EQUAL_UINT8(DIO_SW_PATCH_VERSION, info.sw_patch_version);
    AssertNoDet();
}

/** @req SWS_Dio_00008 */
void test_GetVersionInfo_NullPointer_ReportsDet(void)
{
    Dio_GetVersionInfo(NULL_PTR);
    TEST_ASSERT_EQUAL(DIO_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/* --- Runner -------------------------------------------------------------- */

int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_Init_NullConfig_ReportsDetAndSkipsHwInit);
    RUN_TEST(test_Init_ValidConfig_InvokesBackendInitOnce);

    RUN_TEST(test_ReadChannel_BeforeInit_ReportsUninit);
    RUN_TEST(test_ReadChannel_ReadsInputRegister);
    RUN_TEST(test_ReadChannel_PortB_IsAddressable);
    RUN_TEST(test_ReadChannel_PinOutOfRange_ReportsDet);
    RUN_TEST(test_ReadChannel_PortOutOfRange_ReportsDet);

    RUN_TEST(test_WriteChannel_BeforeInit_ReportsUninit);
    RUN_TEST(test_WriteChannel_DrivesOutputRegister);

    RUN_TEST(test_ReadPort_ReturnsInputRegister);
    RUN_TEST(test_ReadPort_UnroutedPort_ReportsDet);
    RUN_TEST(test_WritePort_WritesOutputRegister);
    RUN_TEST(test_WritePort_UnroutedPort_ReportsDet);

    RUN_TEST(test_ReadChannelGroup_ExtractsMaskedBits);
    RUN_TEST(test_ReadChannelGroup_NullPointer_ReportsDet);
    RUN_TEST(test_WriteChannelGroup_PreservesUnrelatedBits);
    RUN_TEST(test_WriteChannelGroup_NullPointer_ReportsDet);

    RUN_TEST(test_MaskedWritePort_PreservesUnmaskedBits);
    RUN_TEST(test_FlipChannel_TogglesAndReturnsNewLevel);
    RUN_TEST(test_FlipChannel_BeforeInit_ReportsUninit);

    RUN_TEST(test_GetVersionInfo_FillsModuleIdentity);
    RUN_TEST(test_GetVersionInfo_NullPointer_ReportsDet);

    return UNITY_END();
}
