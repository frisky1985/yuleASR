/**
 * @file test_spi.c
 * @brief Spi hardware-backend contract tests.
 * @req SWS_Spi
 *
 * The real src/Spi.c is linked against hw/mock/Spi_Hw.c. Every test drives the
 * generic driver through the Spi_Hw.h contract; a new chip provider can reuse
 * this suite by replacing the mock with its own register model.
 */

#include "unity.h"

#include "Spi.h"
#include "Spi_Cfg.h"
#include "Spi_Hw_Mock.h"
#include "mock_det.h"

/* Test seam exposed by Spi.c when SPI_UNIT_TEST is defined. */
extern void Spi_TestReset(void);

/* Time base used by the transfer timeout. Not under test here. */
uint32 Gpt_GetTimeElapsed(uint8 Channel)
{
    (void)Channel;
    return 0U;
}

static Spi_ChannelConfigType testChannels[SPI_CHANNEL_COUNT];
static Spi_ExternalDeviceType testDevices[2];
static Spi_ConfigType testConfig;

static void BuildTestConfig(void)
{
    uint8 i;

    for (i = 0U; i < (uint8)SPI_CHANNEL_COUNT; i++) {
        testChannels[i].ChannelId = i;
        testChannels[i].DataMode = SPI_DATA_MODE_8BIT;
        testChannels[i].ClockMode = SPI_CLOCK_MODE_0;
        testChannels[i].BaudRate = 1000000U;
        testChannels[i].LsbFirst = FALSE;
        testChannels[i].DmaEnabled = FALSE;
        testChannels[i].DmaTxChannel = 0U;
        testChannels[i].DmaRxChannel = 0U;
        testChannels[i].InterruptEnabled = TRUE;
        testChannels[i].InterruptPriority = 4U;
    }

    testDevices[0].DeviceId = 0U;
    testDevices[0].ChannelId = 0U;
    testDevices[0].ChipSelectPin = 1U;
    testDevices[0].ChipSelectActiveLow = TRUE;
    testDevices[0].ChipSelectDelay = 0U;
    testDevices[0].BaudRate = 500000U;

    testDevices[1].DeviceId = 1U;
    testDevices[1].ChannelId = 1U;
    testDevices[1].ChipSelectPin = 2U;
    testDevices[1].ChipSelectActiveLow = TRUE;
    testDevices[1].ChipSelectDelay = 0U;
    testDevices[1].BaudRate = 250000U;

    testConfig.ChannelCount = (uint8)SPI_CHANNEL_COUNT;
    testConfig.ChannelConfig = testChannels;
    testConfig.DeviceConfig = testDevices;
    testConfig.DeviceCount = 2U;
}

void setUp(void)
{
    Spi_TestReset();
    Spi_Hw_MockReset();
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

/** @req SWS_Spi_00001 */
void test_Init_NullConfig_ReportsDetAndSkipsHwInit(void)
{
    Spi_Init(NULL_PTR);
    TEST_ASSERT_EQUAL(SPI_E_PARAM_POINTER, Det_MockData.ErrorId);
    TEST_ASSERT_EQUAL_UINT32(0U, Spi_Hw_MockGetInitCount());
}

/** @req SWS_Spi_00001 */
void test_Init_ConfiguresAvailableChannelsOnly(void)
{
    Spi_Hw_MockSetChannelAvailable(3U, FALSE);

    Spi_Init(&testConfig);

    TEST_ASSERT_EQUAL_UINT32(1U, Spi_Hw_MockGetInitCount());
    TEST_ASSERT_TRUE(Spi_Hw_MockIsConfigured(0U));
    TEST_ASSERT_TRUE(Spi_Hw_MockIsConfigured(2U));
    TEST_ASSERT_FALSE(Spi_Hw_MockIsConfigured(3U));
    TEST_ASSERT_EQUAL_UINT32(1000000U, Spi_Hw_MockGetBaudRate(0U));
    TEST_ASSERT_EQUAL(SPI_IDLE, Spi_GetStatus());
    AssertNoDet();
}

/* --- DeInit -------------------------------------------------------------- */

/** @req SWS_Spi_00002 */
void test_DeInit_BeforeInit_ReportsUninit(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, Spi_DeInit());
    TEST_ASSERT_EQUAL(SPI_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Spi_00002 */
void test_DeInit_DisablesChannelsAndClearsStatus(void)
{
    Spi_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_OK, Spi_DeInit());

    TEST_ASSERT_FALSE(Spi_Hw_MockIsConfigured(0U));
    TEST_ASSERT_EQUAL(SPI_UNINIT, Spi_GetStatus());
}

/* --- Sync transmit ------------------------------------------------------- */

/** @req SWS_Spi_00003 */
void test_SyncTransmit_BeforeInit_ReportsUninit(void)
{
    uint8 tx[2] = { 0xAAU, 0xBBU };
    uint8 rx[2] = { 0U, 0U };

    TEST_ASSERT_EQUAL(E_NOT_OK, Spi_SyncTransmit(0U, tx, rx, 2U));
    TEST_ASSERT_EQUAL(SPI_E_UNINIT, Det_MockData.ErrorId);
}

/** @req SWS_Spi_00003 */
void test_SyncTransmit_LoopsBytesBackAndCompletes(void)
{
    uint8 tx[3] = { 0x11U, 0x22U, 0x33U };
    uint8 rx[3] = { 0U, 0U, 0U };

    Spi_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_OK, Spi_SyncTransmit(0U, tx, rx, 3U));

    TEST_ASSERT_EQUAL_HEX8(0x11U, rx[0]);
    TEST_ASSERT_EQUAL_HEX8(0x22U, rx[1]);
    TEST_ASSERT_EQUAL_HEX8(0x33U, rx[2]);
    TEST_ASSERT_EQUAL(SPI_IDLE, Spi_GetStatus());
    TEST_ASSERT_EQUAL(SPI_JOB_OK, Spi_GetJobResult());
    TEST_ASSERT_EQUAL_UINT32(3U, Spi_Hw_MockGetWrittenCount(0U));
    /* Device 0 selects CS 1 and programs its own baud rate. */
    TEST_ASSERT_EQUAL_UINT8(1U, Spi_Hw_MockGetSelectedDevice(0U));
    TEST_ASSERT_EQUAL_UINT32(500000U, Spi_Hw_MockGetBaudRate(0U));
    AssertNoDet();
}

