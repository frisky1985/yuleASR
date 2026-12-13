/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : Spi.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Spi_Hw.h
 * @brief Spi hardware backend contract.
 *
 * This header is the ONLY interface between the chip-independent Spi driver
 * logic (src/Spi.c) and the target hardware.  One implementation is selected
 * at build time from hw/<chip>/Spi_Hw.c; see src/bsw/mcal/CMakeLists.txt.
 *
 * The backend owns everything that is physical: instance selection, FIFO
 * handling, chip-select wiring, DMA and interrupt enable bits.  The generic
 * layer owns the AUTOSAR API, parameter validation, job/status bookkeeping and
 * the transfer timeout (it never blocks inside the backend).
 *
 * Rules for backend implementers:
 *  - No AUTOSAR API (Spi_*) may be called from a backend.
 *  - No DET reporting: parameter validation belongs to the generic layer.
 *  - Channel is the logical AUTOSAR channel (index into Spi_Config.ChannelConfig).
 *    The generic layer calls Spi_Hw_IsChannelAvailable() before every other
 *    call, but a backend must still return safely for an unmapped channel.
 *  - TryWriteByte/TryReadByte must never block: they either move one byte and
 *    return E_OK, or return E_NOT_OK when the FIFO cannot accept/provide data.
 */

#ifndef SPI_HW_H
#define SPI_HW_H

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "Std_Types.h"
#include "Spi.h"

/*==================================================================================================
*                                          TYPE DEFINITIONS
==================================================================================================*/

/*==================================================================================================
*                                   FUNCTION PROTOTYPES
==================================================================================================*/

/**
 * @brief One-time module initialization (clock gating, global resets).
 *
 * Called once by Spi_Init() before any per-channel configuration.
 */
void Spi_Hw_Init(void);

/**
 * @brief Reports whether Channel is routed to an SPI instance on this chip.
 * @param[in] Channel Logical AUTOSAR channel
 * @return TRUE if the channel maps to real hardware, FALSE otherwise
 */
boolean Spi_Hw_IsChannelAvailable(uint8 Channel);

/**
 * @brief Applies the frame format, clock mode and FIFO set-up of a channel.
 * @param[in] Channel Logical AUTOSAR channel
 * @param[in] Config  Validated channel configuration
 */
void Spi_Hw_ConfigureChannel(uint8 Channel, const Spi_ChannelConfigType* Config);

/**
 * @brief Selects the peripheral chip select driven by a channel.
 * @param[in] Channel    Logical AUTOSAR channel
 * @param[in] ChipSelect Backend chip-select index
 */
void Spi_Hw_SelectDevice(uint8 Channel, uint8 ChipSelect);

/**
 * @brief Programs the serial clock divider for a channel.
 * @param[in] Channel  Logical AUTOSAR channel
 * @param[in] BaudRate Target baud rate in bit/s
 */
void Spi_Hw_SetBaudRate(uint8 Channel, uint32 BaudRate);

/**
 * @brief Pushes one byte into the transmit FIFO.
 * @param[in] Channel Logical AUTOSAR channel
 * @param[in] TxByte  Byte to transmit
 * @return E_OK when the byte was queued, E_NOT_OK when the FIFO is full
 */
Std_ReturnType Spi_Hw_TryWriteByte(uint8 Channel, uint8 TxByte);

/**
 * @brief Pops one byte from the receive FIFO.
 * @param[in]  Channel Logical AUTOSAR channel
 * @param[out] RxByte  Received byte
 * @return E_OK when a byte was read, E_NOT_OK when no data is available
 */
Std_ReturnType Spi_Hw_TryReadByte(uint8 Channel, uint8* RxByte);

/**
 * @brief Starts a non-blocking (interrupt or DMA driven) transfer.
 *
 * The backend keeps the buffer pointers until the transfer completes or is
 * stopped.  It must not block.
 *
 * @param[in] Channel Logical AUTOSAR channel
 * @param[in] Config  Channel configuration (DMA/interrupt selection)
 * @param[in] TxData  Bytes to send (NULL_PTR sends 0xFF filler)
 * @param[out] RxData Received bytes (NULL_PTR discards)
 * @param[in] Length  Number of bytes
 */
void Spi_Hw_StartAsync(uint8 Channel, const Spi_ChannelConfigType* Config,
                       const uint8* TxData, uint8* RxData, uint32 Length);

/**
 * @brief Moves data between FIFOs and the transfer buffers (ISR context).
 * @param[in] Channel Logical AUTOSAR channel
 */
void Spi_Hw_ServiceAsync(uint8 Channel);

/**
 * @brief Number of bytes completed by the active asynchronous transfer.
 * @param[in] Channel Logical AUTOSAR channel
 * @return Completed byte count
 */
uint32 Spi_Hw_GetTransferred(uint8 Channel);

/**
 * @brief Stops an asynchronous transfer and disables its interrupts/DMA.
 * @param[in] Channel Logical AUTOSAR channel
 */
void Spi_Hw_StopAsync(uint8 Channel);

/**
 * @brief Disables a channel (called from Spi_DeInit()).
 * @param[in] Channel Logical AUTOSAR channel
 */
void Spi_Hw_DeInitChannel(uint8 Channel);

#endif /* SPI_HW_H */
