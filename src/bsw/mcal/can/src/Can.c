/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : chip-independent
* Dependencies         : Can.h, Can_Hw.h
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file Can.c
 * @brief CAN driver - chip-independent logic.
 * @req SHALL_CAN - CAN driver implementation
 * @version 1.0.0
 * @date 2026-04-14
 * @author Shanghai Yule Electronics Technology Co., Ltd.
 *
 * All hardware access is delegated to the backend contract in Can_Hw.h. The
 * backend is selected at build time from hw/<chip>/, so this file contains no
 * chip conditionals and no register addresses.
 */

#include "Can.h"
#include "Can_Cfg.h"
#include "Can_Hw.h"
#include "Det.h"

#ifdef QEMU_CAN_LOOPBACK
#include "ComStack_Types.h"
#endif

#define CAN_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

static boolean Can_DriverInitialized = FALSE;
static Can_ControllerStateType Can_ControllerState[CAN_NUM_CONTROLLERS];
static const Can_ConfigType* Can_ConfigPtr = NULL_PTR;
/* Runtime error surface per controller: error counters and derived error
 * state (CAN_ERRORSTATE_ACTIVE/PASSIVE/BUSOFF). Maintained on the existing
 * state paths: Can_Init (reset), Can_SetControllerMode(STARTED) (bus-off
 * recovery reset) and Can_MainFunction_BusOff (migration from the backend
 * error counters / bus-off flag). */
static uint8 Can_RxErrorCounter[CAN_NUM_CONTROLLERS];
static uint8 Can_TxErrorCounter[CAN_NUM_CONTROLLERS];
static Can_ErrorStateType Can_ErrorState[CAN_NUM_CONTROLLERS];

#define CAN_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

/** @req SWS_Can_00101 */
static boolean Can_IsValidFdLength(uint8 length)
{
    /* ISO 11898-1 only defines these payload lengths in the CAN FD DLC field */
    if (length <= 8U) {
        return TRUE;
    }
    switch (length) {
        case 12U: case 16U: case 20U: case 24U:
        case 32U: case 48U: case 64U:
            return TRUE;
        default:
            return FALSE;
    }
}

/** @req SWS_Can_00108 */
static Can_ErrorStateType Can_DeriveErrorState(uint8 txErrorCounter, uint8 rxErrorCounter, boolean busOff)
{
    if (busOff != FALSE) {
        return CAN_ERRORSTATE_BUSOFF;
    }
    if ((txErrorCounter >= 128U) || (rxErrorCounter >= 128U)) {
        return CAN_ERRORSTATE_PASSIVE;
    }
    return CAN_ERRORSTATE_ACTIVE;
}

#define CAN_START_SEC_CODE
#include "MemMap.h"

#ifdef CAN_UNIT_TEST
/** Test seam: restores the pre-init state so every test starts clean. */
void Can_TestReset(void)
{
    uint8 i;

    Can_DriverInitialized = FALSE;
    Can_ConfigPtr = NULL_PTR;

    for (i = 0U; i < (uint8)CAN_NUM_CONTROLLERS; i++) {
        Can_ControllerState[i] = CAN_CS_UNINIT;
        Can_RxErrorCounter[i] = 0U;
        Can_TxErrorCounter[i] = 0U;
        Can_ErrorState[i] = CAN_ERRORSTATE_ACTIVE;
    }
}
#endif