/** @req SWS_Spi_00003 */
void test_SyncTransmit_NullRxBuffer_DiscardsData(void)
{
    uint8 tx[2] = { 0x55U, 0x66U };

    Spi_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_OK, Spi_SyncTransmit(0U, tx, NULL_PTR, 2U));
    TEST_ASSERT_EQUAL(SPI_IDLE, Spi_GetStatus());
    AssertNoDet();
}

/** @req SWS_Spi_00003 */
void test_SyncTransmit_InvalidDevice_ReturnsNotOk(void)
{
    uint8 tx[1] = { 0x01U };
    uint8 rx[1] = { 0U };

    Spi_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Spi_SyncTransmit(9U, tx, rx, 1U));
}

/** @req SWS_Spi_00003 */
void test_SyncTransmit_WhileBusy_ReturnsNotOk(void)
{
    uint8 tx[2] = { 0x01U, 0x02U };
    uint8 rx[2] = { 0U, 0U };

    Spi_Init(&testConfig);
    TEST_ASSERT_EQUAL(E_OK, Spi_AsyncTransmit(0U, tx, rx, 2U));

    TEST_ASSERT_EQUAL(E_NOT_OK, Spi_SyncTransmit(1U, tx, rx, 2U));
}

/* --- Async transmit ------------------------------------------------------ */

/** @req SWS_Spi_00004 */
void test_AsyncTransmit_StartsJobAndReportsPending(void)
{
    uint8 tx[2] = { 0x0AU, 0x0BU };
    uint8 rx[2] = { 0U, 0U };

    Spi_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_OK, Spi_AsyncTransmit(0U, tx, rx, 2U));

    TEST_ASSERT_EQUAL(SPI_BUSY, Spi_GetStatus());
    TEST_ASSERT_EQUAL(SPI_JOB_PENDING, Spi_GetJobResult());
    AssertNoDet();
}

/** @req SWS_Spi_00004 */
void test_AsyncTransmit_IsrHandlerCompletesJob(void)
{
    uint8 tx[2] = { 0x5AU, 0xA5U };
    uint8 rx[2] = { 0U, 0U };

    Spi_Init(&testConfig);
    TEST_ASSERT_EQUAL(E_OK, Spi_AsyncTransmit(0U, tx, rx, 2U));

    Spi_IsrHandler(0U);

    TEST_ASSERT_EQUAL_HEX8(0x5AU, rx[0]);
    TEST_ASSERT_EQUAL_HEX8(0xA5U, rx[1]);
    TEST_ASSERT_EQUAL(SPI_IDLE, Spi_GetStatus());
    TEST_ASSERT_EQUAL(SPI_JOB_OK, Spi_GetJobResult());
    AssertNoDet();
}

