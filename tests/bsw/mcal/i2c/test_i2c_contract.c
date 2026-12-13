/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : I2c - hardware backend contract tests
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *================================================================================================*/

#include "unity.h"

#include "I2c.h"
#include "I2c_Hw.h"
#include "I2c_Hw_Mock.h"

extern void I2c_TestReset(void);

static I2c_ChannelConfigType Channels[2];
static I2c_ConfigType        Config;

static void FillChannel(I2c_ChannelConfigType* Ch, uint8 Index)
{
    Ch->ChannelId                 = Index;
    Ch->HwUnit                    = Index;
    Ch->OpMode                    = I2C_MODE_MASTER;
    Ch->TransferMode              = I2C_TRANSFER_POLLING;
    Ch->MasterConfig.ClockMode    = I2C_CLOCK_STANDARD;
    Ch->MasterConfig.CustomClockFreq = I2C_STANDARD_MODE_FREQ;
    Ch->MasterConfig.MultiMasterEnabled = FALSE;
    Ch->MasterConfig.ClockStretchingEnabled = TRUE;
    Ch->SlaveConfig.NumSlaveAddresses = 0U;
    Ch->DmaConfig.DmaTxEnabled    = FALSE;
    Ch->DmaConfig.DmaRxEnabled    = FALSE;
    Ch->InterruptConfig.InterruptEnabled = FALSE;
    Ch->TxNotification            = NULL_PTR;
    Ch->RxNotification            = NULL_PTR;
    Ch->ErrorNotification         = NULL_PTR;
}

void setUp(void)
{
    I2c_TestReset();
    I2c_Hw_MockReset();

    FillChannel(&Channels[0], 0U);
    FillChannel(&Channels[1], 1U);

    Config.Channels            = Channels;
    Config.NumChannels         = 2U;
    Config.DevErrorDetect      = TRUE;
    Config.VersionInfoApi      = TRUE;
    Config.PeripheralClockFreq = 24000000U;
}

void tearDown(void)
{
}

static void InitDriver(void)
{
    I2c_Init(&Config);
}

/*--------------------------------------------------------------------------------------------------
 * Init / DeInit
 *------------------------------------------------------------------------------------------------*/
static void test_init_null_is_ignored(void)
{
    I2c_Init(NULL_PTR);
    TEST_ASSERT_EQUAL(I2C_UNINIT, I2c_GetStatus());
}

static void test_init_sets_idle(void)
{
    InitDriver();
    TEST_ASSERT_EQUAL(I2C_IDLE, I2c_GetStatus());
}

static void test_init_twice_is_ignored(void)
{
    InitDriver();
    I2c_Init(&Config);
    TEST_ASSERT_EQUAL(I2C_IDLE, I2c_GetStatus());
}

static void test_deinit_before_init_returns_not_ok(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, I2c_DeInit());
}

static void test_deinit_after_init_returns_ok(void)
{
    InitDriver();
    TEST_ASSERT_EQUAL(E_OK, I2c_DeInit());
    TEST_ASSERT_EQUAL(I2C_UNINIT, I2c_GetStatus());
}

/*--------------------------------------------------------------------------------------------------
 * Write
 *------------------------------------------------------------------------------------------------*/
static void test_write_before_init_returns_not_ok(void)
{
    uint8 data[2] = { 0x01U, 0x02U };
    TEST_ASSERT_EQUAL(E_NOT_OK, I2c_WriteBytes(0U, 0x50U, data, 2U, I2C_ADDR_MODE_7BIT));
}

static void test_write_null_buffer_returns_not_ok(void)
{
    InitDriver();
    TEST_ASSERT_EQUAL(E_NOT_OK, I2c_WriteBytes(0U, 0x50U, NULL_PTR, 2U, I2C_ADDR_MODE_7BIT));
}

