/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Uart - S32K312 LPUART backend
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *
 * @file    Uart_Hw.c
 * @brief   LPUART0..3 provider for S32K312 (AUTOSAR logical channels 0..3).
 *
 * Limitations (reported through Uart_Hw_CapabilitiesType):
 *  - LPUART supports 8/9-bit frames only; 5/6/7-bit configurations are
 *    rejected instead of being silently mis-programmed.
 *  - Hardware RTS/CTS flow control is not implemented in this provider.
 *  - The LPUART input clock is taken from UART_REF_CLOCK_HZ; PCC gating and
 *    the actual clock tree are owned by Mcu.
 *================================================================================================*/

#include "Uart_Hw.h"
#include "Uart_Cfg.h"
#include "S32K312.h"

#define UART_HW_CHANNELS        (4U)
#define UART_HW_FIFO_DEPTH      (4U)
#define UART_HW_OSR             (16U)
#define UART_HW_SBR_MAX         (0x1FFFU)

static const uint32 Uart_HwBase[UART_HW_CHANNELS] =
{
    S32K312_LPUART0_BASE,
    S32K312_LPUART1_BASE,
    S32K312_LPUART2_BASE,
    S32K312_LPUART3_BASE
};

static const Uart_Hw_CapabilitiesType Uart_HwCapabilities =
{
    UART_HW_CHANNELS,
    UART_HW_FIFO_DEPTH,
    TRUE,       /* DMA request lines are available (BAUD.TDMAE/RDMAE) */
    FALSE,      /* RTS/CTS not implemented */
    FALSE,      /* 5/6/7-bit frames not supported by LPUART */
    TRUE        /* LIN break detect */
};

static boolean Uart_HwValid(Uart_ChannelType Channel)
{
    return (Channel < UART_HW_CHANNELS) ? TRUE : FALSE;
}

static uint32 Uart_HwBaseOf(Uart_ChannelType Channel)
{
    return Uart_HwValid(Channel) ? Uart_HwBase[Channel] : 0U;
}

static uint32 Uart_HwRead(Uart_ChannelType Channel, uint32 Offset)
{
    return REG_READ32(Uart_HwBaseOf(Channel) + Offset);
}

static void Uart_HwWrite(Uart_ChannelType Channel, uint32 Offset, uint32 Value)
{
    REG_WRITE32(Uart_HwBaseOf(Channel) + Offset, Value);
}

static Std_ReturnType Uart_HwComputeBaud(uint32 BaudRate, uint32* BaudValue)
{
    uint32 sbr;

    if ((BaudRate == 0U) || (BaudValue == NULL_PTR))
    {
        return E_NOT_OK;
    }

    /* SBR = round(fck / (Baud * OSR)) using integer arithmetic. */
    sbr = (UART_REF_CLOCK_HZ + (BaudRate * (UART_HW_OSR / 2U))) /
          (BaudRate * UART_HW_OSR);

    if ((sbr == 0U) || (sbr > UART_HW_SBR_MAX))
    {
        return E_NOT_OK;
    }

    *BaudValue = ((uint32)UART_HW_OSR << LPUART_BAUD_OSR_SHIFT) | (sbr & LPUART_BAUD_SBR_MASK);
    return E_OK;
}

void Uart_Hw_Init(void)
{
    /* Clock gating and pin muxing are owned by Mcu/Port. */
}

const Uart_Hw_CapabilitiesType* Uart_Hw_GetCapabilities(void)
{
    return &Uart_HwCapabilities;
}

boolean Uart_Hw_IsChannelAvailable(Uart_ChannelType Channel)
{
    return Uart_HwValid(Channel);
}

