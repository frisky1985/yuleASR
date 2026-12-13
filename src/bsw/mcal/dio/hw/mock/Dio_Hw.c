/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : host / SIL
* Dependencies         : Dio_Hw.h, Dio_Hw_Mock.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Dio_Hw.c
 * @brief In-memory Dio hardware backend used by host unit tests and SIL.
 *
 * The register model keeps input (PDIR) and output (PDOR) state separate,
 * mirroring real GPIO behaviour: writing a pin does not change what the input
 * register reports.  Default port availability matches the S32K312 reference
 * backend (PTA..PTE) so that unrouted-port paths are exercised on the host.
 */

#include "Dio_Hw.h"
#include "Dio_Hw_Mock.h"

#define DIO_HW_MOCK_DEFAULT_PORT_COUNT   5U

static Dio_PortLevelType Dio_Hw_MockInput[DIO_NUM_PORTS];
static Dio_PortLevelType Dio_Hw_MockOutput[DIO_NUM_PORTS];
static boolean Dio_Hw_MockAvailable[DIO_NUM_PORTS];
static uint32 Dio_Hw_MockInitCount;

void Dio_Hw_MockReset(void)
{
    uint8 port;

    for (port = 0U; port < (uint8)DIO_NUM_PORTS; port++)
    {
        Dio_Hw_MockInput[port] = 0U;
        Dio_Hw_MockOutput[port] = 0U;
        Dio_Hw_MockAvailable[port] = (port < DIO_HW_MOCK_DEFAULT_PORT_COUNT) ? TRUE : FALSE;
    }

    Dio_Hw_MockInitCount = 0U;
}

void Dio_Hw_MockSetPortAvailable(Dio_PortType PortId, boolean Available)
{
    if (PortId < (Dio_PortType)DIO_NUM_PORTS)
    {
        Dio_Hw_MockAvailable[PortId] = Available;
    }
}

void Dio_Hw_MockSetInputPort(Dio_PortType PortId, Dio_PortLevelType Level)
{
    if (PortId < (Dio_PortType)DIO_NUM_PORTS)
    {
        Dio_Hw_MockInput[PortId] = Level;
    }
}

Dio_PortLevelType Dio_Hw_MockGetOutputPort(Dio_PortType PortId)
{
    if (PortId >= (Dio_PortType)DIO_NUM_PORTS)
    {
        return 0U;
    }

    return Dio_Hw_MockOutput[PortId];
}

void Dio_Hw_MockSetOutputPort(Dio_PortType PortId, Dio_PortLevelType Level)
{
    if (PortId < (Dio_PortType)DIO_NUM_PORTS)
    {
        Dio_Hw_MockOutput[PortId] = Level;
    }
}

uint32 Dio_Hw_MockGetInitCount(void)
{
    return Dio_Hw_MockInitCount;
}

void Dio_Hw_Init(void)
{
    Dio_Hw_MockInitCount++;
}

boolean Dio_Hw_IsPortAvailable(Dio_PortType PortId)
{
    if (PortId >= (Dio_PortType)DIO_NUM_PORTS)
    {
        return FALSE;
    }

    return Dio_Hw_MockAvailable[PortId];
}

Dio_LevelType Dio_Hw_ReadChannel(Dio_PortType PortId, uint8 Pin)
{
    if (PortId >= (Dio_PortType)DIO_NUM_PORTS)
    {
        return STD_LOW;
    }

    return (Dio_LevelType)(((Dio_Hw_MockInput[PortId] & (1UL << Pin)) != 0UL) ? STD_HIGH : STD_LOW);
}

void Dio_Hw_WriteChannel(Dio_PortType PortId, uint8 Pin, Dio_LevelType Level)
{
    if (PortId >= (Dio_PortType)DIO_NUM_PORTS)
    {
        return;
    }

    if (Level == STD_HIGH)
    {
        Dio_Hw_MockOutput[PortId] |= (1UL << Pin);
    }
    else
    {
        Dio_Hw_MockOutput[PortId] &= ~(1UL << Pin);
    }
}

Dio_LevelType Dio_Hw_FlipChannel(Dio_PortType PortId, uint8 Pin)
{
    Dio_LevelType newLevel;

    if (PortId >= (Dio_PortType)DIO_NUM_PORTS)
    {
        return STD_LOW;
    }

    newLevel = (Dio_LevelType)(((Dio_Hw_MockOutput[PortId] & (1UL << Pin)) != 0UL) ? STD_LOW : STD_HIGH);
    Dio_Hw_MockOutput[PortId] ^= (1UL << Pin);

    return newLevel;
}

Dio_PortLevelType Dio_Hw_ReadPort(Dio_PortType PortId)
{
    if (PortId >= (Dio_PortType)DIO_NUM_PORTS)
    {
        return 0U;
    }

    return Dio_Hw_MockInput[PortId];
}

void Dio_Hw_WritePort(Dio_PortType PortId, Dio_PortLevelType Level)
{
    if (PortId < (Dio_PortType)DIO_NUM_PORTS)
    {
        Dio_Hw_MockOutput[PortId] = Level;
    }
}

void Dio_Hw_MaskedWritePort(Dio_PortType PortId, Dio_PortLevelType Level, Dio_PortLevelType Mask)
{
    if (PortId >= (Dio_PortType)DIO_NUM_PORTS)
    {
        return;
    }

    Dio_Hw_MockOutput[PortId] &= ~Mask;
    Dio_Hw_MockOutput[PortId] |= (Level & Mask);
}

Dio_PortLevelType Dio_Hw_ReadChannelGroup(Dio_PortType PortId, Dio_PortLevelType Mask, uint8 Offset)
{
    if (PortId >= (Dio_PortType)DIO_NUM_PORTS)
    {
        return 0U;
    }

    return (Dio_Hw_MockInput[PortId] & Mask) >> Offset;
}

void Dio_Hw_WriteChannelGroup(Dio_PortType PortId, Dio_PortLevelType Mask, uint8 Offset,
                              Dio_PortLevelType Level)
{
    if (PortId >= (Dio_PortType)DIO_NUM_PORTS)
    {
        return;
    }

    Dio_Hw_MockOutput[PortId] &= ~Mask;
    Dio_Hw_MockOutput[PortId] |= (Level << Offset) & Mask;
}