static void test_write_success_reaches_backend(void)
{
    uint8 data[2] = { 0xAAU, 0xBBU };

    InitDriver();
    TEST_ASSERT_EQUAL(E_OK, I2c_WriteBytes(0U, 0x50U, data, 2U, I2C_ADDR_MODE_7BIT));

    TEST_ASSERT_EQUAL_UINT32(1U, I2c_Hw_MockGetStartCount());
    TEST_ASSERT_EQUAL_UINT32(2U, I2c_Hw_MockGetWriteCount());
    TEST_ASSERT_EQUAL_UINT32(1U, I2c_Hw_MockGetStopCount());
    TEST_ASSERT_EQUAL_UINT16(0x50U, I2c_Hw_MockGetLastAddress());
    TEST_ASSERT_EQUAL_UINT8(0xAAU, I2c_Hw_MockGetTxByte(0U));
    TEST_ASSERT_EQUAL_UINT8(0xBBU, I2c_Hw_MockGetTxByte(1U));
}

static void test_write_nack_returns_not_ok(void)
{
    uint8 data[1] = { 0x01U };

    InitDriver();
    I2c_Hw_MockSetNack(TRUE);

    TEST_ASSERT_EQUAL(E_NOT_OK, I2c_WriteBytes(0U, 0x50U, data, 1U, I2C_ADDR_MODE_7BIT));
    TEST_ASSERT_EQUAL(I2C_IDLE, I2c_GetStatus());
}

/*--------------------------------------------------------------------------------------------------
 * Read
 *------------------------------------------------------------------------------------------------*/
static void test_read_before_init_returns_not_ok(void)
{
    uint8 data[2];
    TEST_ASSERT_EQUAL(E_NOT_OK, I2c_ReadBytes(0U, 0x50U, data, 2U, I2C_ADDR_MODE_7BIT));
}

static void test_read_success_returns_bytes(void)
{
    uint8 data[2] = { 0U, 0U };

    InitDriver();
    I2c_Hw_MockPushRxByte(0x11U);
    I2c_Hw_MockPushRxByte(0x22U);

    TEST_ASSERT_EQUAL(E_OK, I2c_ReadBytes(0U, 0x50U, data, 2U, I2C_ADDR_MODE_7BIT));
    TEST_ASSERT_EQUAL_UINT8(0x11U, data[0]);
    TEST_ASSERT_EQUAL_UINT8(0x22U, data[1]);
    TEST_ASSERT_EQUAL_UINT32(1U, I2c_Hw_MockGetStopCount());
}

static void test_read_without_data_returns_not_ok(void)
{
    uint8 data[1] = { 0U };

    InitDriver();
    TEST_ASSERT_EQUAL(E_NOT_OK, I2c_ReadBytes(0U, 0x50U, data, 1U, I2C_ADDR_MODE_7BIT));
}

/*--------------------------------------------------------------------------------------------------
 * Write-read
 *------------------------------------------------------------------------------------------------*/
static void test_write_read_success(void)
{
    uint8 tx[1] = { 0x30U };
    uint8 rx[2] = { 0U, 0U };

    InitDriver();
    I2c_Hw_MockPushRxByte(0x41U);
    I2c_Hw_MockPushRxByte(0x42U);

    TEST_ASSERT_EQUAL(E_OK, I2c_WriteRead(0U, 0x50U, tx, 1U, rx, 2U, I2C_ADDR_MODE_7BIT));
    TEST_ASSERT_EQUAL_UINT8(0x41U, rx[0]);
    TEST_ASSERT_EQUAL_UINT8(0x42U, rx[1]);
    TEST_ASSERT_TRUE(I2c_Hw_MockGetStartCount() >= 2U);
    TEST_ASSERT_EQUAL_UINT32(1U, I2c_Hw_MockGetStopCount());
}

/*--------------------------------------------------------------------------------------------------
 * Configuration / bus control
 *------------------------------------------------------------------------------------------------*/
static void test_set_clock_mode_before_init_returns_not_ok(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, I2c_SetClockMode(0U, I2C_CLOCK_FAST));
}

static void test_set_clock_mode_after_init_returns_ok(void)
{
    InitDriver();
    TEST_ASSERT_EQUAL(E_OK, I2c_SetClockMode(0U, I2C_CLOCK_FAST));
}

static void test_enable_interrupt_before_init_returns_not_ok(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, I2c_EnableInterrupt(0U));
}

