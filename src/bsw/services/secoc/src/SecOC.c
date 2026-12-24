/**
 * @file SecOC.c
 * @brief Secure Onboard Communication
 * @copyright Copyright (c) 2025 yuleASR Project
 * @license MIT License
 * 
 * AUTOSAR Classic Platform - BSW Module
 * This file is part of the yuleASR AUTOSAR implementation.
 */

/*==================================================================================================
 *                              SECURE ONBOARD COMMUNICATION (SecOC)
 *==================================================================================================
 * FILENAME: SecOC.c
 * AUTOSAR VERSION: R22-11
 * DOCUMENT: AUTOSAR_SWS_SecureOnboardCommunication.pdf
 *==================================================================================================
 * PROJECT: yuleASR Classic AUTOSAR BSW
 * DESCRIPTION: Implementation of Secure Onboard Communication module
 *==================================================================================================
 */

/*==================================================================================================
 *                                         INCLUDES
 *==================================================================================================*/
#include "SecOC.h"
#include "PduR.h"
#include "Csm.h"
#include "Det.h"
#include "SchM_SecOC.h"
#include "NvM.h"
#include <string.h>

/*==================================================================================================
 *                                    VERSION CHECK
 *==================================================================================================*/
#if defined(SECOC_AR_RELEASE_MAJOR_VERSION) && (SECOC_AR_RELEASE_MAJOR_VERSION != 4u)
    #error "SecOC.c: AR major version mismatch"
#endif

#if defined(SECOC_AR_RELEASE_MINOR_VERSION) && (SECOC_AR_RELEASE_MINOR_VERSION != 7u)
    #error "SecOC.c: AR minor version mismatch"
#endif

/*==================================================================================================
 *                                    LOCAL DEFINES
 *==================================================================================================*/
#define SECOC_FRESHNESS_BYTE_LEN            (SECOC_FRESHNESS_VALUE_LENGTH / 8u)
#define SECOC_FRESHNESS_TX_BYTE_LEN         (SECOC_FRESHNESS_VALUE_TX_LENGTH / 8u)

/*--------------------------------------------------------------------------------------------------
 * Dem hook (weak symbol)
 * SecOC must not hard-link the Dem module: the hook is declared weak, so builds without Dem
 * keep working and the call is skipped.  The Dem integration provides the strong definition.
 * The event id comes from the configuration contract (SecOC.general.dem_event_id).
 *------------------------------------------------------------------------------------------------*/
#ifndef SECOC_DEM_EVENT_ID
#define SECOC_DEM_EVENT_ID                  (1u)
#endif
#ifndef DEM_EVENT_STATUS_FAILED
#define DEM_EVENT_STATUS_FAILED             (0x20u)  /* AUTOSAR Dem_EventStatusType */
#endif

#if defined(__GNUC__) || defined(__clang__)
#define SECOC_DEM_WEAK                      __attribute__((weak))
#else
#define SECOC_DEM_WEAK
#endif

extern Std_ReturnType Dem_ReportErrorStatus(uint16 EventId, uint8 EventStatus) SECOC_DEM_WEAK;

/*==================================================================================================
 *                                    LOCAL TYPES
 *==================================================================================================*/
typedef struct {
    uint8 data[SECOC_MAX_PDU_LENGTH];
    PduLengthType length;
    boolean inUse;
    PduIdType pduId;
} SecOC_BufferType;

typedef struct {
    uint32 freshnessValue;
    uint32 lastVerifiedFreshness;
    SecOC_VerificationStatusType status;
    SecOC_VerificationResultType lastResult;
    uint8 retryCount;
    boolean authInProgress;
    uint16 timeoutCounter;
} SecOC_RxPduStateType;

typedef struct {
    uint32 freshnessValue;
    boolean txInProgress;
} SecOC_TxPduStateType;

/*==================================================================================================
 *                                    LOCAL VARIABLES
 *==================================================================================================*/
#define SECOC_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "SecOC_MemMap.h"

static SecOC_BufferType SecOC_TxBuffers[SECOC_NUM_TX_PDUS];
static SecOC_BufferType SecOC_RxBuffers[SECOC_NUM_RX_PDUS];
static SecOC_TxPduStateType SecOC_TxPduState[SECOC_NUM_TX_PDUS];
static SecOC_RxPduStateType SecOC_RxPduState[SECOC_NUM_RX_PDUS];
static boolean SecOC_Initialized_Local = FALSE;

