/**********************************************************************************************************************
 * @file       Crypto_Hsm.c
 * @brief      Crypto Driver HSM (Hardware Security Module) Interface
 * @author     YuleTech AutoSAR Team
 * @version    2.0.0
 * @date       2026-12-24
 * @copyright  Shanghai Yule Electronics Technology Co., Ltd.
 *
 * @description
 *      HSM trust-root driver front end.  The state machine, the DET reporting
 *      and the keyId -> handle bookkeeping live here; every cryptographic
 *      primitive is delegated to an injected Crypto_Hsm_BackendType:
 *
 *        - Crypto_Hsm_GetMbedTLSBackend(): software reference backend
 *        - Crypto_Hsm_GetS32K3Backend():   NXP S32K3 HSM adapter
 *
 *      Fail-closed: without an installed backend Crypto_Hsm_Init() fails and
 *      every operation is refused (DET + E_NOT_OK).  Safe-boot verification
 *      only reports CRYPTO_VERIFICATION_PASSED when the backend verified the
 *      MAC of the image hash.
 *********************************************************************************************************************/

/**********************************************************************************************************************
 * INCLUDES
 *********************************************************************************************************************/
#include "Crypto.h"
#include "Crypto_Hsm_Backend.h"
#include "Det.h"
#include "MemMap.h"

/**********************************************************************************************************************
 * LOCAL MACROS
 *********************************************************************************************************************/
/* DET entries use the same unconditional policy as Crypto.c */
#define CRYPTO_HSM_DET(ApiId, ErrorId) \
    (void)Det_ReportError(CRYPTO_MODULE_ID, 0U, (ApiId), (ErrorId))

/**********************************************************************************************************************
 * LOCAL DATA TYPES
 *********************************************************************************************************************/
typedef enum
{
    HSM_STATE_UNINIT = 0,
    HSM_STATE_INIT,
    HSM_STATE_READY,
    HSM_STATE_BUSY,
    HSM_STATE_ERROR
} Hsm_StateType;

/**********************************************************************************************************************
 * LOCAL VARIABLES
 *********************************************************************************************************************/
#define CRYPTO_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"
STATIC Hsm_StateType Hsm_State = HSM_STATE_UNINIT;
STATIC const Crypto_HsmConfigType* Hsm_ConfigPtr = NULL_PTR;
STATIC const Crypto_Hsm_BackendType* Hsm_BackendPtr = NULL_PTR;
/* keyId -> opaque backend handle, index = Crypto key id */
STATIC Crypto_Hsm_KeyHandleType Hsm_KeyHandles[CRYPTO_HSM_MAX_KEY_SLOTS];
#define CRYPTO_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

/**********************************************************************************************************************
 * LOCAL FUNCTION PROTOTYPES
 *********************************************************************************************************************/
STATIC boolean Hsm_BackendComplete(const Crypto_Hsm_BackendType* backend);
STATIC void Hsm_ClearKeyHandles(void);
STATIC Crypto_Hsm_KeyHandleType Hsm_FindHandle(Crypto_KeyIdType keyId);
STATIC Std_ReturnType Hsm_StoreHandle(Crypto_KeyIdType keyId, Crypto_Hsm_KeyHandleType handle);
STATIC Std_ReturnType Hsm_ProcessAesJob(const Crypto_JobType* job);
STATIC Std_ReturnType Hsm_ProcessMacVerifyJob(const Crypto_JobType* job);
STATIC Std_ReturnType Hsm_ProcessRandomJob(const Crypto_JobType* job);

/**********************************************************************************************************************
 * LOCAL FUNCTIONS
 *********************************************************************************************************************/
/**********************************************************************************************************************
 * * Hsm_BackendComplete
 *********************************************************************************************************************/
STATIC boolean Hsm_BackendComplete(const Crypto_Hsm_BackendType* backend)
{
    return ((backend->Init != NULL_PTR) &&
            (backend->DeInit != NULL_PTR) &&
            (backend->LoadKey != NULL_PTR) &&
            (backend->KeyImport != NULL_PTR) &&
            (backend->KeyRelease != NULL_PTR) &&
            (backend->KeyDerive != NULL_PTR) &&
            (backend->AesGcmEncrypt != NULL_PTR) &&
            (backend->AesGcmDecrypt != NULL_PTR) &&
            (backend->MacVerify != NULL_PTR) &&
            (backend->Random != NULL_PTR) &&
            (backend->SelfTest != NULL_PTR)) ? TRUE : FALSE;
}

