/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP S32K312
* Dependencies         : Can_Hw.h, S32K312.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Can_Hw.c
 * @brief Can hardware backend for NXP S32K312 (FlexCAN).
 *
 * This file is the only place in the Can module that knows about FlexCAN
 * registers.  Adding a chip means adding a sibling directory with another
 * implementation of Can_Hw.h; Can.c is never touched.
 *
 * Mapping notes:
 *  - S32K312 exposes two FlexCAN instances; logical controllers 0 and 1 map
 *    1:1.  Any other controller reports "not available".
 *  - The register offsets and bit fields below follow the FlexCAN layout of
 *    the S32K3 reference manual (MCR/CTRL1/ECR/ESR1/IMASK1/IFLAG1/MB array).
 *  - Clock gating is owned by the Mcu/PCC configuration.
 */

#include "Can_Hw.h"
#include "S32K312.h"

#define CAN_HW_SUPPORTED_CONTROLLERS    2U
#define CAN_HW_TIMEOUT                  10000U
#define CAN_HW_FD_MAX_WORDS             16U

/* FlexCAN register offsets */
#define CAN_HW_MCR_OFF                  (0x00U)
#define CAN_HW_CTRL1_OFF                (0x04U)
#define CAN_HW_ECR_OFF                  (0x1CU)
#define CAN_HW_ESR1_OFF                 (0x20U)
#define CAN_HW_IMASK2_OFF               (0x24U)
#define CAN_HW_IMASK1_OFF               (0x28U)
#define CAN_HW_IFLAG1_OFF               (0x30U)
#define CAN_HW_MB_OFF                   (0x80U)
#define CAN_HW_MB_SIZE                  (16U)

/* MCR bits */
#define CAN_HW_MCR_FRZ                  (0x40000000U)
#define CAN_HW_MCR_HALT                 (0x10000000U)
#define CAN_HW_MCR_NOTRDY               (0x08000000U)
#define CAN_HW_MCR_MAXMB_MASK           (0x0000007FU)

/* CTRL1 fields */
#define CAN_HW_CTRL1_PRESDIV_MASK       (0xFF000000U)
#define CAN_HW_CTRL1_RJW_MASK           (0x00C00000U)
#define CAN_HW_CTRL1_PSEG1_MASK         (0x00380000U)
#define CAN_HW_CTRL1_PSEG2_MASK         (0x00070000U)
#define CAN_HW_CTRL1_PROPSEG_MASK       (0x00000007U)

/* Message-buffer control word */
#define CAN_HW_MB_CODE_MASK             (0x0F000000U)
#define CAN_HW_MB_CODE_TX_INACTIVE      (0x08000000U)
#define CAN_HW_MB_CODE_TX_ACTIVE        (0x00000000U)

/* ESR1 bits */
#define CAN_HW_ESR1_BOFFINT             (0x00000004U)
#define CAN_HW_ESR1_ERRINT              (0x00000002U)
#define CAN_HW_ESR1_WAKINT              (0x00000001U)

/**
 * @brief Maps a logical controller onto its FlexCAN instance base address.
 * @param[in] Controller Logical controller index
 * @return Base address, or 0 when the controller is not routed
 */
static uint32 Can_Hw_GetBase(uint8 Controller)
{
    uint32 base;

    switch (Controller)
    {
        case 0U: base = S32K312_CAN0_BASE; break;
        case 1U: base = S32K312_CAN1_BASE; break;
        default: base = 0U;                break;
    }

    return base;
}

/**
 * @brief Maps a payload length onto the CAN FD DLC code.
 * @param[in] Length Payload length in bytes
 * @return DLC code
 */
static uint8 Can_Hw_FdLengthToDlcCode(uint8 Length)
{
    switch (Length)
    {
        case 12U: return 9U;
        case 16U: return 10U;
        case 20U: return 11U;
        case 24U: return 12U;
        case 32U: return 13U;
        case 48U: return 14U;
        case 64U: return 15U;
        default:  return Length;
    }
}

/**
 * @brief Busy-waits until the controller acknowledges freeze mode.
 * @param[in] Base FlexCAN base address
 * @return E_OK on acknowledge, E_NOT_OK on timeout
 */