/* Freshness value sync master counter */
static uint32 SecOC_SyncMasterFreshness = 0u;

#if (SECOC_ENABLE_FRESHNESS_PERSISTENCE == STD_ON)
typedef struct {
    uint32 txFreshness[SECOC_NUM_TX_PDUS];
    uint32 rxLastVerifiedFreshness[SECOC_NUM_RX_PDUS];
    uint32 syncMasterFreshness;
    uint32 magic;
} SecOC_FreshnessNvMType;

#define SECOC_FRESHNESS_NVM_MAGIC    (0x534F4346u)

static SecOC_FreshnessNvMType SecOC_FreshnessNvMData;
static boolean SecOC_FreshnessDirty = FALSE;
#endif

#define SECOC_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "SecOC_MemMap.h"

/*==================================================================================================
 *                                    GLOBAL VARIABLES
 *==================================================================================================*/
#define SECOC_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "SecOC_MemMap.h"

boolean SecOC_Initialized = FALSE;
const SecOC_ConfigType* SecOC_ConfigPtr = NULL_PTR;

#define SECOC_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "SecOC_MemMap.h"

/*==================================================================================================
 *                                    LOCAL FUNCTIONS
 *==================================================================================================*/
#define SECOC_START_SEC_CODE
#include "SecOC_MemMap.h"

/**
 * @brief Get TX PDU index from PDU ID
 * @req SWS_SecOC_00100
 */
static sint16 SecOC_GetTxPduIndex(PduIdType pduId)
{
    if (pduId < SECOC_NUM_TX_PDUS) {
        return (sint16)pduId;
    }
    return -1;
}

/**
 * @brief Get RX PDU index from PDU ID
 * @req SWS_SecOC_00101
 */
static sint16 SecOC_GetRxPduIndex(PduIdType pduId)
{
    if (pduId < SECOC_NUM_RX_PDUS) {
        return (sint16)pduId;
    }
    return -1;
}

/**
 * @brief Increment freshness value
 * @req SWS_SecOC_00102
 */
static uint32 SecOC_IncrementFreshness(uint32 freshness)
{
    freshness++;
    /* Check for overflow */
    if (freshness >= SECOC_FRESHNESS_RESET_THRESHOLD) {
        freshness = 0u;
    }
    return freshness;
}

#if (SECOC_ENABLE_FRESHNESS_PERSISTENCE == STD_ON)
static void SecOC_RestoreFreshnessFromNvM(void)
{
    SecOC_FreshnessNvMType restored;
    uint16 i;

    (void)memset(&restored, 0, sizeof(restored));
    if (NvM_ReadBlock((NvM_BlockIdType)SECOC_NVM_BLOCK_FRESHNESS, &restored) != E_OK) {
        return;
    }
    if (restored.magic != SECOC_FRESHNESS_NVM_MAGIC) {
        return;
    }
    for (i = 0u; i < (uint16)SECOC_NUM_TX_PDUS; i++) {
        SecOC_TxPduState[i].freshnessValue = restored.txFreshness[i];
    }
    for (i = 0u; i < (uint16)SECOC_NUM_RX_PDUS; i++) {
        SecOC_RxPduState[i].lastVerifiedFreshness = restored.rxLastVerifiedFreshness[i];
    }
    SecOC_SyncMasterFreshness = restored.syncMasterFreshness;
}

static void SecOC_ScheduleFreshnessWrite(void)
{
    uint16 i;

    if (SecOC_FreshnessDirty == FALSE) {
        return;
    }
    for (i = 0u; i < (uint16)SECOC_NUM_TX_PDUS; i++) {
        SecOC_FreshnessNvMData.txFreshness[i] = SecOC_TxPduState[i].freshnessValue;
    }
    for (i = 0u; i < (uint16)SECOC_NUM_RX_PDUS; i++) {
        SecOC_FreshnessNvMData.rxLastVerifiedFreshness[i] = SecOC_RxPduState[i].lastVerifiedFreshness;
    }
    SecOC_FreshnessNvMData.syncMasterFreshness = SecOC_SyncMasterFreshness;
    SecOC_FreshnessNvMData.magic = SECOC_FRESHNESS_NVM_MAGIC;
    (void)NvM_WriteBlock((NvM_BlockIdType)SECOC_NVM_BLOCK_FRESHNESS, &SecOC_FreshnessNvMData);
    SecOC_FreshnessDirty = FALSE;
}
#endif

