/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP i.MX8M Mini
* Peripheral           : N/A (Service Layer)
* Dependencies         : PduR, Dem
*
* SW Version           : 1.0.0
* Build Version        : S32K3XXS32K3XX_MCAL_1.0.0
* Build Date           : 2026-04-15
* Author               : AI Agent (Dcm Development)
*
* (c) Copyright 2024-2026 Shanghai Yule Electronics Technology Co., Ltd.
* All Rights Reserved.
==================================================================================================*/

/*==================================================================================================
*                                             INCLUDES
==================================================================================================*/
#include "Dcm.h"
#include "Dcm_Cfg.h"
#include "PduR.h"
#include "Dem.h"
/* CRITICAL FIX: Dem_Config extern — demanded by Dcm_ProcessReadDTCInformation */
extern const Dem_ConfigType Dem_Config;

#include "Det.h"
#include "MemMap.h"
#include "string.h"

/*==================================================================================================
*                                  LOCAL CONSTANT DEFINITIONS
==================================================================================================*/
#define DCM_INSTANCE_ID                 (0x00U)

/* Module state */
#define DCM_STATE_UNINIT                (0x00U)
#define DCM_STATE_INIT                  (0x01U)
#define DCM_STATE_BUSY                  (0x02U)

/* Protocol state */
#define DCM_PROTOCOL_IDLE               (0x00U)
#define DCM_PROTOCOL_RX_IN_PROGRESS     (0x01U)
#define DCM_PROTOCOL_PROCESSING         (0x02U)
#define DCM_PROTOCOL_TX_IN_PROGRESS     (0x03U)

/* Response type */
#define DCM_RESPONSE_POSITIVE           (0x00U)
#define DCM_RESPONSE_NEGATIVE           (0x01U)

/*==================================================================================================
*                                  LOCAL MACRO DEFINITIONS
==================================================================================================*/
#if (DCM_DEV_ERROR_DETECT == STD_ON)
    #define DCM_DET_REPORT_ERROR(ApiId, ErrorId) \
        (void)Det_ReportError(DCM_MODULE_ID, DCM_INSTANCE_ID, (ApiId), (ErrorId))
#else
    #define DCM_DET_REPORT_ERROR(ApiId, ErrorId)
#endif

/*==================================================================================================
*                                  LOCAL TYPE DEFINITIONS
==================================================================================================*/
/* Protocol runtime state */
typedef struct
{
    uint8 State;
    uint8 CurrentSID;
    uint8 CurrentSubFunction;
    uint16 RxDataLength;
    uint16 TxDataLength;
    uint8 RxBuffer[DCM_RX_BUFFER_SIZE];
    uint8 TxBuffer[DCM_TX_BUFFER_SIZE];
    uint32 P2Timer;
    boolean ResponsePending;
} Dcm_ProtocolStateType;

/* Module internal state */
typedef struct
{
    uint8 State;
    const Dcm_ConfigType* ConfigPtr;
    uint8 CurrentSession;
    uint8 CurrentSecurityLevel;
    uint8 SecurityAttempts;
    uint32 SecurityDelayTimer;
    boolean SecurityDelayActive;
    uint32 S3Timer;
    uint8 IssuedSeed[DCM_SEED_SIZE];
    uint8 IssuedSeedLevel;
    boolean SeedValid;
    uint32 SeedRequestCounter;
    Dcm_ProtocolStateType ProtocolStates[DCM_NUM_PROTOCOLS];
    /* Download/Transfer state */
    uint32 DownloadAddress;
    uint32 DownloadSize;
    uint32 TransferOffset;
    uint8 BlockSequenceCounter;
    boolean TransferActive;
} Dcm_InternalStateType;

/*==================================================================================================
*                                  LOCAL VARIABLE DECLARATIONS
==================================================================================================*/
/* Configuration values are expressed in milliseconds; Dcm_MainFunction is
 * scheduled every DCM_MAIN_FUNCTION_PERIOD_MS. Convert once at load time. */
#define DCM_MS_TO_TICKS(ms) \
    ((((uint32)(ms)) + ((uint32)DCM_MAIN_FUNCTION_PERIOD_MS) - 1U) / ((uint32)DCM_MAIN_FUNCTION_PERIOD_MS))

#if defined(__GNUC__)
#define DCM_WEAK __attribute__((weak))
#else
#define DCM_WEAK
#endif

#define DCM_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

STATIC Dcm_InternalStateType Dcm_InternalState;
/* Reference PRNG state used by the default (weak) Dcm_GetSeed callout. */
STATIC uint32 Dcm_SeedRandom = 0x9E3779B9U;

#define DCM_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

/*==================================================================================================
*                                  LOCAL FUNCTION PROTOTYPES
==================================================================================================*/
STATIC void Dcm_ProcessRequest(uint8 ProtocolId);
STATIC void Dcm_SendPositiveResponse(uint8 ProtocolId, uint8 SID, const uint8* Data, uint16 Length);
STATIC void Dcm_SendNegativeResponse(uint8 ProtocolId, uint8 SID, uint8 NRC);
STATIC Std_ReturnType Dcm_ProcessDiagnosticSessionControl(uint8 ProtocolId, const uint8* Data, uint16 Length);
STATIC Std_ReturnType Dcm_ProcessEcuReset(uint8 ProtocolId, const uint8* Data, uint16 Length);
STATIC Std_ReturnType Dcm_ProcessSecurityAccess(uint8 ProtocolId, const uint8* Data, uint16 Length);
STATIC Std_ReturnType Dcm_ProcessTesterPresent(uint8 ProtocolId, const uint8* Data, uint16 Length);
STATIC Std_ReturnType Dcm_ProcessReadDataByIdentifier(uint8 ProtocolId, const uint8* Data, uint16 Length);
STATIC Std_ReturnType Dcm_ProcessWriteDataByIdentifier(uint8 ProtocolId, const uint8* Data, uint16 Length);
STATIC Std_ReturnType Dcm_ProcessReadDTCInformation(uint8 ProtocolId, const uint8* Data, uint16 Length);
STATIC Std_ReturnType Dcm_ProcessClearDiagnosticInformation(uint8 ProtocolId, const uint8* Data, uint16 Length);
STATIC Std_ReturnType Dcm_ProcessRoutineControl(uint8 ProtocolId, const uint8* Data, uint16 Length);
STATIC Std_ReturnType Dcm_ProcessRequestDownload(uint8 ProtocolId, const uint8* Data, uint16 Length);
STATIC Std_ReturnType Dcm_ProcessTransferData(uint8 ProtocolId, const uint8* Data, uint16 Length);
STATIC Std_ReturnType Dcm_ProcessRequestTransferExit(uint8 ProtocolId, const uint8* Data, uint16 Length);
STATIC const Dcm_DIDConfigType* Dcm_FindDID(uint16 DID);
STATIC const Dcm_RIDConfigType* Dcm_FindRID(uint16 RID);

/*==================================================================================================
*                                      LOCAL FUNCTIONS
==================================================================================================*/
#define DCM_START_SEC_CODE
#include "MemMap.h"

/**
 * @brief   Find DID configuration by DID value
 */
STATIC const Dcm_DIDConfigType* Dcm_FindDID(uint16 DID)
{
    const Dcm_DIDConfigType* result = NULL_PTR;
    uint8 i;

    if (Dcm_InternalState.ConfigPtr != NULL_PTR)
    {
        for (i = 0U; i < Dcm_InternalState.ConfigPtr->NumDIDs; i++)
        {
            if (Dcm_InternalState.ConfigPtr->DIDs[i].DID == DID)
            {
                result = &Dcm_InternalState.ConfigPtr->DIDs[i];
                break;
            }
        }
    }

    return result;
}

/**
 * @brief   Find RID configuration by RID value
 */
STATIC const Dcm_RIDConfigType* Dcm_FindRID(uint16 RID)
{
    const Dcm_RIDConfigType* result = NULL_PTR;
    uint8 i;

    if (Dcm_InternalState.ConfigPtr != NULL_PTR)
    {
        for (i = 0U; i < Dcm_InternalState.ConfigPtr->NumRIDs; i++)
        {
            if (Dcm_InternalState.ConfigPtr->RIDs[i].RID == RID)
            {
                result = &Dcm_InternalState.ConfigPtr->RIDs[i];
                break;
            }
        }
    }

    return result;
}

