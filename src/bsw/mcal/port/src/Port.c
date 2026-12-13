/**
 * @file Port.c
 * @brief PORT Driver implementation - chip-independent logic.
 * @req SHALL_PORT - PORT Driver implementation
 * @version 2.0.0
 * @date 2026-12-13
 * @author Shanghai Yule Electronics Technology Co., Ltd.
 * @copyright Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 *
 * All hardware access is delegated to the backend contract in Port_Hw.h. The
 * backend is selected at build time from hw/<chip>/, so this file contains no
 * chip conditionals and no register addresses.
 */
/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "Port.h"
#include "Port_Cfg.h"
#include "Port_Hw.h"
#include "Det.h"

/* Pin encoding: (port << 8) | pinIndex. PORT_TOTAL_NUM_PINS is the number of
 * logical pins, not the highest encoded identifier, so range checks must use
 * the encoding width plus the per-port pin count. */
#define PORT_PIN_PORT_SHIFT     8U
#define PORT_PIN_MAX            ((PORT_NUM_PORTS) * (1UL << PORT_PIN_PORT_SHIFT))
#define PORT_PIN_IS_VALID(pin)  (((pin) < PORT_PIN_MAX) && \
                                 (((pin) & 0xFFU) < (uint16)PORT_NUM_PINS_PER_PORT))

/*==================================================================================================
*                                    LOCAL TYPES
==================================================================================================*/
typedef struct {
    boolean initialized;
    const Port_ConfigType* configPtr;
} Port_DriverStateType;

/*==================================================================================================
*                                    LOCAL VARIABLES
==================================================================================================*/
#define PORT_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

static Port_DriverStateType Port_DriverState = {
    .initialized = FALSE,
    .configPtr = NULL_PTR
};

#define PORT_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

#ifdef PORT_UNIT_TEST
/** Test seam: restores the pre-init state so every test starts clean. */
void Port_TestReset(void)
{
    Port_DriverState.initialized = FALSE;
    Port_DriverState.configPtr = NULL_PTR;
}
#endif

/**
 * @brief Finds the configuration entry for a pin.
 * @param[in] Pin Encoded pin identifier
 * @return Pointer to the entry, or NULL_PTR when the pin is not configured
 */
static const Port_PinConfigType* Port_FindPinConfig(Port_PinType Pin)
{
    const Port_PinConfigType* pinConfig = NULL_PTR;
    uint16 i;

    for (i = 0U; i < Port_DriverState.configPtr->NumPins; i++) {
        if (Port_DriverState.configPtr->PinConfigs[i].Pin == Pin) {
            pinConfig = &Port_DriverState.configPtr->PinConfigs[i];
            break;
        }
    }

    return pinConfig;
}

/*==================================================================================================
*                                    GLOBAL FUNCTIONS
==================================================================================================*/
#define PORT_START_SEC_CODE
#include "MemMap.h"

/**
 * @brief Initializes the PORT driver
 * @req SHALL_PORT - Initializes the PORT driver
 */