/** @req SWS_Can_00001 */
void Can_Init(const Can_ConfigType* Config)
{
    uint8 i;

    #if (CAN_DEV_ERROR_DETECT == STD_ON)
    if (Config == NULL_PTR) {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, CAN_SID_INIT, CAN_E_PARAM_POINTER);
        return;
    }
    if (Can_DriverInitialized == TRUE) {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, CAN_SID_INIT, CAN_E_TRANSITION);
        return;
    }
    #endif

    Can_ConfigPtr = Config;

    Can_Hw_Init();

    for (i = 0U; i < (uint8)CAN_NUM_CONTROLLERS; i++) {
        Can_ControllerState[i] = CAN_CS_UNINIT;
        Can_RxErrorCounter[i] = 0U;
        Can_TxErrorCounter[i] = 0U;
        Can_ErrorState[i] = CAN_ERRORSTATE_ACTIVE;

        /* Unmapped controllers stay untouched: a configuration that names more
         * controllers than the chip provides must not program a wrong instance. */
        if ((i < Config->NumControllers) &&
            (Can_Hw_IsControllerAvailable(i) != FALSE)) {
            if (Can_Hw_InitController(i, &Config->Controllers[i]) == E_OK) {
                Can_ControllerState[i] = CAN_CS_STOPPED;
            }
        }
    }

    Can_DriverInitialized = TRUE;
}

/** @req SWS_Can_00002 */
void Can_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
    #if (CAN_DEV_ERROR_DETECT == STD_ON)
    if (versioninfo == NULL_PTR) {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, CAN_SID_GETVERSIONINFO, CAN_E_PARAM_POINTER);
        return;
    }
    #endif
    versioninfo->vendorID = CAN_VENDOR_ID;
    versioninfo->moduleID = CAN_MODULE_ID;
    versioninfo->sw_major_version = CAN_SW_MAJOR_VERSION;
    versioninfo->sw_minor_version = CAN_SW_MINOR_VERSION;
    versioninfo->sw_patch_version = CAN_SW_PATCH_VERSION;
}

/** @req SWS_Can_00003 */
Can_ReturnType Can_SetControllerMode(uint8 Controller, Can_ControllerStateType Transition)
{
    #if (CAN_DEV_ERROR_DETECT == STD_ON)
    if (Can_DriverInitialized == FALSE) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_SETCONTROLLERMODE, CAN_E_UNINIT);
        return CAN_NOT_OK;
    }
    if (Controller >= CAN_NUM_CONTROLLERS) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_SETCONTROLLERMODE, CAN_E_PARAM_CONTROLLER);
        return CAN_NOT_OK;
    }
    #endif

    switch (Transition) {
        case CAN_CS_STARTED:
            if (Can_ControllerState[Controller] != CAN_CS_STOPPED) {
                return CAN_NOT_OK;
            }
            if (Can_Hw_SetControllerMode(Controller, TRUE) != E_OK) {
                return CAN_NOT_OK;
            }
            Can_ControllerState[Controller] = CAN_CS_STARTED;
            /* Bus-off recovery: a controller that leaves freeze mode starts
             * with zeroed error counters and leaves the BUSOFF state. */
            Can_RxErrorCounter[Controller] = 0U;
            Can_TxErrorCounter[Controller] = 0U;
            Can_ErrorState[Controller] = CAN_ERRORSTATE_ACTIVE;
            break;

        case CAN_CS_STOPPED:
            if (Can_ControllerState[Controller] != CAN_CS_STARTED) {
                return CAN_NOT_OK;
            }
            if (Can_Hw_SetControllerMode(Controller, FALSE) != E_OK) {
                return CAN_NOT_OK;
            }
            Can_ControllerState[Controller] = CAN_CS_STOPPED;
            break;

        case CAN_CS_SLEEP:
            /* Not supported in this implementation */
            return CAN_NOT_OK;

        default:
            return CAN_NOT_OK;
    }

    return CAN_OK;
}

/** @req SWS_Can_00004 */
void Can_DisableControllerInterrupts(uint8 Controller)
{
    #if (CAN_DEV_ERROR_DETECT == STD_ON)
    if (Can_DriverInitialized == FALSE) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_DISABLECONTROLLERINTERRUPTS, CAN_E_UNINIT);
        return;
    }
    if (Controller >= CAN_NUM_CONTROLLERS) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_DISABLECONTROLLERINTERRUPTS, CAN_E_PARAM_CONTROLLER);
        return;
    }
    #endif

    Can_Hw_SetInterruptsEnabled(Controller, FALSE, FALSE);
}