/**
 * @brief Build authentication data
 * @req SWS_SecOC_00103
 */
static void SecOC_BuildAuthData(const uint8* pduData, PduLengthType pduLength,
                                 uint32 freshnessValue, uint8 dataId,
                                 uint8* authData, uint16* authDataLen)
{
    uint16 idx = 0u;
    PduLengthType i;   /* pduLength 可达 SECOC_MAX_PDU_LENGTH(256), uint8 会回绕 */
    
    /* Add Data ID */
    authData[idx++] = dataId;
    
    /* Add freshness value (full) */
    for (i = 0u; i < SECOC_FRESHNESS_BYTE_LEN; i++) {
        authData[idx++] = (uint8)(freshnessValue >> ((SECOC_FRESHNESS_BYTE_LEN - 1u - i) * 8u));
    }
    
    /* Add PDU data */
    for (i = 0u; i < pduLength; i++) {
        authData[idx++] = pduData[i];
    }
    
    *authDataLen = idx;
}

/**
 * @brief Generate authentication code
 * @req SWS_SecOC_00104
 */
static Std_ReturnType SecOC_GenerateAuthCode(const uint8* authData, uint16 authDataLen,
                                              uint8* authCode, uint32* authCodeLen)
{
    /* SINGLESHOT (START|FINISH): a streaming START alone never triggers the
     * FINISH path inside Csm, so no MAC was ever produced (P1 Phase 8 fix) */
    return Csm_MacGenerate(SECOC_CSM_JOB_ID_AUTH, CSM_OPERATIONMODE_SINGLESHOT,
                           authData, authDataLen, authCode, authCodeLen);
}

/**
 * @brief Verify authentication code
 * @req SWS_SecOC_00105
 */
static Std_ReturnType SecOC_VerifyAuthCode(const uint8* authData, uint16 authDataLen,
                                            const uint8* authCode, uint32 authCodeLen,
                                            Csm_VerifyResultType* verifyResult)
{
    return Csm_MacVerify(SECOC_CSM_JOB_ID_VERIFY, CSM_OPERATIONMODE_SINGLESHOT,
                         authData, authDataLen, authCode, authCodeLen, verifyResult);
}

/**
 * @brief Process TX PDU - add security
 * @req SWS_SecOC_00106
 */
static Std_ReturnType SecOC_ProcessTxPdu(PduIdType pduId)
{
    sint16 idx;
    uint8 authData[SECOC_MAX_PDU_LENGTH + SECOC_FRESHNESS_BYTE_LEN + 1u];
    uint16 authDataLen;
    uint8 authCode[SECOC_MAX_AUTH_INFO_LEN];
    /* Pass the full buffer capacity: the Csm backend digest (HMAC-SHA256,
     * 32B) is longer than the truncated SecOC auth code (16B). Passing only
     * the truncated length made Csm_MacGenerate fail with E_NOT_OK and the
     * whole TX path returned before ever transmitting (P1 Phase 8 fix).
     * Only the first SECOC_AUTH_INFO_LENGTH bytes go on wire. */
    uint32 authCodeLen = SECOC_MAX_AUTH_INFO_LEN;
    uint8 securedPdu[SECOC_MAX_PDU_LENGTH + SECOC_FRESHNESS_TX_BYTE_LEN + SECOC_AUTH_INFO_LENGTH];
    PduLengthType securedPduLen;
    PduLengthType i;   /* 上界为 PduLengthType, 数据段可达 256 字节 */
    Std_ReturnType result;
    
    idx = SecOC_GetTxPduIndex(pduId);
    if (idx < 0) {
        return E_NOT_OK;
    }
    
    if (!SecOC_TxBuffers[idx].inUse) {
        return E_NOT_OK;
    }
    
    /* Increment freshness value */
    SecOC_TxPduState[idx].freshnessValue = 
        SecOC_IncrementFreshness(SecOC_TxPduState[idx].freshnessValue);
#if (SECOC_ENABLE_FRESHNESS_PERSISTENCE == STD_ON)
    SecOC_FreshnessDirty = TRUE;
#endif
    
    /* Build authentication data */
    SecOC_BuildAuthData(SecOC_TxBuffers[idx].data, SecOC_TxBuffers[idx].length,
                        SecOC_TxPduState[idx].freshnessValue, (uint8)pduId,
                        authData, &authDataLen);
    
    /* Generate authentication code */
    result = SecOC_GenerateAuthCode(authData, authDataLen, authCode, &authCodeLen);
    
    if (result != E_OK) {
        return E_NOT_OK;
    }
    
    /* Build secured PDU: [Data][Freshness (truncated)][Auth Code] */
    securedPduLen = 0u;
    
    /* Add original data (length <= SECOC_MAX_PDU_LENGTH, 已在 IfTransmit 校验) */
    for (i = 0u; i < SecOC_TxBuffers[idx].length; i++) {
        securedPdu[securedPduLen++] = SecOC_TxBuffers[idx].data[i];
    }
    
    /* Add truncated freshness value */
    for (i = 0u; i < SECOC_FRESHNESS_TX_BYTE_LEN; i++) {
        securedPdu[securedPduLen++] = 
            (uint8)(SecOC_TxPduState[idx].freshnessValue >> 
                   ((SECOC_FRESHNESS_TX_BYTE_LEN - 1u - i) * 8u));
    }
    
    /* Add authentication code */
    for (i = 0u; i < SECOC_AUTH_INFO_LENGTH; i++) {
        securedPdu[securedPduLen++] = authCode[i];
    }
    
    /* Transmit via PduR */
    {
        PduInfoType pduInfo;
        pduInfo.SduDataPtr = securedPdu;
        pduInfo.SduLength = securedPduLen;
        pduInfo.MetaDataPtr = NULL_PTR;
        
        result = PduR_SecOCTransmit(pduId, &pduInfo);
    }
    
    SecOC_TxBuffers[idx].inUse = FALSE;
    SecOC_TxPduState[idx].txInProgress = FALSE;
    
    return result;
}