/**
 * @brief   Send positive response
 * @req SWS_Dcm_00102
 */
STATIC void Dcm_SendPositiveResponse(uint8 ProtocolId, uint8 SID, const uint8* Data, uint16 Length)
{
    Dcm_ProtocolStateType* protocolState = &Dcm_InternalState.ProtocolStates[ProtocolId];
    uint16 i;

    if (Length < DCM_TX_BUFFER_SIZE)
    {
        /* Build positive response: SID + 0x40（ISO 14229-1） */
        protocolState->TxBuffer[0] = SID + (uint32_t)(DCM_POSITIVE_RESPONSE_SID_OFFSET);

        /* Copy response data */
        for (i = 0U; i < Length; i++)
        {
            protocolState->TxBuffer[i + 1U] = Data[i];
        }

        protocolState->TxDataLength = Length + 1U;
        protocolState->State = DCM_PROTOCOL_TX_IN_PROGRESS;

        /* Trigger transmission via PduR */
        {
            PduInfoType pduInfo;
            pduInfo.SduDataPtr = protocolState->TxBuffer;
            pduInfo.SduLength = protocolState->TxDataLength;
            pduInfo.MetaDataPtr = NULL_PTR;

            (void)PduR_Transmit(ProtocolId, &pduInfo);
        }
    }
    else
    {
        Dcm_SendNegativeResponse(ProtocolId, SID, DCM_E_RESPONSE_TOO_LONG);
    }
}

/**
 * @brief   Send negative response
 * @req SWS_Dcm_00103
 */
STATIC void Dcm_SendNegativeResponse(uint8 ProtocolId, uint8 SID, uint8 NRC)
{
    Dcm_ProtocolStateType* protocolState = &Dcm_InternalState.ProtocolStates[ProtocolId];

    /* Build negative response: 0x7F + SID + NRC */
    protocolState->TxBuffer[0] = DCM_NEGATIVE_RESPONSE_SID;
    protocolState->TxBuffer[1] = SID;
    protocolState->TxBuffer[2] = NRC;

    protocolState->TxDataLength = 3U;
    protocolState->State = DCM_PROTOCOL_TX_IN_PROGRESS;

    /* Trigger transmission via PduR */
    {
        PduInfoType pduInfo;
        pduInfo.SduDataPtr = protocolState->TxBuffer;
        pduInfo.SduLength = protocolState->TxDataLength;
        pduInfo.MetaDataPtr = NULL_PTR;

        (void)PduR_Transmit(ProtocolId, &pduInfo);
    }
}

/**
 * @brief   Process Diagnostic Session Control service
 * @req SWS_Dcm_00100
 */
STATIC Std_ReturnType Dcm_ProcessDiagnosticSessionControl(uint8 ProtocolId, const uint8* Data, uint16 Length)
{
    Std_ReturnType result = E_NOT_OK;
    uint8 sessionType;
    uint8 responseData[5];/* 5 bytes: session + P2 hi + P2 lo + P2* hi + P2* lo */

    if (Length >= 1U)
    {
        sessionType = Data[0];

        /* Validate session type */
        switch (sessionType)
        {
            case DCM_DEFAULT_SESSION:
            case DCM_PROGRAMMING_SESSION:
            case DCM_EXTENDED_DIAGNOSTIC_SESSION:
            case DCM_SAFETY_SYSTEM_DIAGNOSTIC_SESSION:
                /* Update current session */
                Dcm_InternalState.CurrentSession = sessionType;

                /* Returning to the default session locks security access. */
                if (sessionType == DCM_DEFAULT_SESSION)
                {
                    Dcm_InternalState.CurrentSecurityLevel = DCM_SEC_LEV_LOCKED;
                    Dcm_InternalState.SeedValid = FALSE;
                }

                /* Build response: session type + P2 + P2* */
                responseData[0] = sessionType;
                responseData[1] = (uint8)(DCM_P2SERVER_MAX >> 8);
                responseData[2] = (uint8)(DCM_P2SERVER_MAX);
                responseData[3] = (uint8)(DCM_P2STAR_SERVER_MAX >> 8);
                responseData[4] = (uint8)(DCM_P2STAR_SERVER_MAX);

                Dcm_SendPositiveResponse(ProtocolId, DCM_SERVICE_DIAGNOSTIC_SESSION_CONTROL, responseData, 5U);
                result = E_OK;
                break;

            default:
                Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_DIAGNOSTIC_SESSION_CONTROL, DCM_E_SUBFUNCTION_NOT_SUPPORTED);
                break;
        }
    }
    else
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_DIAGNOSTIC_SESSION_CONTROL, DCM_E_INCORRECT_MESSAGE_LENGTH);
    }

    return result;
}

/**
 * @brief   Process ECU Reset service
 * @req SWS_Dcm_00101
 */
STATIC Std_ReturnType Dcm_ProcessEcuReset(uint8 ProtocolId, const uint8* Data, uint16 Length)
{
    Std_ReturnType result = E_NOT_OK;
    uint8 resetType;
    uint8 responseData[1];

    if (Length >= 1U)
    {
        resetType = Data[0];

        /* Validate reset type */
        switch (resetType)
        {
            case 0x01U: /* Hard Reset */
            case 0x02U: /* Key Off On Reset */
            case 0x03U: /* Soft Reset */
            case 0x04U: /* Enable Rapid Power Shutdown */
            case 0x05U: /* Disable Rapid Power Shutdown */
                /* Build response: reset type */
                responseData[0] = resetType;
                Dcm_SendPositiveResponse(ProtocolId, DCM_SERVICE_ECU_RESET, responseData, 1U);

                /* Perform reset (implementation specific) */
                /* Mcu_PerformReset(); */

                result = E_OK;
                break;

            default:
                Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_ECU_RESET, DCM_E_SUBFUNCTION_NOT_SUPPORTED);
                break;
        }
    }
    else
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_ECU_RESET, DCM_E_INCORRECT_MESSAGE_LENGTH);
    }

    return result;
}

/**
 * @brief   Process Security Access service
 * @req SWS_Dcm_00102
 */
