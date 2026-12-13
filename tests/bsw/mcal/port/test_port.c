/**
 * @file test_port.c
 * @brief Port hardware-backend contract tests.
 * @req SWS_Port
 *
 * The real src/Port.c is linked against hw/mock/Port_Hw.c. Every test drives
 * the generic driver through the Port_Hw.h contract; a new chip provider can
 * reuse this suite by replacing the mock with its own register model.
 */

#include "unity.h"

#include "Port.h"
#include "Port_Cfg.h"
#include "Port_Hw_Mock.h"
#include "mock_det.h"

/* Test seam exposed by Port.c when PORT_UNIT_TEST is defined. */
extern void Port_TestReset(void);

static Port_PinConfigType testPins[6];
static Port_ConfigType testConfig;

static void BuildTestConfig(void)
{
    /* pin 3: GPIO output, initial high, fully changeable */
    testPins[0].Pin = PORT_A_PIN_3;
    testPins[0].Direction = PORT_PIN_OUT;
    testPins[0].Mode = PORT_PIN_MODE_GPIO;
    testPins[0].DirectionChangeable = TRUE;
    testPins[0].ModeChangeable = TRUE;
    testPins[0].InitialLevel = PORT_PIN_LEVEL_HIGH;
    testPins[0].PullUpEnable = FALSE;
    testPins[0].PullDownEnable = FALSE;

    /* pin 4: GPIO input with pull-up, direction changeable, mode fixed */
    testPins[1].Pin = PORT_A_PIN_4;
    testPins[1].Direction = PORT_PIN_IN;
    testPins[1].Mode = PORT_PIN_MODE_GPIO;
    testPins[1].DirectionChangeable = TRUE;
    testPins[1].ModeChangeable = FALSE;
    testPins[1].InitialLevel = PORT_PIN_LEVEL_LOW;
    testPins[1].PullUpEnable = TRUE;
    testPins[1].PullDownEnable = FALSE;

    /* pin 5: UART with pull-down, direction fixed, mode changeable */
    testPins[2].Pin = PORT_A_PIN_5;
    testPins[2].Direction = PORT_PIN_IN;
    testPins[2].Mode = PORT_PIN_MODE_UART;
    testPins[2].DirectionChangeable = FALSE;
    testPins[2].ModeChangeable = TRUE;
    testPins[2].InitialLevel = PORT_PIN_LEVEL_LOW;
    testPins[2].PullUpEnable = FALSE;
    testPins[2].PullDownEnable = TRUE;

    /* pin 6: CAN, direction and mode fixed */
    testPins[3].Pin = PORT_A_PIN_6;
    testPins[3].Direction = PORT_PIN_IN;
    testPins[3].Mode = PORT_PIN_MODE_CAN;
    testPins[3].DirectionChangeable = FALSE;
    testPins[3].ModeChangeable = FALSE;
    testPins[3].InitialLevel = PORT_PIN_LEVEL_LOW;
    testPins[3].PullUpEnable = FALSE;
    testPins[3].PullDownEnable = FALSE;

    /* pin 7: GPIO output, initial low, direction fixed */
    testPins[4].Pin = PORT_A_PIN_7;
    testPins[4].Direction = PORT_PIN_OUT;
    testPins[4].Mode = PORT_PIN_MODE_GPIO;
    testPins[4].DirectionChangeable = FALSE;
    testPins[4].ModeChangeable = FALSE;
    testPins[4].InitialLevel = PORT_PIN_LEVEL_LOW;
    testPins[4].PullUpEnable = FALSE;
    testPins[4].PullDownEnable = FALSE;

    /* port B pin 0: proves the second port is addressable */
    testPins[5].Pin = PORT_B_PIN_0;
    testPins[5].Direction = PORT_PIN_IN;
    testPins[5].Mode = PORT_PIN_MODE_GPIO;
    testPins[5].DirectionChangeable = TRUE;
    testPins[5].ModeChangeable = TRUE;
    testPins[5].InitialLevel = PORT_PIN_LEVEL_LOW;
    testPins[5].PullUpEnable = FALSE;
    testPins[5].PullDownEnable = FALSE;

    testConfig.NumPins = 6U;
    testConfig.PinConfigs = testPins;
}