/** @req SWS_Port_00001 */
void Port_Init(const Port_ConfigType* ConfigPtr)
{
    uint16 i;

    #if (PORT_DEV_ERROR_DETECT == STD_ON)
    if (ConfigPtr == NULL_PTR) {
        (void)Det_ReportError(PORT_MODULE_ID, 0U, PORT_SID_INIT, PORT_E_PARAM_CONFIG);
        return;
    }

    if (Port_DriverState.initialized == TRUE) {
        (void)Det_ReportError(PORT_MODULE_ID, 0U, PORT_SID_INIT, PORT_E_ALREADY_INITIALIZED);
        return;
    }
    #endif

    Port_Hw_Init();

    /* Configure all pins */
    for (i = 0U; i < ConfigPtr->NumPins; i++) {
        const Port_PinConfigType* pinConfig = &ConfigPtr->PinConfigs[i];

        if (Port_Hw_IsPinAvailable(pinConfig->Pin) == FALSE) {
            #if (PORT_DEV_ERROR_DETECT == STD_ON)
            (void)Det_ReportError(PORT_MODULE_ID, 0U, PORT_SID_INIT, PORT_E_PARAM_PIN);
            #endif
            continue;
        }

        Port_Hw_SetPinMode(pinConfig->Pin, pinConfig->Mode);
        Port_Hw_ConfigurePinPad(pinConfig->Pin, pinConfig);

        if (pinConfig->Mode == PORT_PIN_MODE_GPIO) {
            if (pinConfig->Direction == PORT_PIN_OUT) {
                /* Latch the initial level before enabling the output driver. */
                Port_Hw_WritePin(pinConfig->Pin, pinConfig->InitialLevel);
            }
            Port_Hw_SetPinDirection(pinConfig->Pin, pinConfig->Direction);
        }
    }

    Port_DriverState.configPtr = ConfigPtr;
    Port_DriverState.initialized = TRUE;
}

/**
 * @brief Deinitializes the Port Driver module
 * @req SHALL_PORT - Deinitializes the Port Driver module
 */
#if (PORT_DE_INIT_API == STD_ON)
/** @req SWS_Port_00002 */
void Port_DeInit(void)
{
    #if (PORT_DEV_ERROR_DETECT == STD_ON)
    if (Port_DriverState.initialized == FALSE) {
        (void)Det_ReportError(PORT_MODULE_ID, 0U, PORT_SID_DEINIT, PORT_E_UNINIT);
        return;
    }
    #endif

    Port_DriverState.configPtr = NULL_PTR;
    Port_DriverState.initialized = FALSE;
}
#endif

/**
 * @brief Sets pin direction
 * @req SHALL_PORT - Sets pin direction
 */
#if (PORT_SET_PIN_DIRECTION_API == STD_ON)
/** @req SWS_Port_00003 */
void Port_SetPinDirection(Port_PinType Pin, Port_PinDirectionType Direction)
{
    const Port_PinConfigType* pinConfig;

    #if (PORT_DEV_ERROR_DETECT == STD_ON)
    if (Port_DriverState.initialized == FALSE) {
        (void)Det_ReportError(PORT_MODULE_ID, 0U, PORT_SID_SET_PIN_DIRECTION, PORT_E_UNINIT);
        return;
    }

    if (PORT_PIN_IS_VALID(Pin) == FALSE) {
        (void)Det_ReportError(PORT_MODULE_ID, 0U, PORT_SID_SET_PIN_DIRECTION, PORT_E_PARAM_PIN);
        return;
    }
    #endif

    pinConfig = Port_FindPinConfig(Pin);

    #if (PORT_DEV_ERROR_DETECT == STD_ON)
    if ((pinConfig == NULL_PTR) || (pinConfig->DirectionChangeable == FALSE)) {
        (void)Det_ReportError(PORT_MODULE_ID, 0U, PORT_SID_SET_PIN_DIRECTION,
                              PORT_E_DIRECTION_UNCHANGEABLE);
        return;
    }
    #endif

    if (Port_Hw_IsPinAvailable(Pin) == FALSE) {
        #if (PORT_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(PORT_MODULE_ID, 0U, PORT_SID_SET_PIN_DIRECTION, PORT_E_PARAM_PIN);
        #endif
        return;
    }

    Port_Hw_SetPinDirection(Pin, Direction);
}
#endif

/**
 * @brief Refreshes port direction
 * @req SHALL_PORT - Refreshes port direction
 */
