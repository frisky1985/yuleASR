/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent (hardware access via hw/<chip>/Mcu_Hw.c)
* Dependencies         : Mcu.h, Mcu_Hw.h, Det.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/*==================================================================================================
 *                                      MCU DRIVER
 *==================================================================================================
 * FILENAME: Mcu.c
 * AUTOSAR VERSION: R22-11
 * DOCUMENT: AUTOSAR_SWS_McuDriver.pdf
 *==================================================================================================
 * PROJECT: yuleASR Classic AUTOSAR BSW
 * DESCRIPTION: Implementation of MCU Driver module
 *
 * The generic layer owns AUTOSAR validation, driver state and the public API.
 * All microcontroller register access is delegated to the backend selected in
 * hw/<chip>/: clock tree and PLL programming, power mode entry, reset cause
 * decoding and RAM section initialization are vendor-driver responsibilities.
 * A backend that lacks a capability must fail explicitly; nothing here fakes a
 * successful result.
 *==================================================================================================
 */

/*==================================================================================================
 *                                         INCLUDE FILES
 *==================================================================================================*/
#include "Mcu.h"
#include "Mcu_Hw.h"
#include "Det.h"

/* Sentinels for "no clock configured": valid clock settings are bound by the
 * NumClockConfigs check in Mcu_InitClock and stay far below this value. */
#define MCU_CLOCK_INVALID               ((Mcu_ClockType)0xFFFFFFFFU)

#if (MCU_DEV_ERROR_DETECT == STD_ON)
#define MCU_REPORT_DET(api, err)        ((void)Det_ReportError(MCU_MODULE_ID, MCU_INSTANCE_ID, (api), (err)))
#else
#define MCU_REPORT_DET(api, err)        ((void)0)
#endif

/*==================================================================================================
 *                                    LOCAL TYPES
 *==================================================================================================*/
typedef struct
{
    boolean initialized;
    Mcu_ClockType currentClock;
    Mcu_ModeType currentMode;
    Mcu_RamStateType ramState;
} Mcu_DriverStateType;

/*==================================================================================================
 *                                    LOCAL VARIABLES
 *==================================================================================================*/
#define MCU_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

static Mcu_DriverStateType Mcu_DriverState =
{
    FALSE,
    MCU_CLOCK_INVALID,
    MCU_MODE_RUN,
    MCU_RAMSTATE_INVALID
};

static const Mcu_ConfigType* Mcu_ConfigPtr = NULL_PTR;

#define MCU_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

/*==================================================================================================
 *                                    LOCAL FUNCTION PROTOTYPES
 *==================================================================================================*/
static Std_ReturnType Mcu_InitConfiguredRamSections(const Mcu_ConfigType* ConfigPtr);

/*==================================================================================================
 *                                    LOCAL FUNCTIONS
 *==================================================================================================*/

/**
 * @brief Initializes all configured RAM sections through the backend
 * @param ConfigPtr MCU configuration holding the RAM section list
 * @return E_OK when the backend initialized every configured section
 * @req SWS_Mcu_00101
 */
static Std_ReturnType Mcu_InitConfiguredRamSections(const Mcu_ConfigType* ConfigPtr)
{
    uint8 index;

    if (Mcu_Hw_GetCapabilities()->SupportsRamInit == FALSE)
    {
        return E_NOT_OK;
    }

    for (index = 0U; index < ConfigPtr->NumRamSections; index++)
    {
        if (Mcu_Hw_InitRamSection(&ConfigPtr->RamSections[index]) != E_OK)
        {
            return E_NOT_OK;
        }
    }

    return E_OK;
}

/*==================================================================================================
 *                                    GLOBAL FUNCTIONS
 *==================================================================================================*/
#define MCU_START_SEC_CODE
#include "MemMap.h"

/**
 * @brief Initializes the MCU driver
 * @param ConfigPtr Pointer to the MCU configuration
 * @return E_OK on success, E_NOT_OK when the backend cannot initialize the MCU
 * @req SWS_Mcu_00001
 */