STATIC Std_ReturnType Dcm_ProcessSecurityAccess(uint8 ProtocolId, const uint8* Data, uint16 Length)
{
    Std_ReturnType result = E_NOT_OK;
    uint8 subFunction;
    uint8 sub;
    uint8 securityLevel;
    boolean isKeyRequest;
    boolean suppressResponse;
    uint8 responseData[DCM_SEED_SIZE + 1U];

    if (Length >= 1U)
    {
        subFunction = Data[0];
        /* Bit 7 is suppressPosRspMsgIndicationBit; bits 0-6 carry the
         * sub-function. Odd values request a seed, even values send a key
         * (ISO 14229-1). Level identifier = (sub + 1) / 2. */
        suppressResponse = ((subFunction & 0x80U) != 0U) ? TRUE : FALSE;
        sub = (uint8)(subFunction & 0x7FU);
        isKeyRequest = ((sub & 0x01U) == 0U) ? TRUE : FALSE;
        securityLevel = (uint8)((sub + 1U) / 2U);

        if ((sub == 0U) || (securityLevel >= DCM_NUM_SECURITY_LEVELS))
        {
            Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_SECURITY_ACCESS, DCM_E_SUBFUNCTION_NOT_SUPPORTED);
        }
        else if ((Dcm_InternalState.SecurityDelayActive) != 0U)
        {
            Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_SECURITY_ACCESS, DCM_E_REQUIRED_TIME_DELAY_NOT_EXPIRED);
        }
        else if (isKeyRequest == FALSE)
        {
            uint8 seed[DCM_SEED_SIZE];
            uint8 i;

            if (Dcm_InternalState.SecurityAttempts >= DCM_MAX_SECURITY_ATTEMPTS)
            {
                Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_SECURITY_ACCESS, DCM_E_EXCEED_NUMBER_OF_ATTEMPTS);
                Dcm_InternalState.SecurityDelayActive = TRUE;
                Dcm_InternalState.SecurityDelayTimer = DCM_MS_TO_TICKS(DCM_SECURITY_DELAY_TIME);
            }
            else if ((Dcm_InternalState.CurrentSecurityLevel >= securityLevel) &&
                     (securityLevel != DCM_SEC_LEV_LOCKED))
            {
                /* Already unlocked: return a zero seed (ISO 14229-1). */
                responseData[0] = sub;
                for (i = 0U; i < DCM_SEED_SIZE; i++)
                {
                    responseData[i + 1U] = 0x00U;
                }
                if (suppressResponse == FALSE)
                {
                    Dcm_SendPositiveResponse(ProtocolId, DCM_SERVICE_SECURITY_ACCESS, responseData, DCM_SEED_SIZE + 1U);
                }
                result = E_OK;
            }
            else if ((Dcm_InternalState.SeedValid != FALSE) &&
                     (Dcm_InternalState.IssuedSeedLevel != securityLevel))
            {
                Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_SECURITY_ACCESS, DCM_E_REQUESTSEQUENCEERROR);
            }
            else if (Dcm_GetSeed(securityLevel, seed, DCM_SEED_SIZE) != E_OK)
            {
                Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_SECURITY_ACCESS, DCM_E_CONDITIONSNOTCORRECT);
            }
            else
            {
                responseData[0] = sub;
                for (i = 0U; i < DCM_SEED_SIZE; i++)
                {
                    Dcm_InternalState.IssuedSeed[i] = seed[i];
                    responseData[i + 1U] = seed[i];
                }
                Dcm_InternalState.IssuedSeedLevel = securityLevel;
                Dcm_InternalState.SeedValid = TRUE;

                if (suppressResponse == FALSE)
                {
                    Dcm_SendPositiveResponse(ProtocolId, DCM_SERVICE_SECURITY_ACCESS, responseData, DCM_SEED_SIZE + 1U);
                }
                result = E_OK;
            }
        }
        else
        {
            /* Send Key */
            if (Length >= (DCM_KEY_SIZE + 1U))
            {
                if ((Dcm_InternalState.SeedValid == FALSE) ||
                    (Dcm_InternalState.IssuedSeedLevel != securityLevel))
                {
                    Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_SECURITY_ACCESS, DCM_E_REQUESTSEQUENCEERROR);
                }
                else if (Dcm_CompareKey(securityLevel, &Data[1], DCM_KEY_SIZE) == E_OK)
                {
                    Dcm_InternalState.CurrentSecurityLevel = securityLevel;
                    Dcm_InternalState.SecurityAttempts = 0U;
                    Dcm_InternalState.SeedValid = FALSE;

                    responseData[0] = sub;
                    if (suppressResponse == FALSE)
                    {
                        Dcm_SendPositiveResponse(ProtocolId, DCM_SERVICE_SECURITY_ACCESS, responseData, 1U);
                    }
                    result = E_OK;
                }
                else
                {
                    Dcm_InternalState.SecurityAttempts++;
                    Dcm_InternalState.SeedValid = FALSE;
                    Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_SECURITY_ACCESS, DCM_E_INVALID_KEY);
                }
            }
            else
            {
                Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_SECURITY_ACCESS, DCM_E_INCORRECT_MESSAGE_LENGTH);
            }
        }
    }
    else
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_SECURITY_ACCESS, DCM_E_INCORRECT_MESSAGE_LENGTH);
    }

    return result;
}

/**
 * @brief   Process Tester Present service
 * @req SWS_Dcm_00103
 */
STATIC Std_ReturnType Dcm_ProcessTesterPresent(uint8 ProtocolId, const uint8* Data, uint16 Length)
{
    Std_ReturnType result = E_NOT_OK;
    uint8 subFunction;
    uint8 responseData[1];

    if (Length >= 1U)
    {
        subFunction = Data[0];

        if ((subFunction == 0x00U) || (subFunction == 0x80U))
        {
            /* Reset S3 timer */
            Dcm_InternalState.S3Timer = DCM_MS_TO_TICKS(DCM_S3SERVER);

            /* Send response (suppress for subFunction 0x80 if required) */
            if (subFunction == 0x00U)
            {
                responseData[0] = subFunction;
                Dcm_SendPositiveResponse(ProtocolId, DCM_SERVICE_TESTER_PRESENT, responseData, 1U);
            }

            result = E_OK;
        }
        else
        {
            Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_TESTER_PRESENT, DCM_E_SUBFUNCTION_NOT_SUPPORTED);
        }
    }
    else
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_TESTER_PRESENT, DCM_E_INCORRECT_MESSAGE_LENGTH);
    }

    return result;
}

/**
 * @brief   Process Read Data By Identifier service
 * @req SWS_Dcm_00104
 */
STATIC Std_ReturnType Dcm_ProcessReadDataByIdentifier(uint8 ProtocolId, const uint8* Data, uint16 Length)
{
    Std_ReturnType result = E_NOT_OK;
    uint16 did;
    const Dcm_DIDConfigType* didConfig;
    uint8 responseData[DCM_TX_BUFFER_SIZE];

    if (Length >= 2U)
    {
        /* Extract DID (big endian) */
        did = ((uint16)Data[0] << 8U) | Data[1];

        /* Find DID configuration */
        didConfig = Dcm_FindDID(did);

        if (didConfig != NULL_PTR)
        {
            /* Check security level */
            if (Dcm_InternalState.CurrentSecurityLevel >= didConfig->SecurityLevel)
            {
                /* Check session type */
                if ((didConfig->SessionType == (uint32_t)(DCM_DEFAULT_SESSION)) ||
                    (Dcm_InternalState.CurrentSession == didConfig->SessionType))
                {
                    /* Read data */
                    if (didConfig->ReadDataFnc != NULL_PTR)
                    {
                        if (didConfig->ReadDataFnc(&responseData[2]) == E_OK)
                        {
                            /* Build response: DID + data */
                            responseData[0] = (uint8)(did >> 8U);
                            responseData[1] = (uint8)(did);
                            Dcm_SendPositiveResponse(ProtocolId, DCM_SERVICE_READ_DATA_BY_IDENTIFIER, responseData, didConfig->DataLength + 2U);
                            result = E_OK;
                        }
                        else
                        {
                            Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_READ_DATA_BY_IDENTIFIER, DCM_E_CONDITIONS_NOT_CORRECT);
                        }
                    }
                    else
                    {
                        Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_READ_DATA_BY_IDENTIFIER, DCM_E_CONDITIONS_NOT_CORRECT);
                    }
                }
                else
                {
                    Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_READ_DATA_BY_IDENTIFIER, DCM_E_SERVICE_NOT_SUPPORTED);
                }
            }
            else
            {
                Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_READ_DATA_BY_IDENTIFIER, DCM_E_SECURITY_ACCESS_DENIED);
            }
        }
        else
        {
            Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_READ_DATA_BY_IDENTIFIER, DCM_E_REQUEST_OUT_OF_RANGE);
        }
    }
    else
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_READ_DATA_BY_IDENTIFIER, DCM_E_INCORRECT_MESSAGE_LENGTH);
    }

    return result;
}

/**
 * @brief   Process Write Data By Identifier service
 * @req SWS_Dcm_00105
 */
