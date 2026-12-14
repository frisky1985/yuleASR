/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Platform             : chip-independent
 * Dependencies         : Mcu.h
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

/**
 * @file Mcu_Hw.h
 * @brief MCU driver backend contract.
 *
 * The generic Mcu module owns AUTOSAR state, DET validation and the public
 * API. A provider owns only the actual microcontroller operations: clock
 * tree programming, PLL distribution, power mode entry, reset cause decoding
 * and RAM section initialization. PLL/clock register sequences and reset
 * cause bit decoding must come from the silicon vendor driver; they must not
 * be reimplemented in the generic layer.
 */
#ifndef MCU_HW_H
#define MCU_HW_H

#include "Std_Types.h"
#include "Mcu.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    boolean SupportsClockConfig;
    boolean SupportsModeControl;
    boolean SupportsRamInit;
} Mcu_Hw_CapabilitiesType;

/** Initializes the vendor MCU/clock driver for the given configuration. */
Std_ReturnType Mcu_Hw_Init(const Mcu_ConfigType* ConfigPtr);

/** Returns the static capability descriptor of the selected provider. */
const Mcu_Hw_CapabilitiesType* Mcu_Hw_GetCapabilities(void);

/** Applies one clock configuration through the vendor clock driver. */
Std_ReturnType Mcu_Hw_InitClock(const Mcu_ClockConfigType* ClockConfigPtr);

/** Switches the system clock to the PLL output. */
Std_ReturnType Mcu_Hw_DistributePllClock(void);

/** Reports the PLL lock state decoded by the vendor driver. */
Mcu_PllStatusType Mcu_Hw_GetPllStatus(void);

/** Enters the requested MCU power mode. */
Std_ReturnType Mcu_Hw_SetMode(Mcu_ModeType Mode);

/** Returns the reset cause decoded from the vendor reset status register. */
Mcu_ResetType Mcu_Hw_GetResetReason(void);

/** Returns the raw vendor reset status register value. */
Mcu_RawResetType Mcu_Hw_GetResetRawValue(void);

/** Triggers a system reset. E_NOT_OK means the provider cannot reset. */
Std_ReturnType Mcu_Hw_PerformReset(void);

/** Initializes one RAM section using the vendor RAM initialization support. */
Std_ReturnType Mcu_Hw_InitRamSection(const Mcu_RamSectionType* RamSectionPtr);

#ifdef __cplusplus
}
#endif

#endif /* MCU_HW_H */