Std_ReturnType Mcu_Init(const Mcu_ConfigType* ConfigPtr)
{
#if (MCU_DEV_ERROR_DETECT == STD_ON)
    if (ConfigPtr == NULL_PTR)
    {
        MCU_REPORT_DET(MCU_SID_INIT, MCU_E_PARAM_CONFIG);
        return E_NOT_OK;
    }

    if (Mcu_DriverState.initialized == TRUE)
    {
        MCU_REPORT_DET(MCU_SID_INIT, MCU_E_ALREADY_INITIALIZED);
        return E_NOT_OK;
    }
#endif

    if (Mcu_Hw_Init(ConfigPtr) != E_OK)
    {
        MCU_REPORT_DET(MCU_SID_INIT, MCU_E_INIT_FAILED);
        Mcu_ConfigPtr = NULL_PTR;
        Mcu_DriverState.initialized = FALSE;
        Mcu_DriverState.ramState = MCU_RAMSTATE_INVALID;
        return E_NOT_OK;
    }

    Mcu_ConfigPtr = ConfigPtr;
    Mcu_DriverState.initialized = TRUE;
    Mcu_DriverState.currentClock = MCU_CLOCK_INVALID;
    Mcu_DriverState.currentMode = MCU_MODE_RUN;
    Mcu_DriverState.ramState = MCU_RAMSTATE_UNINITIALIZED;

    if ((ConfigPtr->RamSections != NULL_PTR) && (ConfigPtr->NumRamSections > 0U))
    {
        if (Mcu_InitConfiguredRamSections(ConfigPtr) != E_OK)
        {
            MCU_REPORT_DET(MCU_SID_INIT, MCU_E_INIT_FAILED);
            Mcu_ConfigPtr = NULL_PTR;
            Mcu_DriverState.initialized = FALSE;
            Mcu_DriverState.ramState = MCU_RAMSTATE_INVALID;
            return E_NOT_OK;
        }
        Mcu_DriverState.ramState = MCU_RAMSTATE_INITIALIZED;
    }

    return E_OK;
}

/**
 * @brief Initializes the MCU clock
 * @param ClockSetting Index of the clock configuration to apply
 * @return E_OK on success, E_NOT_OK on parameter or backend failure
 * @req SWS_Mcu_00002
 */
Std_ReturnType Mcu_InitClock(Mcu_ClockType ClockSetting)
{
#if (MCU_DEV_ERROR_DETECT == STD_ON)
    if (Mcu_DriverState.initialized == FALSE)
    {
        MCU_REPORT_DET(MCU_SID_INIT_CLOCK, MCU_E_UNINIT);
        return E_NOT_OK;
    }

    if ((Mcu_ConfigPtr->ClockConfigs == NULL_PTR) || (ClockSetting >= Mcu_ConfigPtr->NumClockConfigs))
    {
        MCU_REPORT_DET(MCU_SID_INIT_CLOCK, MCU_E_PARAM_CLOCK);
        return E_NOT_OK;
    }
#endif

#if (MCU_NO_PLL == STD_OFF)
    if (Mcu_Hw_GetCapabilities()->SupportsClockConfig == FALSE)
    {
        MCU_REPORT_DET(MCU_SID_INIT_CLOCK, MCU_E_INIT_FAILED);
        return E_NOT_OK;
    }

    if (Mcu_Hw_InitClock(&Mcu_ConfigPtr->ClockConfigs[ClockSetting]) != E_OK)
    {
        return E_NOT_OK;
    }
#endif

    Mcu_DriverState.currentClock = ClockSetting;
    return E_OK;
}

/**
 * @brief Distributes the PLL clock to the system
 * @req SWS_Mcu_00003
 */
