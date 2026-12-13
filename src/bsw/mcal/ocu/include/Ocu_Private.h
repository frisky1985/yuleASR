/**
 * @file Ocu_Private.h
 * @brief OCU (Output Compare Unit) Driver private header
 * @version 1.0.0
 * @date 2026-04-29
 * @author Shanghai Yule Electronics Technology Co., Ltd.
 * @copyright Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 *
 * AutoSAR Standard: OCU Driver Private
 * Layer: MCAL (Microcontroller Driver Layer)
 * ASIL Level: D
 */

#ifndef OCU_PRIVATE_H
#define OCU_PRIVATE_H

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "Std_Types.h"
#include "Ocu.h"
#include "Ocu_Cfg.h"
#include "Ocu_Lcfg.h"

#if (OCU_DEV_ERROR_DETECT == STD_ON)
#include "Det.h"
#endif

/*==================================================================================================
*                                    VERSION INFORMATION
==================================================================================================*/
#define OCU_PRIVATE_VENDOR_ID                   (0x01U) /* YuleTech Vendor ID */
#define OCU_PRIVATE_MODULE_ID                   (0x7AU) /* OCU Module ID */
#define OCU_PRIVATE_AR_RELEASE_MAJOR_VERSION    (0x04U)
#define OCU_PRIVATE_AR_RELEASE_MINOR_VERSION    (0x04U)
#define OCU_PRIVATE_AR_RELEASE_REVISION_VERSION (0x00U)
#define OCU_PRIVATE_SW_MAJOR_VERSION            (0x01U)
#define OCU_PRIVATE_SW_MINOR_VERSION            (0x00U)
#define OCU_PRIVATE_SW_PATCH_VERSION            (0x00U)

/*==================================================================================================
*                                    VERSION CHECK
==================================================================================================*/
#if (OCU_AR_RELEASE_MAJOR_VERSION != OCU_PRIVATE_AR_RELEASE_MAJOR_VERSION)
    #error "Ocu_Private.h: AR major version mismatch with Ocu.h"
#endif

#if (OCU_AR_RELEASE_MINOR_VERSION != OCU_PRIVATE_AR_RELEASE_MINOR_VERSION)
    #error "Ocu_Private.h: AR minor version mismatch with Ocu.h"
#endif

/*==================================================================================================
*                                    INTERNAL MACROS
==================================================================================================*/
/**
 * @brief Module initialization states
 */
#define OCU_UNINIT                              (0x00U)
#define OCU_INITIALIZED                         (0x01U)

/**
 * @brief Channel index validation macro
 */
#define OCU_IS_VALID_CHANNEL(ch) \
    (((ch) < OCU_NUM_CHANNELS) ? TRUE : FALSE)

/**
 * @brief Check if module is initialized
 */
#define OCU_IS_INITIALIZED() \
    ((Ocu_ModuleState == OCU_INITIALIZED) ? TRUE : FALSE)

/**
 * @brief Report development error macro
 */
#if (OCU_DEV_ERROR_DETECT == STD_ON)
#define OCU_REPORT_ERROR(ApiId, ErrorId) \
    (void)Det_ReportError(OCU_MODULE_ID, 0U, (ApiId), (ErrorId))
#else
#define OCU_REPORT_ERROR(ApiId, ErrorId)
#endif

/**
 * @brief Report development error with validation
 */
#if (OCU_DEV_ERROR_DETECT == STD_ON)
#define OCU_VALIDATE(Expr, ApiId, ErrorId, RetVal) \
    do { \
        if (!(Expr)) { \
            OCU_REPORT_ERROR((ApiId), (ErrorId)); \
            return (RetVal); \
        } \
    } while(0)
#else
#define OCU_VALIDATE(Expr, ApiId, ErrorId, RetVal)
#endif

/**
 * @brief Report development error with void return
 */
#if (OCU_DEV_ERROR_DETECT == STD_ON)
#define OCU_VALIDATE_VOID(Expr, ApiId, ErrorId) \
    do { \
        if (!(Expr)) { \
            OCU_REPORT_ERROR((ApiId), (ErrorId)); \
            return; \
        } \
    } while(0)
#else
#define OCU_VALIDATE_VOID(Expr, ApiId, ErrorId)
#endif

/*==================================================================================================
*                                    INTERNAL TYPE DEFINITIONS
==================================================================================================*/
/**
 * @brief OCU Channel State Structure
 */
typedef struct {
    Ocu_StateType State;                      /**< Channel state (stopped/running) */
    Ocu_OutputPinStateType CurrentPinState;   /**< Current pin state */
    Ocu_ValueType CompareValue;               /**< Current compare value */
    Ocu_PinActionType PinAction;              /**< Current pin action */
    boolean IsRunning;                        /**< Running flag */
    boolean NotificationEnabled;              /**< Notification enable flag */
} Ocu_ChannelStateType;

/*==================================================================================================
*                                    INTERNAL VARIABLES
==================================================================================================*/
#define OCU_START_SEC_VAR_INIT_UNSPECIFIED
#include "MemMap.h"

/**
 * @brief Module initialization state
 */
extern uint8 Ocu_ModuleState;

#define OCU_STOP_SEC_VAR_INIT_UNSPECIFIED
#include "MemMap.h"

#define OCU_START_SEC_VAR_NO_INIT_UNSPECIFIED
#include "MemMap.h"

/**
 * @brief Channel runtime states
 */
extern Ocu_ChannelStateType Ocu_ChannelState[OCU_NUM_CHANNELS];

/**
 * @brief Pointer to current configuration
 */
extern const Ocu_ConfigType* Ocu_CurrentConfig;

#define OCU_STOP_SEC_VAR_NO_INIT_UNSPECIFIED
#include "MemMap.h"

/*==================================================================================================
*                                    INTERNAL FUNCTION PROTOTYPES
==================================================================================================*/
#define OCU_START_SEC_CODE
#include "MemMap.h"

/**
 * @brief Synchronises the software state with the level hardware drove on the
 *        last compare match and dispatches the notification.
 * @param Channel Channel that triggered interrupt
 */
void Ocu_ProcessCompareMatch(Ocu_ChannelType Channel);

#define OCU_STOP_SEC_CODE
#include "MemMap.h"

#endif /* OCU_PRIVATE_H */