STATIC Std_ReturnType Dcm_ProcessWriteDataByIdentifier(uint8 ProtocolId, const uint8* Data, uint16 Length)
{
    Std_ReturnType result = E_NOT_OK;
    uint16 did;
    const Dcm_DIDConfigType* didConfig;

    if (Length >= 2U)
    {
        /* Extract DID (big endian) */
        did = ((uint16)Data[0] << 8U) | Data[1];

        /* Find DID configuration */
        didConfig = Dcm_FindDID(did);

        if (didConfig != NULL_PTR)
        {
            /* Check security level */
            if (Dcm_InternalState.CurrentSecurityLevel >= didConfig->SecurityLevel)
            {
                /* Check session type */
                if ((didConfig->SessionType == (uint32_t)(DCM_DEFAULT_SESSION)) ||
                    (Dcm_InternalState.CurrentSession == didConfig->SessionType))
                {
                    /* Write data */
                    if (didConfig->WriteDataFnc != NULL_PTR)
                    {
                        if (didConfig->WriteDataFnc(&Data[2], (uint16)(Length - 2U)) == E_OK)
                        {
                            /* Build response: DID */
                            uint8 responseData[2];
                            responseData[0] = (uint8)(did >> 8U);
                            responseData[1] = (uint8)(did);
                            Dcm_SendPositiveResponse(ProtocolId, DCM_SERVICE_WRITE_DATA_BY_IDENTIFIER, responseData, 2U);
                            result = E_OK;
                        }
                        else
                        {
                            Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_WRITE_DATA_BY_IDENTIFIER, DCM_E_CONDITIONS_NOT_CORRECT);
                        }
                    }
                    else
                    {
                        Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_WRITE_DATA_BY_IDENTIFIER, DCM_E_REQUEST_OUT_OF_RANGE);
                    }
                }
                else
                {
                    Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_WRITE_DATA_BY_IDENTIFIER, DCM_E_SERVICE_NOT_SUPPORTED);
                }
            }
            else
            {
                Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_WRITE_DATA_BY_IDENTIFIER, DCM_E_SECURITY_ACCESS_DENIED);
            }
        }
        else
        {
            Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_WRITE_DATA_BY_IDENTIFIER, DCM_E_REQUEST_OUT_OF_RANGE);
        }
    }
    else
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_WRITE_DATA_BY_IDENTIFIER, DCM_E_INCORRECT_MESSAGE_LENGTH);
    }

    return result;
}

/* Dcm_ProcessReadDTCInformation 子功能等价重构助手 */

/**
 * @brief reportNumberOfDTCByStatusMask (0x01/0x12) 响应构造 (等价重构助手)
 */
STATIC void Dcm_ReportNumberOfDTC(uint8 subFunction, uint8 dtcStatusMask,
                                  uint8* responseData, uint16* responseLength)
{
    uint16 dtcCount = 0U;
    uint8 i;

    /* Count DTCs matching the status mask */
    for (i = 0U; i < Dem_Config.NumDtcs; i++)
    {
        Dem_DTCStatusType dtcStatus;
        if (Dem_GetDTCStatus(Dem_Config.DtcParameters[i].Dtc,
                             DEM_DTC_ORIGIN_PRIMARY_MEMORY, &dtcStatus) == E_OK)
        {
            if ((dtcStatus & dtcStatusMask) != 0U)
            {
                dtcCount++;
            }
        }
    }

    responseData[0] = subFunction;
    responseData[1] = DEM_DTC_STATUS_AVAILABILITY_MASK;
    responseData[2] = 0x00U; /* DTCFormatIdentifier = ISO_14229 */
    responseData[3] = (uint8)(dtcCount >> 8);
    responseData[4] = (uint8)(dtcCount);
    *responseLength = 5U;
}

/**
 * @brief reportDTCByStatusMask (0x02/0x13) 响应构造 (等价重构助手)
 */
STATIC void Dcm_ReportDTCByStatusMask(uint8 subFunction, uint8 dtcStatusMask,
                                      uint8* responseData, uint16* responseLength)
{
    uint8 i;
    uint16 idx = 2U;

    responseData[0] = subFunction;
    responseData[1] = DEM_DTC_STATUS_AVAILABILITY_MASK;

    /* Return all DTCs matching the status mask */
    for (i = 0U; i < Dem_Config.NumDtcs; i++)
    {
        Dem_DTCStatusType dtcStatus;
        if (Dem_GetDTCStatus(Dem_Config.DtcParameters[i].Dtc,
                             DEM_DTC_ORIGIN_PRIMARY_MEMORY, &dtcStatus) == E_OK)
        {
            if ((dtcStatus & dtcStatusMask) != 0U)
            {
                if ((idx + 4U) < DCM_TX_BUFFER_SIZE)
                {
                    responseData[idx] = (uint8)(Dem_Config.DtcParameters[i].Dtc >> 16);
                    idx++;
                    responseData[idx] = (uint8)(Dem_Config.DtcParameters[i].Dtc >> 8);
                    idx++;
                    responseData[idx] = (uint8)(Dem_Config.DtcParameters[i].Dtc);
                    idx++;
                    responseData[idx] = dtcStatus;
                    idx++;
                }
            }
        }
    }

    *responseLength = idx;
}

/**
 * @brief reportSupportedDTC (0x0A) 响应构造 (等价重构助手)
 */
STATIC void Dcm_ReportSupportedDTC(uint8* responseData, uint16* responseLength)
{
    uint8 i;
    uint16 idx = 2U;

    responseData[0] = 0x0AU; /* reportSupportedDTC */
    responseData[1] = DEM_DTC_STATUS_AVAILABILITY_MASK;

    /* Return all configured DTCs */
    for (i = 0U; i < Dem_Config.NumDtcs; i++)
    {
        Dem_DTCStatusType dtcStatus;
        if (Dem_GetDTCStatus(Dem_Config.DtcParameters[i].Dtc,
                             DEM_DTC_ORIGIN_PRIMARY_MEMORY, &dtcStatus) == E_OK)
        {
            if ((idx + 4U) < DCM_TX_BUFFER_SIZE)
            {
                responseData[idx] = (uint8)(Dem_Config.DtcParameters[i].Dtc >> 16);
                idx++;
                responseData[idx] = (uint8)(Dem_Config.DtcParameters[i].Dtc >> 8);
                idx++;
                responseData[idx] = (uint8)(Dem_Config.DtcParameters[i].Dtc);
                idx++;
                responseData[idx] = dtcStatus;
                idx++;
            }
        }
    }

    *responseLength = idx;
}

/**
 * @brief ReadDTCInformation 子功能派发 (等价重构助手): 长度校验、
 *        正/负响应发送与 fallback 路径与原实现一致
 */
STATIC Std_ReturnType Dcm_ReadDtcSubFunction(uint8 ProtocolId, uint8 subFunction, const uint8* Data,
                                             uint16 Length)
{
    Std_ReturnType result = E_NOT_OK;
    uint8 responseData[DCM_TX_BUFFER_SIZE];
    uint16 responseLength = 0U;

    switch (subFunction)
    {
        case 0x01U: /* reportNumberOfDTCByStatusMask */
        case 0x12U: /* reportNumberOfEmissionsRelatedOBDDTCByStatusMask */
            if (Length >= 2U)
            {
                Dcm_ReportNumberOfDTC(subFunction, Data[1], responseData, &responseLength);
                Dcm_SendPositiveResponse(ProtocolId, DCM_SERVICE_READ_DTC_INFORMATION, responseData, responseLength);
                result = E_OK;
            }
            else
            {
                Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_READ_DTC_INFORMATION, DCM_E_INCORRECT_MESSAGE_LENGTH);
            }
            break;

        case 0x02U: /* reportDTCByStatusMask */
        case 0x13U: /* reportEmissionsRelatedOBDDTCByStatusMask */
            if (Length >= 2U)
            {
                Dcm_ReportDTCByStatusMask(subFunction, Data[1], responseData, &responseLength);
                Dcm_SendPositiveResponse(ProtocolId, DCM_SERVICE_READ_DTC_INFORMATION, responseData, responseLength);
                result = E_OK;
            }
            else
            {
                Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_READ_DTC_INFORMATION, DCM_E_INCORRECT_MESSAGE_LENGTH);
            }
            break;

        case 0x06U: /* reportDTCExtDataRecordByDTCNumber */
            if (Length >= 5U)
            {
                uint32 dtc = ((uint32)Data[1] << 16) | ((uint32)Data[2] << 8) | Data[3];
                uint8 extDataRecordNumber = Data[4];

                /* Simplified: return empty extended data */
                responseData[0] = subFunction;
                responseData[1] = (uint8)(dtc >> 16);
                responseData[2] = (uint8)(dtc >> 8);
                responseData[3] = (uint8)(dtc);
                responseData[4] = 0x00U; /* DTC status */
                responseData[5] = extDataRecordNumber;
                responseLength = 6U;
                Dcm_SendPositiveResponse(ProtocolId, DCM_SERVICE_READ_DTC_INFORMATION, responseData, responseLength);
                result = E_OK;
            }
            else
            {
                Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_READ_DTC_INFORMATION, DCM_E_INCORRECT_MESSAGE_LENGTH);
            }
            break;

        case 0x0AU: /* reportSupportedDTC */
            Dcm_ReportSupportedDTC(responseData, &responseLength);
            Dcm_SendPositiveResponse(ProtocolId, DCM_SERVICE_READ_DTC_INFORMATION, responseData, responseLength);
            result = E_OK;
            break;

        default:
            /* Simplified fallback - return no DTCs */
            responseData[0] = subFunction;
            responseData[1] = DEM_DTC_STATUS_AVAILABILITY_MASK;
            responseData[2] = 0x00U;
            responseData[3] = 0x00U;
            responseData[4] = 0x00U;
            Dcm_SendPositiveResponse(ProtocolId, DCM_SERVICE_READ_DTC_INFORMATION, responseData, 5U);
            result = E_OK;
            break;
    }

    return result;
}