void Mcu_DistributePllClock(void)
{
#if (MCU_DEV_ERROR_DETECT == STD_ON)
    if (Mcu_DriverState.initialized == FALSE)
    {
        MCU_REPORT_DET(MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_UNINIT);
        return;
    }

    if (Mcu_DriverState.currentClock == MCU_CLOCK_INVALID)
    {
        MCU_REPORT_DET(MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_PLL_NOT_LOCKED);
        return;
    }
#endif

    if (Mcu_Hw_GetCapabilities()->SupportsClockConfig == FALSE)
    {
        MCU_REPORT_DET(MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_INIT_FAILED);
        return;
    }

    if (Mcu_Hw_DistributePllClock() != E_OK)
    {
        MCU_REPORT_DET(MCU_SID_DISTRIBUTE_PLL_CLOCK, MCU_E_PLL_NOT_LOCKED);
    }
}

/**
 * @brief Gets the PLL lock status
 * @return PLL status reported by the backend, MCU_PLL_STATUS_UNDEFINED when
 *         the backend cannot report it
 * @req SWS_Mcu_00004
 */
Mcu_PllStatusType Mcu_GetPllStatus(void)
{
#if (MCU_DEV_ERROR_DETECT == STD_ON)
    if (Mcu_DriverState.initialized == FALSE)
    {
        MCU_REPORT_DET(MCU_SID_GET_PLL_STATUS, MCU_E_UNINIT);
        return MCU_PLL_STATUS_UNDEFINED;
    }
#endif

#if (MCU_NO_PLL == STD_ON)
    return MCU_PLL_STATUS_LOCKED;
#else
    if (Mcu_Hw_GetCapabilities()->SupportsClockConfig == FALSE)
    {
        return MCU_PLL_STATUS_UNDEFINED;
    }

    return Mcu_Hw_GetPllStatus();
#endif
}

/**
 * @brief Sets the MCU power mode
 * @param McuMode Index of the mode configuration to enter
 * @req SWS_Mcu_00005
 */
void Mcu_SetMode(Mcu_ModeType McuMode)
{
#if (MCU_DEV_ERROR_DETECT == STD_ON)
    if (Mcu_DriverState.initialized == FALSE)
    {
        MCU_REPORT_DET(MCU_SID_SET_MODE, MCU_E_UNINIT);
        return;
    }

    if ((Mcu_ConfigPtr->ModeConfigs == NULL_PTR) || (McuMode >= Mcu_ConfigPtr->NumModes))
    {
        MCU_REPORT_DET(MCU_SID_SET_MODE, MCU_E_PARAM_MODE);
        return;
    }
#endif

    if (Mcu_Hw_GetCapabilities()->SupportsModeControl == FALSE)
    {
        MCU_REPORT_DET(MCU_SID_SET_MODE, MCU_E_INIT_FAILED);
        return;
    }

    if (Mcu_Hw_SetMode(McuMode) == E_OK)
    {
        Mcu_DriverState.currentMode = McuMode;
    }
}

/**
 * @brief Gets the reset cause
 * @return Reset cause decoded by the backend
 * @req SWS_Mcu_00006
 */
Mcu_ResetType Mcu_GetResetReason(void)
{
#if (MCU_DEV_ERROR_DETECT == STD_ON)
    if (Mcu_DriverState.initialized == FALSE)
    {
        MCU_REPORT_DET(MCU_SID_GET_RESET_REASON, MCU_E_UNINIT);
        return MCU_RST_UNDEFINED;
    }
#endif

    return Mcu_Hw_GetResetReason();
}

/**
 * @brief Gets the raw reset status register value
 * @return Raw reset status value read by the backend
 * @req SWS_Mcu_00007
 */
Mcu_RawResetType Mcu_GetResetRawValue(void)
{
#if (MCU_DEV_ERROR_DETECT == STD_ON)
    if (Mcu_DriverState.initialized == FALSE)
    {
        MCU_REPORT_DET(MCU_SID_GET_RESET_RAW_VALUE, MCU_E_UNINIT);
        return 0U;
    }
#endif

    return Mcu_Hw_GetResetRawValue();
}

/**
 * @brief Performs a system reset
 * @req SWS_Mcu_00008
 */
