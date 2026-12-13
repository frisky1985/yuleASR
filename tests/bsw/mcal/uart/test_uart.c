/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Uart - hardware backend contract tests
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *
 * @file    test_uart.c
 * @brief   Runs the real chip-independent Uart.c against hw/mock/Uart_Hw.c.
 *================================================================================================*/

#include "unity.h"

#include "Uart.h"
#include "Uart_Hw.h"
#include "Uart_Hw_Mock.h"
#include "Dma.h"
#include "Gpt.h"

extern void Uart_TestReset(void);

#define TEST_CHANNELS   (4U)

static Uart_ChannelConfigType TestChannelConfig[TEST_CHANNELS];
static Uart_ConfigType        TestConfig;

static uint32 TestTime;
static uint32 DmaInitCount;
static uint32 DmaEnableCount;
static uint32 DmaDisableCount;
static Dma_ConfigType LastDmaConfig;
static uint8  LastDmaChannel;

/*--------------------------------------------------------------------------------------------------
 * Stubs for the driver's external dependencies
 *------------------------------------------------------------------------------------------------*/
uint32 Gpt_GetTimeElapsed(uint8 Channel)
{
    (void)Channel;
    return TestTime++;
}

void Dma_InitChannel(const Dma_ConfigType* ConfigPtr)
{
    LastDmaConfig = *ConfigPtr;
    DmaInitCount++;
}

void Dma_EnableChannel(uint8 Channel)
{
    LastDmaChannel = Channel;
    DmaEnableCount++;
}

void Dma_DisableChannel(uint8 Channel)
{
    LastDmaChannel = Channel;
    DmaDisableCount++;
}

/*--------------------------------------------------------------------------------------------------
 * Fixture
 *------------------------------------------------------------------------------------------------*/
void setUp(void)
{
    uint8 channel;

    Uart_TestReset();
    Uart_Hw_MockReset();

    TestTime        = 0U;
    DmaInitCount    = 0U;
    DmaEnableCount  = 0U;
    DmaDisableCount = 0U;
    LastDmaChannel  = 0xFFU;

    for (channel = 0U; channel < TEST_CHANNELS; channel++)
    {
        TestChannelConfig[channel].ChannelId       = channel;
        TestChannelConfig[channel].BaudRate        = 115200U;
        TestChannelConfig[channel].DataBits        = UART_DATA_BITS_8;
        TestChannelConfig[channel].StopBits        = UART_STOP_BITS_1;
        TestChannelConfig[channel].Parity          = UART_PARITY_NONE;
        TestChannelConfig[channel].OpMode          = UART_MODE_POLLING;
        TestChannelConfig[channel].HwHandshake     = UART_HW_HANDSHAKE_NONE;
        TestChannelConfig[channel].FifoMode        = UART_FIFO_ENABLED;
        TestChannelConfig[channel].TxFifoThreshold = 2U;
        TestChannelConfig[channel].RxFifoThreshold = 2U;
        TestChannelConfig[channel].DmaEnabled      = FALSE;
        TestChannelConfig[channel].DmaTxChannel    = 0U;
        TestChannelConfig[channel].DmaRxChannel    = 1U;
        TestChannelConfig[channel].IrqPriority     = 1U;
        TestChannelConfig[channel].TxTimeout       = 10U;
        TestChannelConfig[channel].RxTimeout       = 10U;
    }

    TestConfig.ChannelCount  = 1U;
    TestConfig.ChannelConfig = TestChannelConfig;
}

void tearDown(void)
{
}

static void InitDefault(void)
{
    Uart_Init(&TestConfig);
}

/*--------------------------------------------------------------------------------------------------
 * Initialisation
 *------------------------------------------------------------------------------------------------*/
static void test_init_null_config_is_ignored(void)
{
    Uart_Init(NULL_PTR);
    TEST_ASSERT_EQUAL(UART_STATE_UNINIT, Uart_GetStatus(0U));
}

static void test_init_configures_available_channel(void)
{
    InitDefault();

    TEST_ASSERT_EQUAL(UART_STATE_READY, Uart_GetStatus(0U));
    TEST_ASSERT_TRUE(Uart_Hw_MockIsConfigured(0U));
    TEST_ASSERT_EQUAL_UINT32(115200U, Uart_Hw_MockGetBaudRate(0U));
    TEST_ASSERT_EQUAL_UINT8(1U, Uart_Hw_MockGetInitCount(0U));
}