/**
 * @brief   Process Read DTC Information service
 * @req SWS_Dcm_00106
 */
STATIC Std_ReturnType Dcm_ProcessReadDTCInformation(uint8 ProtocolId, const uint8* Data, uint16 Length)
{
    Std_ReturnType result = E_NOT_OK;

    if (Length >= 1U)
    {
        result = Dcm_ReadDtcSubFunction(ProtocolId, Data[0], Data, Length);
    }
    else
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_READ_DTC_INFORMATION, DCM_E_INCORRECT_MESSAGE_LENGTH);
    }

    return result;
}

/**
 * @brief   Process Clear Diagnostic Information service
 * @req SWS_Dcm_00107
 */
STATIC Std_ReturnType Dcm_ProcessClearDiagnosticInformation(uint8 ProtocolId, const uint8* Data, uint16 Length)
{
    Std_ReturnType result = E_NOT_OK;

    if (Length >= 3U)
    {
        /* Clear DTCs (implementation specific) */
        /* Dem_ClearDTCs(); */

        Dcm_SendPositiveResponse(ProtocolId, DCM_SERVICE_CLEAR_DIAGNOSTIC_INFORMATION, NULL_PTR, 0U);
        result = E_OK;
    }
    else
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_CLEAR_DIAGNOSTIC_INFORMATION, DCM_E_INCORRECT_MESSAGE_LENGTH);
    }

    return result;
}

/**
 * @brief   Build routine header (subFunction + RID) and send positive response
 */
STATIC void Dcm_RoutineSendPositive(uint8 ProtocolId, uint8 SubFunction, uint16 Rid, uint8* ResponseData, uint16 ResponseLength)
{
    ResponseData[0] = SubFunction;
    ResponseData[1] = (uint8)(Rid >> 8U);
    ResponseData[2] = (uint8)(Rid);
    Dcm_SendPositiveResponse(ProtocolId, DCM_SERVICE_ROUTINE_CONTROL, ResponseData, ResponseLength + 3U);
}

/**
 * @brief   Execute startRoutine callback and send response
 * @details NULL callback keeps result E_NOT_OK without negative response
 *          (original fall-through semantics)
 */
STATIC Std_ReturnType Dcm_RoutineRunStart(uint8 ProtocolId, uint8 SubFunction, uint16 Rid, const Dcm_RIDConfigType* RidConfig, const uint8* Data, uint16 Length, uint8* ResponseData, uint16* ResponseLength)
{
    if (RidConfig->StartFnc == NULL_PTR)
    {
        return E_NOT_OK;
    }

    if (RidConfig->StartFnc(&Data[3], (uint16)(Length - 3U), &ResponseData[3], ResponseLength) == E_OK)
    {
        Dcm_RoutineSendPositive(ProtocolId, SubFunction, Rid, ResponseData, *ResponseLength);
        return E_OK;
    }

    Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_ROUTINE_CONTROL, DCM_E_CONDITIONS_NOT_CORRECT);
    return E_NOT_OK;
}

/**
 * @brief   Execute stopRoutine callback and send response
 */
STATIC Std_ReturnType Dcm_RoutineRunStop(uint8 ProtocolId, uint8 SubFunction, uint16 Rid, const Dcm_RIDConfigType* RidConfig, const uint8* Data, uint16 Length, uint8* ResponseData, uint16* ResponseLength)
{
    if (RidConfig->StopFnc == NULL_PTR)
    {
        return E_NOT_OK;
    }

    if (RidConfig->StopFnc(&Data[3], (uint16)(Length - 3U), &ResponseData[3], ResponseLength) == E_OK)
    {
        Dcm_RoutineSendPositive(ProtocolId, SubFunction, Rid, ResponseData, *ResponseLength);
        return E_OK;
    }

    Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_ROUTINE_CONTROL, DCM_E_CONDITIONS_NOT_CORRECT);
    return E_NOT_OK;
}

/**
 * @brief   Execute requestRoutineResults callback and send response
 */
STATIC Std_ReturnType Dcm_RoutineRunRequestResult(uint8 ProtocolId, uint8 SubFunction, uint16 Rid, const Dcm_RIDConfigType* RidConfig, uint8* ResponseData, uint16* ResponseLength)
{
    if (RidConfig->RequestResultFnc == NULL_PTR)
    {
        return E_NOT_OK;
    }

    if (RidConfig->RequestResultFnc(&ResponseData[3], ResponseLength) == E_OK)
    {
        Dcm_RoutineSendPositive(ProtocolId, SubFunction, Rid, ResponseData, *ResponseLength);
        return E_OK;
    }

    Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_ROUTINE_CONTROL, DCM_E_CONDITIONS_NOT_CORRECT);
    return E_NOT_OK;
}

/**
 * @brief   Process Routine Control service
 * @req SWS_Dcm_00108
 */
STATIC Std_ReturnType Dcm_ProcessRoutineControl(uint8 ProtocolId, const uint8* Data, uint16 Length)
{
    Std_ReturnType result = E_NOT_OK;
    uint8 subFunction;
    uint16 rid;
    const Dcm_RIDConfigType* ridConfig;
    uint8 responseData[DCM_TX_BUFFER_SIZE];
    uint16 responseLength = 0U;

    if (Length < 3U)
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_ROUTINE_CONTROL, DCM_E_INCORRECT_MESSAGE_LENGTH);
        return E_NOT_OK;
    }

    subFunction = Data[0];
    rid = ((uint16)Data[1] << 8U) | Data[2];

    /* Find RID configuration */
    ridConfig = Dcm_FindRID(rid);

    if (ridConfig == NULL_PTR)
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_ROUTINE_CONTROL, DCM_E_REQUEST_OUT_OF_RANGE);
        return E_NOT_OK;
    }

    /* Check security level */
    if (Dcm_InternalState.CurrentSecurityLevel < ridConfig->SecurityLevel)
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_ROUTINE_CONTROL, DCM_E_SECURITY_ACCESS_DENIED);
        return E_NOT_OK;
    }

    /* Check session type (default session always allowed) */
    if ((ridConfig->SessionType != (uint32_t)(DCM_DEFAULT_SESSION)) &&
        (Dcm_InternalState.CurrentSession != ridConfig->SessionType))
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_ROUTINE_CONTROL, DCM_E_SERVICE_NOT_SUPPORTED);
        return E_NOT_OK;
    }

    /* Process routine based on subfunction */
    switch (subFunction)
    {
        case 0x01U: /* Start Routine */
            result = Dcm_RoutineRunStart(ProtocolId, subFunction, rid, ridConfig, Data, Length, responseData, &responseLength);
            break;

        case 0x02U: /* Stop Routine */
            result = Dcm_RoutineRunStop(ProtocolId, subFunction, rid, ridConfig, Data, Length, responseData, &responseLength);
            break;

        case 0x03U: /* Request Routine Results */
            result = Dcm_RoutineRunRequestResult(ProtocolId, subFunction, rid, ridConfig, responseData, &responseLength);
            break;

        default:
            Dcm_SendNegativeResponse(ProtocolId, DCM_SERVICE_ROUTINE_CONTROL, DCM_E_SUBFUNCTION_NOT_SUPPORTED);
            break;
    }

    return result;
}

/**
 * @brief   Process Request Download service (0x34)
 * @req SWS_Dcm_00109
 */