/**********************************************************************************************************************
 * * Hsm_ClearKeyHandles
 *********************************************************************************************************************/
STATIC void Hsm_ClearKeyHandles(void)
{
    uint32 index;

    for (index = 0U; index < CRYPTO_HSM_MAX_KEY_SLOTS; index++)
    {
        Hsm_KeyHandles[index] = CRYPTO_HSM_KEY_HANDLE_INVALID;
    }
}

/**********************************************************************************************************************
 * * Hsm_FindHandle
 *********************************************************************************************************************/
STATIC Crypto_Hsm_KeyHandleType Hsm_FindHandle(Crypto_KeyIdType keyId)
{
    if (keyId >= CRYPTO_HSM_MAX_KEY_SLOTS)
    {
        return CRYPTO_HSM_KEY_HANDLE_INVALID;
    }
    return Hsm_KeyHandles[keyId];
}

/**********************************************************************************************************************
 * * Hsm_StoreHandle
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_StoreHandle(Crypto_KeyIdType keyId, Crypto_Hsm_KeyHandleType handle)
{
    if ((keyId >= CRYPTO_HSM_MAX_KEY_SLOTS) || (handle == CRYPTO_HSM_KEY_HANDLE_INVALID))
    {
        return E_NOT_OK;
    }
    Hsm_KeyHandles[keyId] = handle;
    return E_OK;
}

/**********************************************************************************************************************
 * * Hsm_ProcessAesJob - AES-GCM ENCRYPT / DECRYPT
 * *
 * * Field conventions follow Crypto_MbedTLS_JobGcmService():
 * *   input8Ptr/inputLength          plaintext (encrypt) / ciphertext (decrypt)
 * *   secondaryInputPtr/Length       AAD
 * *   tertiaryInputPtr/Length        IV
 * *   output8Ptr                     ciphertext (encrypt) / plaintext (decrypt)
 * *   secondaryOutputPtr             tag (encrypt)
 * *   input8Ptr + inputLength        tag (decrypt, appended)
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_ProcessAesJob(const Crypto_JobType* job)
{
    const Crypto_JobPrimitiveInputOutputType* io = job->jobPrimitiveInputOutput;
    Crypto_Hsm_KeyHandleType handle = Hsm_FindHandle(job->cryptoKeyId);
    const uint8* aad = (const uint8*)io->secondaryInputPtr;
    const uint8* iv = (const uint8*)io->tertiaryInputPtr;

    if (handle == CRYPTO_HSM_KEY_HANDLE_INVALID)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_PARAM_HANDLE);
        return E_NOT_OK;
    }
    if ((io->input8Ptr == NULL_PTR) || (io->output8Ptr == NULL_PTR) || (iv == NULL_PTR) ||
        ((io->secondaryInputLength > 0U) && (aad == NULL_PTR)))
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_PARAM_POINTER);
        return E_NOT_OK;
    }

    if (job->jobPrimitiveInfo->service == CRYPTO_SERVICE_ENCRYPT)
    {
        uint8* tag = (uint8*)io->secondaryOutputPtr;

        if (tag == NULL_PTR)
        {
            CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_PARAM_POINTER);
            return E_NOT_OK;
        }
        return Hsm_BackendPtr->AesGcmEncrypt(handle, iv, io->tertiaryInputLength, aad,
                                             io->secondaryInputLength, io->input8Ptr,
                                             io->inputLength, io->output8Ptr, tag);
    }

    {
        const uint8* tag = &io->input8Ptr[io->inputLength];

        return Hsm_BackendPtr->AesGcmDecrypt(handle, iv, io->tertiaryInputLength, aad,
                                             io->secondaryInputLength, io->input8Ptr,
                                             io->inputLength, tag, io->output8Ptr);
    }
}

/**********************************************************************************************************************
 * * Hsm_ProcessMacVerifyJob - MACVERIFY
 * *
 * *   input8Ptr/inputLength        message
 * *   secondaryInputPtr/Length     expected MAC
 * *   verifyPtr                    PASSED / FAILED outcome
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_ProcessMacVerifyJob(const Crypto_JobType* job)
{
    const Crypto_JobPrimitiveInputOutputType* io = job->jobPrimitiveInputOutput;
    Crypto_Hsm_KeyHandleType handle = Hsm_FindHandle(job->cryptoKeyId);
    const uint8* mac = (const uint8*)io->secondaryInputPtr;

    if (handle == CRYPTO_HSM_KEY_HANDLE_INVALID)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_PARAM_HANDLE);
        return E_NOT_OK;
    }
    if ((io->input8Ptr == NULL_PTR) || (mac == NULL_PTR) || (io->verifyPtr == NULL_PTR))
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_PARAM_POINTER);
        return E_NOT_OK;
    }

    if (Hsm_BackendPtr->MacVerify(handle, io->input8Ptr, io->inputLength, mac,
                                  io->secondaryInputLength) == E_OK)
    {
        *io->verifyPtr = CRYPTO_VERIFICATION_PASSED;
    }
    else
    {
        *io->verifyPtr = CRYPTO_VERIFICATION_FAILED;
    }
    return E_OK;
}

/**********************************************************************************************************************
 * * Hsm_ProcessRandomJob - RANDOMGENERATE
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_ProcessRandomJob(const Crypto_JobType* job)
{
    const Crypto_JobPrimitiveInputOutputType* io = job->jobPrimitiveInputOutput;

    if ((io->output8Ptr == NULL_PTR) || (io->outputLengthPtr == NULL_PTR) ||
        (*io->outputLengthPtr == 0U))
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    return Hsm_BackendPtr->Random(io->output8Ptr, *io->outputLengthPtr);
}

/**********************************************************************************************************************
 * * Hsm_DispatchJob
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_DispatchJob(const Crypto_JobType* job)
{
    Std_ReturnType result;

    switch (job->jobPrimitiveInfo->service)
    {
        case CRYPTO_SERVICE_ENCRYPT:
        case CRYPTO_SERVICE_DECRYPT:
            result = Hsm_ProcessAesJob(job);
            break;
        case CRYPTO_SERVICE_MACVERIFY:
            result = Hsm_ProcessMacVerifyJob(job);
            break;
        case CRYPTO_SERVICE_RANDOMGENERATE:
            result = Hsm_ProcessRandomJob(job);
            break;
        default:
            /* HASH / SIGN / KEYDERIVE / ECDH are not trust-root primitives */
            CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_NOT_SUPPORTED);
            result = E_NOT_OK;
            break;
    }
    return result;
}