static void test_init_skips_unavailable_channel(void)
{
    Uart_Hw_MockSetChannelAvailable(0U, FALSE);
    InitDefault();

    TEST_ASSERT_EQUAL(UART_STATE_UNINIT, Uart_GetStatus(0U));
    TEST_ASSERT_FALSE(Uart_Hw_MockIsConfigured(0U));
    TEST_ASSERT_EQUAL_UINT8(0U, Uart_Hw_MockGetInitCount(0U));
}

static void test_init_clamps_channel_count(void)
{
    TestConfig.ChannelCount = 8U;
    Uart_Init(&TestConfig);

    TEST_ASSERT_TRUE(Uart_Hw_MockIsConfigured(3U));
    TEST_ASSERT_EQUAL(UART_STATE_READY, Uart_GetStatus(3U));
}

static void test_init_rejects_5_to_7_data_bits(void)
{
    TestChannelConfig[0].DataBits = UART_DATA_BITS_7;
    InitDefault();

    TEST_ASSERT_EQUAL(UART_STATE_UNINIT, Uart_GetStatus(0U));
    TEST_ASSERT_FALSE(Uart_Hw_MockIsConfigured(0U));
}

static void test_init_rejects_hardware_handshake(void)
{
    TestChannelConfig[0].HwHandshake = UART_HW_HANDSHAKE_RTS_CTS;
    InitDefault();

    TEST_ASSERT_EQUAL(UART_STATE_UNINIT, Uart_GetStatus(0U));
    TEST_ASSERT_FALSE(Uart_Hw_MockIsConfigured(0U));
}

static void test_init_rejects_zero_baud_rate(void)
{
    TestChannelConfig[0].BaudRate = 0U;
    InitDefault();

    TEST_ASSERT_EQUAL(UART_STATE_UNINIT, Uart_GetStatus(0U));
    TEST_ASSERT_FALSE(Uart_Hw_MockIsConfigured(0U));
}

static void test_second_init_is_ignored(void)
{
    InitDefault();
    TestChannelConfig[0].BaudRate = 9600U;
    Uart_Init(&TestConfig);

    TEST_ASSERT_EQUAL_UINT32(115200U, Uart_Hw_MockGetBaudRate(0U));
    TEST_ASSERT_EQUAL_UINT8(1U, Uart_Hw_MockGetInitCount(0U));
}

static void test_deinit_disables_channel(void)
{
    InitDefault();
    Uart_DeInit();

    TEST_ASSERT_EQUAL(UART_STATE_UNINIT, Uart_GetStatus(0U));
    TEST_ASSERT_FALSE(Uart_Hw_MockIsConfigured(0U));
}

/*--------------------------------------------------------------------------------------------------
 * Polling transmit
 *------------------------------------------------------------------------------------------------*/
static void test_send_null_data_returns_not_ok(void)
{
    InitDefault();
    TEST_ASSERT_EQUAL(E_NOT_OK, Uart_Send(0U, NULL_PTR, 1U));
}

static void test_send_before_init_returns_not_ok(void)
{
    const uint8 data = 0x55U;
    TEST_ASSERT_EQUAL(E_NOT_OK, Uart_Send(0U, &data, 1U));
}

static void test_send_zero_length_returns_not_ok(void)
{
    const uint8 data = 0x55U;
    InitDefault();
    TEST_ASSERT_EQUAL(E_NOT_OK, Uart_Send(0U, &data, 0U));
}

static void test_send_writes_all_bytes(void)
{
    const uint8 data[3] = { 0x11U, 0x22U, 0x33U };

    InitDefault();
    TEST_ASSERT_EQUAL(E_OK, Uart_Send(0U, data, 3U));

    TEST_ASSERT_EQUAL_UINT32(3U, Uart_Hw_MockGetTxByteCount(0U));
    TEST_ASSERT_EQUAL_UINT8(0x11U, Uart_Hw_MockGetTxByte(0U, 0U));
    TEST_ASSERT_EQUAL_UINT8(0x22U, Uart_Hw_MockGetTxByte(0U, 1U));
    TEST_ASSERT_EQUAL_UINT8(0x33U, Uart_Hw_MockGetTxByte(0U, 2U));
    TEST_ASSERT_EQUAL(UART_RESULT_OK, Uart_GetTxResult(0U));
    TEST_ASSERT_EQUAL(UART_STATE_READY, Uart_GetStatus(0U));
}