static Std_ReturnType Can_Hw_WaitFreezeAck(uint32 Base)
{
    uint32 timeout = CAN_HW_TIMEOUT;

    while ((REG_READ32(Base + CAN_HW_MCR_OFF) & CAN_HW_MCR_FRZ) == 0U)
    {
        if (timeout == 0U)
        {
            return E_NOT_OK;
        }
        timeout--;
    }

    return E_OK;
}

/**
 * @brief Busy-waits until the controller leaves not-ready state.
 * @param[in] Base FlexCAN base address
 * @return E_OK when ready, E_NOT_OK on timeout
 */
static Std_ReturnType Can_Hw_WaitNotReady(uint32 Base)
{
    uint32 timeout = CAN_HW_TIMEOUT;

    while ((REG_READ32(Base + CAN_HW_MCR_OFF) & CAN_HW_MCR_NOTRDY) != 0U)
    {
        if (timeout == 0U)
        {
            return E_NOT_OK;
        }
        timeout--;
    }

    return E_OK;
}

void Can_Hw_Init(void)
{
    /* FlexCAN clock gating is configured by the Mcu/PCC driver. */
}

boolean Can_Hw_IsControllerAvailable(uint8 Controller)
{
    return (Controller < CAN_HW_SUPPORTED_CONTROLLERS) ? TRUE : FALSE;
}

Std_ReturnType Can_Hw_InitController(uint8 Controller, const Can_ControllerConfigType* Config)
{
    uint32 base = Can_Hw_GetBase(Controller);
    const Can_BaudrateConfigType* baudrate;
    uint32 mcr;
    uint32 ctrl1;
    uint32 mb;
    uint8 j;

    if ((base == 0U) || (Config == NULL_PTR) || (Config->BaudrateConfigs == NULL_PTR))
    {
        return E_NOT_OK;
    }

    /* Enable module, then enter freeze mode for configuration. */
    REG_WRITE32(base + CAN_HW_MCR_OFF, 0U);
    mcr = REG_READ32(base + CAN_HW_MCR_OFF);
    mcr |= CAN_HW_MCR_HALT | CAN_HW_MCR_FRZ;
    REG_WRITE32(base + CAN_HW_MCR_OFF, mcr);

    if (Can_Hw_WaitFreezeAck(base) != E_OK)
    {
        return E_NOT_OK;
    }

    /* Largest message-buffer index. */
    mcr = REG_READ32(base + CAN_HW_MCR_OFF);
    mcr &= ~CAN_HW_MCR_MAXMB_MASK;
    mcr |= ((uint32)CAN_NUM_HOH - 1U) & CAN_HW_MCR_MAXMB_MASK;
    REG_WRITE32(base + CAN_HW_MCR_OFF, mcr);

    /* Nominal bit timing. */
    baudrate = &Config->BaudrateConfigs[0];
    ctrl1 = 0U;
    ctrl1 |= ((baudrate->Prescaler - 1U) << 24) & CAN_HW_CTRL1_PRESDIV_MASK;
    ctrl1 |= ((baudrate->SyncJumpWidth - 1U) << 22) & CAN_HW_CTRL1_RJW_MASK;
    ctrl1 |= ((baudrate->PhaseSeg1 - 1U) << 19) & CAN_HW_CTRL1_PSEG1_MASK;
    ctrl1 |= ((baudrate->PhaseSeg2 - 1U) << 16) & CAN_HW_CTRL1_PSEG2_MASK;
    ctrl1 |= ((baudrate->PropSeg - 1U) << 0) & CAN_HW_CTRL1_PROPSEG_MASK;
    REG_WRITE32(base + CAN_HW_CTRL1_OFF, ctrl1);

    /* Invalidate every message buffer. */
    for (j = 0U; j < (uint8)CAN_NUM_HOH; j++)
    {
        mb = base + CAN_HW_MB_OFF + ((uint32)j * CAN_HW_MB_SIZE);
        REG_WRITE32(mb + 0U, CAN_HW_MB_CODE_TX_INACTIVE);
        REG_WRITE32(mb + 4U, 0U);
        REG_WRITE32(mb + 8U, 0U);
        REG_WRITE32(mb + 12U, 0U);
    }

    REG_WRITE32(base + CAN_HW_IFLAG1_OFF, 0xFFFFFFFFU);

    /* Bus-off/error interrupts are optional. */
    REG_WRITE32(base + CAN_HW_IMASK1_OFF,
                (Config->BusOffProcessing != FALSE) ? CAN_HW_ESR1_BOFFINT : 0U);

    return E_OK;
}

