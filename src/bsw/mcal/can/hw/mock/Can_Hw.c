/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : host / SIL
* Dependencies         : Can_Hw.h, Can_Hw_Mock.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Can_Hw.c
 * @brief In-memory Can hardware backend used by host unit tests and SIL.
 *
 * The backend models the observable FlexCAN behaviour the generic driver
 * relies on: mailbox availability, flag registers, error counters and the
 * bus-off/wakeup status bits.  It never touches real registers.
 */

#include "Can_Hw.h"
#include "Can_Hw_Mock.h"

#define CAN_HW_MOCK_MAX_MB   32U

typedef struct
{
    boolean  Available;
    boolean  Configured;
    boolean  InitFails;
    boolean  ModeFails;
    boolean  Started;
    boolean  InterruptsEnabled;
    boolean  BusOffInterruptEnabled;
    boolean  TxMailboxFree[CAN_HW_MOCK_MAX_MB];
    uint32   TxFlags;
    uint32   RxFlags;
    uint8    TxErrorCounter;
    uint8    RxErrorCounter;
    boolean  BusOff;
    boolean  BusOffCleared;
    boolean  Wakeup;
    uint32   WriteCount;
    uint8    LastMailbox;
    uint32   LastId;
    uint8    LastDlc;
    boolean  LastFd;
    uint8    LastPayload[64];
} Can_Hw_MockControllerType;

static Can_Hw_MockControllerType Can_Hw_MockController[CAN_NUM_CONTROLLERS];
static uint32 Can_Hw_MockInitCount;

void Can_Hw_MockReset(void)
{
    uint8 ctrl;
    uint8 mb;

    for (ctrl = 0U; ctrl < (uint8)CAN_NUM_CONTROLLERS; ctrl++)
    {
        Can_Hw_MockController[ctrl].Available = TRUE;
        Can_Hw_MockController[ctrl].Configured = FALSE;
        Can_Hw_MockController[ctrl].InitFails = FALSE;
        Can_Hw_MockController[ctrl].ModeFails = FALSE;
        Can_Hw_MockController[ctrl].Started = FALSE;
        Can_Hw_MockController[ctrl].InterruptsEnabled = FALSE;
        Can_Hw_MockController[ctrl].BusOffInterruptEnabled = FALSE;
        Can_Hw_MockController[ctrl].TxFlags = 0U;
        Can_Hw_MockController[ctrl].RxFlags = 0U;
        Can_Hw_MockController[ctrl].TxErrorCounter = 0U;
        Can_Hw_MockController[ctrl].RxErrorCounter = 0U;
        Can_Hw_MockController[ctrl].BusOff = FALSE;
        Can_Hw_MockController[ctrl].BusOffCleared = FALSE;
        Can_Hw_MockController[ctrl].Wakeup = FALSE;
        Can_Hw_MockController[ctrl].WriteCount = 0U;
        Can_Hw_MockController[ctrl].LastMailbox = 0U;
        Can_Hw_MockController[ctrl].LastId = 0U;
        Can_Hw_MockController[ctrl].LastDlc = 0U;
        Can_Hw_MockController[ctrl].LastFd = FALSE;

        for (mb = 0U; mb < (uint8)CAN_HW_MOCK_MAX_MB; mb++)
        {
            Can_Hw_MockController[ctrl].TxMailboxFree[mb] = TRUE;
        }
        for (mb = 0U; mb < 64U; mb++)
        {
            Can_Hw_MockController[ctrl].LastPayload[mb] = 0U;
        }
    }

    Can_Hw_MockInitCount = 0U;
}

void Can_Hw_MockSetControllerAvailable(uint8 Controller, boolean Available)
{
    if (Controller < CAN_NUM_CONTROLLERS)
    {
        Can_Hw_MockController[Controller].Available = Available;
    }
}

void Can_Hw_MockSetInitFails(uint8 Controller, boolean Fails)
{
    if (Controller < CAN_NUM_CONTROLLERS)
    {
        Can_Hw_MockController[Controller].InitFails = Fails;
    }
}

void Can_Hw_MockSetModeFails(uint8 Controller, boolean Fails)
{
    if (Controller < CAN_NUM_CONTROLLERS)
    {
        Can_Hw_MockController[Controller].ModeFails = Fails;
    }
}

void Can_Hw_MockSetTxMailboxFree(uint8 Controller, uint8 MbIndex, boolean Free)
{
    if ((Controller < CAN_NUM_CONTROLLERS) && (MbIndex < CAN_HW_MOCK_MAX_MB))
    {
        Can_Hw_MockController[Controller].TxMailboxFree[MbIndex] = Free;
    }
}

void Can_Hw_MockSetTxFlags(uint8 Controller, uint32 Flags)
{
    if (Controller < CAN_NUM_CONTROLLERS)
    {
        Can_Hw_MockController[Controller].TxFlags = Flags;
    }
}