/**********************************************************************************************************************
 * * GLOBAL FUNCTIONS - BACKEND INJECTION
 *********************************************************************************************************************/
#define CRYPTO_START_SEC_CODE
#include "MemMap.h"

/**********************************************************************************************************************
 * * Crypto_Hsm_InstallBackend
 *********************************************************************************************************************/
/** @req SWS_Crypto_00019 */
Std_ReturnType Crypto_Hsm_InstallBackend(const Crypto_Hsm_BackendType* backend)
{
    if (backend == NULL_PTR)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_INIT, CRYPTO_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if (Hsm_BackendComplete(backend) == FALSE)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_INIT, CRYPTO_E_PARAM_HANDLE);
        return E_NOT_OK;
    }
    if (Hsm_State != HSM_STATE_UNINIT)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_INIT, CRYPTO_E_PARAM_STATE);
        return E_NOT_OK;
    }
    Hsm_BackendPtr = backend;
    return E_OK;
}

/**********************************************************************************************************************
 * * Crypto_Hsm_GetBackend
 *********************************************************************************************************************/
const Crypto_Hsm_BackendType* Crypto_Hsm_GetBackend(void)
{
    return Hsm_BackendPtr;
}

/**********************************************************************************************************************
 * * GLOBAL FUNCTIONS - HSM INITIALIZATION
 *********************************************************************************************************************/
/**********************************************************************************************************************
 * * Crypto_Hsm_Init
 *********************************************************************************************************************/