Std_ReturnType Uart_Hw_InitChannel(Uart_ChannelType Channel, const Uart_ChannelConfigType* Config)
{
    uint32 baudValue;
    uint32 ctrl = 0U;
    uint32 fifo = 0U;
    uint32 baud;

    if ((Uart_HwValid(Channel) == FALSE) || (Config == NULL_PTR))
    {
        return E_NOT_OK;
    }

    if ((Config->DataBits != UART_DATA_BITS_8) ||
        (Config->HwHandshake != UART_HW_HANDSHAKE_NONE) ||
        (Config->StopBits == UART_STOP_BITS_1_5))
    {
        return E_NOT_OK;
    }

    if (Uart_HwComputeBaud(Config->BaudRate, &baudValue) != E_OK)
    {
        return E_NOT_OK;
    }

    /* Soft reset, then release. */
    Uart_HwWrite(Channel, LPUART_GLOBAL_OFF, LPUART_GLOBAL_RST);
    Uart_HwWrite(Channel, LPUART_GLOBAL_OFF, 0U);

    /* Frame format. */
    ctrl = LPUART_CTRL_TE | LPUART_CTRL_RE;
    if (Config->Parity != UART_PARITY_NONE)
    {
        ctrl |= LPUART_CTRL_PE;
        if (Config->Parity == UART_PARITY_ODD)
        {
            ctrl |= LPUART_CTRL_PT;
        }
    }
    if (Config->OpMode == UART_MODE_INTERRUPT)
    {
        ctrl |= (LPUART_CTRL_TIE | LPUART_CTRL_RIE |
                 LPUART_CTRL_ORIE | LPUART_CTRL_FEIE |
                 LPUART_CTRL_PEIE | LPUART_CTRL_NEIE);
    }
    Uart_HwWrite(Channel, LPUART_CTRL_OFF, ctrl);

    /* Baud rate + stop bits + DMA request lines. */
    baud = baudValue;
    if (Config->StopBits == UART_STOP_BITS_2)
    {
        baud |= LPUART_BAUD_SBNS;
    }
    if (Config->DmaEnabled != FALSE)
    {
        baud |= (LPUART_BAUD_TDMAE | LPUART_BAUD_RDMAE);
    }
    Uart_HwWrite(Channel, LPUART_BAUD_OFF, baud);

    /* FIFO: clamp ECUC thresholds to the 4-entry hardware depth. */
    if (Config->FifoMode == UART_FIFO_ENABLED)
    {
        uint32 txWater = (Config->TxFifoThreshold > (UART_HW_FIFO_DEPTH - 1U)) ?
                         (UART_HW_FIFO_DEPTH - 1U) : Config->TxFifoThreshold;
        uint32 rxWater = (Config->RxFifoThreshold > (UART_HW_FIFO_DEPTH - 1U)) ?
                         (UART_HW_FIFO_DEPTH - 1U) : Config->RxFifoThreshold;

        fifo = LPUART_FIFO_TXFE | LPUART_FIFO_RXFE;
        Uart_HwWrite(Channel, LPUART_WATER_OFF,
                     (txWater & LPUART_WATER_TXWATER_MASK) |
                     ((rxWater << LPUART_WATER_RXWATER_SHIFT) & LPUART_WATER_RXWATER_MASK));
    }
    Uart_HwWrite(Channel, LPUART_FIFO_OFF, fifo);

    /* Clear stale status flags (write-one-to-clear). */
    Uart_HwWrite(Channel, LPUART_STAT_OFF,
                 LPUART_STAT_OR | LPUART_STAT_FE | LPUART_STAT_NF |
                 LPUART_STAT_PF | LPUART_STAT_LBKDIF);

    return E_OK;
}

void Uart_Hw_DeInitChannel(Uart_ChannelType Channel)
{
    if (Uart_HwValid(Channel) != FALSE)
    {
        Uart_HwWrite(Channel, LPUART_CTRL_OFF, 0U);
        Uart_HwWrite(Channel, LPUART_BAUD_OFF, 0U);
    }
}

Std_ReturnType Uart_Hw_SetBaudRate(Uart_ChannelType Channel, uint32 BaudRate)
{
    uint32 baudValue;
    uint32 baud;

    if (Uart_HwValid(Channel) == FALSE)
    {
        return E_NOT_OK;
    }

    if (Uart_HwComputeBaud(BaudRate, &baudValue) != E_OK)
    {
        return E_NOT_OK;
    }

    baud = Uart_HwRead(Channel, LPUART_BAUD_OFF);
    baud &= (uint32)~(LPUART_BAUD_SBR_MASK | LPUART_BAUD_OSR_MASK);
    baud |= baudValue;
    Uart_HwWrite(Channel, LPUART_BAUD_OFF, baud);

    return E_OK;
}

boolean Uart_Hw_IsTxReady(Uart_ChannelType Channel)
{
    if (Uart_HwValid(Channel) == FALSE)
    {
        return FALSE;
    }
    return ((Uart_HwRead(Channel, LPUART_STAT_OFF) & LPUART_STAT_TDRE) != 0U) ? TRUE : FALSE;
}

boolean Uart_Hw_IsTxComplete(Uart_ChannelType Channel)
{
    if (Uart_HwValid(Channel) == FALSE)
    {
        return TRUE;
    }
    return ((Uart_HwRead(Channel, LPUART_STAT_OFF) & LPUART_STAT_TC) != 0U) ? TRUE : FALSE;
}

void Uart_Hw_WriteByte(Uart_ChannelType Channel, uint8 Data)
{
    if (Uart_HwValid(Channel) != FALSE)
    {
        Uart_HwWrite(Channel, LPUART_DATA_OFF, (uint32)Data);
    }
}

boolean Uart_Hw_IsRxReady(Uart_ChannelType Channel)
{
    if (Uart_HwValid(Channel) == FALSE)
    {
        return FALSE;
    }
    return ((Uart_HwRead(Channel, LPUART_STAT_OFF) & LPUART_STAT_RDRF) != 0U) ? TRUE : FALSE;
}