/* SecOC_ProcessRxPdu 等价重构助手 */
static uint32 SecOC_ExtendFreshness(uint32 lastVerified, uint32 truncatedFreshness);
static void SecOC_VerifyRxBuffer(sint16 idx, PduIdType pduId,
                                 uint8* securedPdu, PduLengthType securedPduLen);

/**
 * @brief Process RX PDU - verify security
 * @req SWS_SecOC_00107
 */
static void SecOC_ProcessRxPdu(PduIdType pduId)
{
    sint16 idx;
    uint8* securedPdu;
    PduLengthType securedPduLen;

    idx = SecOC_GetRxPduIndex(pduId);
    if (idx < 0) {
        return;
    }

    if (!SecOC_RxBuffers[idx].inUse) {
        return;
    }

    SecOC_RxPduState[idx].authInProgress = TRUE;

    securedPdu = SecOC_RxBuffers[idx].data;
    securedPduLen = SecOC_RxBuffers[idx].length;

    /* Calculate original data length */
    if (securedPduLen < (SECOC_FRESHNESS_TX_BYTE_LEN + SECOC_AUTH_INFO_LENGTH)) {
        SecOC_RxPduState[idx].status = SECOC_VERIFICATIONFAILURE_STATUS;
        SecOC_RxPduState[idx].lastResult = SECOC_AUTHENTICATIONBUILDFAILURE;
        SecOC_RxPduState[idx].authInProgress = FALSE;
        SecOC_RxBuffers[idx].inUse = FALSE;
        return;
    }

    SecOC_VerifyRxBuffer(idx, pduId, securedPdu, securedPduLen);

    SecOC_RxPduState[idx].authInProgress = FALSE;
    SecOC_RxBuffers[idx].inUse = FALSE;
}

/**
 * @brief Reconstruct full 32-bit freshness from the truncated RX value (等价重构助手).
 * Window method: take high bits from lastVerifiedFreshness, then adjust
 * for wrap-around when the truncated counter rolled over since the last
 * verified value.  Half-range threshold = 0x8000 for 16-bit truncation.
 */
static uint32 SecOC_ExtendFreshness(uint32 lastVerified, uint32 truncatedFreshness)
{
    uint32 highBits = lastVerified & 0xFFFF0000u;
    uint16 lastLow = (uint16)(lastVerified & 0xFFFFu);
    uint16 rxLow = (uint16)(truncatedFreshness & 0xFFFFu);
    int32 diff = (int32)rxLow - (int32)lastLow;

    if (diff < -0x8000) {
        highBits += 0x10000u;
    } else if (diff > 0x8000) {
        if (highBits >= 0x10000u) {
            highBits -= 0x10000u;
        }
    }
    return highBits | (uint32)rxLow;
}

