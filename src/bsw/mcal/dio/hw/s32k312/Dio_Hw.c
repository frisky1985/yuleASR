/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP S32K312
* Dependencies         : Dio_Hw.h, S32K312.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Dio_Hw.c
 * @brief Dio hardware backend for NXP S32K312 (SIUL2 GPIO).
 *
 * This file is the only place in the Dio module that knows about SIUL2
 * registers.  Adding a chip means adding a sibling directory with another
 * implementation of Dio_Hw.h; Dio.c is never touched.
 */

#include "Dio_Hw.h"
#include "SchM_Dio.h"
#include "S32K312.h"

/* S32K312 routes five GPIO port groups (PTA..PTE) through SIUL2. */
#define DIO_HW_PIN_MASK             31U

/**
 * @brief Maps an AUTOSAR port id to the SIUL2 GPIO group base address.
 * @param[in] PortId Logical port identifier
 * @return Base address, or 0 when the port is not routed
 */
static uint32 Dio_Hw_GetPortBase(Dio_PortType PortId)
{
    uint32 base;

    switch (PortId)
    {
        case (Dio_PortType)DIO_PORT_A: base = SIUL2_GPIO_PORT(0U); break;
        case (Dio_PortType)DIO_PORT_B: base = SIUL2_GPIO_PORT(1U); break;
        case (Dio_PortType)DIO_PORT_C: base = SIUL2_GPIO_PORT(2U); break;
        case (Dio_PortType)DIO_PORT_D: base = SIUL2_GPIO_PORT(3U); break;
        case (Dio_PortType)DIO_PORT_E: base = SIUL2_GPIO_PORT(4U); break;
        default:                       base = 0U;                 break;
    }

    return base;
}

void Dio_Hw_Init(void)
{
    /* Pin muxing and direction are configured by the Port driver. */
}

boolean Dio_Hw_IsPortAvailable(Dio_PortType PortId)
{
    return (Dio_Hw_GetPortBase(PortId) != 0U) ? TRUE : FALSE;
}

Dio_LevelType Dio_Hw_ReadChannel(Dio_PortType PortId, uint8 Pin)
{
    uint32 base = Dio_Hw_GetPortBase(PortId);
    uint32 value;

    if ((base == 0U) || (Pin > DIO_HW_PIN_MASK))
    {
        return STD_LOW;
    }

    value = REG_READ32(base + SIUL2_GPIO_PDIR_OFF);
    return (Dio_LevelType)(((value & (1UL << Pin)) != 0UL) ? STD_HIGH : STD_LOW);
}

void Dio_Hw_WriteChannel(Dio_PortType PortId, uint8 Pin, Dio_LevelType Level)
{
    uint32 base = Dio_Hw_GetPortBase(PortId);

    if ((base == 0U) || (Pin > DIO_HW_PIN_MASK))
    {
        return;
    }

    if (Level == STD_HIGH)
    {
        REG_WRITE32(base + SIUL2_GPIO_PSOR_OFF, (1UL << Pin));
    }
    else
    {
        REG_WRITE32(base + SIUL2_GPIO_PCOR_OFF, (1UL << Pin));
    }
}

Dio_LevelType Dio_Hw_FlipChannel(Dio_PortType PortId, uint8 Pin)
{
    uint32 base = Dio_Hw_GetPortBase(PortId);
    uint32 drValue;
    Dio_LevelType newLevel;

    if ((base == 0U) || (Pin > DIO_HW_PIN_MASK))
    {
        return STD_LOW;
    }

    drValue = REG_READ32(base + SIUL2_GPIO_PDOR_OFF);
    newLevel = (Dio_LevelType)(((drValue & (1UL << Pin)) != 0UL) ? STD_LOW : STD_HIGH);
    REG_WRITE32(base + SIUL2_GPIO_PTOR_OFF, (1UL << Pin));

    return newLevel;
}

Dio_PortLevelType Dio_Hw_ReadPort(Dio_PortType PortId)
{
    uint32 base = Dio_Hw_GetPortBase(PortId);

    if (base == 0U)
    {
        return 0U;
    }

    return (Dio_PortLevelType)REG_READ32(base + SIUL2_GPIO_PDIR_OFF);
}

void Dio_Hw_WritePort(Dio_PortType PortId, Dio_PortLevelType Level)
{
    uint32 base = Dio_Hw_GetPortBase(PortId);

    if (base == 0U)
    {
        return;
    }

    REG_WRITE32(base + SIUL2_GPIO_PDOR_OFF, (uint32)Level);
}

void Dio_Hw_MaskedWritePort(Dio_PortType PortId, Dio_PortLevelType Level, Dio_PortLevelType Mask)
{
    uint32 base = Dio_Hw_GetPortBase(PortId);
    uint32 drValue;

    if (base == 0U)
    {
        return;
    }

    SchM_Enter_Dio_MaskedWritePort();
    drValue = REG_READ32(base + SIUL2_GPIO_PDOR_OFF);
    drValue &= ~((uint32)Mask);
    drValue |= ((uint32)Level & (uint32)Mask);
    REG_WRITE32(base + SIUL2_GPIO_PDOR_OFF, drValue);
    SchM_Exit_Dio_MaskedWritePort();
}

Dio_PortLevelType Dio_Hw_ReadChannelGroup(Dio_PortType PortId, Dio_PortLevelType Mask, uint8 Offset)
{
    uint32 base = Dio_Hw_GetPortBase(PortId);
    uint32 portValue;

    if (base == 0U)
    {
        return 0U;
    }

    portValue = REG_READ32(base + SIUL2_GPIO_PDIR_OFF);
    return (Dio_PortLevelType)((portValue & (uint32)Mask) >> Offset);
}

void Dio_Hw_WriteChannelGroup(Dio_PortType PortId, Dio_PortLevelType Mask, uint8 Offset,
                              Dio_PortLevelType Level)
{
    uint32 base = Dio_Hw_GetPortBase(PortId);
    uint32 drValue;

    if (base == 0U)
    {
        return;
    }

    SchM_Enter_Dio_WriteChannelGroup();
    drValue = REG_READ32(base + SIUL2_GPIO_PDOR_OFF);
    drValue &= ~((uint32)Mask);
    drValue |= ((uint32)Level << Offset) & (uint32)Mask;
    REG_WRITE32(base + SIUL2_GPIO_PDOR_OFF, drValue);
    SchM_Exit_Dio_WriteChannelGroup();
}