void setUp(void)
{
    Port_TestReset();
    Port_Hw_MockReset();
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

/** @req SWS_Port_00001 */
void test_Init_NullConfig_ReportsDetAndSkipsHwInit(void)
{
    Port_Init(NULL_PTR);
    TEST_ASSERT_EQUAL(PORT_E_PARAM_CONFIG, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(0U, Port_Hw_MockGetInitCount());
}

/** @req SWS_Port_00001 */
void test_Init_ConfiguresMuxPadDirectionAndLevel(void)
{
    Port_Init(&testConfig);

    TEST_ASSERT_EQUAL_UINT32(1U, Port_Hw_MockGetInitCount());

    /* GPIO output high */
    TEST_ASSERT_EQUAL(PORT_PIN_MODE_GPIO, Port_Hw_MockGetMode(PORT_A_PIN_3));
    TEST_ASSERT_EQUAL(PORT_PIN_OUT, Port_Hw_MockGetDirection(PORT_A_PIN_3));
    TEST_ASSERT_EQUAL(PORT_PIN_LEVEL_HIGH, Port_Hw_MockGetOutputLevel(PORT_A_PIN_3));

    /* GPIO input with pull-up */
    TEST_ASSERT_EQUAL(PORT_PIN_IN, Port_Hw_MockGetDirection(PORT_A_PIN_4));
    TEST_ASSERT_TRUE(Port_Hw_MockIsPullUp(PORT_A_PIN_4));
    TEST_ASSERT_FALSE(Port_Hw_MockIsPullDown(PORT_A_PIN_4));

    /* Alternate function pins keep their mode and pad settings */
    TEST_ASSERT_EQUAL(PORT_PIN_MODE_UART, Port_Hw_MockGetMode(PORT_A_PIN_5));
    TEST_ASSERT_TRUE(Port_Hw_MockIsPullDown(PORT_A_PIN_5));
    TEST_ASSERT_EQUAL(PORT_PIN_MODE_CAN, Port_Hw_MockGetMode(PORT_A_PIN_6));

    /* Second port */
    TEST_ASSERT_EQUAL(PORT_PIN_MODE_GPIO, Port_Hw_MockGetMode(PORT_B_PIN_0));

    AssertNoDet();
}

/** @req SWS_Port_00001 */
void test_Init_SecondCall_ReportsAlreadyInitialized(void)
{
    Port_Init(&testConfig);
    Port_Init(&testConfig);
    TEST_ASSERT_EQUAL(PORT_E_ALREADY_INITIALIZED, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(1U, Port_Hw_MockGetInitCount());
}

/** @req SWS_Port_00001 */
void test_Init_UnroutedPin_ReportsDetAndContinues(void)
{
    Port_PinConfigType pin;
    Port_ConfigType config;

    pin = testPins[0];
    pin.Pin = (Port_PinType)(PORT_F << 8); /* port F is not routed on S32K312 */
    config.NumPins = 1U;
    config.PinConfigs = &pin;

    Port_Init(&config);
    TEST_ASSERT_EQUAL(PORT_E_PARAM_PIN, Det_MockData.ErrorId);
}

/* --- DeInit -------------------------------------------------------------- */

/** @req SWS_Port_00002 */
void test_DeInit_BeforeInit_ReportsUninit(void)
{
    Port_DeInit();
    TEST_ASSERT_EQUAL(PORT_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Port_00002 */
void test_DeInit_ReturnsDriverToUninitializedState(void)
{
    Port_Init(&testConfig);
    Port_DeInit();
    Det_Mock_Reset();

    Port_SetPinDirection(PORT_A_PIN_3, PORT_PIN_IN);
    TEST_ASSERT_EQUAL(PORT_E_UNINIT, Det_MockData.ErrorId);
}

/* --- SetPinDirection ----------------------------------------------------- */

/** @req SWS_Port_00003 */
void test_SetPinDirection_BeforeInit_ReportsUninit(void)
{
    Port_SetPinDirection(PORT_A_PIN_3, PORT_PIN_IN);
    TEST_ASSERT_EQUAL(PORT_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Port_00003 */
void test_SetPinDirection_ChangeablePin_UpdatesBackend(void)
{
    Port_Init(&testConfig);

    Port_SetPinDirection(PORT_A_PIN_3, PORT_PIN_IN);
    TEST_ASSERT_EQUAL(PORT_PIN_IN, Port_Hw_MockGetDirection(PORT_A_PIN_3));

    Port_SetPinDirection(PORT_B_PIN_0, PORT_PIN_OUT);
    TEST_ASSERT_EQUAL(PORT_PIN_OUT, Port_Hw_MockGetDirection(PORT_B_PIN_0));

    AssertNoDet();
}

/** @req SWS_Port_00003 */
void test_SetPinDirection_FixedPin_ReportsUnchangeable(void)
{
    Port_Init(&testConfig);
    Port_SetPinDirection(PORT_A_PIN_7, PORT_PIN_IN);
    TEST_ASSERT_EQUAL(PORT_E_DIRECTION_UNCHANGEABLE, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL(PORT_PIN_OUT, Port_Hw_MockGetDirection(PORT_A_PIN_7));
}

/** @req SWS_Port_00003 */
void test_SetPinDirection_OutOfRange_ReportsDet(void)
{
    Port_Init(&testConfig);
    Port_SetPinDirection((Port_PinType)(PORT_NUM_PORTS << 8), PORT_PIN_OUT);
    TEST_ASSERT_EQUAL(PORT_E_PARAM_PIN, Det_MockData.ErrorId);
}

/* --- RefreshPortDirection ------------------------------------------------ */

/** @req SWS_Port_00004 */
void test_RefreshPortDirection_BeforeInit_ReportsUninit(void)
{
    Port_RefreshPortDirection();
    TEST_ASSERT_EQUAL(PORT_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Port_00004 */
void test_RefreshPortDirection_RestoresConfiguredDirections(void)
{
    Port_Init(&testConfig);

    Port_SetPinDirection(PORT_A_PIN_3, PORT_PIN_IN);
    TEST_ASSERT_EQUAL(PORT_PIN_IN, Port_Hw_MockGetDirection(PORT_A_PIN_3));

    Port_RefreshPortDirection();
    TEST_ASSERT_EQUAL(PORT_PIN_OUT, Port_Hw_MockGetDirection(PORT_A_PIN_3));
    TEST_ASSERT_EQUAL(PORT_PIN_IN, Port_Hw_MockGetDirection(PORT_A_PIN_4));
    AssertNoDet();
}

/* --- SetPinMode ---------------------------------------------------------- */

/** @req SWS_Port_00006 */
void test_SetPinMode_BeforeInit_ReportsUninit(void)
{
    Port_SetPinMode(PORT_A_PIN_5, PORT_PIN_MODE_SPI);
    TEST_ASSERT_EQUAL(PORT_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Port_00006 */
void test_SetPinMode_ChangeablePin_UpdatesMux(void)
{
    Port_Init(&testConfig);

    Port_SetPinMode(PORT_A_PIN_5, PORT_PIN_MODE_SPI);
    TEST_ASSERT_EQUAL(PORT_PIN_MODE_SPI, Port_Hw_MockGetMode(PORT_A_PIN_5));
    AssertNoDet();
}

/** @req SWS_Port_00006 */
void test_SetPinMode_FixedPin_ReportsUnchangeable(void)
{
    Port_Init(&testConfig);
    Port_SetPinMode(PORT_A_PIN_4, PORT_PIN_MODE_CAN);
    TEST_ASSERT_EQUAL(PORT_E_MODE_UNCHANGEABLE, Det_MockData.ErrorId);
}

/** @req SWS_Port_00006 */
void test_SetPinMode_InvalidMode_ReportsDet(void)
{
    Port_Init(&testConfig);
    Port_SetPinMode(PORT_A_PIN_5, (Port_PinModeType)(PORT_PIN_MODE_DISABLED + 1U));
    TEST_ASSERT_EQUAL(PORT_E_PARAM_INVALID_MODE, Det_MockData.ErrorId);
}

/* --- Version info -------------------------------------------------------- */

/** @req SWS_Port_00005 */
void test_GetVersionInfo_FillsModuleIdentity(void)
{
    Std_VersionInfoType info;

    Port_GetVersionInfo(&info);
    TEST_ASSERT_EQUAL_UINT16(PORT_VENDOR_ID, info.vendorID);
    TEST_ASSERT_EQUAL_UINT16(PORT_MODULE_ID, info.moduleID);
    TEST_ASSERT_EQUAL_UINT8(PORT_SW_MAJOR_VERSION, info.sw_major_version);
    TEST_ASSERT_EQUAL_UINT8(PORT_SW_MINOR_VERSION, info.sw_minor_version);
    TEST_ASSERT_EQUAL_UINT8(PORT_SW_PATCH_VERSION, info.sw_patch_version);
    AssertNoDet();
}

/** @req SWS_Port_00005 */
void test_GetVersionInfo_NullPointer_ReportsDet(void)
{
    Port_GetVersionInfo(NULL_PTR);
    TEST_ASSERT_EQUAL(PORT_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/* --- Runner -------------------------------------------------------------- */

int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_Init_NullConfig_ReportsDetAndSkipsHwInit);
    RUN_TEST(test_Init_ConfiguresMuxPadDirectionAndLevel);
    RUN_TEST(test_Init_SecondCall_ReportsAlreadyInitialized);
    RUN_TEST(test_Init_UnroutedPin_ReportsDetAndContinues);

    RUN_TEST(test_DeInit_BeforeInit_ReportsUninit);
    RUN_TEST(test_DeInit_ReturnsDriverToUninitializedState);

    RUN_TEST(test_SetPinDirection_BeforeInit_ReportsUninit);
    RUN_TEST(test_SetPinDirection_ChangeablePin_UpdatesBackend);
    RUN_TEST(test_SetPinDirection_FixedPin_ReportsUnchangeable);
    RUN_TEST(test_SetPinDirection_OutOfRange_ReportsDet);

    RUN_TEST(test_RefreshPortDirection_BeforeInit_ReportsUninit);
    RUN_TEST(test_RefreshPortDirection_RestoresConfiguredDirections);

    RUN_TEST(test_SetPinMode_BeforeInit_ReportsUninit);
    RUN_TEST(test_SetPinMode_ChangeablePin_UpdatesMux);
    RUN_TEST(test_SetPinMode_FixedPin_ReportsUnchangeable);
    RUN_TEST(test_SetPinMode_InvalidMode_ReportsDet);

    RUN_TEST(test_GetVersionInfo_FillsModuleIdentity);
    RUN_TEST(test_GetVersionInfo_NullPointer_ReportsDet);

    return UNITY_END();
}