static void test_send_returns_busy_while_interrupt_tx_active(void)
{
    const uint8 data = 0x10U;

    InitDefault();
    TEST_ASSERT_EQUAL(E_OK, Uart_SendInterrupt(0U, &data, 1U));
    TEST_ASSERT_EQUAL(E_NOT_OK, Uart_Send(0U, &data, 1U));
}

static void test_send_times_out_when_tx_never_ready(void)
{
    const uint8 data = 0x10U;

    TestChannelConfig[0].TxTimeout = 5U;
    InitDefault();
    Uart_Hw_MockSetTxReady(0U, FALSE);

    TEST_ASSERT_EQUAL(E_NOT_OK, Uart_Send(0U, &data, 1U));
    TEST_ASSERT_EQUAL(UART_RESULT_TIMEOUT, Uart_GetTxResult(0U));
    TEST_ASSERT_EQUAL(UART_STATE_READY, Uart_GetStatus(0U));
}

/*--------------------------------------------------------------------------------------------------
 * Polling receive
 *------------------------------------------------------------------------------------------------*/
static void test_receive_null_buffer_returns_not_ok(void)
{
    InitDefault();
    TEST_ASSERT_EQUAL(E_NOT_OK, Uart_Receive(0U, NULL_PTR, 1U));
}

static void test_receive_before_init_returns_not_ok(void)
{
    uint8 buffer = 0U;
    TEST_ASSERT_EQUAL(E_NOT_OK, Uart_Receive(0U, &buffer, 1U));
}

