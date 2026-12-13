/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : host / SIL
* Dependencies         : Port_Hw.h, Port_Hw_Mock.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Port_Hw.c
 * @brief In-memory Port hardware backend used by host unit tests and SIL.
 */

#include "Port_Hw.h"
#include "Port_Hw_Mock.h"

#define PORT_HW_MOCK_PIN_MASK   31U

static Port_PinModeType          Port_Hw_MockMode[PORT_NUM_PORTS][PORT_NUM_PINS_PER_PORT];
static Port_PinDirectionType     Port_Hw_MockDirection[PORT_NUM_PORTS][PORT_NUM_PINS_PER_PORT];
static Port_PinLevelType         Port_Hw_MockOutput[PORT_NUM_PORTS][PORT_NUM_PINS_PER_PORT];
static boolean                   Port_Hw_MockPullUp[PORT_NUM_PORTS][PORT_NUM_PINS_PER_PORT];
static boolean                   Port_Hw_MockPullDown[PORT_NUM_PORTS][PORT_NUM_PINS_PER_PORT];
static boolean                   Port_Hw_MockAvailable[PORT_NUM_PORTS][PORT_NUM_PINS_PER_PORT];
static uint32                    Port_Hw_MockInitCount;

static boolean Port_Hw_MockDecode(Port_PinType Pin, uint8* Port, uint8* PinNum)
{
    *Port = (uint8)(Pin >> 8);
    *PinNum = (uint8)(Pin & 0xFFU);

    if ((*Port >= (uint8)PORT_NUM_PORTS) || (*PinNum > PORT_HW_MOCK_PIN_MASK))
    {
        return FALSE;
    }

    return TRUE;
}

void Port_Hw_MockReset(void)
{
    uint8 port;
    uint8 pinNum;

    for (port = 0U; port < (uint8)PORT_NUM_PORTS; port++)
    {
        for (pinNum = 0U; pinNum < (uint8)PORT_NUM_PINS_PER_PORT; pinNum++)
        {
            Port_Hw_MockMode[port][pinNum] = PORT_PIN_MODE_GPIO;
            Port_Hw_MockDirection[port][pinNum] = PORT_PIN_IN;
            Port_Hw_MockOutput[port][pinNum] = PORT_PIN_LEVEL_LOW;
            Port_Hw_MockPullUp[port][pinNum] = FALSE;
            Port_Hw_MockPullDown[port][pinNum] = FALSE;
            Port_Hw_MockAvailable[port][pinNum] = (port <= (uint8)PORT_E) ? TRUE : FALSE;
        }
    }

    Port_Hw_MockInitCount = 0U;
}

void Port_Hw_MockSetPinAvailable(Port_PinType Pin, boolean Available)
{
    uint8 port;
    uint8 pinNum;

    if (Port_Hw_MockDecode(Pin, &port, &pinNum) != FALSE)
    {
        Port_Hw_MockAvailable[port][pinNum] = Available;
    }
}

Port_PinModeType Port_Hw_MockGetMode(Port_PinType Pin)
{
    uint8 port;
    uint8 pinNum;

    if (Port_Hw_MockDecode(Pin, &port, &pinNum) == FALSE)
    {
        return PORT_PIN_MODE_DISABLED;
    }

    return Port_Hw_MockMode[port][pinNum];
}

Port_PinDirectionType Port_Hw_MockGetDirection(Port_PinType Pin)
{
    uint8 port;
    uint8 pinNum;

    if (Port_Hw_MockDecode(Pin, &port, &pinNum) == FALSE)
    {
        return PORT_PIN_IN;
    }

    return Port_Hw_MockDirection[port][pinNum];
}

Port_PinLevelType Port_Hw_MockGetOutputLevel(Port_PinType Pin)
{
    uint8 port;
    uint8 pinNum;

    if (Port_Hw_MockDecode(Pin, &port, &pinNum) == FALSE)
    {
        return PORT_PIN_LEVEL_LOW;
    }

    return Port_Hw_MockOutput[port][pinNum];
}

boolean Port_Hw_MockIsPullUp(Port_PinType Pin)
{
    uint8 port;
    uint8 pinNum;

    if (Port_Hw_MockDecode(Pin, &port, &pinNum) == FALSE)
    {
        return FALSE;
    }

    return Port_Hw_MockPullUp[port][pinNum];
}

boolean Port_Hw_MockIsPullDown(Port_PinType Pin)
{
    uint8 port;
    uint8 pinNum;

    if (Port_Hw_MockDecode(Pin, &port, &pinNum) == FALSE)
    {
        return FALSE;
    }

    return Port_Hw_MockPullDown[port][pinNum];
}

uint32 Port_Hw_MockGetInitCount(void)
{
    return Port_Hw_MockInitCount;
}

void Port_Hw_Init(void)
{
    Port_Hw_MockInitCount++;
}

boolean Port_Hw_IsPinAvailable(Port_PinType Pin)
{
    uint8 port;
    uint8 pinNum;

    if (Port_Hw_MockDecode(Pin, &port, &pinNum) == FALSE)
    {
        return FALSE;
    }

    return Port_Hw_MockAvailable[port][pinNum];
}

void Port_Hw_SetPinMode(Port_PinType Pin, Port_PinModeType Mode)
{
    uint8 port;
    uint8 pinNum;

    if (Port_Hw_MockDecode(Pin, &port, &pinNum) != FALSE)
    {
        Port_Hw_MockMode[port][pinNum] = Mode;
    }
}

void Port_Hw_ConfigurePinPad(Port_PinType Pin, const Port_PinConfigType* Config)
{
    uint8 port;
    uint8 pinNum;

    if ((Config == NULL_PTR) || (Port_Hw_MockDecode(Pin, &port, &pinNum) == FALSE))
    {
        return;
    }

    Port_Hw_MockPullUp[port][pinNum] = (Config->PullUpEnable != FALSE) ? TRUE : FALSE;
    Port_Hw_MockPullDown[port][pinNum] = (Config->PullDownEnable != FALSE) ? TRUE : FALSE;
}

void Port_Hw_SetPinDirection(Port_PinType Pin, Port_PinDirectionType Direction)
{
    uint8 port;
    uint8 pinNum;

    if (Port_Hw_MockDecode(Pin, &port, &pinNum) != FALSE)
    {
        Port_Hw_MockDirection[port][pinNum] = Direction;
    }
}

void Port_Hw_WritePin(Port_PinType Pin, Port_PinLevelType Level)
{
    uint8 port;
    uint8 pinNum;

    if (Port_Hw_MockDecode(Pin, &port, &pinNum) != FALSE)
    {
        Port_Hw_MockOutput[port][pinNum] = Level;
    }
}