/** @req SWS_Crypto_00020 */
Std_ReturnType Crypto_Hsm_Init(const Crypto_HsmConfigType* config)
{
    if (config == NULL_PTR)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_INIT, CRYPTO_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if (Hsm_BackendPtr == NULL_PTR)
    {
        /* Fail-closed: no trust root installed, HSM services stay unavailable. */
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_INIT, CRYPTO_E_UNINIT);
        Hsm_State = HSM_STATE_UNINIT;
        return E_NOT_OK;
    }

    if (Hsm_State != HSM_STATE_UNINIT)
    {
        Crypto_Hsm_DeInit();
    }

    Hsm_ConfigPtr = config;
    Hsm_State = HSM_STATE_INIT;
    if (Hsm_BackendPtr->Init() != E_OK)
    {
        Hsm_State = HSM_STATE_ERROR;
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_INIT, CRYPTO_E_PARAM_STATE);
        return E_NOT_OK;
    }

    Hsm_ClearKeyHandles();
    Hsm_State = HSM_STATE_READY;
    return E_OK;
}

/**********************************************************************************************************************
 * * Crypto_Hsm_DeInit
 *********************************************************************************************************************/
/** @req SWS_Crypto_00021 */
void Crypto_Hsm_DeInit(void)
{
    if (Hsm_State == HSM_STATE_UNINIT)
    {
        return;
    }
    if (Hsm_BackendPtr != NULL_PTR)
    {
        Hsm_BackendPtr->DeInit();
    }
    Hsm_ClearKeyHandles();
    Hsm_State = HSM_STATE_UNINIT;
    Hsm_ConfigPtr = NULL_PTR;
}

/**********************************************************************************************************************
 * * GLOBAL FUNCTIONS - HSM STATUS
 *********************************************************************************************************************/
/**********************************************************************************************************************
 * * Crypto_Hsm_IsAvailable
 *********************************************************************************************************************/
/** @req SWS_Crypto_00022 */
boolean Crypto_Hsm_IsAvailable(void)
{
    return ((Hsm_State == HSM_STATE_READY) || (Hsm_State == HSM_STATE_BUSY)) ? TRUE : FALSE;
}

/**********************************************************************************************************************
 * * Crypto_Hsm_GetState
 *********************************************************************************************************************/
/** @req SWS_Crypto_00023 */
Crypto_HsmStateType Crypto_Hsm_GetState(void)
{
    switch (Hsm_State)
    {
        case HSM_STATE_READY:
            return CRYPTO_HSM_IDLE;
        case HSM_STATE_BUSY:
            return CRYPTO_HSM_BUSY;
        case HSM_STATE_ERROR:
            return CRYPTO_HSM_ERROR;
        case HSM_STATE_UNINIT:
        case HSM_STATE_INIT:
        default:
            return CRYPTO_HSM_UNINIT;
    }
}

/**********************************************************************************************************************
 * * GLOBAL FUNCTIONS - HSM OPERATIONS
 *********************************************************************************************************************/
/**********************************************************************************************************************
 * * Crypto_Hsm_ProcessJob
 *********************************************************************************************************************/
/** @req SWS_Crypto_00024 */
Std_ReturnType Crypto_Hsm_ProcessJob(const Crypto_JobType* job)
{
    Std_ReturnType result;

    if (Hsm_State != HSM_STATE_READY)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    if ((job == NULL_PTR) || (job->jobPrimitiveInfo == NULL_PTR) ||
        (job->jobPrimitiveInputOutput == NULL_PTR))
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_PARAM_POINTER);
        return E_NOT_OK;
    }

    Hsm_State = HSM_STATE_BUSY;
    result = Hsm_DispatchJob(job);
    Hsm_State = HSM_STATE_READY;
    return result;
}

/**********************************************************************************************************************
 * * Crypto_Hsm_KeyImport
 *********************************************************************************************************************/