/** @req SWS_Port_00004 */
void Port_RefreshPortDirection(void)
{
    uint16 i;

    #if (PORT_DEV_ERROR_DETECT == STD_ON)
    if (Port_DriverState.initialized == FALSE) {
        (void)Det_ReportError(PORT_MODULE_ID, 0U, PORT_SID_REFRESH_PORT_DIRECTION, PORT_E_UNINIT);
        return;
    }
    #endif

    /* Refresh all pin directions from configuration */
    for (i = 0U; i < Port_DriverState.configPtr->NumPins; i++) {
        const Port_PinConfigType* pinConfig = &Port_DriverState.configPtr->PinConfigs[i];

        if ((pinConfig->Mode == PORT_PIN_MODE_GPIO) &&
            (Port_Hw_IsPinAvailable(pinConfig->Pin) != FALSE)) {
            Port_Hw_SetPinDirection(pinConfig->Pin, pinConfig->Direction);
        }
    }
}

/**
 * @brief Gets version information
 * @req SHALL_PORT - Gets version information
 */
#if (PORT_VERSION_INFO_API == STD_ON)
/** @req SWS_Port_00005 */
void Port_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
    #if (PORT_DEV_ERROR_DETECT == STD_ON)
    if (versioninfo == NULL_PTR) {
        (void)Det_ReportError(PORT_MODULE_ID, 0U, PORT_SID_GET_VERSION_INFO, PORT_E_PARAM_POINTER);
        return;
    }
    #endif

    versioninfo->vendorID = PORT_VENDOR_ID;
    versioninfo->moduleID = PORT_MODULE_ID;
    versioninfo->sw_major_version = PORT_SW_MAJOR_VERSION;
    versioninfo->sw_minor_version = PORT_SW_MINOR_VERSION;
    versioninfo->sw_patch_version = PORT_SW_PATCH_VERSION;
}
#endif

/**
 * @brief Sets pin mode
 * @req SHALL_PORT - Sets pin mode
 */
#if (PORT_SET_PIN_MODE_API == STD_ON)
/** @req SWS_Port_00006 */
void Port_SetPinMode(Port_PinType Pin, Port_PinModeType Mode)
{
    const Port_PinConfigType* pinConfig;

    #if (PORT_DEV_ERROR_DETECT == STD_ON)
    if (Port_DriverState.initialized == FALSE) {
        (void)Det_ReportError(PORT_MODULE_ID, 0U, PORT_SID_SET_PIN_MODE, PORT_E_UNINIT);
        return;
    }

    if (PORT_PIN_IS_VALID(Pin) == FALSE) {
        (void)Det_ReportError(PORT_MODULE_ID, 0U, PORT_SID_SET_PIN_MODE, PORT_E_PARAM_PIN);
        return;
    }

    if (Mode > PORT_PIN_MODE_DISABLED) {
        (void)Det_ReportError(PORT_MODULE_ID, 0U, PORT_SID_SET_PIN_MODE, PORT_E_PARAM_INVALID_MODE);
        return;
    }
    #endif

    pinConfig = Port_FindPinConfig(Pin);

    #if (PORT_DEV_ERROR_DETECT == STD_ON)
    if ((pinConfig == NULL_PTR) || (pinConfig->ModeChangeable == FALSE)) {
        (void)Det_ReportError(PORT_MODULE_ID, 0U, PORT_SID_SET_PIN_MODE, PORT_E_MODE_UNCHANGEABLE);
        return;
    }
    #endif

    if (Port_Hw_IsPinAvailable(Pin) == FALSE) {
        #if (PORT_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(PORT_MODULE_ID, 0U, PORT_SID_SET_PIN_MODE, PORT_E_PARAM_PIN);
        #endif
        return;
    }

    Port_Hw_SetPinMode(Pin, Mode);
}
#endif

#define PORT_STOP_SEC_CODE
#include "MemMap.h"

/* Version check */
#if defined(PORT_AR_RELEASE_MAJOR_VERSION) && (PORT_AR_RELEASE_MAJOR_VERSION != 4u)
#error "Port: AR major mismatch"
#endif
#if defined(PORT_AR_RELEASE_MINOR_VERSION) && (PORT_AR_RELEASE_MINOR_VERSION != 4u)
#error "Port: AR minor mismatch"
#endif