void Can_Hw_MockSetRxFlags(uint8 Controller, uint32 Flags)
{
    if (Controller < CAN_NUM_CONTROLLERS)
    {
        Can_Hw_MockController[Controller].RxFlags = Flags;
    }
}

void Can_Hw_MockSetErrorCounters(uint8 Controller, uint8 TxErrorCounter, uint8 RxErrorCounter)
{
    if (Controller < CAN_NUM_CONTROLLERS)
    {
        Can_Hw_MockController[Controller].TxErrorCounter = TxErrorCounter;
        Can_Hw_MockController[Controller].RxErrorCounter = RxErrorCounter;
    }
}

void Can_Hw_MockSetBusOff(uint8 Controller, boolean BusOff)
{
    if (Controller < CAN_NUM_CONTROLLERS)
    {
        Can_Hw_MockController[Controller].BusOff = BusOff;
    }
}

void Can_Hw_MockSetWakeup(uint8 Controller, boolean Wakeup)
{
    if (Controller < CAN_NUM_CONTROLLERS)
    {
        Can_Hw_MockController[Controller].Wakeup = Wakeup;
    }
}

uint32 Can_Hw_MockGetInitCount(void)
{
    return Can_Hw_MockInitCount;
}

boolean Can_Hw_MockIsConfigured(uint8 Controller)
{
    return (Controller < CAN_NUM_CONTROLLERS) ? Can_Hw_MockController[Controller].Configured : FALSE;
}

boolean Can_Hw_MockIsStarted(uint8 Controller)
{
    return (Controller < CAN_NUM_CONTROLLERS) ? Can_Hw_MockController[Controller].Started : FALSE;
}

boolean Can_Hw_MockIsInterruptsEnabled(uint8 Controller)
{
    return (Controller < CAN_NUM_CONTROLLERS) ? Can_Hw_MockController[Controller].InterruptsEnabled : FALSE;
}

boolean Can_Hw_MockIsBusOffInterruptEnabled(uint8 Controller)
{
    return (Controller < CAN_NUM_CONTROLLERS) ? Can_Hw_MockController[Controller].BusOffInterruptEnabled : FALSE;
}

uint32 Can_Hw_MockGetWriteCount(uint8 Controller)
{
    return (Controller < CAN_NUM_CONTROLLERS) ? Can_Hw_MockController[Controller].WriteCount : 0U;
}

uint8 Can_Hw_MockGetLastMailbox(uint8 Controller)
{
    return (Controller < CAN_NUM_CONTROLLERS) ? Can_Hw_MockController[Controller].LastMailbox : 0U;
}

uint32 Can_Hw_MockGetLastId(uint8 Controller)
{
    return (Controller < CAN_NUM_CONTROLLERS) ? Can_Hw_MockController[Controller].LastId : 0U;
}

uint8 Can_Hw_MockGetLastDlc(uint8 Controller)
{
    return (Controller < CAN_NUM_CONTROLLERS) ? Can_Hw_MockController[Controller].LastDlc : 0U;
}

boolean Can_Hw_MockGetLastFd(uint8 Controller)
{
    return (Controller < CAN_NUM_CONTROLLERS) ? Can_Hw_MockController[Controller].LastFd : FALSE;
}

uint8 Can_Hw_MockGetLastPayloadByte(uint8 Controller, uint8 Index)
{
    if ((Controller >= CAN_NUM_CONTROLLERS) || (Index >= 64U))
    {
        return 0U;
    }

    return Can_Hw_MockController[Controller].LastPayload[Index];
}

boolean Can_Hw_MockIsBusOffCleared(uint8 Controller)
{
    return (Controller < CAN_NUM_CONTROLLERS) ? Can_Hw_MockController[Controller].BusOffCleared : FALSE;
}

void Can_Hw_Init(void)
{
    Can_Hw_MockInitCount++;
}

boolean Can_Hw_IsControllerAvailable(uint8 Controller)
{
    if (Controller >= CAN_NUM_CONTROLLERS)
    {
        return FALSE;
    }

    return Can_Hw_MockController[Controller].Available;
}

Std_ReturnType Can_Hw_InitController(uint8 Controller, const Can_ControllerConfigType* Config)
{
    (void)Config;

    if (Controller >= CAN_NUM_CONTROLLERS)
    {
        return E_NOT_OK;
    }

    if (Can_Hw_MockController[Controller].InitFails != FALSE)
    {
        return E_NOT_OK;
    }

    Can_Hw_MockController[Controller].Configured = TRUE;
    Can_Hw_MockController[Controller].Started = FALSE;

    return E_OK;
}

Std_ReturnType Can_Hw_SetControllerMode(uint8 Controller, boolean Started)
{
    if (Controller >= CAN_NUM_CONTROLLERS)
    {
        return E_NOT_OK;
    }

    if (Can_Hw_MockController[Controller].ModeFails != FALSE)
    {
        return E_NOT_OK;
    }

    Can_Hw_MockController[Controller].Started = Started;

    return E_OK;
}

