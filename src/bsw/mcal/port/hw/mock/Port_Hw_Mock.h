/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : host / SIL
* Dependencies         : Port_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Port_Hw_Mock.h
 * @brief Test controls for the in-memory Port hardware backend.
 */

#ifndef PORT_HW_MOCK_H
#define PORT_HW_MOCK_H

#include "Port_Hw.h"

/** Clears the pad model and restores default availability (ports A..E). */
void Port_Hw_MockReset(void);

/** Selects whether a pin is routed to hardware. */
void Port_Hw_MockSetPinAvailable(Port_PinType Pin, boolean Available);

/** Returns the mux mode last applied to the pin. */
Port_PinModeType Port_Hw_MockGetMode(Port_PinType Pin);

/** Returns the GPIO direction last applied to the pin. */
Port_PinDirectionType Port_Hw_MockGetDirection(Port_PinType Pin);

/** Returns the output latch level last applied to the pin. */
Port_PinLevelType Port_Hw_MockGetOutputLevel(Port_PinType Pin);

/** Reports whether the pad was configured with a pull-up. */
boolean Port_Hw_MockIsPullUp(Port_PinType Pin);

/** Reports whether the pad was configured with a pull-down. */
boolean Port_Hw_MockIsPullDown(Port_PinType Pin);

/** Number of times Port_Hw_Init() has been called since the last reset. */
uint32 Port_Hw_MockGetInitCount(void);

#endif /* PORT_HW_MOCK_H */