Std_ReturnType Can_Hw_SetControllerMode(uint8 Controller, boolean Started)
{
    uint32 base = Can_Hw_GetBase(Controller);
    uint32 mcr;

    if (base == 0U)
    {
        return E_NOT_OK;
    }

    mcr = REG_READ32(base + CAN_HW_MCR_OFF);

    if (Started != FALSE)
    {
        mcr &= ~CAN_HW_MCR_HALT;
        REG_WRITE32(base + CAN_HW_MCR_OFF, mcr);
        return Can_Hw_WaitNotReady(base);
    }

    mcr |= CAN_HW_MCR_HALT | CAN_HW_MCR_FRZ;
    REG_WRITE32(base + CAN_HW_MCR_OFF, mcr);
    return Can_Hw_WaitFreezeAck(base);
}

void Can_Hw_SetInterruptsEnabled(uint8 Controller, boolean Enabled, boolean BusOffProcessing)
{
    uint32 base = Can_Hw_GetBase(Controller);
    uint32 mask;

    if (base == 0U)
    {
        return;
    }

    if (Enabled == FALSE)
    {
        REG_WRITE32(base + CAN_HW_IMASK1_OFF, 0U);
        REG_WRITE32(base + CAN_HW_IMASK2_OFF, 0U);
        return;
    }

    mask = (BusOffProcessing != FALSE) ? (CAN_HW_ESR1_BOFFINT | CAN_HW_ESR1_ERRINT) : 0U;
    REG_WRITE32(base + CAN_HW_IMASK1_OFF, mask);
}

boolean Can_Hw_IsTxMailboxFree(uint8 Controller, uint8 MbIndex)
{
    uint32 base = Can_Hw_GetBase(Controller);
    uint32 mb;

    if ((base == 0U) || (MbIndex >= (uint8)CAN_NUM_HOH))
    {
        return FALSE;
    }

    mb = base + CAN_HW_MB_OFF + ((uint32)MbIndex * CAN_HW_MB_SIZE);
    return ((REG_READ32(mb + 0U) & CAN_HW_MB_CODE_MASK) == CAN_HW_MB_CODE_TX_INACTIVE) ? TRUE : FALSE;
}

Std_ReturnType Can_Hw_WriteFrame(uint8 Controller, uint8 MbIndex, const Can_PduType* PduInfo)
{
    uint32 base = Can_Hw_GetBase(Controller);
    uint32 mb;
    uint32 idValue;
    uint32 csValue;
    uint8 word;
    uint8 byte;
    uint8 maxWords;

    if ((base == 0U) || (PduInfo == NULL_PTR) || (MbIndex >= (uint8)CAN_NUM_HOH))
    {
        return E_NOT_OK;
    }

    mb = base + CAN_HW_MB_OFF + ((uint32)MbIndex * CAN_HW_MB_SIZE);

    if (PduInfo->idType == CAN_ID_TYPE_EXTENDED)
    {
        idValue = (PduInfo->CanId & 0x1FFFFFFFU) | 0x80000000U;
    }
    else
    {
        idValue = (PduInfo->CanId & 0x7FFU) << 18;
    }
    REG_WRITE32(mb + 4U, idValue);

    if (PduInfo->FdFrame != FALSE)
    {
        maxWords = (uint8)CAN_HW_FD_MAX_WORDS;
        for (word = 0U; word < maxWords; word++)
        {
            uint32 dataWord = 0U;
            for (byte = 0U; byte < 4U; byte++)
            {
                uint8 index = (uint8)((word * 4U) + byte);
                if ((PduInfo->SduPtr != NULL_PTR) && (index < PduInfo->CanDlc))
                {
                    dataWord |= (uint32)PduInfo->SduPtr[index] << (byte * 8U);
                }
            }
            REG_WRITE32(mb + 8U + ((uint32)word * 4U), dataWord);
        }
        csValue = CAN_HW_MB_CODE_TX_ACTIVE | ((uint32)Can_Hw_FdLengthToDlcCode(PduInfo->CanDlc) << 16);
    }
    else
    {
        uint32 dataWord0 = 0U;
        uint32 dataWord1 = 0U;

        for (byte = 0U; (byte < PduInfo->CanDlc) && (byte < 4U); byte++)
        {
            dataWord0 |= (uint32)PduInfo->SduPtr[byte] << (byte * 8U);
        }
        for (byte = 4U; (byte < PduInfo->CanDlc) && (byte < 8U); byte++)
        {
            dataWord1 |= (uint32)PduInfo->SduPtr[byte] << ((byte - 4U) * 8U);
        }
        REG_WRITE32(mb + 8U, dataWord0);
        REG_WRITE32(mb + 12U, dataWord1);

        csValue = CAN_HW_MB_CODE_TX_ACTIVE | ((uint32)(PduInfo->CanDlc & 0x0FU) << 16);
    }

    REG_WRITE32(mb + 0U, csValue);

    return E_OK;
}