/** @req SWS_Can_00005 */
void Can_EnableControllerInterrupts(uint8 Controller)
{
    boolean busOffProcessing;

    #if (CAN_DEV_ERROR_DETECT == STD_ON)
    if (Can_DriverInitialized == FALSE) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_ENABLECONTROLLERINTERRUPTS, CAN_E_UNINIT);
        return;
    }
    if (Controller >= CAN_NUM_CONTROLLERS) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_ENABLECONTROLLERINTERRUPTS, CAN_E_PARAM_CONTROLLER);
        return;
    }
    #endif

    busOffProcessing = Can_ConfigPtr->Controllers[Controller].BusOffProcessing;
    Can_Hw_SetInterruptsEnabled(Controller, TRUE, busOffProcessing);
}

/* Can_Write 等价重构助手: DLC 校验与 FD/经典帧负载写入逐路径保留 */

#if (CAN_DEV_ERROR_DETECT == STD_ON)
/** @brief FD/经典帧 DLC 校验 (等价重构助手, 仅 DET 使能时调用) */
static Can_ReturnType Can_WriteCheckDlc(uint8 controller, const Can_PduType* PduInfo)
{
    if (PduInfo->FdFrame == TRUE) {
        /* FD frames require a controller baudrate config with FD enabled;
         * same lookup as Can_Init (BaudrateConfigs[0]) via the stored config */
        const Can_ControllerConfigType* ctrlConfig = &Can_ConfigPtr->Controllers[controller];
        const Can_BaudrateConfigType* fdConfig = &ctrlConfig->BaudrateConfigs[0];
        if (fdConfig->FdEnabled != TRUE) {
            (void)Det_ReportError(CAN_MODULE_ID, 0U, CAN_SID_WRITECANID, CAN_E_PARAM_DLC);
            return CAN_NOT_OK;
        }
        if (Can_IsValidFdLength(PduInfo->CanDlc) != TRUE) {
            (void)Det_ReportError(CAN_MODULE_ID, 0U, CAN_SID_WRITECANID, CAN_E_PARAM_DLC);
            return CAN_NOT_OK;
        }
    } else if (PduInfo->CanDlc > 8U) {
        /* Classic frames remain limited to the 0..8 DLC range */
        (void)Det_ReportError(CAN_MODULE_ID, 0U, CAN_SID_WRITECANID, CAN_E_PARAM_DLC);
        return CAN_NOT_OK;
    }
    return CAN_OK;
}
#endif

/** @req SWS_Can_00006 */
Can_ReturnType Can_Write(Can_HwHandleType Hth, const Can_PduType* PduInfo)
{
    uint8 controller;
    uint8 mbIndex;

    #if (CAN_DEV_ERROR_DETECT == STD_ON)
    if (Can_DriverInitialized == FALSE) {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, CAN_SID_WRITECANID, CAN_E_UNINIT);
        return CAN_NOT_OK;
    }
    if (PduInfo == NULL_PTR) {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, CAN_SID_WRITECANID, CAN_E_PARAM_POINTER);
        return CAN_NOT_OK;
    }
    if (Hth >= CAN_NUM_HOH) {
        (void)Det_ReportError(CAN_MODULE_ID, 0U, CAN_SID_WRITECANID, CAN_E_PARAM_HANDLE);
        return CAN_NOT_OK;
    }
    #endif

    controller = (uint8)(Hth / (CAN_NUM_HOH / CAN_NUM_CONTROLLERS));
    mbIndex = (uint8)(Hth % (CAN_NUM_HOH / CAN_NUM_CONTROLLERS));

    #if (CAN_DEV_ERROR_DETECT == STD_ON)
    if (Can_WriteCheckDlc(controller, PduInfo) != CAN_OK) {
        return CAN_NOT_OK;
    }
    #endif

    /* Check if mailbox is available */
    if (Can_Hw_IsTxMailboxFree(controller, mbIndex) == FALSE) {
        return CAN_BUSY;
    }

    if (Can_Hw_WriteFrame(controller, mbIndex, PduInfo) != E_OK) {
        return CAN_NOT_OK;
    }