static void test_enable_disable_interrupt_after_init(void)
{
    InitDriver();
    TEST_ASSERT_EQUAL(E_OK, I2c_EnableInterrupt(0U));
    TEST_ASSERT_EQUAL(E_OK, I2c_DisableInterrupt(0U));
}

static void test_set_slave_address_returns_ok(void)
{
    Channels[1].OpMode = I2C_MODE_SLAVE;
    InitDriver();
    TEST_ASSERT_EQUAL(E_OK, I2c_SetSlaveAddress(1U, 0x33U, I2C_ADDR_MODE_7BIT));
}

static void test_set_slave_address_on_master_returns_not_ok(void)
{
    InitDriver();
    TEST_ASSERT_EQUAL(E_NOT_OK, I2c_SetSlaveAddress(0U, 0x33U, I2C_ADDR_MODE_7BIT));
}

static void test_get_bus_state(void)
{
    InitDriver();
    TEST_ASSERT_EQUAL(I2C_BUS_STATE_IDLE, I2c_GetBusState(0U));

    I2c_Hw_MockSetBusBusy(TRUE);
    TEST_ASSERT_EQUAL(I2C_BUS_STATE_BUSY, I2c_GetBusState(0U));
}

static void test_clear_bus_returns_ok(void)
{
    InitDriver();
    I2c_Hw_MockSetBusBusy(TRUE);
    TEST_ASSERT_EQUAL(E_OK, I2c_ClearBus(0U));
}

static void test_software_reset_returns_ok(void)
{
    InitDriver();
    TEST_ASSERT_EQUAL(E_OK, I2c_SoftwareReset(0U));
}

static void test_set_transfer_mode_returns_ok(void)
{
    InitDriver();
    TEST_ASSERT_EQUAL(E_OK, I2c_SetTransferMode(0U, I2C_TRANSFER_INTERRUPT));
}

static void test_get_version_info(void)
{
    Std_VersionInfoType info;

    I2c_GetVersionInfo(&info);
    TEST_ASSERT_EQUAL(I2C_VENDOR_ID, info.vendorID);
    TEST_ASSERT_EQUAL(I2C_MODULE_ID, info.moduleID);
    TEST_ASSERT_EQUAL(I2C_SW_MAJOR_VERSION, info.sw_major_version);
}

static void test_main_function_does_not_crash(void)
{
    InitDriver();
    I2c_MainFunction();
    TEST_ASSERT_TRUE(TRUE);
}

/*--------------------------------------------------------------------------------------------------
 * Runner
 *------------------------------------------------------------------------------------------------*/
int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_init_null_is_ignored);
    RUN_TEST(test_init_sets_idle);
    RUN_TEST(test_init_twice_is_ignored);
    RUN_TEST(test_deinit_before_init_returns_not_ok);
    RUN_TEST(test_deinit_after_init_returns_ok);

    RUN_TEST(test_write_before_init_returns_not_ok);
    RUN_TEST(test_write_null_buffer_returns_not_ok);
    RUN_TEST(test_write_success_reaches_backend);
    RUN_TEST(test_write_nack_returns_not_ok);

    RUN_TEST(test_read_before_init_returns_not_ok);
    RUN_TEST(test_read_success_returns_bytes);
    RUN_TEST(test_read_without_data_returns_not_ok);

    RUN_TEST(test_write_read_success);

    RUN_TEST(test_set_clock_mode_before_init_returns_not_ok);
    RUN_TEST(test_set_clock_mode_after_init_returns_ok);
    RUN_TEST(test_enable_interrupt_before_init_returns_not_ok);
    RUN_TEST(test_enable_disable_interrupt_after_init);
    RUN_TEST(test_set_slave_address_returns_ok);
    RUN_TEST(test_set_slave_address_on_master_returns_not_ok);
    RUN_TEST(test_get_bus_state);
    RUN_TEST(test_clear_bus_returns_ok);
    RUN_TEST(test_software_reset_returns_ok);
    RUN_TEST(test_set_transfer_mode_returns_ok);
    RUN_TEST(test_get_version_info);
    RUN_TEST(test_main_function_does_not_crash);

    return UNITY_END();
}
