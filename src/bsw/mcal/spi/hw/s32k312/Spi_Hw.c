/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP S32K312
* Dependencies         : Spi_Hw.h, S32K312.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Spi_Hw.c
 * @brief Spi hardware backend for NXP S32K312 (LPSPI).
 *
 * This file is the only place in the Spi module that knows about LPSPI
 * registers.  Adding a chip means adding a sibling directory with another
 * implementation of Spi_Hw.h; Spi.c is never touched.
 *
 * Mapping notes:
 *  - S32K312 exposes three LPSPI instances; logical channels 0..2 map 1:1 and
 *    channel 3 reports "not available" so a mismatched configuration is
 *    rejected instead of programming a wrong instance.
 *  - Chip select is driven through the LPSPI hardware PCS field (TCR[PCS]).
 *  - Asynchronous transfers are interrupt driven; the board-specific DMA
 *    request routing is not modelled by the platform header, so the DMA enable
 *    registers are left untouched.
 *  - Clock gating is owned by the Mcu/PCC configuration.
 */

#include "Spi_Hw.h"
#include "S32K312.h"

#define SPI_HW_SUPPORTED_CHANNELS   3U
#define SPI_HW_MAX_DIVIDER          255U
#define SPI_HW_FIFO_WATERMARK       1U
#define SPI_HW_TCR_PCS_MASK         (0x7UL)

typedef struct
{
    const uint8* TxData;
    uint8*       RxData;
    uint32       Length;
    uint32       Transferred;
    uint32       Tcr;        /* frame format command word for the channel */
} Spi_Hw_StateType;

static Spi_Hw_StateType Spi_Hw_State[SPI_CHANNEL_COUNT];

/**
 * @brief Maps a logical channel onto its LPSPI instance base address.
 * @param[in] Channel Logical AUTOSAR channel
 * @return Base address, or 0 when the channel is not routed
 */
static uint32 Spi_Hw_GetBase(uint8 Channel)
{
    uint32 base;

    switch (Channel)
    {
        case 0U: base = S32K312_LPSPI0_BASE; break;
        case 1U: base = S32K312_LPSPI1_BASE; break;
        case 2U: base = S32K312_LPSPI2_BASE; break;
        default: base = 0U;                  break;
    }

    return base;
}

/**
 * @brief Builds the TCR frame word from the channel configuration.
 * @param[in] Config Validated channel configuration
 * @return TCR value without chip select
 */
static uint32 Spi_Hw_BuildTcr(const Spi_ChannelConfigType* Config)
{
    uint32 frameBits;
    uint32 tcr = 0U;

    switch (Config->DataMode)
    {
        case SPI_DATA_MODE_16BIT: frameBits = 16U; break;
        case SPI_DATA_MODE_32BIT: frameBits = 32U; break;
        default:                  frameBits = 8U;  break;
    }

    tcr = (frameBits - 1U) & LPSPI_TCR_FRAMESZ_MASK;

    if ((Config->ClockMode == SPI_CLOCK_MODE_2) || (Config->ClockMode == SPI_CLOCK_MODE_3))
    {
        tcr |= LPSPI_TCR_CPOL;
    }
    if ((Config->ClockMode == SPI_CLOCK_MODE_1) || (Config->ClockMode == SPI_CLOCK_MODE_3))
    {
        tcr |= LPSPI_TCR_CPHA;
    }
    if (Config->LsbFirst != FALSE)
    {
        tcr |= LPSPI_TCR_LSBF;
    }

    return tcr;
}

void Spi_Hw_Init(void)
{
    /* LPSPI clock gating is configured by the Mcu/PCC driver. */
}

boolean Spi_Hw_IsChannelAvailable(uint8 Channel)
{
    return (Channel < SPI_HW_SUPPORTED_CHANNELS) ? TRUE : FALSE;
}

void Spi_Hw_ConfigureChannel(uint8 Channel, const Spi_ChannelConfigType* Config)
{
    uint32 base = Spi_Hw_GetBase(Channel);

    if (base == 0U)
    {
        return;
    }

    REG_WRITE32(base + LPSPI_CR_OFF, LPSPI_CR_RST);
    REG_WRITE32(base + LPSPI_CR_OFF, 0U);

    REG_WRITE32(base + LPSPI_CFGR0_OFF, 0U);
    REG_WRITE32(base + LPSPI_CFGR1_OFF, LPSPI_CFGR1_MASTER);
    REG_WRITE32(base + LPSPI_FCR_OFF,
                (uint32)SPI_HW_FIFO_WATERMARK |
                ((uint32)SPI_HW_FIFO_WATERMARK << LPSPI_FCR_TXWATER_SHIFT));
    REG_WRITE32(base + LPSPI_IER_OFF, 0U);
    REG_WRITE32(base + LPSPI_DER_OFF, 0U);

    Spi_Hw_State[Channel].Tcr = Spi_Hw_BuildTcr(Config);
    Spi_Hw_State[Channel].TxData = NULL_PTR;
    Spi_Hw_State[Channel].RxData = NULL_PTR;
    Spi_Hw_State[Channel].Length = 0U;
    Spi_Hw_State[Channel].Transferred = 0U;

    REG_WRITE32(base + LPSPI_TCR_OFF, Spi_Hw_State[Channel].Tcr);
    REG_WRITE32(base + LPSPI_CR_OFF, LPSPI_CR_MEN);

    Spi_Hw_SetBaudRate(Channel, Config->BaudRate);
}