STATIC Std_ReturnType Dcm_ProcessRequestDownload(uint8 ProtocolId, const uint8* Data, uint16 Length)
{
    Std_ReturnType result = E_NOT_OK;
    uint8 dataFormatIdentifier;
    uint8 addressAndLengthFormatIdentifier;
    uint8 memoryAddressSize;
    uint8 memorySizeSize;
    uint8 responseData[5];/* 5 bytes: session + P2 hi + P2 lo + P2* hi + P2* lo */

    if (Length >= 3U)
    {
        dataFormatIdentifier = Data[0];
        addressAndLengthFormatIdentifier = Data[1];
        memoryAddressSize = (addressAndLengthFormatIdentifier >> 4U) & 0x0FU;
        memorySizeSize = addressAndLengthFormatIdentifier & 0x0FU;

        if (Length >= (2U + memoryAddressSize + memorySizeSize))
        {
            uint32 memoryAddress = 0U;
            uint32 memorySize = 0U;
            uint8 i;

            /* Extract memory address */
            for (i = 0U; i < memoryAddressSize; i++)
            {
                memoryAddress = (memoryAddress << 8U) | Data[2U + i];
            }

            /* Extract memory size */
            for (i = 0U; i < memorySizeSize; i++)
            {
                memorySize = (memorySize << 8U) | Data[2U + memoryAddressSize + i];
            }

            /* Store download parameters */
            Dcm_InternalState.DownloadAddress = memoryAddress;
            Dcm_InternalState.DownloadSize = memorySize;
            Dcm_InternalState.TransferOffset = 0U;
            Dcm_InternalState.BlockSequenceCounter = 0U;
            Dcm_InternalState.TransferActive = TRUE;

            /* Build response: lengthFormatIdentifier + maxNumberOfBlockLength */
            responseData[0] = 0x20U; /* lengthFormatIdentifier */
            responseData[1] = 0x00U;
            responseData[2] = (uint8)(DCM_TRANSFER_BLOCK_SIZE >> 8U);
            responseData[3] = (uint8)(DCM_TRANSFER_BLOCK_SIZE);

            Dcm_SendPositiveResponse(ProtocolId, DCM_UDS_SID_REQUEST_DOWNLOAD, responseData, 4U);
            result = E_OK;
        }
        else
        {
            Dcm_SendNegativeResponse(ProtocolId, DCM_UDS_SID_REQUEST_DOWNLOAD, DCM_E_INCORRECT_MESSAGE_LENGTH);
        }
    }
    else
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_UDS_SID_REQUEST_DOWNLOAD, DCM_E_INCORRECT_MESSAGE_LENGTH);
    }

    (void)dataFormatIdentifier; /* Unused in simplified implementation */
    return result;
}

/**
 * @brief   Process Transfer Data service (0x36)
 * @req SWS_Dcm_00110
 */
STATIC Std_ReturnType Dcm_ProcessTransferData(uint8 ProtocolId, const uint8* Data, uint16 Length)
{
    Std_ReturnType result = E_NOT_OK;
    uint8 blockSequenceCounter;
    uint16 dataLength;

    if (!Dcm_InternalState.TransferActive)
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_UDS_SID_TRANSFER_DATA, DCM_E_REQUESTSEQUENCEERROR);
        return result;
    }

    if (Length >= 1U)
    {
        blockSequenceCounter = Data[0];
        dataLength = (uint16)(Length - 1U);

        /* Validate block sequence counter */
        if (blockSequenceCounter == (uint8)(Dcm_InternalState.BlockSequenceCounter + 1U))
        {
            /* Update transfer state */
            Dcm_InternalState.BlockSequenceCounter = blockSequenceCounter;
            Dcm_InternalState.TransferOffset += dataLength;

            /* In a real implementation, data would be written to flash here */
            /* For now, just acknowledge the transfer */

            /* Build response: blockSequenceCounter */
            Dcm_SendPositiveResponse(ProtocolId, DCM_UDS_SID_TRANSFER_DATA, &blockSequenceCounter, 1U);
            result = E_OK;
        }
        else
        {
            Dcm_SendNegativeResponse(ProtocolId, DCM_UDS_SID_TRANSFER_DATA, DCM_E_WRONGBLOCKSEQUENCECOUNTER);
        }
    }
    else
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_UDS_SID_TRANSFER_DATA, DCM_E_INCORRECT_MESSAGE_LENGTH);
    }

    return result;
}

/**
 * @brief   Process Request Transfer Exit service (0x37)
 * @req SWS_Dcm_00111
 */
STATIC Std_ReturnType Dcm_ProcessRequestTransferExit(uint8 ProtocolId, const uint8* Data, uint16 Length)
{
    Std_ReturnType result = E_NOT_OK;

    if (!Dcm_InternalState.TransferActive)
    {
        Dcm_SendNegativeResponse(ProtocolId, DCM_UDS_SID_REQUEST_TRANSFER_EXIT, DCM_E_REQUESTSEQUENCEERROR);
        return result;
    }

    (void)Data;
    (void)Length;

    /* Finalize transfer */
    Dcm_InternalState.TransferActive = FALSE;
    Dcm_InternalState.BlockSequenceCounter = 0U;

    /* Build positive response (no parameters) */
    Dcm_SendPositiveResponse(ProtocolId, DCM_UDS_SID_REQUEST_TRANSFER_EXIT, NULL_PTR, 0U);
    result = E_OK;

    return result;
}

/**
 * @brief   Process incoming diagnostic request
 * @req SWS_Dcm_00101
 */
STATIC void Dcm_ProcessRequest(uint8 ProtocolId)
{
    Dcm_ProtocolStateType* protocolState = &Dcm_InternalState.ProtocolStates[ProtocolId];
    uint8 serviceId;

    if (protocolState->RxDataLength > 0U)
    {
        serviceId = protocolState->RxBuffer[0];

        /* Process based on service ID */
        switch (serviceId)
        {
            case DCM_SERVICE_DIAGNOSTIC_SESSION_CONTROL:
                (void)Dcm_ProcessDiagnosticSessionControl(ProtocolId, &protocolState->RxBuffer[1], (uint16)(protocolState->RxDataLength - 1U));
                break;

            case DCM_SERVICE_ECU_RESET:
                (void)Dcm_ProcessEcuReset(ProtocolId, &protocolState->RxBuffer[1], (uint16)(protocolState->RxDataLength - 1U));
                break;

            case DCM_SERVICE_SECURITY_ACCESS:
                (void)Dcm_ProcessSecurityAccess(ProtocolId, &protocolState->RxBuffer[1], (uint16)(protocolState->RxDataLength - 1U));
                break;

            case DCM_SERVICE_TESTER_PRESENT:
                (void)Dcm_ProcessTesterPresent(ProtocolId, &protocolState->RxBuffer[1], (uint16)(protocolState->RxDataLength - 1U));
                break;

            case DCM_SERVICE_READ_DATA_BY_IDENTIFIER:
                (void)Dcm_ProcessReadDataByIdentifier(ProtocolId, &protocolState->RxBuffer[1], (uint16)(protocolState->RxDataLength - 1U));
                break;

            case DCM_SERVICE_WRITE_DATA_BY_IDENTIFIER:
                (void)Dcm_ProcessWriteDataByIdentifier(ProtocolId, &protocolState->RxBuffer[1], (uint16)(protocolState->RxDataLength - 1U));
                break;

            case DCM_SERVICE_READ_DTC_INFORMATION:
                (void)Dcm_ProcessReadDTCInformation(ProtocolId, &protocolState->RxBuffer[1], (uint16)(protocolState->RxDataLength - 1U));
                break;

            case DCM_SERVICE_CLEAR_DIAGNOSTIC_INFORMATION:
                (void)Dcm_ProcessClearDiagnosticInformation(ProtocolId, &protocolState->RxBuffer[1], (uint16)(protocolState->RxDataLength - 1U));
                break;

            case DCM_SERVICE_ROUTINE_CONTROL:
                (void)Dcm_ProcessRoutineControl(ProtocolId, &protocolState->RxBuffer[1], (uint16)(protocolState->RxDataLength - 1U));
                break;

            case DCM_UDS_SID_REQUEST_DOWNLOAD:
                (void)Dcm_ProcessRequestDownload(ProtocolId, &protocolState->RxBuffer[1], (uint16)(protocolState->RxDataLength - 1U));
                break;

            case DCM_UDS_SID_TRANSFER_DATA:
                (void)Dcm_ProcessTransferData(ProtocolId, &protocolState->RxBuffer[1], (uint16)(protocolState->RxDataLength - 1U));
                break;

            case DCM_UDS_SID_REQUEST_TRANSFER_EXIT:
                (void)Dcm_ProcessRequestTransferExit(ProtocolId, &protocolState->RxBuffer[1], (uint16)(protocolState->RxDataLength - 1U));
                break;

            default:
                Dcm_SendNegativeResponse(ProtocolId, serviceId, DCM_E_SERVICE_NOT_SUPPORTED);
                break;
        }

        /* Any request received in a non-default session restarts S3
         * (ISO 14229-1); 0x3E is not the only keep-alive. */
        if (Dcm_InternalState.CurrentSession != DCM_DEFAULT_SESSION)
        {
            Dcm_InternalState.S3Timer = DCM_MS_TO_TICKS(DCM_S3SERVER);
        }
    }
}

