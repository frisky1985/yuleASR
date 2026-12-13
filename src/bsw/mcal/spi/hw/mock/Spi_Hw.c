/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : host / SIL
* Dependencies         : Spi_Hw.h, Spi_Hw_Mock.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Spi_Hw.c
 * @brief In-memory Spi hardware backend used by host unit tests and SIL.
 *
 * The synchronous path is a loopback: every byte queued with
 * Spi_Hw_TryWriteByte() is returned by the next Spi_Hw_TryReadByte().  The
 * asynchronous path copies the transmit buffer into the receive buffer in
 * Spi_Hw_ServiceAsync(), so one ISR call completes the transfer.
 */

#include "Spi_Hw.h"
#include "Spi_Hw_Mock.h"

#define SPI_HW_MOCK_FIFO_DEPTH   64U

typedef struct
{
    uint8  Wire[SPI_HW_MOCK_FIFO_DEPTH];
    uint32 WireHead;
    uint32 WireTail;
    uint32 Written;
    boolean Configured;
    boolean Available;
    uint32 BaudRate;
    uint8  SelectedDevice;
    const uint8* TxData;
    uint8* RxData;
    uint32 Length;
    uint32 Transferred;
} Spi_Hw_MockStateType;

static Spi_Hw_MockStateType Spi_Hw_MockState[SPI_CHANNEL_COUNT];
static uint32 Spi_Hw_MockInitCount;

void Spi_Hw_MockReset(void)
{
    uint8 ch;
    uint32 i;

    for (ch = 0U; ch < (uint8)SPI_CHANNEL_COUNT; ch++)
    {
        for (i = 0U; i < SPI_HW_MOCK_FIFO_DEPTH; i++)
        {
            Spi_Hw_MockState[ch].Wire[i] = 0U;
        }
        Spi_Hw_MockState[ch].WireHead = 0U;
        Spi_Hw_MockState[ch].WireTail = 0U;
        Spi_Hw_MockState[ch].Written = 0U;
        Spi_Hw_MockState[ch].Configured = FALSE;
        Spi_Hw_MockState[ch].Available = TRUE;
        Spi_Hw_MockState[ch].BaudRate = 0U;
        Spi_Hw_MockState[ch].SelectedDevice = 0U;
        Spi_Hw_MockState[ch].TxData = NULL_PTR;
        Spi_Hw_MockState[ch].RxData = NULL_PTR;
        Spi_Hw_MockState[ch].Length = 0U;
        Spi_Hw_MockState[ch].Transferred = 0U;
    }

    Spi_Hw_MockInitCount = 0U;
}

void Spi_Hw_MockSetChannelAvailable(uint8 Channel, boolean Available)
{
    if (Channel < (uint8)SPI_CHANNEL_COUNT)
    {
        Spi_Hw_MockState[Channel].Available = Available;
    }
}

boolean Spi_Hw_MockIsConfigured(uint8 Channel)
{
    return (Channel < (uint8)SPI_CHANNEL_COUNT) ? Spi_Hw_MockState[Channel].Configured : FALSE;
}

uint32 Spi_Hw_MockGetBaudRate(uint8 Channel)
{
    return (Channel < (uint8)SPI_CHANNEL_COUNT) ? Spi_Hw_MockState[Channel].BaudRate : 0U;
}

uint8 Spi_Hw_MockGetSelectedDevice(uint8 Channel)
{
    return (Channel < (uint8)SPI_CHANNEL_COUNT) ? Spi_Hw_MockState[Channel].SelectedDevice : 0U;
}

void Spi_Hw_MockSetRxByte(uint8 Channel, uint8 Byte)
{
    if (Channel < (uint8)SPI_CHANNEL_COUNT)
    {
        Spi_Hw_MockState[Channel].Wire[Spi_Hw_MockState[Channel].WireHead] = Byte;
        Spi_Hw_MockState[Channel].WireHead =
            (Spi_Hw_MockState[Channel].WireHead + 1U) % SPI_HW_MOCK_FIFO_DEPTH;
    }
}

uint32 Spi_Hw_MockGetInitCount(void)
{
    return Spi_Hw_MockInitCount;
}

uint32 Spi_Hw_MockGetWrittenCount(uint8 Channel)
{
    return (Channel < (uint8)SPI_CHANNEL_COUNT) ? Spi_Hw_MockState[Channel].Written : 0U;
}

void Spi_Hw_Init(void)
{
    Spi_Hw_MockInitCount++;
}

boolean Spi_Hw_IsChannelAvailable(uint8 Channel)
{
    if (Channel >= (uint8)SPI_CHANNEL_COUNT)
    {
        return FALSE;
    }

    return Spi_Hw_MockState[Channel].Available;
}