void Spi_Hw_SelectDevice(uint8 Channel, uint8 ChipSelect)
{
    uint32 base = Spi_Hw_GetBase(Channel);

    if (base == 0U)
    {
        return;
    }

    Spi_Hw_State[Channel].Tcr =
        (Spi_Hw_State[Channel].Tcr & (uint32)~LPSPI_TCR_PCS_MASK) |
        (((uint32)ChipSelect & SPI_HW_TCR_PCS_MASK) << LPSPI_TCR_PCS_SHIFT);
}

void Spi_Hw_SetBaudRate(uint8 Channel, uint32 BaudRate)
{
    uint32 base = Spi_Hw_GetBase(Channel);
    uint32 divider;

    if (base == 0U)
    {
        return;
    }

    if (BaudRate == 0U)
    {
        divider = SPI_HW_MAX_DIVIDER;
    }
    else
    {
        divider = (uint32)SPI_REF_CLOCK_HZ / BaudRate;
        divider = (divider == 0U) ? 1U : (divider - 1U);
        if (divider > SPI_HW_MAX_DIVIDER)
        {
            divider = SPI_HW_MAX_DIVIDER;
        }
    }

    REG_WRITE32(base + LPSPI_CCR_OFF,
                (divider & LPSPI_CCR_SCKDIV_MASK) |
                (1UL << LPSPI_CCR_DBT_SHIFT) |
                (divider << LPSPI_CCR_SCKPCS_SHIFT));
}

Std_ReturnType Spi_Hw_TryWriteByte(uint8 Channel, uint8 TxByte)
{
    uint32 base = Spi_Hw_GetBase(Channel);

    if (base == 0U)
    {
        return E_NOT_OK;
    }

    /* TDF: the transmit FIFO can accept at least one more frame. */
    if ((REG_READ32(base + LPSPI_SR_OFF) & LPSPI_SR_TDF) == 0U)
    {
        return E_NOT_OK;
    }

    REG_WRITE32(base + LPSPI_TCR_OFF, Spi_Hw_State[Channel].Tcr);
    REG_WRITE32(base + LPSPI_TDR_OFF, (uint32)TxByte);

    return E_OK;
}

Std_ReturnType Spi_Hw_TryReadByte(uint8 Channel, uint8* RxByte)
{
    uint32 base = Spi_Hw_GetBase(Channel);

    if ((base == 0U) || (RxByte == NULL_PTR))
    {
        return E_NOT_OK;
    }

    /* RDF: the receive FIFO holds at least one frame. */
    if ((REG_READ32(base + LPSPI_SR_OFF) & LPSPI_SR_RDF) == 0U)
    {
        return E_NOT_OK;
    }

    *RxByte = (uint8)(REG_READ32(base + LPSPI_RDR_OFF) & 0xFFU);

    return E_OK;
}

void Spi_Hw_StartAsync(uint8 Channel, const Spi_ChannelConfigType* Config,
                       const uint8* TxData, uint8* RxData, uint32 Length)
{
    uint32 base = Spi_Hw_GetBase(Channel);

    if (base == 0U)
    {
        return;
    }

    Spi_Hw_State[Channel].TxData = TxData;
    Spi_Hw_State[Channel].RxData = RxData;
    Spi_Hw_State[Channel].Length = Length;
    Spi_Hw_State[Channel].Transferred = 0U;

    (void)Config; /* DMA routing is board-specific; interrupt path is used */

    REG_WRITE32(base + LPSPI_IER_OFF, LPSPI_IER_TDIE | LPSPI_IER_RDIE);
}

void Spi_Hw_ServiceAsync(uint8 Channel)
{
    uint32 base = Spi_Hw_GetBase(Channel);
    Spi_Hw_StateType* state = &Spi_Hw_State[Channel];
    uint8 rxByte;

    if (base == 0U)
    {
        return;
    }

    while (state->Transferred < state->Length)
    {
        boolean progress = FALSE;
        uint8 txByte = (state->TxData != NULL_PTR) ? state->TxData[state->Transferred] : 0xFFU;

        if (Spi_Hw_TryWriteByte(Channel, txByte) == E_OK)
        {
            progress = TRUE;
        }

        if (Spi_Hw_TryReadByte(Channel, &rxByte) == E_OK)
        {
            if (state->RxData != NULL_PTR)
            {
                state->RxData[state->Transferred] = rxByte;
            }
            state->Transferred++;
            progress = TRUE;
        }

        if (progress == FALSE)
        {
            break;
        }
    }

    if (state->Transferred >= state->Length)
    {
        REG_WRITE32(base + LPSPI_IER_OFF, 0U);
    }
}

uint32 Spi_Hw_GetTransferred(uint8 Channel)
{
    return (Channel < (uint8)SPI_CHANNEL_COUNT) ? Spi_Hw_State[Channel].Transferred : 0U;
}

void Spi_Hw_StopAsync(uint8 Channel)
{
    uint32 base = Spi_Hw_GetBase(Channel);

    if (base == 0U)
    {
        return;
    }

    REG_WRITE32(base + LPSPI_IER_OFF, 0U);
    REG_WRITE32(base + LPSPI_DER_OFF, 0U);
    Spi_Hw_State[Channel].Length = Spi_Hw_State[Channel].Transferred;
}

void Spi_Hw_DeInitChannel(uint8 Channel)
{
    uint32 base = Spi_Hw_GetBase(Channel);

    if (base == 0U)
    {
        return;
    }

    REG_WRITE32(base + LPSPI_IER_OFF, 0U);
    REG_WRITE32(base + LPSPI_DER_OFF, 0U);
    REG_WRITE32(base + LPSPI_CR_OFF, 0U);
    Spi_Hw_State[Channel].Length = 0U;
    Spi_Hw_State[Channel].Transferred = 0U;
}