#ifdef QEMU_CAN_LOOPBACK
    {
        Can_HwType hwMailbox;
        PduInfoType rxPduInfo;
        extern void CanIf_RxIndication(const Can_HwType* Mailbox,
                                        const PduInfoType* PduInfoPtr);

        hwMailbox.ControllerId = (uint8)controller;
        hwMailbox.Hoh = Hth;
        hwMailbox.CanId = PduInfo->CanId;

        rxPduInfo.SduDataPtr = (uint8*)PduInfo->SduPtr;
        rxPduInfo.SduLength = (PduLengthType)PduInfo->CanDlc;
        rxPduInfo.MetaDataPtr = NULL_PTR;

        CanIf_RxIndication(&hwMailbox, &rxPduInfo);
    }
#endif

    return CAN_OK;
}

/** @req SWS_Can_00007 */
void Can_MainFunction_Write(void)
{
    uint8 ctrlIdx;

    /* Polling mode implementation - check TX completion */
    for (ctrlIdx = 0U; ctrlIdx < (uint8)CAN_NUM_CONTROLLERS; ctrlIdx++) {
        if (Can_ControllerState[ctrlIdx] == CAN_CS_STARTED) {
            uint32 flags = Can_Hw_GetTxCompleteFlags(ctrlIdx, 0U,
                                                     (uint8)(CAN_NUM_HOH / CAN_NUM_CONTROLLERS));

            if (flags != 0U) {
                /* Notify upper layer would happen here; clear the flags. */
                Can_Hw_ClearTxCompleteFlags(ctrlIdx, flags);
            }
        }
    }
}

/** @req SWS_Can_00008 */
void Can_MainFunction_Read(void)
{
    uint8 ctrlIdx;
    uint8 firstMb = (uint8)(CAN_NUM_HOH / CAN_NUM_CONTROLLERS);
    uint8 mbCount = (uint8)(CAN_NUM_HOH - firstMb);

    /* Polling mode implementation - check RX reception */
    for (ctrlIdx = 0U; ctrlIdx < (uint8)CAN_NUM_CONTROLLERS; ctrlIdx++) {
        if (Can_ControllerState[ctrlIdx] == CAN_CS_STARTED) {
            uint32 flags = Can_Hw_GetRxPendingFlags(ctrlIdx, firstMb, mbCount);

            if (flags != 0U) {
                /* Read message and notify upper layer would happen here. */
                Can_Hw_ClearRxPendingFlags(ctrlIdx, flags);
            }
        }
    }
}

/** @req SWS_Can_00009 */
void Can_MainFunction_BusOff(void)
{
    uint8 ctrlIdx;

    for (ctrlIdx = 0U; ctrlIdx < (uint8)CAN_NUM_CONTROLLERS; ctrlIdx++) {
        if (Can_ControllerState[ctrlIdx] == CAN_CS_STARTED) {
            boolean busOff = FALSE;

            /* Refresh the error counters from the hardware error counter
             * register (TXERRCNT / RXERRCNT). */
            Can_Hw_GetErrorCounters(ctrlIdx, &Can_TxErrorCounter[ctrlIdx],
                                    &Can_RxErrorCounter[ctrlIdx]);

            if (Can_Hw_IsBusOff(ctrlIdx) != FALSE) {
                /* Bus-off detected */
                /* CanIf_ControllerBusOff(ctrlIdx); */
                Can_Hw_ClearBusOff(ctrlIdx);
                busOff = TRUE;
            }
            Can_ErrorState[ctrlIdx] = Can_DeriveErrorState(Can_TxErrorCounter[ctrlIdx],
                                                           Can_RxErrorCounter[ctrlIdx],
                                                           busOff);
        }
    }
}

/** @req SWS_Can_00010 */
void Can_MainFunction_Wakeup(void)
{
    /* Wakeup handling */
}