/**
 * @brief Verify one buffered RX PDU (等价重构助手): extract freshness and auth
 * code, run MAC verification and update state / forward data accordingly.
 */
static void SecOC_VerifyRxBuffer(sint16 idx, PduIdType pduId,
                                 uint8* securedPdu, PduLengthType securedPduLen)
{
    uint8 authData[SECOC_MAX_PDU_LENGTH + SECOC_FRESHNESS_BYTE_LEN + 1u];
    uint16 authDataLen;
    uint8 receivedAuthCode[SECOC_MAX_AUTH_INFO_LEN];
    Csm_VerifyResultType verifyResult;
    PduLengthType originalDataLen;
    uint8 i;
    uint32 receivedFreshness;
    Std_ReturnType result;

    /* Calculate original data length */
    originalDataLen = securedPduLen - SECOC_FRESHNESS_TX_BYTE_LEN - SECOC_AUTH_INFO_LENGTH;

    /* Extract truncated freshness value */
    receivedFreshness = 0u;
    for (i = 0u; i < SECOC_FRESHNESS_TX_BYTE_LEN; i++) {
        receivedFreshness = (receivedFreshness << 8u) |
                           securedPdu[originalDataLen + i];
    }

    /* Reconstruct full 32-bit freshness from the 16-bit truncated RX value
     * (window method, see SecOC_ExtendFreshness). */
    receivedFreshness = SecOC_ExtendFreshness(SecOC_RxPduState[idx].lastVerifiedFreshness,
                                              receivedFreshness);

    /* Extract authentication code */
    for (i = 0u; i < SECOC_AUTH_INFO_LENGTH; i++) {
        receivedAuthCode[i] = securedPdu[originalDataLen + SECOC_FRESHNESS_TX_BYTE_LEN + i];
    }

    /* Build authentication data for verification */
    SecOC_BuildAuthData(securedPdu, originalDataLen, receivedFreshness, (uint8)pduId,
                        authData, &authDataLen);

    /* Verify authentication code */
    result = SecOC_VerifyAuthCode(authData, authDataLen, receivedAuthCode,
                                   SECOC_AUTH_INFO_LENGTH, &verifyResult);

    if ((result == E_OK) && (verifyResult == CSM_E_VER_OK)) {
        SecOC_RxPduState[idx].status = SECOC_VERIFICATIONSUCCESS_STATUS;
        SecOC_RxPduState[idx].lastResult = SECOC_VERIFICATIONSUCCESS;
        SecOC_RxPduState[idx].lastVerifiedFreshness = receivedFreshness;
#if (SECOC_ENABLE_FRESHNESS_PERSISTENCE == STD_ON)
        SecOC_FreshnessDirty = TRUE;
#endif

        /* Forward verified data to upper layer */
        {
            PduInfoType pduInfo;
            pduInfo.SduDataPtr = securedPdu;
            pduInfo.SduLength = originalDataLen;
            pduInfo.MetaDataPtr = NULL_PTR;

            PduR_SecOCRxIndication(pduId, &pduInfo);
        }
    } else {
        SecOC_RxPduState[idx].status = SECOC_VERIFICATIONFAILURE_STATUS;
        SecOC_RxPduState[idx].lastResult = SECOC_VERIFICATIONFAILURE;
        SecOC_RxPduState[idx].retryCount++;

        if (SecOC_RxPduState[idx].retryCount >= SECOC_VERIFICATION_RETRY_COUNT) {
            /* MAC verification keeps failing: report the event to Dem.
             * The hook is weak, so builds without Dem skip the report. */
            if (Dem_ReportErrorStatus != NULL_PTR) {
                (void)Dem_ReportErrorStatus((uint16)SECOC_DEM_EVENT_ID,
                                            (uint8)DEM_EVENT_STATUS_FAILED);
            }
        }
    }
}

/*==================================================================================================
 *                                    GLOBAL FUNCTIONS
 *==================================================================================================*/

/**
 * @brief Initializes the SecOC module
 * @req SWS_SecOC_00001
 */
