/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : host / SIL
* Dependencies         : Spi_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Spi_Hw_Mock.h
 * @brief Test controls for the in-memory Spi hardware backend.
 *
 * Only test code includes this header.  The backend itself implements
 * Spi_Hw.h and is linked instead of a chip backend when running on the host.
 */

#ifndef SPI_HW_MOCK_H
#define SPI_HW_MOCK_H

#include "Spi_Hw.h"

/** Clears all channel state and restores default availability (all channels). */
void Spi_Hw_MockReset(void);

/** Selects whether Channel is routed to hardware. */
void Spi_Hw_MockSetChannelAvailable(uint8 Channel, boolean Available);

/** TRUE when Spi_Hw_ConfigureChannel() has been applied to the channel. */
boolean Spi_Hw_MockIsConfigured(uint8 Channel);

/** Reads the baud rate last programmed for a channel. */
uint32 Spi_Hw_MockGetBaudRate(uint8 Channel);

/** Reads the chip select last selected for a channel. */
uint8 Spi_Hw_MockGetSelectedDevice(uint8 Channel);

/** Presets the byte that Spi_Hw_TryReadByte() returns. */
void Spi_Hw_MockSetRxByte(uint8 Channel, uint8 Byte);

/** Number of times Spi_Hw_Init() has been called since the last reset. */
uint32 Spi_Hw_MockGetInitCount(void);

/** Number of bytes queued through Spi_Hw_TryWriteByte(). */
uint32 Spi_Hw_MockGetWrittenCount(uint8 Channel);

#endif /* SPI_HW_MOCK_H */