/*==================================================================================================
*                                      GLOBAL FUNCTIONS
==================================================================================================*/

/**
 * @brief   Initializes the DCM module
 * @req SWS_Dcm_00001
 */
void Dcm_Init(const Dcm_ConfigType* ConfigPtr)
{
    uint8 i;

#if (DCM_DEV_ERROR_DETECT == STD_ON)
    if (ConfigPtr == NULL_PTR)
    {
        DCM_DET_REPORT_ERROR(DCM_SERVICE_ID_INIT, DCM_E_PARAM_POINTER);
        return;
    }
#endif

    /* Store configuration pointer */
    Dcm_InternalState.ConfigPtr = ConfigPtr;

    /* Initialize session and security */
    Dcm_InternalState.CurrentSession = DCM_DEFAULT_SESSION;
    Dcm_InternalState.CurrentSecurityLevel = DCM_SEC_LEV_LOCKED;
    Dcm_InternalState.SecurityAttempts = 0U;
    Dcm_InternalState.SecurityDelayActive = FALSE;
    Dcm_InternalState.SecurityDelayTimer = 0U;
    Dcm_InternalState.S3Timer = DCM_MS_TO_TICKS(DCM_S3SERVER);
    Dcm_InternalState.IssuedSeedLevel = DCM_SEC_LEV_LOCKED;
    Dcm_InternalState.SeedValid = FALSE;
    Dcm_InternalState.SeedRequestCounter = 0U;
    Dcm_SeedRandom = 0x9E3779B9U;

    /* Initialize transfer state */
    Dcm_InternalState.DownloadAddress = 0U;
    Dcm_InternalState.DownloadSize = 0U;
    Dcm_InternalState.TransferOffset = 0U;
    Dcm_InternalState.BlockSequenceCounter = 0U;
    Dcm_InternalState.TransferActive = FALSE;

    /* Initialize protocol states */
    for (i = 0U; i < DCM_NUM_PROTOCOLS; i++)
    {
        Dcm_InternalState.ProtocolStates[i].State = DCM_PROTOCOL_IDLE;
        Dcm_InternalState.ProtocolStates[i].CurrentSID = 0U;
        Dcm_InternalState.ProtocolStates[i].RxDataLength = 0U;
        Dcm_InternalState.ProtocolStates[i].TxDataLength = 0U;
        Dcm_InternalState.ProtocolStates[i].P2Timer = 0U;
        Dcm_InternalState.ProtocolStates[i].ResponsePending = FALSE;
    }

    /* Set module state to initialized */
    Dcm_InternalState.State = DCM_STATE_INIT;
}

/**
 * @brief   Deinitializes the DCM module
 * @req SWS_Dcm_00002
 */
void Dcm_DeInit(void)
{
#if (DCM_DEV_ERROR_DETECT == STD_ON)
    if (Dcm_InternalState.State != DCM_STATE_INIT)
    {
        DCM_DET_REPORT_ERROR(DCM_SERVICE_ID_DEINIT, DCM_E_UNINIT);
        return;
    }
#endif

    /* Clear configuration pointer */
    Dcm_InternalState.ConfigPtr = NULL_PTR;

    /* Reset session and security */
    Dcm_InternalState.CurrentSession = DCM_DEFAULT_SESSION;
    Dcm_InternalState.CurrentSecurityLevel = DCM_SEC_LEV_LOCKED;

    /* Set module state to uninitialized */
    Dcm_InternalState.State = DCM_STATE_UNINIT;
}

/**
 * @brief   Main function for DCM processing
 * @req SWS_Dcm_00003
 */
void Dcm_MainFunction(void)
{
    uint8 i;

    if (Dcm_InternalState.State == DCM_STATE_INIT)
    {
        /* S3 is one global timer because this implementation keeps a single
         * active session across protocols. */
        if (Dcm_InternalState.S3Timer > 0U)
        {
            Dcm_InternalState.S3Timer--;
            if (Dcm_InternalState.S3Timer == 0U)
            {
                /* Session timeout - return to default session and lock */
                Dcm_InternalState.CurrentSession = DCM_DEFAULT_SESSION;
                Dcm_InternalState.CurrentSecurityLevel = DCM_SEC_LEV_LOCKED;
                Dcm_InternalState.SeedValid = FALSE;
            }
        }

        /* Security delay is global and must be decremented once per call,
         * not once per protocol. */
        if ((Dcm_InternalState.SecurityDelayActive) != 0U)
        {
            if (Dcm_InternalState.SecurityDelayTimer > 0U)
            {
                Dcm_InternalState.SecurityDelayTimer--;
            }
            if (Dcm_InternalState.SecurityDelayTimer == 0U)
            {
                Dcm_InternalState.SecurityDelayActive = FALSE;
                Dcm_InternalState.SecurityAttempts = 0U;
            }
        }

        /* Process each protocol */
        for (i = 0U; i < DCM_NUM_PROTOCOLS; i++)
        {
            Dcm_ProtocolStateType* protocolState = &Dcm_InternalState.ProtocolStates[i];

            /* Handle P2 timeout */
            if (protocolState->P2Timer > 0U)
            {
                protocolState->P2Timer--;
                if (protocolState->P2Timer == 0U)
                {
                    /* P2 timeout - send response pending if needed */
                    if ((protocolState->ResponsePending) != 0U)
                    {
                        Dcm_SendNegativeResponse(i, protocolState->CurrentSID, DCM_E_RESPONSE_TOO_LONG);
                        protocolState->ResponsePending = FALSE;
                    }
                }
            }
        }
    }
}

/**
 * @brief   TxConfirmation callback from PduR
 * @req SWS_Dcm_00004
 */
void Dcm_TxConfirmation(PduIdType TxPduId, Std_ReturnType result)
{
#if (DCM_DEV_ERROR_DETECT == STD_ON)
    if (Dcm_InternalState.State != DCM_STATE_INIT)
    {
        DCM_DET_REPORT_ERROR(DCM_SERVICE_ID_TXCONFIRMATION, DCM_E_UNINIT);
        return;
    }
#endif

    if (TxPduId < DCM_NUM_PROTOCOLS)
    {
        /* Reset protocol state to idle after transmission complete */
        Dcm_InternalState.ProtocolStates[TxPduId].State = DCM_PROTOCOL_IDLE;
        Dcm_InternalState.ProtocolStates[TxPduId].TxDataLength = 0U;
    }
}

/**
 * @brief   RxIndication callback from PduR
 * @req SWS_Dcm_00005
 */