/** @brief Imports plaintext key material into the backend; returns an opaque handle. */
Std_ReturnType Crypto_Hsm_KeyImport(const uint8* keyMaterial, uint32 keyLength,
                                    Crypto_Hsm_KeyHandleType* handle)
{
    if (Hsm_State != HSM_STATE_READY)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_KEYELEMENTSET, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    if ((keyMaterial == NULL_PTR) || (handle == NULL_PTR) || (keyLength == 0U) ||
        (keyLength > CRYPTO_HSM_MAX_KEY_MATERIAL))
    {
        CRYPTO_HSM_DET(CRYPTO_SID_KEYELEMENTSET, CRYPTO_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    return Hsm_BackendPtr->KeyImport(keyMaterial, keyLength, handle);
}

/**********************************************************************************************************************
 * * Crypto_Hsm_BindKeyHandle
 *********************************************************************************************************************/
/**
 * @brief Maps an imported backend handle onto a configured Crypto key id so
 *        that job processing can resolve it (used by KeyM after KeyImport).
 */
Std_ReturnType Crypto_Hsm_BindKeyHandle(Crypto_KeyIdType keyId, Crypto_Hsm_KeyHandleType handle)
{
    if (Hsm_State != HSM_STATE_READY)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_KEYELEMENTSET, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    if (Hsm_StoreHandle(keyId, handle) != E_OK)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_KEYELEMENTSET, CRYPTO_E_PARAM_HANDLE);
        return E_NOT_OK;
    }
    return E_OK;
}

/**********************************************************************************************************************
 * * Crypto_Hsm_KeyRelease
 *********************************************************************************************************************/
/** @brief Wipes a backend key slot and forgets its handle. */
Std_ReturnType Crypto_Hsm_KeyRelease(Crypto_Hsm_KeyHandleType handle)
{
    uint32 index;

    if (Hsm_State != HSM_STATE_READY)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_KEYELEMENTCLEAR, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    if (handle == CRYPTO_HSM_KEY_HANDLE_INVALID)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_KEYELEMENTCLEAR, CRYPTO_E_PARAM_HANDLE);
        return E_NOT_OK;
    }

    for (index = 0U; index < CRYPTO_HSM_MAX_KEY_SLOTS; index++)
    {
        if (Hsm_KeyHandles[index] == handle)
        {
            Hsm_KeyHandles[index] = CRYPTO_HSM_KEY_HANDLE_INVALID;
        }
    }
    return Hsm_BackendPtr->KeyRelease(handle);
}

/**********************************************************************************************************************
 * * Crypto_Hsm_LoadKey
 *********************************************************************************************************************/
/** @req SWS_Crypto_00025 */
Std_ReturnType Crypto_Hsm_LoadKey(Crypto_KeyIdType keyId)
{
    Crypto_Hsm_KeyHandleType handle = CRYPTO_HSM_KEY_HANDLE_INVALID;

    if (Hsm_State != HSM_STATE_READY)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_KEYGENERATE, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    if (keyId >= CRYPTO_HSM_MAX_KEY_SLOTS)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_KEYGENERATE, CRYPTO_E_PARAM_HANDLE);
        return E_NOT_OK;
    }
    if (Hsm_BackendPtr->LoadKey(keyId, &handle) != E_OK)
    {
        /* Backend has no persistent key store (software reference backend) */
        return E_NOT_OK;
    }
    return Hsm_StoreHandle(keyId, handle);
}

/**********************************************************************************************************************
 * * Crypto_Hsm_UnloadKey
 *********************************************************************************************************************/
/** @req SWS_Crypto_00026 */
Std_ReturnType Crypto_Hsm_UnloadKey(Crypto_KeyIdType keyId)
{
    Crypto_Hsm_KeyHandleType handle = Hsm_FindHandle(keyId);

    if (Hsm_State != HSM_STATE_READY)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_KEYELEMENTCLEAR, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    if (handle == CRYPTO_HSM_KEY_HANDLE_INVALID)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_KEYELEMENTCLEAR, CRYPTO_E_PARAM_HANDLE);
        return E_NOT_OK;
    }
    return Crypto_Hsm_KeyRelease(handle);
}

/**********************************************************************************************************************
 * * Crypto_Hsm_SelfTest
 *********************************************************************************************************************/
/** @req SWS_Crypto_00027 */
Std_ReturnType Crypto_Hsm_SelfTest(void)
{
    if (Hsm_State != HSM_STATE_READY)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    return Hsm_BackendPtr->SelfTest();
}