uint8 Uart_Hw_ReadByte(Uart_ChannelType Channel)
{
    if (Uart_HwValid(Channel) == FALSE)
    {
        return 0U;
    }
    return (uint8)(Uart_HwRead(Channel, LPUART_DATA_OFF) & LPUART_DATA_MASK);
}

boolean Uart_Hw_HasOverrun(Uart_ChannelType Channel)
{
    if (Uart_HwValid(Channel) == FALSE)
    {
        return FALSE;
    }
    return ((Uart_HwRead(Channel, LPUART_STAT_OFF) & LPUART_STAT_OR) != 0U) ? TRUE : FALSE;
}

boolean Uart_Hw_HasBreak(Uart_ChannelType Channel)
{
    if (Uart_HwValid(Channel) == FALSE)
    {
        return FALSE;
    }
    return ((Uart_HwRead(Channel, LPUART_STAT_OFF) & LPUART_STAT_LBKDIF) != 0U) ? TRUE : FALSE;
}

void Uart_Hw_ClearErrors(Uart_ChannelType Channel)
{
    if (Uart_HwValid(Channel) != FALSE)
    {
        Uart_HwWrite(Channel, LPUART_STAT_OFF,
                     LPUART_STAT_OR | LPUART_STAT_FE | LPUART_STAT_NF |
                     LPUART_STAT_PF | LPUART_STAT_LBKDIF);
    }
}

void Uart_Hw_SetTxInterrupt(Uart_ChannelType Channel, boolean Enable)
{
    uint32 ctrl;

    if (Uart_HwValid(Channel) == FALSE)
    {
        return;
    }

    ctrl = Uart_HwRead(Channel, LPUART_CTRL_OFF);
    if (Enable != FALSE)
    {
        ctrl |= LPUART_CTRL_TIE;
    }
    else
    {
        ctrl &= (uint32)~LPUART_CTRL_TIE;
    }
    Uart_HwWrite(Channel, LPUART_CTRL_OFF, ctrl);
}

void Uart_Hw_SetRxInterrupt(Uart_ChannelType Channel, boolean Enable)
{
    uint32 ctrl;

    if (Uart_HwValid(Channel) == FALSE)
    {
        return;
    }

    ctrl = Uart_HwRead(Channel, LPUART_CTRL_OFF);
    if (Enable != FALSE)
    {
        ctrl |= LPUART_CTRL_RIE;
    }
    else
    {
        ctrl &= (uint32)~LPUART_CTRL_RIE;
    }
    Uart_HwWrite(Channel, LPUART_CTRL_OFF, ctrl);
}

void Uart_Hw_SetInterrupts(Uart_ChannelType Channel, boolean Enable)
{
    uint32 ctrl;

    if (Uart_HwValid(Channel) == FALSE)
    {
        return;
    }

    ctrl = Uart_HwRead(Channel, LPUART_CTRL_OFF);
    if (Enable != FALSE)
    {
        ctrl |= (LPUART_CTRL_TIE | LPUART_CTRL_RIE);
    }
    else
    {
        ctrl &= (uint32)~(LPUART_CTRL_TIE | LPUART_CTRL_RIE);
    }
    Uart_HwWrite(Channel, LPUART_CTRL_OFF, ctrl);
}

void Uart_Hw_ClearFifo(Uart_ChannelType Channel)
{
    if (Uart_HwValid(Channel) != FALSE)
    {
        Uart_HwWrite(Channel, LPUART_FIFO_OFF, LPUART_FIFO_TXFLUSH | LPUART_FIFO_RXFLUSH);
    }
}

void Uart_Hw_SetDmaRequest(Uart_ChannelType Channel, boolean TxEnable, boolean RxEnable)
{
    uint32 baud;

    if (Uart_HwValid(Channel) == FALSE)
    {
        return;
    }

    baud = Uart_HwRead(Channel, LPUART_BAUD_OFF);
    if (TxEnable != FALSE)
    {
        baud |= LPUART_BAUD_TDMAE;
    }
    else
    {
        baud &= (uint32)~LPUART_BAUD_TDMAE;
    }
    if (RxEnable != FALSE)
    {
        baud |= LPUART_BAUD_RDMAE;
    }
    else
    {
        baud &= (uint32)~LPUART_BAUD_RDMAE;
    }
    Uart_HwWrite(Channel, LPUART_BAUD_OFF, baud);
}

uintptr Uart_Hw_GetDataAddress(Uart_ChannelType Channel)
{
    if (Uart_HwValid(Channel) == FALSE)
    {
        return (uintptr)0U;
    }
    return (uintptr)(Uart_HwBase[Channel] + LPUART_DATA_OFF);
}