void Mcu_PerformReset(void)
{
#if (MCU_DEV_ERROR_DETECT == STD_ON)
    if (Mcu_DriverState.initialized == FALSE)
    {
        MCU_REPORT_DET(MCU_SID_PERFORM_RESET, MCU_E_UNINIT);
        return;
    }
#endif

#if (MCU_PERFORM_RESET_API == STD_ON)
    if (Mcu_Hw_PerformReset() != E_OK)
    {
        MCU_REPORT_DET(MCU_SID_PERFORM_RESET, MCU_E_INIT_FAILED);
    }
#endif
}

/**
 * @brief Gets version information
 * @param versioninfo Pointer to the version info destination
 * @req SWS_Mcu_00009
 */
void Mcu_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
#if (MCU_DEV_ERROR_DETECT == STD_ON)
    if (versioninfo == NULL_PTR)
    {
        MCU_REPORT_DET(MCU_SID_GET_VERSION_INFO, MCU_E_PARAM_POINTER);
        return;
    }
#endif

#if (MCU_VERSION_INFO_API == STD_ON)
    versioninfo->vendorID = MCU_VENDOR_ID;
    versioninfo->moduleID = MCU_MODULE_ID;
    versioninfo->sw_major_version = MCU_SW_MAJOR_VERSION;
    versioninfo->sw_minor_version = MCU_SW_MINOR_VERSION;
    versioninfo->sw_patch_version = MCU_SW_PATCH_VERSION;
#endif
}

/**
 * @brief Initializes one RAM section
 * @param RamSection Index of the RAM section to initialize
 * @return E_OK on success, E_NOT_OK on parameter/capability/backend failure
 * @req SWS_Mcu_00010
 */
Std_ReturnType Mcu_InitRamSection(uint8 RamSection)
{
#if (MCU_DEV_ERROR_DETECT == STD_ON)
    if (Mcu_DriverState.initialized == FALSE)
    {
        MCU_REPORT_DET(MCU_SID_INIT_RAM_SECTION, MCU_E_UNINIT);
        return E_NOT_OK;
    }

    if ((Mcu_ConfigPtr->RamSections == NULL_PTR) || (RamSection >= Mcu_ConfigPtr->NumRamSections))
    {
        MCU_REPORT_DET(MCU_SID_INIT_RAM_SECTION, MCU_E_PARAM_RAMSECTION);
        return E_NOT_OK;
    }
#endif

    if (Mcu_Hw_GetCapabilities()->SupportsRamInit == FALSE)
    {
        MCU_REPORT_DET(MCU_SID_INIT_RAM_SECTION, MCU_E_INIT_FAILED);
        return E_NOT_OK;
    }

    if (Mcu_Hw_InitRamSection(&Mcu_ConfigPtr->RamSections[RamSection]) != E_OK)
    {
        return E_NOT_OK;
    }

    Mcu_DriverState.ramState = MCU_RAMSTATE_INITIALIZED;
    return E_OK;
}

/**
 * @brief Gets the RAM initialization state
 * @return Real RAM state tracked from backend results. When the API is not
 *         configured (MCU_GET_RAM_STATE_API == STD_OFF) the function reports
 *         MCU_RAMSTATE_INVALID rather than claiming valid RAM.
 * @req SWS_Mcu_00011
 */
Mcu_RamStateType Mcu_GetRamState(void)
{
#if (MCU_DEV_ERROR_DETECT == STD_ON)
    if (Mcu_DriverState.initialized == FALSE)
    {
        MCU_REPORT_DET(MCU_SID_GET_RAM_STATE, MCU_E_UNINIT);
        return MCU_RAMSTATE_INVALID;
    }
#endif

#if (MCU_GET_RAM_STATE_API == STD_ON)
    return Mcu_DriverState.ramState;
#else
    return MCU_RAMSTATE_INVALID;
#endif
}

#define MCU_STOP_SEC_CODE
#include "MemMap.h"

/* Version check */
#if defined(MCU_AR_RELEASE_MAJOR_VERSION) && (MCU_AR_RELEASE_MAJOR_VERSION != 4u)
#error "Mcu: AR major mismatch"
#endif
#if defined(MCU_AR_RELEASE_MINOR_VERSION) && (MCU_AR_RELEASE_MINOR_VERSION != 4u)
#error "Mcu: AR minor mismatch"
#endif