/**********************************************************************************************************************
 * * Crypto_Hsm_KeyDerive
 *********************************************************************************************************************/
/**
 * @brief Derives a key inside the backend; returns a new opaque handle.
 *
 * The parent plaintext never leaves the trust root: the backend performs the
 * KDF over its own key slot and stores the result as a new slot. The derived
 * handle is owned by the caller and must be released with Crypto_Hsm_KeyRelease().
 */
/** @req SWS_Crypto_00019 */
Std_ReturnType Crypto_Hsm_KeyDerive(Crypto_Hsm_KeyHandleType parentHandle,
                                    const Crypto_Hsm_KeyDeriveParamsType* params,
                                    Crypto_Hsm_KeyHandleType* derivedHandle)
{
    if (Hsm_State != HSM_STATE_READY)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    if ((params == NULL_PTR) || (derivedHandle == NULL_PTR) ||
        (parentHandle == CRYPTO_HSM_KEY_HANDLE_INVALID))
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if ((params->OutputLength == 0U) ||
        (params->OutputLength > CRYPTO_HSM_MAX_KEY_MATERIAL) ||
        ((params->Label == NULL_PTR) && (params->LabelLength != 0U)) ||
        ((params->Context == NULL_PTR) && (params->ContextLength != 0U)))
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_PARAM_HANDLE);
        return E_NOT_OK;
    }
    if ((params->kdf != CRYPTO_HSM_KDF_SP800_108_COUNTER) &&
        (params->kdf != CRYPTO_HSM_KDF_HKDF_SHA256))
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }

    *derivedHandle = CRYPTO_HSM_KEY_HANDLE_INVALID;
    if (Hsm_BackendPtr->KeyDerive(parentHandle, params, derivedHandle) != E_OK)
    {
        /* Fail-closed: unsupported KDF or unknown parent leaves no handle */
        *derivedHandle = CRYPTO_HSM_KEY_HANDLE_INVALID;
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }
    return E_OK;
}

/**********************************************************************************************************************
 * * Crypto_Hsm_GenerateRandom
 *********************************************************************************************************************/
/** @req SWS_Crypto_00028 */
Std_ReturnType Crypto_Hsm_GenerateRandom(uint8* output, uint32 length)
{
    if (Hsm_State != HSM_STATE_READY)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_RANDOMGENERATE, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    if ((output == NULL_PTR) || (length == 0U))
    {
        CRYPTO_HSM_DET(CRYPTO_SID_RANDOMGENERATE, CRYPTO_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    return Hsm_BackendPtr->Random(output, length);
}

/**********************************************************************************************************************
 * * Crypto_Hsm_SecureBootVerify
 *********************************************************************************************************************/
/** @req SWS_Crypto_00029 */
Std_ReturnType Crypto_Hsm_SecureBootVerify(Crypto_Hsm_KeyHandleType keyHandle,
                                           const uint8* imageHash, uint32 imageHashLen,
                                           const uint8* signature, uint32 signatureLen,
                                           Crypto_VerifyResultType* verifyResult)
{
    if (verifyResult != NULL_PTR)
    {
        /* Fail-closed default: only a backend PASS may overwrite it. */
        *verifyResult = CRYPTO_VERIFICATION_FAILED;
    }
    if (Hsm_State != HSM_STATE_READY)
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_UNINIT);
        return E_NOT_OK;
    }
    if ((imageHash == NULL_PTR) || (signature == NULL_PTR) || (verifyResult == NULL_PTR) ||
        (keyHandle == CRYPTO_HSM_KEY_HANDLE_INVALID) ||
        (imageHashLen == 0U) || (signatureLen == 0U))
    {
        CRYPTO_HSM_DET(CRYPTO_SID_HSM_PROCESS, CRYPTO_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    if (Hsm_BackendPtr->MacVerify(keyHandle, imageHash, imageHashLen,
                                  signature, signatureLen) != E_OK)
    {
        return E_NOT_OK;
    }
    *verifyResult = CRYPTO_VERIFICATION_PASSED;
    return E_OK;
}

#define CRYPTO_STOP_SEC_CODE
#include "MemMap.h"
/**********************************************************************************************************************
 * * END OF FILE
 **********************************************************************************************************************/