/** @req SWS_Can_00011 */
void Can_MainFunction_Mode(void)
{
    /* Mode transition handling */
}

/** @req SWS_Can_00012 */
Std_ReturnType Can_CheckWakeup(uint8 Controller)
{
    #if (CAN_DEV_ERROR_DETECT == STD_ON)
    if (Can_DriverInitialized == FALSE) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_CHECKWAKEUP, CAN_E_UNINIT);
        return E_NOT_OK;
    }
    if (Controller >= CAN_NUM_CONTROLLERS) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_CHECKWAKEUP, CAN_E_PARAM_CONTROLLER);
        return E_NOT_OK;
    }
    #endif

    return (Can_Hw_IsWakeup(Controller) != FALSE) ? E_OK : E_NOT_OK;
}

/** @req SWS_Can_00013 */
Std_ReturnType Can_GetControllerErrorState(uint8 Controller, Can_ErrorStateType* ErrorStatePtr)
{
    #if (CAN_DEV_ERROR_DETECT == STD_ON)
    if (Can_DriverInitialized == FALSE) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_GETCONTROLLERERRORSTATE, CAN_E_UNINIT);
        return E_NOT_OK;
    }
    if (Controller >= CAN_NUM_CONTROLLERS) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_GETCONTROLLERERRORSTATE, CAN_E_PARAM_CONTROLLER);
        return E_NOT_OK;
    }
    if (ErrorStatePtr == NULL_PTR) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_GETCONTROLLERERRORSTATE, CAN_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    #endif

    *ErrorStatePtr = Can_ErrorState[Controller];
    return E_OK;
}

/** @req SWS_Can_00014 */
Std_ReturnType Can_GetControllerRxErrorCounter(uint8 Controller, uint8* RxErrorCounterPtr)
{
    #if (CAN_DEV_ERROR_DETECT == STD_ON)
    if (Can_DriverInitialized == FALSE) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_GETCONTROLLERRXERRORCOUNTER, CAN_E_UNINIT);
        return E_NOT_OK;
    }
    if (Controller >= CAN_NUM_CONTROLLERS) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_GETCONTROLLERRXERRORCOUNTER, CAN_E_PARAM_CONTROLLER);
        return E_NOT_OK;
    }
    if (RxErrorCounterPtr == NULL_PTR) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_GETCONTROLLERRXERRORCOUNTER, CAN_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    #endif

    *RxErrorCounterPtr = Can_RxErrorCounter[Controller];
    return E_OK;
}

/** @req SWS_Can_00015 */
Std_ReturnType Can_GetControllerTxErrorCounter(uint8 Controller, uint8* TxErrorCounterPtr)
{
    #if (CAN_DEV_ERROR_DETECT == STD_ON)
    if (Can_DriverInitialized == FALSE) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_GETCONTROLLERTXERRORCOUNTER, CAN_E_UNINIT);
        return E_NOT_OK;
    }
    if (Controller >= CAN_NUM_CONTROLLERS) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_GETCONTROLLERTXERRORCOUNTER, CAN_E_PARAM_CONTROLLER);
        return E_NOT_OK;
    }
    if (TxErrorCounterPtr == NULL_PTR) {
        (void)Det_ReportError(CAN_MODULE_ID, Controller, CAN_SID_GETCONTROLLERTXERRORCOUNTER, CAN_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    #endif

    *TxErrorCounterPtr = Can_TxErrorCounter[Controller];
    return E_OK;
}

#define CAN_STOP_SEC_CODE
#include "MemMap.h"

/* Version check */
#if defined(CAN_AR_RELEASE_MAJOR_VERSION) && (CAN_AR_RELEASE_MAJOR_VERSION != 4u)
#error "Can: AR major mismatch"
#endif
#if defined(CAN_AR_RELEASE_MINOR_VERSION) && (CAN_AR_RELEASE_MINOR_VERSION != 4u)
#error "Can: AR minor mismatch"
#endif