void SecOC_Init(const SecOC_ConfigType* configPtr)
{
    uint16 i;
    
#if (SECOC_DEV_ERROR_DETECT == STD_ON)
    if (SecOC_Initialized_Local == TRUE) {
        (void)Det_ReportError(SECOC_MODULE_ID, SECOC_INSTANCE_ID, SECOC_SID_INIT, 
                               SECOC_E_ALREADY_INITIALIZED);
        return;
    }
    
    if (configPtr == NULL_PTR) {
        (void)Det_ReportError(SECOC_MODULE_ID, SECOC_INSTANCE_ID, SECOC_SID_INIT, 
                               SECOC_E_PARAM_POINTER);
        return;
    }
#endif

    SchM_Enter_SecOC_SECOC_EXCLUSIVE_AREA_0();
    
    /* Initialize TX state */
    for (i = 0u; i < SECOC_NUM_TX_PDUS; i++) {
        SecOC_TxPduState[i].freshnessValue = 0u;
        SecOC_TxPduState[i].txInProgress = FALSE;
        SecOC_TxBuffers[i].inUse = FALSE;
        SecOC_TxBuffers[i].pduId = i;
    }
    
    /* Initialize RX state */
    for (i = 0u; i < SECOC_NUM_RX_PDUS; i++) {
        SecOC_RxPduState[i].freshnessValue = 0u;
        SecOC_RxPduState[i].lastVerifiedFreshness = 0u;
        SecOC_RxPduState[i].status = SECOC_UNVERIFIED;
        SecOC_RxPduState[i].lastResult = SECOC_NO_VERIFICATION;
        SecOC_RxPduState[i].retryCount = 0u;
        SecOC_RxPduState[i].authInProgress = FALSE;
        SecOC_RxPduState[i].timeoutCounter = 0u;
        SecOC_RxBuffers[i].inUse = FALSE;
        SecOC_RxBuffers[i].pduId = i;
    }
    
    SecOC_SyncMasterFreshness = 0u;
    SecOC_ConfigPtr = configPtr;
    SecOC_Initialized_Local = TRUE;
    SecOC_Initialized = TRUE;
    
#if (SECOC_ENABLE_FRESHNESS_PERSISTENCE == STD_ON)
    SecOC_FreshnessDirty = FALSE;
    SecOC_RestoreFreshnessFromNvM();
#endif

    SchM_Exit_SecOC_SECOC_EXCLUSIVE_AREA_0();
}

/**
 * @brief Deinitializes the SecOC module
 * @req SWS_SecOC_00002
 */
void SecOC_DeInit(void)
{
    uint16 i;
    
#if (SECOC_DEV_ERROR_DETECT == STD_ON)
    if (SecOC_Initialized_Local == FALSE) {
        (void)Det_ReportError(SECOC_MODULE_ID, SECOC_INSTANCE_ID, SECOC_SID_DEINIT, 
                               SECOC_E_UNINIT);
        return;
    }
#endif

    SchM_Enter_SecOC_SECOC_EXCLUSIVE_AREA_0();

#if (SECOC_ENABLE_FRESHNESS_PERSISTENCE == STD_ON)
    SecOC_ScheduleFreshnessWrite();
#endif

    /* Reset TX state */
    for (i = 0u; i < SECOC_NUM_TX_PDUS; i++) {
        SecOC_TxPduState[i].txInProgress = FALSE;
        SecOC_TxBuffers[i].inUse = FALSE;
    }
    
    /* Reset RX state */
    for (i = 0u; i < SECOC_NUM_RX_PDUS; i++) {
        SecOC_RxPduState[i].status = SECOC_UNVERIFIED;
        SecOC_RxPduState[i].authInProgress = FALSE;
        SecOC_RxBuffers[i].inUse = FALSE;
    }
    
    SecOC_ConfigPtr = NULL_PTR;
    SecOC_Initialized_Local = FALSE;
    SecOC_Initialized = FALSE;
    
    SchM_Exit_SecOC_SECOC_EXCLUSIVE_AREA_0();
}

/**
 * @brief Gets version information
 * @req SWS_SecOC_00040
 */
#if (SECOC_VERSION_INFO_API == STD_ON)
void SecOC_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
#if (SECOC_DEV_ERROR_DETECT == STD_ON)
    if (versioninfo == NULL_PTR) {
        (void)Det_ReportError(SECOC_MODULE_ID, SECOC_INSTANCE_ID, SECOC_SID_GETVERSIONINFO, 
                               SECOC_E_PARAM_POINTER);
        return;
    }
