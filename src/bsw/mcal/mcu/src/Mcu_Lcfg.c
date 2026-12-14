/** @file Mcu_Lcfg.c @brief Mcu Link-Time Configuration */
/* @req SWS_Mcu_00001 @req SWS_Mcu_00002 @req SWS_Mcu_00003 */

#include "Mcu.h"
#include "Mcu_Cfg.h"

/*
 * Empty baseline configuration.
 *
 * Target clock tree, PLL and RAM section values are target specific and are
 * produced by the yuleASR configurator (generated Lcfg). This file only gives
 * the integrator an explicit, all-fields-initialized baseline instead of
 * relying on implicit zero-fill:
 *   - no clock configuration -> Mcu_InitClock reports MCU_E_PARAM_CLOCK
 *   - no mode configuration  -> Mcu_SetMode reports MCU_E_PARAM_MODE
 *   - no RAM section         -> no RAM section is initialized
 * The hardware backend still decides whether configuration is possible at all
 * (on S32K312 without the NXP RTD Mcu/Clock IP driver Mcu_Init fails).
 */
const Mcu_ConfigType Mcu_Config =
{
    0U,             /* ClockSetting */
    0U,             /* ClockFrequency */
    0U,             /* PllMultiplier */
    0U,             /* PllDivider */
    FALSE,          /* PllEnabled */
    NULL_PTR,       /* RamSections */
    0U,             /* NumRamSections */
    NULL_PTR,       /* ClockConfigs */
    0U,             /* NumClockConfigs */
    NULL_PTR,       /* ModeConfigs */
    0U              /* NumModes */
};