/** @req SWS_Spi_00004 */
void test_AsyncTransmit_InvalidDevice_ReturnsNotOk(void)
{
    uint8 tx[1] = { 0x01U };
    uint8 rx[1] = { 0U };

    Spi_Init(&testConfig);

    TEST_ASSERT_EQUAL(E_NOT_OK, Spi_AsyncTransmit(9U, tx, rx, 1U));
    TEST_ASSERT_EQUAL(SPI_IDLE, Spi_GetStatus());
}

/* --- ISR ---------------------------------------------------------------- */

/** @req SWS_Spi_00007 */
void test_IsrHandler_BeforeInit_IsIgnored(void)
{
    Spi_IsrHandler(0U);
    TEST_ASSERT_EQUAL(SPI_UNINIT, Spi_GetStatus());
    AssertNoDet();
}

/** @req SWS_Spi_00007 */
void test_IsrHandler_InvalidChannel_IsIgnored(void)
{
    Spi_Init(&testConfig);
    Spi_IsrHandler(200U);
    TEST_ASSERT_EQUAL(SPI_IDLE, Spi_GetStatus());
    AssertNoDet();
}

/* --- Status ------------------------------------------------------------- */

/** @req SWS_Spi_00006 */
void test_GetJobResult_BeforeInit_ReportsFailed(void)
{
    TEST_ASSERT_EQUAL(SPI_JOB_FAILED, Spi_GetJobResult());
}

/* --- MainFunction ------------------------------------------------------- */

/** @req SWS_Spi_00008 */
void test_MainFunction_IdleState_DoesNothing(void)
{
    Spi_Init(&testConfig);

    Spi_MainFunction();

    TEST_ASSERT_EQUAL(SPI_IDLE, Spi_GetStatus());
    TEST_ASSERT_EQUAL(SPI_JOB_OK, Spi_GetJobResult());
    AssertNoDet();
}

/* --- Version info ------------------------------------------------------- */

/** @req SWS_Spi_00009 */
void test_GetVersionInfo_FillsModuleIdentity(void)
{
    Std_VersionInfoType info;

    Spi_GetVersionInfo(&info);
    TEST_ASSERT_EQUAL_UINT16(SPI_VENDOR_ID, info.vendorID);
    TEST_ASSERT_EQUAL_UINT16(SPI_MODULE_ID, info.moduleID);
    TEST_ASSERT_EQUAL_UINT8(SPI_SW_MAJOR_VERSION, info.sw_major_version);
    TEST_ASSERT_EQUAL_UINT8(SPI_SW_MINOR_VERSION, info.sw_minor_version);
    TEST_ASSERT_EQUAL_UINT8(SPI_SW_PATCH_VERSION, info.sw_patch_version);
    AssertNoDet();
}

/** @req SWS_Spi_00009 */
void test_GetVersionInfo_NullPointer_ReportsDet(void)
{
    Spi_GetVersionInfo(NULL_PTR);
    TEST_ASSERT_EQUAL(SPI_E_PARAM_POINTER, Det_MockData.ErrorId);
}

/* --- Runner -------------------------------------------------------------- */

int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_Init_NullConfig_ReportsDetAndSkipsHwInit);
    RUN_TEST(test_Init_ConfiguresAvailableChannelsOnly);

    RUN_TEST(test_DeInit_BeforeInit_ReportsUninit);
    RUN_TEST(test_DeInit_DisablesChannelsAndClearsStatus);

    RUN_TEST(test_SyncTransmit_BeforeInit_ReportsUninit);
    RUN_TEST(test_SyncTransmit_LoopsBytesBackAndCompletes);
    RUN_TEST(test_SyncTransmit_NullRxBuffer_DiscardsData);
    RUN_TEST(test_SyncTransmit_InvalidDevice_ReturnsNotOk);
    RUN_TEST(test_SyncTransmit_WhileBusy_ReturnsNotOk);

    RUN_TEST(test_AsyncTransmit_StartsJobAndReportsPending);
    RUN_TEST(test_AsyncTransmit_IsrHandlerCompletesJob);
    RUN_TEST(test_AsyncTransmit_InvalidDevice_ReturnsNotOk);

    RUN_TEST(test_IsrHandler_BeforeInit_IsIgnored);
    RUN_TEST(test_IsrHandler_InvalidChannel_IsIgnored);

    RUN_TEST(test_GetJobResult_BeforeInit_ReportsFailed);

    RUN_TEST(test_MainFunction_IdleState_DoesNothing);

    RUN_TEST(test_GetVersionInfo_FillsModuleIdentity);
    RUN_TEST(test_GetVersionInfo_NullPointer_ReportsDet);

    return UNITY_END();
}