#endif

    versioninfo->vendorID = SECOC_VENDOR_ID;
    versioninfo->moduleID = SECOC_MODULE_ID;
    versioninfo->sw_major_version = SECOC_SW_MAJOR_VERSION;
    versioninfo->sw_minor_version = SECOC_SW_MINOR_VERSION;
    versioninfo->sw_patch_version = SECOC_SW_PATCH_VERSION;
}
#endif

/**
 * @brief Transmits a secured PDU
 * @req SWS_SecOC_00010
 */
Std_ReturnType SecOC_IfTransmit(PduIdType TxPduId, const PduInfoType* PduInfoPtr)
{
    sint16 idx;
    uint16 i;
    
#if (SECOC_DEV_ERROR_DETECT == STD_ON)
    if (SecOC_Initialized_Local == FALSE) {
        (void)Det_ReportError(SECOC_MODULE_ID, SECOC_INSTANCE_ID, SECOC_SID_IFTRANSMIT, 
                               SECOC_E_UNINIT);
        return E_NOT_OK;
    }
    
    if (PduInfoPtr == NULL_PTR) {
        (void)Det_ReportError(SECOC_MODULE_ID, SECOC_INSTANCE_ID, SECOC_SID_IFTRANSMIT, 
                               SECOC_E_PARAM_POINTER);
        return E_NOT_OK;
    }
#endif

    idx = SecOC_GetTxPduIndex(TxPduId);
    if (idx < 0) {
#if (SECOC_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(SECOC_MODULE_ID, SECOC_INSTANCE_ID, SECOC_SID_IFTRANSMIT, 
                               SECOC_E_INVALID_PDU_SDU_ID);
#endif
        return E_NOT_OK;
    }
    
    if (SecOC_TxBuffers[idx].inUse) {
        return E_NOT_OK;
    }

    /* SduLength 必须落在发送缓冲容量内, 否则 memcpy 会越界写 SecOC_TxBuffers */
    if (PduInfoPtr->SduLength > (PduLengthType)SECOC_MAX_PDU_LENGTH)
    {
#if (SECOC_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(SECOC_MODULE_ID, SECOC_INSTANCE_ID, SECOC_SID_IFTRANSMIT,
                               SECOC_E_INVALID_PARAMETER);
#endif
        return E_NOT_OK;
    }

    /* Copy PDU data into the TX buffer */
    if ((PduInfoPtr != NULL_PTR) && (PduInfoPtr->SduDataPtr != NULL_PTR))
    {
        SecOC_TxBuffers[idx].length = PduInfoPtr->SduLength;
        (void)memcpy(SecOC_TxBuffers[idx].data, PduInfoPtr->SduDataPtr, PduInfoPtr->SduLength);
        SecOC_TxBuffers[idx].inUse = TRUE;
        SecOC_TxBuffers[idx].pduId = TxPduId;
    }

    return E_OK;
}

/**
 * @brief Receive indication callback for secured PDUs (buffers the PDU;
 *        verification happens in SecOC_MainFunctionRx)
 * @req SWS_SecOC_00011
 */
void SecOC_IfRxIndication(PduIdType RxPduId, const PduInfoType* PduInfoPtr)
{
    sint16 idx;
    
#if (SECOC_DEV_ERROR_DETECT == STD_ON)
    if (SecOC_Initialized_Local == FALSE) {
        (void)Det_ReportError(SECOC_MODULE_ID, SECOC_INSTANCE_ID, SECOC_SID_IFRXINDICATION, 
                               SECOC_E_UNINIT);
        return;
    }
    
    if (PduInfoPtr == NULL_PTR) {
        (void)Det_ReportError(SECOC_MODULE_ID, SECOC_INSTANCE_ID, SECOC_SID_IFRXINDICATION, 
                               SECOC_E_PARAM_POINTER);
        return;
    }
#endif

    idx = SecOC_GetRxPduIndex(RxPduId);
    if (idx < 0) {
#if (SECOC_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(SECOC_MODULE_ID, SECOC_INSTANCE_ID, SECOC_SID_IFRXINDICATION, 
                               SECOC_E_INVALID_PDU_SDU_ID);
#endif
        return;
    }
    
    if (SecOC_RxBuffers[idx].inUse) {
        /* previous PDU still pending verification: drop the new one (busy) */
        return;
    }
    
    if ((PduInfoPtr->SduDataPtr != NULL_PTR) &&
        (PduInfoPtr->SduLength > 0u) &&
        (PduInfoPtr->SduLength <= SECOC_MAX_PDU_LENGTH)) {
        SecOC_RxBuffers[idx].length = PduInfoPtr->SduLength;
        (void)memcpy(SecOC_RxBuffers[idx].data, PduInfoPtr->SduDataPtr, PduInfoPtr->SduLength);
        SecOC_RxBuffers[idx].inUse = TRUE;
        SecOC_RxBuffers[idx].pduId = RxPduId;
    }