static void test_receive_reads_bytes(void)
{
    uint8 buffer[2] = { 0U, 0U };

    InitDefault();
    Uart_Hw_MockPushRxByte(0U, 0xAAU);
    Uart_Hw_MockPushRxByte(0U, 0xBBU);

    TEST_ASSERT_EQUAL(E_OK, Uart_Receive(0U, buffer, 2U));
    TEST_ASSERT_EQUAL_UINT8(0xAAU, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(0xBBU, buffer[1]);
    TEST_ASSERT_EQUAL(UART_RESULT_OK, Uart_GetRxResult(0U));
    TEST_ASSERT_EQUAL(UART_STATE_READY, Uart_GetStatus(0U));
}

static void test_receive_reports_overrun(void)
{
    uint8 buffer = 0U;

    InitDefault();
    Uart_Hw_MockSetOverrun(0U, TRUE);

    TEST_ASSERT_EQUAL(E_NOT_OK, Uart_Receive(0U, &buffer, 1U));
    TEST_ASSERT_EQUAL(UART_RESULT_ERROR, Uart_GetRxResult(0U));
    TEST_ASSERT_FALSE(Uart_Hw_HasOverrun(0U));
}

static void test_receive_times_out_when_no_data(void)
{
    uint8 buffer = 0U;

    TestChannelConfig[0].RxTimeout = 5U;
    InitDefault();
    Uart_Hw_MockSetRxReady(0U, FALSE);

    TEST_ASSERT_EQUAL(E_NOT_OK, Uart_Receive(0U, &buffer, 1U));
    TEST_ASSERT_EQUAL(UART_RESULT_TIMEOUT, Uart_GetRxResult(0U));
    TEST_ASSERT_EQUAL(UART_STATE_READY, Uart_GetStatus(0U));
}

/*--------------------------------------------------------------------------------------------------
 * Interrupt transmit / receive
 *------------------------------------------------------------------------------------------------*/
static void test_send_interrupt_enables_tx_interrupt(void)
{
    const uint8 data[2] = { 0x01U, 0x02U };

    InitDefault();
    TEST_ASSERT_EQUAL(E_OK, Uart_SendInterrupt(0U, data, 2U));

    TEST_ASSERT_EQUAL(UART_STATE_TX_BUSY, Uart_GetStatus(0U));
    TEST_ASSERT_TRUE(Uart_Hw_MockIsTxInterruptEnabled(0U));
}

static void test_send_interrupt_completes_and_disables_interrupt(void)
{
    const uint8 data[2] = { 0x01U, 0x02U };

    InitDefault();
    TEST_ASSERT_EQUAL(E_OK, Uart_SendInterrupt(0U, data, 2U));

    Uart_IsrHandler(0U);    /* byte 0 */
    Uart_IsrHandler(0U);    /* byte 1 */
    Uart_IsrHandler(0U);    /* completion */

    TEST_ASSERT_EQUAL_UINT32(2U, Uart_Hw_MockGetTxByteCount(0U));
    TEST_ASSERT_EQUAL_UINT8(0x01U, Uart_Hw_MockGetTxByte(0U, 0U));
    TEST_ASSERT_EQUAL_UINT8(0x02U, Uart_Hw_MockGetTxByte(0U, 1U));
    TEST_ASSERT_EQUAL(UART_STATE_READY, Uart_GetStatus(0U));
    TEST_ASSERT_FALSE(Uart_Hw_MockIsTxInterruptEnabled(0U));
}

static void test_receive_interrupt_enables_rx_interrupt(void)
{
    uint8 buffer[2] = { 0U, 0U };

    InitDefault();
    TEST_ASSERT_EQUAL(E_OK, Uart_ReceiveInterrupt(0U, buffer, 2U));

    TEST_ASSERT_EQUAL(UART_STATE_RX_BUSY, Uart_GetStatus(0U));
    TEST_ASSERT_TRUE(Uart_Hw_MockIsRxInterruptEnabled(0U));
}

static void test_receive_interrupt_completes_and_disables_interrupt(void)
{
    uint8 buffer[2] = { 0U, 0U };

    InitDefault();
    TEST_ASSERT_EQUAL(E_OK, Uart_ReceiveInterrupt(0U, buffer, 2U));

    Uart_Hw_MockPushRxByte(0U, 0x11U);
    Uart_Hw_MockPushRxByte(0U, 0x22U);
    Uart_Hw_MockPushRxByte(0U, 0x33U);   /* triggers completion check */

    Uart_IsrHandler(0U);
    Uart_IsrHandler(0U);
    Uart_IsrHandler(0U);

    TEST_ASSERT_EQUAL_UINT8(0x11U, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(0x22U, buffer[1]);
    TEST_ASSERT_EQUAL_UINT32(2U, Uart_Hw_MockGetReadCount(0U));
    TEST_ASSERT_EQUAL(UART_STATE_READY, Uart_GetStatus(0U));
    TEST_ASSERT_FALSE(Uart_Hw_MockIsRxInterruptEnabled(0U));
}

static void test_isr_reports_error_state(void)
{
    InitDefault();
    Uart_Hw_MockSetTxReady(0U, FALSE);
    Uart_Hw_MockSetOverrun(0U, TRUE);

    Uart_IsrHandler(0U);

    TEST_ASSERT_EQUAL(UART_STATE_ERROR, Uart_GetStatus(0U));
    TEST_ASSERT_FALSE(Uart_Hw_HasOverrun(0U));
}

/*--------------------------------------------------------------------------------------------------
 * DMA
 *------------------------------------------------------------------------------------------------*/
static void test_send_dma_requires_dma_configuration(void)
{
    const uint8 data[2] = { 0x01U, 0x02U };

    InitDefault();
    TEST_ASSERT_EQUAL(E_NOT_OK, Uart_SendDMA(0U, data, 2U));
    TEST_ASSERT_EQUAL_UINT32(0U, DmaInitCount);
}

static void test_send_dma_uses_backend_data_address(void)
{
    const uint8 data[4] = { 1U, 2U, 3U, 4U };

    TestChannelConfig[0].DmaEnabled = TRUE;
    InitDefault();

    TEST_ASSERT_EQUAL(E_OK, Uart_SendDMA(0U, data, 4U));
    TEST_ASSERT_EQUAL_UINT32(1U, DmaInitCount);
    TEST_ASSERT_EQUAL_UINT32((uint32)Uart_Hw_GetDataAddress(0U), LastDmaConfig.DestAddr);
    TEST_ASSERT_EQUAL_UINT32(4U, LastDmaConfig.TransferSize);
    TEST_ASSERT_EQUAL_UINT32(1U, DmaEnableCount);
    TEST_ASSERT_TRUE(Uart_Hw_MockIsDmaTxEnabled(0U));
}

static void test_receive_dma_uses_backend_data_address(void)
{
    uint8 buffer[4] = { 0U };

    TestChannelConfig[0].DmaEnabled = TRUE;
    InitDefault();

    TEST_ASSERT_EQUAL(E_OK, Uart_ReceiveDMA(0U, buffer, 4U));
    TEST_ASSERT_EQUAL_UINT32(1U, DmaInitCount);
    TEST_ASSERT_EQUAL_UINT32((uint32)Uart_Hw_GetDataAddress(0U), LastDmaConfig.SourceAddr);
    TEST_ASSERT_EQUAL_UINT32(4U, LastDmaConfig.TransferSize);
    TEST_ASSERT_TRUE(Uart_Hw_MockIsDmaRxEnabled(0U));
}

/*--------------------------------------------------------------------------------------------------
 * Baud rate
 *------------------------------------------------------------------------------------------------*/
static void test_set_baud_rate_before_init_returns_not_ok(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, Uart_SetBaudRate(0U, 9600U));
}

static void test_set_baud_rate_zero_returns_not_ok(void)
{
    InitDefault();
    TEST_ASSERT_EQUAL(E_NOT_OK, Uart_SetBaudRate(0U, 0U));
}

static void test_set_baud_rate_busy_channel_returns_not_ok(void)
{
    const uint8 data = 0x01U;

    InitDefault();
    TEST_ASSERT_EQUAL(E_OK, Uart_SendInterrupt(0U, &data, 1U));
    TEST_ASSERT_EQUAL(E_NOT_OK, Uart_SetBaudRate(0U, 9600U));
}

static void test_set_baud_rate_updates_backend(void)
{
    InitDefault();
    TEST_ASSERT_EQUAL(E_OK, Uart_SetBaudRate(0U, 9600U));
    TEST_ASSERT_EQUAL_UINT32(9600U, Uart_Hw_MockGetBaudRate(0U));
}

/*--------------------------------------------------------------------------------------------------
 * Shared controls
 *------------------------------------------------------------------------------------------------*/
static void test_enable_and_disable_interrupts(void)
{
    InitDefault();

    Uart_EnableInterrupt(0U);
    TEST_ASSERT_TRUE(Uart_Hw_MockIsTxInterruptEnabled(0U));
    TEST_ASSERT_TRUE(Uart_Hw_MockIsRxInterruptEnabled(0U));

    Uart_DisableInterrupt(0U);
    TEST_ASSERT_FALSE(Uart_Hw_MockIsTxInterruptEnabled(0U));
    TEST_ASSERT_FALSE(Uart_Hw_MockIsRxInterruptEnabled(0U));
}

static void test_clear_fifo_drops_pending_bytes(void)
{
    const uint8 data[3] = { 1U, 2U, 3U };

    InitDefault();
    TEST_ASSERT_EQUAL(E_OK, Uart_Send(0U, data, 3U));
    TEST_ASSERT_EQUAL_UINT32(3U, Uart_Hw_MockGetTxByteCount(0U));

    Uart_ClearFIFO(0U);
    TEST_ASSERT_EQUAL_UINT32(0U, Uart_Hw_MockGetTxByteCount(0U));
}

static void test_abort_resets_channel_and_requests(void)
{
    const uint8 data = 0x01U;

    TestChannelConfig[0].DmaEnabled = TRUE;
    InitDefault();
    TEST_ASSERT_EQUAL(E_OK, Uart_SendInterrupt(0U, &data, 1U));

    Uart_Abort(0U);

    TEST_ASSERT_EQUAL(UART_STATE_READY, Uart_GetStatus(0U));
    TEST_ASSERT_FALSE(Uart_Hw_MockIsTxInterruptEnabled(0U));
    TEST_ASSERT_FALSE(Uart_Hw_MockIsDmaTxEnabled(0U));
}

/*--------------------------------------------------------------------------------------------------
 * MainFunction timeout handling
 *------------------------------------------------------------------------------------------------*/
static void test_main_function_aborts_timed_out_send(void)
{
    const uint8 data[2] = { 0x01U, 0x02U };

    InitDefault();
    TEST_ASSERT_EQUAL(E_OK, Uart_SendInterrupt(0U, data, 2U));

    TestTime = 1000U;
    Uart_MainFunction();

    TEST_ASSERT_EQUAL(UART_RESULT_TIMEOUT, Uart_GetTxResult(0U));
    TEST_ASSERT_EQUAL(UART_STATE_READY, Uart_GetStatus(0U));
}

static void test_main_function_aborts_timed_out_receive(void)
{
    uint8 buffer[2] = { 0U, 0U };

    InitDefault();
    TEST_ASSERT_EQUAL(E_OK, Uart_ReceiveInterrupt(0U, buffer, 2U));

    TestTime = 1000U;
    Uart_MainFunction();

    TEST_ASSERT_EQUAL(UART_RESULT_TIMEOUT, Uart_GetRxResult(0U));
    TEST_ASSERT_EQUAL(UART_STATE_READY, Uart_GetStatus(0U));
}

/*--------------------------------------------------------------------------------------------------
 * Status / version
 *------------------------------------------------------------------------------------------------*/
static void test_get_status_invalid_channel(void)
{
    TEST_ASSERT_EQUAL(UART_STATE_ERROR, Uart_GetStatus(9U));
}

static void test_get_status_before_init(void)
{
    TEST_ASSERT_EQUAL(UART_STATE_UNINIT, Uart_GetStatus(0U));
}

static void test_get_version_info(void)
{
    Std_VersionInfoType info;

    Uart_GetVersionInfo(&info);

    TEST_ASSERT_EQUAL(UART_VENDOR_ID, info.vendorID);
    TEST_ASSERT_EQUAL(UART_MODULE_ID, info.moduleID);
    TEST_ASSERT_EQUAL(UART_SW_MAJOR_VERSION, info.sw_major_version);
    TEST_ASSERT_EQUAL(UART_SW_MINOR_VERSION, info.sw_minor_version);
    TEST_ASSERT_EQUAL(UART_SW_PATCH_VERSION, info.sw_patch_version);
}

static void test_get_version_info_null_is_ignored(void)
{
    Uart_GetVersionInfo(NULL_PTR);
    TEST_ASSERT_TRUE(TRUE);
}

/*--------------------------------------------------------------------------------------------------
 * Runner
 *------------------------------------------------------------------------------------------------*/
int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_init_null_config_is_ignored);
    RUN_TEST(test_init_configures_available_channel);
    RUN_TEST(test_init_skips_unavailable_channel);
    RUN_TEST(test_init_clamps_channel_count);
    RUN_TEST(test_init_rejects_5_to_7_data_bits);
    RUN_TEST(test_init_rejects_hardware_handshake);
    RUN_TEST(test_init_rejects_zero_baud_rate);
    RUN_TEST(test_second_init_is_ignored);
    RUN_TEST(test_deinit_disables_channel);

    RUN_TEST(test_send_null_data_returns_not_ok);
    RUN_TEST(test_send_before_init_returns_not_ok);
    RUN_TEST(test_send_zero_length_returns_not_ok);
    RUN_TEST(test_send_writes_all_bytes);
    RUN_TEST(test_send_returns_busy_while_interrupt_tx_active);
    RUN_TEST(test_send_times_out_when_tx_never_ready);

    RUN_TEST(test_receive_null_buffer_returns_not_ok);
    RUN_TEST(test_receive_before_init_returns_not_ok);
    RUN_TEST(test_receive_reads_bytes);
    RUN_TEST(test_receive_reports_overrun);
    RUN_TEST(test_receive_times_out_when_no_data);

    RUN_TEST(test_send_interrupt_enables_tx_interrupt);
    RUN_TEST(test_send_interrupt_completes_and_disables_interrupt);
    RUN_TEST(test_receive_interrupt_enables_rx_interrupt);
    RUN_TEST(test_receive_interrupt_completes_and_disables_interrupt);
    RUN_TEST(test_isr_reports_error_state);

    RUN_TEST(test_send_dma_requires_dma_configuration);
    RUN_TEST(test_send_dma_uses_backend_data_address);
    RUN_TEST(test_receive_dma_uses_backend_data_address);

    RUN_TEST(test_set_baud_rate_before_init_returns_not_ok);
    RUN_TEST(test_set_baud_rate_zero_returns_not_ok);
    RUN_TEST(test_set_baud_rate_busy_channel_returns_not_ok);
    RUN_TEST(test_set_baud_rate_updates_backend);

    RUN_TEST(test_enable_and_disable_interrupts);
    RUN_TEST(test_clear_fifo_drops_pending_bytes);
    RUN_TEST(test_abort_resets_channel_and_requests);

    RUN_TEST(test_main_function_aborts_timed_out_send);
    RUN_TEST(test_main_function_aborts_timed_out_receive);

    RUN_TEST(test_get_status_invalid_channel);
    RUN_TEST(test_get_status_before_init);
    RUN_TEST(test_get_version_info);
    RUN_TEST(test_get_version_info_null_is_ignored);

    return UNITY_END();
}