void Dcm_RxIndication(PduIdType RxPduId, const PduInfoType* PduInfoPtr)
{
#if (DCM_DEV_ERROR_DETECT == STD_ON)
    if (Dcm_InternalState.State != DCM_STATE_INIT)
    {
        DCM_DET_REPORT_ERROR(DCM_SERVICE_ID_RXINDICATION, DCM_E_UNINIT);
        return;
    }

    if (PduInfoPtr == NULL_PTR)
    {
        DCM_DET_REPORT_ERROR(DCM_SERVICE_ID_RXINDICATION, DCM_E_PARAM_POINTER);
        return;
    }
#endif

    if ((RxPduId < DCM_NUM_PROTOCOLS) && (PduInfoPtr != NULL_PTR))
    {
        Dcm_ProtocolStateType* protocolState = &Dcm_InternalState.ProtocolStates[RxPduId];

        /* Copy received data to RX buffer */
        if ((PduInfoPtr->SduDataPtr != NULL_PTR) && (PduInfoPtr->SduLength > 0U))
        {
            uint16 copyLength = (PduInfoPtr->SduLength < DCM_RX_BUFFER_SIZE) ?
                                (uint16)PduInfoPtr->SduLength : (uint16)DCM_RX_BUFFER_SIZE;

            (void)memcpy(protocolState->RxBuffer, PduInfoPtr->SduDataPtr, copyLength);
            protocolState->RxDataLength = copyLength;
            protocolState->State = DCM_PROTOCOL_PROCESSING;

            /* Process the request */
            Dcm_ProcessRequest((uint8)RxPduId);
        }
    }
}

/**
 * @brief   TriggerTransmit callback from PduR
 * @req SWS_Dcm_00006
 */
Std_ReturnType Dcm_TriggerTransmit(PduIdType TxPduId, PduInfoType* PduInfoPtr)
{
    Std_ReturnType result = E_NOT_OK;

#if (DCM_DEV_ERROR_DETECT == STD_ON)
    if (Dcm_InternalState.State != DCM_STATE_INIT)
    {
        DCM_DET_REPORT_ERROR(DCM_SERVICE_ID_TRIGGERTRANSMIT, DCM_E_UNINIT);
        return E_NOT_OK;
    }

    if (PduInfoPtr == NULL_PTR)
    {
        DCM_DET_REPORT_ERROR(DCM_SERVICE_ID_TRIGGERTRANSMIT, DCM_E_PARAM_POINTER);
        return E_NOT_OK;
    }
#endif

    if ((TxPduId < DCM_NUM_PROTOCOLS) && (PduInfoPtr != NULL_PTR))
    {
        Dcm_ProtocolStateType* protocolState = &Dcm_InternalState.ProtocolStates[TxPduId];

        /* Provide TX data */
        PduInfoPtr->SduDataPtr = protocolState->TxBuffer;
        PduInfoPtr->SduLength = protocolState->TxDataLength;

        result = E_OK;
    }

    return result;
}

/**
 * @brief   Default security access seed callout (weak)
 * @req SWS_Dcm_00102
 *
 * Keeps the stack functional for integration testing with a non-cryptographic
 * xorshift32 generator. Production projects must provide a strong override
 * backed by the HSM/Csm and a per-ECU seed/key algorithm.
 */
DCM_WEAK Std_ReturnType Dcm_GetSeed(uint8 SecurityLevel, uint8* Seed, uint8 SeedLength)
{
    uint8 i;
    uint32 x;

    if (Seed == NULL_PTR)
    {
        return E_NOT_OK;
    }

    Dcm_InternalState.SeedRequestCounter++;
    x = Dcm_SeedRandom ^ ((uint32)SecurityLevel << 24U) ^ Dcm_InternalState.SeedRequestCounter;

    for (i = 0U; i < SeedLength; i++)
    {
        x ^= (x << 13U);
        x ^= (x >> 17U);
        x ^= (x << 5U);
        Seed[i] = (uint8)(x & 0xFFU);
    }

    Dcm_SeedRandom = x;
    return E_OK;
}

/**
 * @brief   Default security access key verification callout (weak)
 * @req SWS_Dcm_00102
 *
 * Mirrors the reference transform used by the default Dcm_GetSeed. Production
 * projects must override this with the OEM key derivation/verification.
 */
DCM_WEAK Std_ReturnType Dcm_CompareKey(uint8 SecurityLevel, const uint8* Key, uint8 KeyLength)
{
    uint8 i;

    if ((Key == NULL_PTR) ||
        (Dcm_InternalState.SeedValid == FALSE) ||
        (Dcm_InternalState.IssuedSeedLevel != SecurityLevel) ||
        (KeyLength > DCM_SEED_SIZE))
    {
        return E_NOT_OK;
    }

    for (i = 0U; i < KeyLength; i++)
    {
        uint8 expected = (uint8)(Dcm_InternalState.IssuedSeed[i] ^ (uint8)(0x5AU + SecurityLevel + i));
        if (Key[i] != expected)
        {
            return E_NOT_OK;
        }
    }

    return E_OK;
}

/**
 * @brief   Get current security level
 * @req SWS_Dcm_00007
 */
Std_ReturnType Dcm_GetSecurityLevel(uint8* SecLevel)
{
    Std_ReturnType result = E_NOT_OK;

#if (DCM_DEV_ERROR_DETECT == STD_ON)
    if (Dcm_InternalState.State != DCM_STATE_INIT)
    {
        DCM_DET_REPORT_ERROR(0x0DU, DCM_E_UNINIT);
        return E_NOT_OK;
    }

    if (SecLevel == NULL_PTR)
    {
        DCM_DET_REPORT_ERROR(0x0DU, DCM_E_PARAM_POINTER);
        return E_NOT_OK;
    }
#endif

    if (SecLevel != NULL_PTR)
    {
        *SecLevel = Dcm_InternalState.CurrentSecurityLevel;
        result = E_OK;
    }

    return result;
}

/**
 * @brief   Get current session control type
 * @req SWS_Dcm_00008
 */
Std_ReturnType Dcm_GetSesCtrlType(uint8* SesCtrlType)
{
    Std_ReturnType result = E_NOT_OK;

#if (DCM_DEV_ERROR_DETECT == STD_ON)
    if (Dcm_InternalState.State != DCM_STATE_INIT)
    {
        DCM_DET_REPORT_ERROR(0x0CU, DCM_E_UNINIT);
        return E_NOT_OK;
    }

    if (SesCtrlType == NULL_PTR)
    {
        DCM_DET_REPORT_ERROR(0x0CU, DCM_E_PARAM_POINTER);
        return E_NOT_OK;
    }
#endif

    if (SesCtrlType != NULL_PTR)
    {
        *SesCtrlType = Dcm_InternalState.CurrentSession;
        result = E_OK;
    }

    return result;
}

/**
 * @brief   Reset to default session
 * @req SWS_Dcm_00009
 */
void Dcm_ResetToDefaultSession(void)
{
    Std_ReturnType result ;

#if (DCM_DEV_ERROR_DETECT == STD_ON)
    if (Dcm_InternalState.State != DCM_STATE_INIT)
    {
        DCM_DET_REPORT_ERROR(0x2DU, DCM_E_UNINIT);
        return;
    }
#endif

    Dcm_InternalState.CurrentSession = DCM_DEFAULT_SESSION;
    Dcm_InternalState.CurrentSecurityLevel = DCM_SEC_LEV_LOCKED;
    Dcm_InternalState.SecurityAttempts = 0U;
    Dcm_InternalState.SecurityDelayActive = FALSE;
    Dcm_InternalState.SecurityDelayTimer = 0U;
    Dcm_InternalState.SeedValid = FALSE;
    Dcm_InternalState.S3Timer = 0U;
    /* void return — matches Dcm.h declaration */
}

/**
 * @brief   Get version information
 * @req SWS_Dcm_00010
 */
#if (DCM_VERSION_INFO_API == STD_ON)
void Dcm_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
#if (DCM_DEV_ERROR_DETECT == STD_ON)
    if (versioninfo == NULL_PTR)
    {
        DCM_DET_REPORT_ERROR(DCM_SERVICE_ID_GETVERSIONINFO, DCM_E_PARAM_POINTER);
        return;
    }
#endif

    if (versioninfo != NULL_PTR)
    {
        versioninfo->vendorID = DCM_VENDOR_ID;
        versioninfo->moduleID = DCM_MODULE_ID;
        versioninfo->sw_major_version = DCM_SW_MAJOR_VERSION;
        versioninfo->sw_minor_version = DCM_SW_MINOR_VERSION;
        versioninfo->sw_patch_version = DCM_SW_PATCH_VERSION;
    }
}
#endif

#define DCM_STOP_SEC_CODE
#include "MemMap.h"

/*==================================================================================================
*                                       END OF FILE
==================================================================================================*/