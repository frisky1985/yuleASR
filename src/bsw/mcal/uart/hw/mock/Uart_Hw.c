/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Uart - mock hardware backend
 *
 * (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
 * All Rights Reserved.
 *
 * @file    Uart_Hw.c
 * @brief   Deterministic in-memory implementation of Uart_Hw.h for host tests.
 *================================================================================================*/

#include "Uart_Hw.h"
#include "Uart_Hw_Mock.h"

#define UART_MOCK_CHANNELS      (4U)
#define UART_MOCK_QUEUE_DEPTH   (256U)

typedef struct
{
    boolean Available;
    boolean Configured;
    boolean BaudRateFails;
    uint32  BaudRate;
    uint32  InitCount;

    boolean TxReady;
    boolean TxComplete;
    uint8   RxReadyMode;        /* 0 = follow queue, 1 = force ready, 2 = force not ready */
    boolean Overrun;
    boolean BreakFlag;

    boolean TxInterruptEnabled;
    boolean RxInterruptEnabled;
    boolean DmaTxEnabled;
    boolean DmaRxEnabled;

    uint8   TxQueue[UART_MOCK_QUEUE_DEPTH];
    uint32  TxCount;
    uint8   RxQueue[UART_MOCK_QUEUE_DEPTH];
    uint32  RxHead;
    uint32  RxCount;
    uint32  ReadCount;

    uintptr DataAddress;
} Uart_MockStateType;

static Uart_MockStateType Uart_MockState[UART_MOCK_CHANNELS];

static const Uart_Hw_CapabilitiesType Uart_MockCapabilities =
{
    UART_MOCK_CHANNELS,
    4U,         /* FIFO depth: S32K312 LPUART is 4 entries */
    TRUE,
    FALSE,      /* hardware flow control not modelled */
    FALSE,      /* 5/6/7 data bits not modelled */
    TRUE
};

static boolean Uart_MockValid(uint8 Channel)
{
    return (Channel < UART_MOCK_CHANNELS) ? TRUE : FALSE;
}

void Uart_Hw_MockReset(void)
{
    uint8 channel;

    for (channel = 0U; channel < UART_MOCK_CHANNELS; channel++)
    {
        Uart_MockStateType* state = &Uart_MockState[channel];

        state->Available          = TRUE;
        state->Configured         = FALSE;
        state->BaudRateFails      = FALSE;
        state->BaudRate           = 0U;
        state->InitCount          = 0U;
        state->TxReady            = TRUE;
        state->TxComplete         = TRUE;
        state->RxReadyMode        = 0U;
        state->Overrun            = FALSE;
        state->BreakFlag          = FALSE;
        state->TxInterruptEnabled = FALSE;
        state->RxInterruptEnabled = FALSE;
        state->DmaTxEnabled       = FALSE;
        state->DmaRxEnabled       = FALSE;
        state->TxCount            = 0U;
        state->RxHead             = 0U;
        state->RxCount            = 0U;
        state->ReadCount          = 0U;
        state->DataAddress        = (uintptr)(0x40000000UL + ((uint32)channel * 0x1000UL));
    }
}

void Uart_Hw_Init(void)
{
    /* No global hardware to initialise. Tests call Uart_Hw_MockReset()
     * in setUp so they can pre-configure channel availability. */
}

const Uart_Hw_CapabilitiesType* Uart_Hw_GetCapabilities(void)
{
    return &Uart_MockCapabilities;
}

boolean Uart_Hw_IsChannelAvailable(Uart_ChannelType Channel)
{
    return Uart_MockValid(Channel) ? Uart_MockState[Channel].Available : FALSE;
}

Std_ReturnType Uart_Hw_InitChannel(Uart_ChannelType Channel, const Uart_ChannelConfigType* Config)
{
    Uart_MockStateType* state;

    if ((Uart_MockValid(Channel) == FALSE) || (Config == NULL_PTR))
    {
        return E_NOT_OK;
    }

    state = &Uart_MockState[Channel];

    if ((state->Available == FALSE) || (Config->BaudRate == 0U) || (state->BaudRateFails != FALSE))
    {
        return E_NOT_OK;
    }

    state->Configured         = TRUE;
    state->BaudRate           = Config->BaudRate;
    state->InitCount++;
    state->TxReady            = TRUE;
    state->TxComplete         = TRUE;
    state->RxReadyMode        = 0U;
    state->Overrun            = FALSE;
    state->BreakFlag          = FALSE;
    state->TxInterruptEnabled = FALSE;
    state->RxInterruptEnabled = FALSE;
    state->DmaTxEnabled       = FALSE;
    state->DmaRxEnabled       = FALSE;
    state->TxCount            = 0U;
    state->RxHead             = 0U;
    state->RxCount            = 0U;

    return E_OK;
}

void Uart_Hw_DeInitChannel(Uart_ChannelType Channel)
{
    if (Uart_MockValid(Channel) != FALSE)
    {
        Uart_MockState[Channel].Configured = FALSE;
    }
}

Std_ReturnType Uart_Hw_SetBaudRate(Uart_ChannelType Channel, uint32 BaudRate)
{
    Uart_MockStateType* state;

    if ((Uart_MockValid(Channel) == FALSE) || (BaudRate == 0U))
    {
        return E_NOT_OK;
    }

    state = &Uart_MockState[Channel];
    if ((state->Configured == FALSE) || (state->BaudRateFails != FALSE))
    {
        return E_NOT_OK;
    }

    state->BaudRate = BaudRate;
    return E_OK;
}

boolean Uart_Hw_IsTxReady(Uart_ChannelType Channel)
{
    return Uart_MockValid(Channel) ? Uart_MockState[Channel].TxReady : FALSE;
}

boolean Uart_Hw_IsTxComplete(Uart_ChannelType Channel)
{
    return Uart_MockValid(Channel) ? Uart_MockState[Channel].TxComplete : TRUE;
}

void Uart_Hw_WriteByte(Uart_ChannelType Channel, uint8 Data)
{
    Uart_MockStateType* state;

    if (Uart_MockValid(Channel) == FALSE)
    {
        return;
    }

    state = &Uart_MockState[Channel];
    if (state->TxCount < UART_MOCK_QUEUE_DEPTH)
    {
        state->TxQueue[state->TxCount] = Data;
    }
    state->TxCount++;
}

boolean Uart_Hw_IsRxReady(Uart_ChannelType Channel)
{
    Uart_MockStateType* state;

    if (Uart_MockValid(Channel) == FALSE)
    {
        return FALSE;
    }

    state = &Uart_MockState[Channel];
    if (state->RxReadyMode == 1U)
    {
        return TRUE;
    }
    if (state->RxReadyMode == 2U)
    {
        return FALSE;
    }
    return (state->RxCount > 0U) ? TRUE : FALSE;
}

uint8 Uart_Hw_ReadByte(Uart_ChannelType Channel)
{
    Uart_MockStateType* state;
    uint8 data = 0U;

    if (Uart_MockValid(Channel) == FALSE)
    {
        return 0U;
    }

    state = &Uart_MockState[Channel];
    if (state->RxCount > 0U)
    {
        data = state->RxQueue[state->RxHead];
        state->RxHead = (state->RxHead + 1U) % UART_MOCK_QUEUE_DEPTH;
        state->RxCount--;
    }
    state->ReadCount++;
    return data;
}

boolean Uart_Hw_HasOverrun(Uart_ChannelType Channel)
{
    return Uart_MockValid(Channel) ? Uart_MockState[Channel].Overrun : FALSE;
}

boolean Uart_Hw_HasBreak(Uart_ChannelType Channel)
{
    return Uart_MockValid(Channel) ? Uart_MockState[Channel].BreakFlag : FALSE;
}

void Uart_Hw_ClearErrors(Uart_ChannelType Channel)
{
    if (Uart_MockValid(Channel) != FALSE)
    {
        Uart_MockState[Channel].Overrun   = FALSE;
        Uart_MockState[Channel].BreakFlag = FALSE;
    }
}

void Uart_Hw_SetTxInterrupt(Uart_ChannelType Channel, boolean Enable)
{
    if (Uart_MockValid(Channel) != FALSE)
    {
        Uart_MockState[Channel].TxInterruptEnabled = Enable;
    }
}

void Uart_Hw_SetRxInterrupt(Uart_ChannelType Channel, boolean Enable)
{
    if (Uart_MockValid(Channel) != FALSE)
    {
        Uart_MockState[Channel].RxInterruptEnabled = Enable;
    }
}

void Uart_Hw_SetInterrupts(Uart_ChannelType Channel, boolean Enable)
{
    if (Uart_MockValid(Channel) != FALSE)
    {
        Uart_MockState[Channel].TxInterruptEnabled = Enable;
        Uart_MockState[Channel].RxInterruptEnabled = Enable;
    }
}

void Uart_Hw_ClearFifo(Uart_ChannelType Channel)
{
    if (Uart_MockValid(Channel) != FALSE)
    {
        Uart_MockState[Channel].TxCount = 0U;
        Uart_MockState[Channel].RxHead  = 0U;
        Uart_MockState[Channel].RxCount = 0U;
    }
}

void Uart_Hw_SetDmaRequest(Uart_ChannelType Channel, boolean TxEnable, boolean RxEnable)
{
    if (Uart_MockValid(Channel) != FALSE)
    {
        Uart_MockState[Channel].DmaTxEnabled = TxEnable;
        Uart_MockState[Channel].DmaRxEnabled = RxEnable;
    }
}

uintptr Uart_Hw_GetDataAddress(Uart_ChannelType Channel)
{
    return Uart_MockValid(Channel) ? Uart_MockState[Channel].DataAddress : (uintptr)0U;
}

/*--------------------------------------------------------------------------------------------------
 * Test control / observation
 *------------------------------------------------------------------------------------------------*/
void Uart_Hw_MockSetChannelAvailable(uint8 Channel, boolean Available)
{
    if (Uart_MockValid(Channel) != FALSE)
    {
        Uart_MockState[Channel].Available = Available;
    }
}

void Uart_Hw_MockSetBaudRateFails(uint8 Channel, boolean Fail)
{
    if (Uart_MockValid(Channel) != FALSE)
    {
        Uart_MockState[Channel].BaudRateFails = Fail;
    }
}

void Uart_Hw_MockSetTxReady(uint8 Channel, boolean Ready)
{
    if (Uart_MockValid(Channel) != FALSE)
    {
        Uart_MockState[Channel].TxReady = Ready;
    }
}

void Uart_Hw_MockSetTxComplete(uint8 Channel, boolean Complete)
{
    if (Uart_MockValid(Channel) != FALSE)
    {
        Uart_MockState[Channel].TxComplete = Complete;
    }
}

void Uart_Hw_MockSetRxReady(uint8 Channel, boolean Ready)
{
    if (Uart_MockValid(Channel) != FALSE)
    {
        Uart_MockState[Channel].RxReadyMode = (Ready != FALSE) ? 1U : 2U;
    }
}

void Uart_Hw_MockSetOverrun(uint8 Channel, boolean Set)
{
    if (Uart_MockValid(Channel) != FALSE)
    {
        Uart_MockState[Channel].Overrun = Set;
    }
}

void Uart_Hw_MockSetBreak(uint8 Channel, boolean Set)
{
    if (Uart_MockValid(Channel) != FALSE)
    {
        Uart_MockState[Channel].BreakFlag = Set;
    }
}

void Uart_Hw_MockPushRxByte(uint8 Channel, uint8 Data)
{
    Uart_MockStateType* state;

    if (Uart_MockValid(Channel) == FALSE)
    {
        return;
    }

    state = &Uart_MockState[Channel];
    if (state->RxCount < UART_MOCK_QUEUE_DEPTH)
    {
        uint32 tail = (state->RxHead + state->RxCount) % UART_MOCK_QUEUE_DEPTH;
        state->RxQueue[tail] = Data;
        state->RxCount++;
    }
}

uint8 Uart_Hw_MockGetInitCount(uint8 Channel)
{
    return Uart_MockValid(Channel) ? (uint8)Uart_MockState[Channel].InitCount : 0U;
}

boolean Uart_Hw_MockIsConfigured(uint8 Channel)
{
    return Uart_MockValid(Channel) ? Uart_MockState[Channel].Configured : FALSE;
}

uint32 Uart_Hw_MockGetBaudRate(uint8 Channel)
{
    return Uart_MockValid(Channel) ? Uart_MockState[Channel].BaudRate : 0U;
}

uint32 Uart_Hw_MockGetTxByteCount(uint8 Channel)
{
    return Uart_MockValid(Channel) ? Uart_MockState[Channel].TxCount : 0U;
}

uint8 Uart_Hw_MockGetTxByte(uint8 Channel, uint32 Index)
{
    if ((Uart_MockValid(Channel) == FALSE) || (Index >= UART_MOCK_QUEUE_DEPTH))
    {
        return 0U;
    }
    return Uart_MockState[Channel].TxQueue[Index];
}

uint32 Uart_Hw_MockGetReadCount(uint8 Channel)
{
    return Uart_MockValid(Channel) ? Uart_MockState[Channel].ReadCount : 0U;
}

boolean Uart_Hw_MockIsTxInterruptEnabled(uint8 Channel)
{
    return Uart_MockValid(Channel) ? Uart_MockState[Channel].TxInterruptEnabled : FALSE;
}

boolean Uart_Hw_MockIsRxInterruptEnabled(uint8 Channel)
{
    return Uart_MockValid(Channel) ? Uart_MockState[Channel].RxInterruptEnabled : FALSE;
}

boolean Uart_Hw_MockIsDmaTxEnabled(uint8 Channel)
{
    return Uart_MockValid(Channel) ? Uart_MockState[Channel].DmaTxEnabled : FALSE;
}

boolean Uart_Hw_MockIsDmaRxEnabled(uint8 Channel)
{
    return Uart_MockValid(Channel) ? Uart_MockState[Channel].DmaRxEnabled : FALSE;
}

uintptr Uart_Hw_MockGetDataAddress(uint8 Channel)
{
    return Uart_Hw_GetDataAddress(Channel);
}