#if (SECOC_DEV_ERROR_DETECT == STD_ON)
    else {
        (void)Det_ReportError(SECOC_MODULE_ID, SECOC_INSTANCE_ID, SECOC_SID_IFRXINDICATION, 
                               SECOC_E_PARAM_POINTER);
    }
#endif
}

/**
 * @brief Tx confirmation callback
 * @req SWS_SecOC_00033
 */
void SecOC_TxConfirmation(PduIdType TxPduId, Std_ReturnType result)
{
    sint16 idx;
    
    (void)result;
    idx = SecOC_GetTxPduIndex(TxPduId);
    if (idx >= 0) {
        SecOC_TxPduState[idx].txInProgress = FALSE;
    }
}

/**
 * @brief Main function for TX processing: authenticates and transmits all
 *        buffered TX PDUs
 * @req SWS_SecOC_00020
 */
void SecOC_MainFunctionTx(void)
{
    PduIdType i;
    
    if (SecOC_Initialized_Local == FALSE) {
        return;
    }
    
    for (i = 0u; i < (PduIdType)SECOC_NUM_TX_PDUS; i++) {
        if ((SecOC_TxBuffers[i].inUse) &&
            (SecOC_TxPduState[i].txInProgress == FALSE)) {
            SecOC_TxPduState[i].txInProgress = TRUE;
            (void)SecOC_ProcessTxPdu(SecOC_TxBuffers[i].pduId);
        }
    }

#if (SECOC_ENABLE_FRESHNESS_PERSISTENCE == STD_ON)
    SecOC_ScheduleFreshnessWrite();
#endif
}

/**
 * @brief Main function for RX processing: verifies all buffered RX PDUs
 * @req SWS_SecOC_00021
 */
void SecOC_MainFunctionRx(void)
{
    PduIdType i;
    
    if (SecOC_Initialized_Local == FALSE) {
        return;
    }
    
    for (i = 0u; i < (PduIdType)SECOC_NUM_RX_PDUS; i++) {
        if (SecOC_RxBuffers[i].inUse) {
            SecOC_ProcessRxPdu(SecOC_RxBuffers[i].pduId);
        }
    }
}

/**
 * @brief Overrides verification status for a PDU
 * @req SWS_SecOC_00012
 */
Std_ReturnType SecOC_VerifyStatusOverride(PduIdType PduId, 
                                          SecOC_VerificationStatusType status)
{
    sint16 idx;
    
    idx = SecOC_GetRxPduIndex(PduId);
    if (idx < 0) {
        return E_NOT_OK;
    }
    
    if ((SecOC_ConfigPtr == NULL_PTR) ||
        (SecOC_ConfigPtr->overrideStatusAllowed != TRUE)) {
        return E_NOT_OK;
    }
    
    SecOC_RxPduState[idx].status = status;
    return E_OK;
}

/**
 * @brief Gets current verification status for a PDU
 * @req SWS_SecOC_00013
 */
SecOC_VerificationStatusType SecOC_GetVerificationStatus(PduIdType PduId)
{
    sint16 idx = SecOC_GetRxPduIndex(PduId);
    
    if (idx < 0) {
        return SECOC_UNVERIFIED;
    }
    return SecOC_RxPduState[idx].status;
}

/**
 * @brief Gets verification result for a PDU
 * @req SWS_SecOC_00014
 */
Std_ReturnType SecOC_GetVerificationResult(PduIdType PduId, 
                                           SecOC_VerificationResultType* resultPtr)
{
    sint16 idx;
    
    if (resultPtr == NULL_PTR) {
        return E_NOT_OK;
    }
    
    idx = SecOC_GetRxPduIndex(PduId);
    if (idx < 0) {
        return E_NOT_OK;
    }
    
    *resultPtr = SecOC_RxPduState[idx].lastResult;
    return E_OK;
}

#define SECOC_STOP_SEC_CODE
#include "MemMap.h"

/*==================================================================================================
*                                       END OF FILE
==================================================================================================*/