void Spi_Hw_ConfigureChannel(uint8 Channel, const Spi_ChannelConfigType* Config)
{
    if (Channel >= (uint8)SPI_CHANNEL_COUNT)
    {
        return;
    }

    Spi_Hw_MockState[Channel].Configured = TRUE;
    Spi_Hw_MockState[Channel].BaudRate = Config->BaudRate;
    Spi_Hw_MockState[Channel].SelectedDevice = 0U;
    Spi_Hw_MockState[Channel].WireHead = 0U;
    Spi_Hw_MockState[Channel].WireTail = 0U;
    Spi_Hw_MockState[Channel].Written = 0U;
    Spi_Hw_MockState[Channel].Transferred = 0U;
}

void Spi_Hw_SelectDevice(uint8 Channel, uint8 ChipSelect)
{
    if (Channel < (uint8)SPI_CHANNEL_COUNT)
    {
        Spi_Hw_MockState[Channel].SelectedDevice = ChipSelect;
    }
}

void Spi_Hw_SetBaudRate(uint8 Channel, uint32 BaudRate)
{
    if (Channel < (uint8)SPI_CHANNEL_COUNT)
    {
        Spi_Hw_MockState[Channel].BaudRate = BaudRate;
    }
}

Std_ReturnType Spi_Hw_TryWriteByte(uint8 Channel, uint8 TxByte)
{
    uint32 used;

    if (Channel >= (uint8)SPI_CHANNEL_COUNT)
    {
        return E_NOT_OK;
    }

    used = (Spi_Hw_MockState[Channel].WireHead + SPI_HW_MOCK_FIFO_DEPTH -
            Spi_Hw_MockState[Channel].WireTail) % SPI_HW_MOCK_FIFO_DEPTH;

    if (used >= (SPI_HW_MOCK_FIFO_DEPTH - 1U))
    {
        return E_NOT_OK;
    }

    Spi_Hw_MockState[Channel].Wire[Spi_Hw_MockState[Channel].WireHead] = TxByte;
    Spi_Hw_MockState[Channel].WireHead =
        (Spi_Hw_MockState[Channel].WireHead + 1U) % SPI_HW_MOCK_FIFO_DEPTH;
    Spi_Hw_MockState[Channel].Written++;

    return E_OK;
}

Std_ReturnType Spi_Hw_TryReadByte(uint8 Channel, uint8* RxByte)
{
    if ((Channel >= (uint8)SPI_CHANNEL_COUNT) || (RxByte == NULL_PTR))
    {
        return E_NOT_OK;
    }

    if (Spi_Hw_MockState[Channel].WireHead == Spi_Hw_MockState[Channel].WireTail)
    {
        return E_NOT_OK;
    }

    *RxByte = Spi_Hw_MockState[Channel].Wire[Spi_Hw_MockState[Channel].WireTail];
    Spi_Hw_MockState[Channel].WireTail =
        (Spi_Hw_MockState[Channel].WireTail + 1U) % SPI_HW_MOCK_FIFO_DEPTH;

    return E_OK;
}

void Spi_Hw_StartAsync(uint8 Channel, const Spi_ChannelConfigType* Config,
                       const uint8* TxData, uint8* RxData, uint32 Length)
{
    (void)Config;

    if (Channel >= (uint8)SPI_CHANNEL_COUNT)
    {
        return;
    }

    Spi_Hw_MockState[Channel].TxData = TxData;
    Spi_Hw_MockState[Channel].RxData = RxData;
    Spi_Hw_MockState[Channel].Length = Length;
    Spi_Hw_MockState[Channel].Transferred = 0U;
}

void Spi_Hw_ServiceAsync(uint8 Channel)
{
    uint32 i;

    if (Channel >= (uint8)SPI_CHANNEL_COUNT)
    {
        return;
    }

    if (Spi_Hw_MockState[Channel].RxData != NULL_PTR)
    {
        for (i = 0U; i < Spi_Hw_MockState[Channel].Length; i++)
        {
            Spi_Hw_MockState[Channel].RxData[i] =
                (Spi_Hw_MockState[Channel].TxData != NULL_PTR)
                    ? Spi_Hw_MockState[Channel].TxData[i]
                    : 0xFFU;
        }
    }

    Spi_Hw_MockState[Channel].Transferred = Spi_Hw_MockState[Channel].Length;
}

uint32 Spi_Hw_GetTransferred(uint8 Channel)
{
    return (Channel < (uint8)SPI_CHANNEL_COUNT) ? Spi_Hw_MockState[Channel].Transferred : 0U;
}

void Spi_Hw_StopAsync(uint8 Channel)
{
    if (Channel < (uint8)SPI_CHANNEL_COUNT)
    {
        Spi_Hw_MockState[Channel].Length = Spi_Hw_MockState[Channel].Transferred;
    }
}

void Spi_Hw_DeInitChannel(uint8 Channel)
{
    if (Channel >= (uint8)SPI_CHANNEL_COUNT)
    {
        return;
    }

    Spi_Hw_MockState[Channel].Configured = FALSE;
    Spi_Hw_MockState[Channel].Length = 0U;
    Spi_Hw_MockState[Channel].Transferred = 0U;
}