/**
 * @brief Builds the region mask for a message-buffer range.
 * @param[in] FirstMb First mailbox index
 * @param[in] MbCount Number of mailboxes
 * @return Bitmask with bits FirstMb..FirstMb+MbCount-1 set
 */
static uint32 Can_Hw_RegionMask(uint8 FirstMb, uint8 MbCount)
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
    uint32 base = Can_Hw_GetBase(Controller);

    if (base == 0U)
    {
        return 0U;
    }

    return REG_READ32(base + CAN_HW_IFLAG1_OFF) & Can_Hw_RegionMask(FirstMb, MbCount);
}

void Can_Hw_ClearTxCompleteFlags(uint8 Controller, uint32 Flags)
{
    uint32 base = Can_Hw_GetBase(Controller);

    if (base != 0U)
    {
        REG_WRITE32(base + CAN_HW_IFLAG1_OFF, Flags);
    }
}

uint32 Can_Hw_GetRxPendingFlags(uint8 Controller, uint8 FirstMb, uint8 MbCount)
{
    uint32 base = Can_Hw_GetBase(Controller);

    if (base == 0U)
    {
        return 0U;
    }

    return REG_READ32(base + CAN_HW_IFLAG1_OFF) & Can_Hw_RegionMask(FirstMb, MbCount);
}

void Can_Hw_ClearRxPendingFlags(uint8 Controller, uint32 Flags)
{
    uint32 base = Can_Hw_GetBase(Controller);

    if (base != 0U)
    {
        REG_WRITE32(base + CAN_HW_IFLAG1_OFF, Flags);
    }
}

void Can_Hw_GetErrorCounters(uint8 Controller, uint8* TxErrorCounter, uint8* RxErrorCounter)
{
    uint32 base = Can_Hw_GetBase(Controller);
    uint32 ecr;

    if (base == 0U)
    {
        return;
    }

    ecr = REG_READ32(base + CAN_HW_ECR_OFF);
    if (TxErrorCounter != NULL_PTR)
    {
        *TxErrorCounter = (uint8)(ecr & 0xFFU);
    }
    if (RxErrorCounter != NULL_PTR)
    {
        *RxErrorCounter = (uint8)((ecr >> 8) & 0xFFU);
    }
}

boolean Can_Hw_IsBusOff(uint8 Controller)
{
    uint32 base = Can_Hw_GetBase(Controller);

    if (base == 0U)
    {
        return FALSE;
    }

    return ((REG_READ32(base + CAN_HW_ESR1_OFF) & CAN_HW_ESR1_BOFFINT) != 0U) ? TRUE : FALSE;
}

void Can_Hw_ClearBusOff(uint8 Controller)
{
    uint32 base = Can_Hw_GetBase(Controller);

    if (base != 0U)
    {
        REG_WRITE32(base + CAN_HW_ESR1_OFF, CAN_HW_ESR1_BOFFINT);
    }
}

boolean Can_Hw_IsWakeup(uint8 Controller)
{
    uint32 base = Can_Hw_GetBase(Controller);

    if (base == 0U)
    {
        return FALSE;
    }

    return ((REG_READ32(base + CAN_HW_ESR1_OFF) & CAN_HW_ESR1_WAKINT) != 0U) ? TRUE : FALSE;
}