void Can_Hw_SetInterruptsEnabled(uint8 Controller, boolean Enabled, boolean BusOffProcessing)
{
    if (Controller >= CAN_NUM_CONTROLLERS)
    {
        return;
    }

    Can_Hw_MockController[Controller].InterruptsEnabled = Enabled;
    Can_Hw_MockController[Controller].BusOffInterruptEnabled =
        ((Enabled != FALSE) && (BusOffProcessing != FALSE)) ? TRUE : FALSE;
}

boolean Can_Hw_IsTxMailboxFree(uint8 Controller, uint8 MbIndex)
{
    if ((Controller >= CAN_NUM_CONTROLLERS) || (MbIndex >= CAN_HW_MOCK_MAX_MB))
    {
        return FALSE;
    }

    return Can_Hw_MockController[Controller].TxMailboxFree[MbIndex];
}

Std_ReturnType Can_Hw_WriteFrame(uint8 Controller, uint8 MbIndex, const Can_PduType* PduInfo)
{
    uint8 i;

    if ((Controller >= CAN_NUM_CONTROLLERS) || (PduInfo == NULL_PTR) ||
        (MbIndex >= CAN_HW_MOCK_MAX_MB))
    {
        return E_NOT_OK;
    }

    Can_Hw_MockController[Controller].WriteCount++;
    Can_Hw_MockController[Controller].LastMailbox = MbIndex;
    Can_Hw_MockController[Controller].LastId = PduInfo->CanId;
    Can_Hw_MockController[Controller].LastDlc = PduInfo->CanDlc;
    Can_Hw_MockController[Controller].LastFd = PduInfo->FdFrame;

    for (i = 0U; (i < PduInfo->CanDlc) && (i < 64U); i++)
    {
        Can_Hw_MockController[Controller].LastPayload[i] =
            (PduInfo->SduPtr != NULL_PTR) ? PduInfo->SduPtr[i] : 0U;
    }

    return E_OK;
}

/**
 * @brief Builds the region mask for a message-buffer range.
 */
static uint32 Can_Hw_MockRegionMask(uint8 FirstMb, uint8 MbCount)
{
    uint32 mask = 0U;
    uint8 i;

    for (i = 0U; i < MbCount; i++)
    {
        uint8 index = (uint8)(FirstMb + i);
        if (index < 32U)
        {
            mask |= (1UL << index);
        }
    }

    return mask;
}

uint32 Can_Hw_GetTxCompleteFlags(uint8 Controller, uint8 FirstMb, uint8 MbCount)
{
    if (Controller >= CAN_NUM_CONTROLLERS)
    {
        return 0U;
    }

    return Can_Hw_MockController[Controller].TxFlags & Can_Hw_MockRegionMask(FirstMb, MbCount);
}

void Can_Hw_ClearTxCompleteFlags(uint8 Controller, uint32 Flags)
{
    if (Controller < CAN_NUM_CONTROLLERS)
    {
        Can_Hw_MockController[Controller].TxFlags &= ~Flags;
    }
}

uint32 Can_Hw_GetRxPendingFlags(uint8 Controller, uint8 FirstMb, uint8 MbCount)
{
    if (Controller >= CAN_NUM_CONTROLLERS)
    {
        return 0U;
    }

    return Can_Hw_MockController[Controller].RxFlags & Can_Hw_MockRegionMask(FirstMb, MbCount);
}

void Can_Hw_ClearRxPendingFlags(uint8 Controller, uint32 Flags)
{
    if (Controller < CAN_NUM_CONTROLLERS)
    {
        Can_Hw_MockController[Controller].RxFlags &= ~Flags;
    }
}

void Can_Hw_GetErrorCounters(uint8 Controller, uint8* TxErrorCounter, uint8* RxErrorCounter)
{
    if (Controller >= CAN_NUM_CONTROLLERS)
    {
        return;
    }

    if (TxErrorCounter != NULL_PTR)
    {
        *TxErrorCounter = Can_Hw_MockController[Controller].TxErrorCounter;
    }
    if (RxErrorCounter != NULL_PTR)
    {
        *RxErrorCounter = Can_Hw_MockController[Controller].RxErrorCounter;
    }
}

boolean Can_Hw_IsBusOff(uint8 Controller)
{
    return (Controller < CAN_NUM_CONTROLLERS) ? Can_Hw_MockController[Controller].BusOff : FALSE;
}

void Can_Hw_ClearBusOff(uint8 Controller)
{
    if (Controller < CAN_NUM_CONTROLLERS)
    {
        Can_Hw_MockController[Controller].BusOffCleared = TRUE;
    }
}

boolean Can_Hw_IsWakeup(uint8 Controller)
{
    return (Controller < CAN_NUM_CONTROLLERS) ? Can_Hw_MockController[Controller].Wakeup : FALSE;
}
