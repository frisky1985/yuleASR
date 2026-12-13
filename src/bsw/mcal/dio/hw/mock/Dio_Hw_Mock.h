/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : host / SIL
* Dependencies         : Dio_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Dio_Hw_Mock.h
 * @brief Test controls for the in-memory Dio hardware backend.
 *
 * Only test code includes this header.  The backend itself implements
 * Dio_Hw.h and is linked instead of a chip backend when running on the host.
 */

#ifndef DIO_HW_MOCK_H
#define DIO_HW_MOCK_H

#include "Dio_Hw.h"

/** Clears registers and restores the default port availability (PTA..PTE). */
void Dio_Hw_MockReset(void);

/** Selects whether PortId is routed to hardware. */
void Dio_Hw_MockSetPortAvailable(Dio_PortType PortId, boolean Available);

/** Sets the input levels (PDIR) sampled for a whole port. */
void Dio_Hw_MockSetInputPort(Dio_PortType PortId, Dio_PortLevelType Level);

/** Reads the output levels (PDOR) driven on a whole port. */
Dio_PortLevelType Dio_Hw_MockGetOutputPort(Dio_PortType PortId);

/** Presets the output levels (PDOR) of a whole port. */
void Dio_Hw_MockSetOutputPort(Dio_PortType PortId, Dio_PortLevelType Level);

/** Number of times Dio_Hw_Init() has been called since the last reset. */
uint32 Dio_Hw_MockGetInitCount(void);

#endif /* DIO_HW_MOCK_H */
