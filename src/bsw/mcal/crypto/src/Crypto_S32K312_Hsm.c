/**********************************************************************************************************************
 * @file       Crypto_S32K312_Hsm.c
 * @brief      HSM service layer (backend delegated)
 * @author     YuleTech AutoSAR Team
 * @version    1.1.0
 * @date       2025-05-01
 * @copyright  Shanghai Yule Electronics Technology Co., Ltd.
 *
 * @description
 *      Generic HSM service layer. Owns API validation, DET reporting, module
 *      and operation state, the caller-side key material bookkeeping in the
 *      AES/ECC contexts and the operation counter. Every silicon operation is
 *      delegated to the Crypto_Hw provider contract (hw/Crypto_Hw.h): the
 *      register map, accelerator control words and BUSY/DONE polling loops
 *      that used to live here were vendor specific and unsupported by any
 *      in-tree driver, so they were removed rather than kept as decoration.
 *
 *      When the selected provider does not claim a capability the operation
 *      reports CRYPTO_E_NOT_SUPPORTED through DET and returns E_NOT_OK; a
 *      backend failure reports CRYPTO_E_HSM_GENERAL_ERROR. No operation
 *      reports success unless the backend reported success.
 *
 * @hardware_reference
 *      NXP S32K3xx Reference Manual - Security Module (HSM)
 *********************************************************************************************************************/

/**********************************************************************************************************************
 * INCLUDES
 *********************************************************************************************************************/
#include "Crypto_S32K312_Hsm.h"
#include "Crypto_Hw.h"
#include "Crypto_HwTrng.h"
#include "Crypto_Cfg.h"
#include "MemMap.h"
#include "Det.h"

/**********************************************************************************************************************
 * LOCAL MACROS
 *********************************************************************************************************************/
/* DET reporting is compiled in only when the module configuration enables it */
#if (CRYPTO_CFG_DEV_ERROR_DETECT == STD_ON)
#define CRYPTO_HSM_DET(ServiceId, ErrorId) \
    (void)Det_ReportError(CRYPTO_MODULE_ID, 0U, (ServiceId), (ErrorId))
#else
#define CRYPTO_HSM_DET(ServiceId, ErrorId) \
    do { (void)(ServiceId); (void)(ErrorId); } while (0)
#endif

/**********************************************************************************************************************
 * LOCAL VARIABLES
 *********************************************************************************************************************/
#define CRYPTO_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

STATIC S32K312_HsmStateType S32K312_Hsm_State = S32K312_HSM_STATE_UNINIT;
STATIC const S32K312_HsmConfigType* S32K312_Hsm_ConfigPtr = NULL_PTR;
STATIC uint32 S32K312_Hsm_OperationCount = 0U;
STATIC uint32 S32K312_Hsm_LastError = S32K312_HSM_SUCCESS;

#define CRYPTO_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

/**********************************************************************************************************************
 * LOCAL FUNCTION PROTOTYPES
 *********************************************************************************************************************/
/* 需要按配置与后端能力双重门控的功能 */
typedef enum
{
    S32K312_HSM_FEATURE_AES = 0,
    S32K312_HSM_FEATURE_ECC,
    S32K312_HSM_FEATURE_SHA,
    S32K312_HSM_FEATURE_KEYSTORE
} S32K312_Hsm_FeatureType;

STATIC boolean S32K312_Hsm_ConfigValid(const S32K312_HsmConfigType* config);
STATIC boolean S32K312_Hsm_ConfigSupported(const S32K312_HsmConfigType* config);
STATIC boolean S32K312_Hsm_FeatureAvailable(S32K312_Hsm_FeatureType Feature);
STATIC Std_ReturnType S32K312_Hsm_CheckFeature(S32K312_Hsm_FeatureType Feature, uint8 ServiceId);
STATIC Crypto_Hw_EccCurveType S32K312_Hsm_MapCurve(S32K312_HsmEccCurveType Curve);

/**********************************************************************************************************************
 * LOCAL FUNCTIONS
 *********************************************************************************************************************/

/**
 * @brief 配置结构有效性: 非空且至少启用一项功能
 */
STATIC boolean S32K312_Hsm_ConfigValid(const S32K312_HsmConfigType* config)
{
    if (config == NULL_PTR)
    {
        return FALSE;
    }
    if ((config->enableAes == FALSE) && (config->enableEcc == FALSE) &&
        (config->enableSha == FALSE) && (config->enableTrng == FALSE) &&
        (config->enableKeyStore == FALSE))
    {
        return FALSE;
    }

    return TRUE;
}

/**
 * @brief 请求的功能是否都被后端能力描述符覆盖
 */
STATIC boolean S32K312_Hsm_ConfigSupported(const S32K312_HsmConfigType* config)
{
    const Crypto_Hw_CapabilitiesType* capabilities = Crypto_Hw_GetCapabilities();

    if (capabilities == NULL_PTR)
    {
        return FALSE;
    }
    if ((config->enableAes == TRUE) && (capabilities->SupportsAes == FALSE))
    {
        return FALSE;
    }
    if ((config->enableEcc == TRUE) && (capabilities->SupportsEcc == FALSE))
    {
        return FALSE;
    }
    if ((config->enableSha == TRUE) && (capabilities->SupportsSha == FALSE))
    {
        return FALSE;
    }
    if ((config->enableTrng == TRUE) && (capabilities->SupportsTrng == FALSE))
    {
        return FALSE;
    }

    return (config->enableKeyStore == FALSE) || (capabilities->SupportsKeyStore == TRUE);
}

/**
 * @brief 功能是否既被配置启用又被后端能力覆盖
 */
STATIC boolean S32K312_Hsm_FeatureAvailable(S32K312_Hsm_FeatureType Feature)
{
    const Crypto_Hw_CapabilitiesType* capabilities = Crypto_Hw_GetCapabilities();

    if ((S32K312_Hsm_ConfigPtr == NULL_PTR) || (capabilities == NULL_PTR))
    {
        return FALSE;
    }

    switch (Feature)
    {
        case S32K312_HSM_FEATURE_AES:
            return ((S32K312_Hsm_ConfigPtr->enableAes == TRUE) &&
                    (capabilities->SupportsAes == TRUE)) ? TRUE : FALSE;
        case S32K312_HSM_FEATURE_ECC:
            return ((S32K312_Hsm_ConfigPtr->enableEcc == TRUE) &&
                    (capabilities->SupportsEcc == TRUE)) ? TRUE : FALSE;
        case S32K312_HSM_FEATURE_SHA:
            return ((S32K312_Hsm_ConfigPtr->enableSha == TRUE) &&
                    (capabilities->SupportsSha == TRUE)) ? TRUE : FALSE;
        case S32K312_HSM_FEATURE_KEYSTORE:
            return ((S32K312_Hsm_ConfigPtr->enableKeyStore == TRUE) &&
                    (capabilities->SupportsKeyStore == TRUE)) ? TRUE : FALSE;
        default:
            return FALSE;
    }
}

/**
 * @brief 操作前置条件: 模块 READY 且该功能可用
 * @details 能力缺失时上报 CRYPTO_E_NOT_SUPPORTED, 而不是静默返回 E_NOT_OK
 */
STATIC Std_ReturnType S32K312_Hsm_CheckFeature(S32K312_Hsm_FeatureType Feature, uint8 ServiceId)
{
    if (S32K312_Hsm_State != S32K312_HSM_STATE_READY)
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_FeatureAvailable(Feature) == FALSE)
    {
        S32K312_Hsm_LastError = S32K312_HSM_ERROR_NOT_SUPPORTED;
        CRYPTO_HSM_DET(ServiceId, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }

    return E_OK;
}

/**
 * @brief 公共曲线枚举 → 后端契约枚举
 */
STATIC Crypto_Hw_EccCurveType S32K312_Hsm_MapCurve(S32K312_HsmEccCurveType Curve)
{
    return (Curve == S32K312_HSM_ECC_CURVE_SECP384R1) ? CRYPTO_HW_ECC_CURVE_P384
                                                      : CRYPTO_HW_ECC_CURVE_P256;
}

#define CRYPTO_START_SEC_CODE
#include "MemMap.h"

/**********************************************************************************************************************
 * GLOBAL FUNCTIONS - INITIALIZATION
 *********************************************************************************************************************/

/**
 * @brief 初始化 HSM 服务层并把配置下发给后端
 */
/** @req SWS_Crypto_00100 */
Std_ReturnType S32K312_Hsm_Init(const S32K312_HsmConfigType* config)
{
    Crypto_Hw_ConfigType hwConfig;

    if (S32K312_Hsm_State != S32K312_HSM_STATE_UNINIT)
    {
        return E_NOT_OK;
    }

    if (S32K312_Hsm_ConfigValid(config) == FALSE)
    {
        return E_NOT_OK;
    }

    if (S32K312_Hsm_ConfigSupported(config) == FALSE)
    {
        S32K312_Hsm_LastError = S32K312_HSM_ERROR_NOT_SUPPORTED;
        CRYPTO_HSM_DET(S32K312_HSM_SID_INIT, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }

    hwConfig.EnableAes = config->enableAes;
    hwConfig.EnableEcc = config->enableEcc;
    hwConfig.EnableSha = config->enableSha;
    hwConfig.EnableKeyStore = config->enableKeyStore;
    hwConfig.TimeoutUs = config->timeoutUs;

    if (Crypto_Hw_Init(&hwConfig) != E_OK)
    {
        S32K312_Hsm_LastError = S32K312_HSM_ERROR_HARDWARE;
        CRYPTO_HSM_DET(S32K312_HSM_SID_INIT, CRYPTO_E_HSM_GENERAL_ERROR);
        return E_NOT_OK;
    }

    /* The entropy source is a service of its own (Crypto_HwTrng), so the HSM
     * only brings it up when it was requested. A requested-but-broken TRNG
     * is a failure, not a warning: the backend is rolled back. */
    if (config->enableTrng == TRUE)
    {
        Crypto_HwTrngConfigType trngConfig;

        trngConfig.enableHealthTests = TRUE;
        trngConfig.enableConditioning = TRUE;
        trngConfig.sampleCount = 0U;
        trngConfig.timeoutUs = config->timeoutUs;

        if (Crypto_HwTrng_Init(&trngConfig) != E_OK)
        {
            (void)Crypto_Hw_DeInit();
            S32K312_Hsm_LastError = S32K312_HSM_ERROR_HARDWARE;
            CRYPTO_HSM_DET(S32K312_HSM_SID_INIT, CRYPTO_E_HSM_GENERAL_ERROR);
            return E_NOT_OK;
        }
    }

    S32K312_Hsm_ConfigPtr = config;
    S32K312_Hsm_State = S32K312_HSM_STATE_READY;
    S32K312_Hsm_OperationCount = 0U;
    S32K312_Hsm_LastError = S32K312_HSM_SUCCESS;

    return E_OK;
}

/**
 * @brief 释放 HSM 后端与熵源, 清除本地状态
 */
/** @req SWS_Crypto_00101 */
void S32K312_Hsm_DeInit(void)
{
    if (S32K312_Hsm_State == S32K312_HSM_STATE_UNINIT)
    {
        return;
    }

    if ((S32K312_Hsm_ConfigPtr != NULL_PTR) && (S32K312_Hsm_ConfigPtr->enableTrng == TRUE))
    {
        Crypto_HwTrng_DeInit();
    }

    (void)Crypto_Hw_DeInit();

    S32K312_Hsm_State = S32K312_HSM_STATE_UNINIT;
    S32K312_Hsm_ConfigPtr = NULL_PTR;
    S32K312_Hsm_OperationCount = 0U;
    S32K312_Hsm_LastError = S32K312_HSM_SUCCESS;
}

/**
 * @brief 执行后端自检; 失败后模块进入 ERROR 态
 */
/** @req SWS_Crypto_00102 */
Std_ReturnType S32K312_Hsm_SelfTest(void)
{
    Std_ReturnType result;

    if (S32K312_Hsm_State != S32K312_HSM_STATE_READY)
    {
        return E_NOT_OK;
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_BUSY;
    result = Crypto_Hw_SelfTest();
    if (result == E_OK)
    {
        S32K312_Hsm_State = S32K312_HSM_STATE_READY;
    }
    else
    {
        S32K312_Hsm_LastError = S32K312_HSM_ERROR_HARDWARE;
        S32K312_Hsm_State = S32K312_HSM_STATE_ERROR;
    }

    return result;
}

/**
 * @brief 读取模块状态与后端能力/固件版本
 */
/** @req SWS_Crypto_00103 */
Std_ReturnType S32K312_Hsm_GetStatus(S32K312_HsmStatusType* status)
{
    const Crypto_Hw_CapabilitiesType* capabilities = Crypto_Hw_GetCapabilities();
    Std_ReturnType versionResult;

    if (status == NULL_PTR)
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_State == S32K312_HSM_STATE_UNINIT)
    {
        return E_NOT_OK;
    }

    status->state = S32K312_Hsm_State;
    status->errorCode = S32K312_Hsm_LastError;
    status->operationCount = S32K312_Hsm_OperationCount;

    if (capabilities != NULL_PTR)
    {
        status->aesAvailable = capabilities->SupportsAes;
        status->eccAvailable = capabilities->SupportsEcc;
        status->shaAvailable = capabilities->SupportsSha;
        status->trngAvailable = capabilities->SupportsTrng;
        status->keyStoreAvailable = capabilities->SupportsKeyStore;
    }
    else
    {
        status->aesAvailable = FALSE;
        status->eccAvailable = FALSE;
        status->shaAvailable = FALSE;
        status->trngAvailable = FALSE;
        status->keyStoreAvailable = FALSE;
    }

    versionResult = Crypto_Hw_GetFirmwareVersion(status->firmwareVersion);
    if (versionResult != E_OK)
    {
        status->firmwareVersion[0] = 0U;
        status->firmwareVersion[1] = 0U;
        status->firmwareVersion[2] = 0U;
        status->firmwareVersion[3] = 0U;
    }

    return E_OK;
}

/**********************************************************************************************************************
 * GLOBAL FUNCTIONS - AES OPERATIONS
 *********************************************************************************************************************/

/**
 * @brief 装载密钥/IV 到调用方上下文 (纯软件簿记, 无硬件访问)
 */
/** @req SWS_Crypto_00104 */
Std_ReturnType S32K312_Hsm_AesInit(S32K312_HsmAesContextType* context,
                                    const uint8* key,
                                    uint32 keyLength,
                                    S32K312_HsmAesModeType mode,
                                    const uint8* iv)
{
    uint32 i;

    if ((context == NULL_PTR) || (key == NULL_PTR))
    {
        return E_NOT_OK;
    }

    if ((keyLength != S32K312_HSM_AES_KEY_SIZE_128) &&
        (keyLength != S32K312_HSM_AES_KEY_SIZE_256))
    {
        CRYPTO_HSM_DET(S32K312_HSM_SID_AES_ENCRYPT, CRYPTO_E_KEY_SIZE_MISMATCH);
        return E_NOT_OK;
    }

    if ((mode != S32K312_HSM_AES_MODE_ECB) &&
        (mode != S32K312_HSM_AES_MODE_CBC) &&
        (mode != S32K312_HSM_AES_MODE_GCM))
    {
        return E_NOT_OK;
    }

    /* CBC/GCM cannot run without an IV: refuse the context instead of leaving
     * context->iv zeroed and silently encrypting with an all-zero IV. */
    if ((mode != S32K312_HSM_AES_MODE_ECB) && (iv == NULL_PTR))
    {
        return E_NOT_OK;
    }

    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_AES,
                                 S32K312_HSM_SID_AES_ENCRYPT) != E_OK)
    {
        return E_NOT_OK;
    }

    for (i = 0U; i < S32K312_HSM_AES_KEY_SIZE_256; i++)
    {
        context->key[i] = 0U;
    }
    for (i = 0U; i < S32K312_HSM_AES_IV_SIZE; i++)
    {
        context->iv[i] = 0U;
    }

    for (i = 0U; i < keyLength; i++)
    {
        context->key[i] = key[i];
    }
    context->keyLength = keyLength;
    context->mode = mode;

    if ((mode != S32K312_HSM_AES_MODE_ECB) && (iv != NULL_PTR))
    {
        for (i = 0U; i < S32K312_HSM_AES_IV_SIZE; i++)
        {
            context->iv[i] = iv[i];
        }
    }

    context->keyLoaded = TRUE;
    return E_OK;
}

/**
 * @brief 块模式入口参数校验 (指针有效性/密钥已装载/整块长度)
 */
static boolean S32K312_Hsm_AesBlockArgsValid(const S32K312_HsmAesContextType* context,
                                             const uint8* input,
                                             const uint8* output,
                                             uint32 length)
{
    if ((context == NULL_PTR) || (input == NULL_PTR) || (output == NULL_PTR))
    {
        return FALSE;
    }
    if (context->keyLoaded == FALSE)
    {
        return FALSE;
    }

    return (length != 0U) && ((length % S32K312_HSM_AES_BLOCK_SIZE) == 0U);
}

/**
 * @brief 把后端返回值收敛为通用层结果并维护状态/计数
 */
static Std_ReturnType S32K312_Hsm_AesFinish(Std_ReturnType result, uint8 serviceId)
{
    if (result == E_OK)
    {
        S32K312_Hsm_OperationCount++;
    }
    else
    {
        S32K312_Hsm_LastError = S32K312_HSM_ERROR_HARDWARE;
        CRYPTO_HSM_DET(serviceId, CRYPTO_E_HSM_GENERAL_ERROR);
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_READY;
    return result;
}

/** @req SWS_Crypto_00105 */
Std_ReturnType S32K312_Hsm_AesEcbEncrypt(const S32K312_HsmAesContextType* context,
                                          const uint8* plaintext,
                                          uint8* ciphertext,
                                          uint32 length)
{
    Std_ReturnType result;

    if (S32K312_Hsm_AesBlockArgsValid(context, plaintext, ciphertext, length) == FALSE)
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_AES,
                                 S32K312_HSM_SID_AES_ENCRYPT) != E_OK)
    {
        return E_NOT_OK;
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_BUSY;
    result = Crypto_Hw_AesEcb(TRUE, context->key, context->keyLength,
                              plaintext, ciphertext, length);

    return S32K312_Hsm_AesFinish(result, S32K312_HSM_SID_AES_ENCRYPT);
}

/** @req SWS_Crypto_00106 */
Std_ReturnType S32K312_Hsm_AesEcbDecrypt(const S32K312_HsmAesContextType* context,
                                          const uint8* ciphertext,
                                          uint8* plaintext,
                                          uint32 length)
{
    Std_ReturnType result;

    if (S32K312_Hsm_AesBlockArgsValid(context, ciphertext, plaintext, length) == FALSE)
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_AES,
                                 S32K312_HSM_SID_AES_DECRYPT) != E_OK)
    {
        return E_NOT_OK;
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_BUSY;
    result = Crypto_Hw_AesEcb(FALSE, context->key, context->keyLength,
                              ciphertext, plaintext, length);

    return S32K312_Hsm_AesFinish(result, S32K312_HSM_SID_AES_DECRYPT);
}

/**
 * @brief CBC 入口公共校验: 块参数 + 上下文模式
 */
static boolean S32K312_Hsm_AesCbcArgsValid(const S32K312_HsmAesContextType* context,
                                           const uint8* input,
                                           const uint8* output,
                                           uint32 length)
{
    if (S32K312_Hsm_AesBlockArgsValid(context, input, output, length) == FALSE)
    {
        return FALSE;
    }

    return (context->mode == S32K312_HSM_AES_MODE_CBC) ? TRUE : FALSE;
}

/** @req SWS_Crypto_00107 */
Std_ReturnType S32K312_Hsm_AesCbcEncrypt(const S32K312_HsmAesContextType* context,
                                          const uint8* plaintext,
                                          uint8* ciphertext,
                                          uint32 length)
{
    Std_ReturnType result;

    if (S32K312_Hsm_AesCbcArgsValid(context, plaintext, ciphertext, length) == FALSE)
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_AES,
                                 S32K312_HSM_SID_AES_ENCRYPT) != E_OK)
    {
        return E_NOT_OK;
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_BUSY;
    result = Crypto_Hw_AesCbc(TRUE, context->key, context->keyLength, context->iv,
                              plaintext, ciphertext, length);

    return S32K312_Hsm_AesFinish(result, S32K312_HSM_SID_AES_ENCRYPT);
}

/** @req SWS_Crypto_00108 */
Std_ReturnType S32K312_Hsm_AesCbcDecrypt(const S32K312_HsmAesContextType* context,
                                          const uint8* ciphertext,
                                          uint8* plaintext,
                                          uint32 length)
{
    Std_ReturnType result;

    if (S32K312_Hsm_AesCbcArgsValid(context, ciphertext, plaintext, length) == FALSE)
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_AES,
                                 S32K312_HSM_SID_AES_DECRYPT) != E_OK)
    {
        return E_NOT_OK;
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_BUSY;
    result = Crypto_Hw_AesCbc(FALSE, context->key, context->keyLength, context->iv,
                              ciphertext, plaintext, length);

    return S32K312_Hsm_AesFinish(result, S32K312_HSM_SID_AES_DECRYPT);
}

/**
 * @brief GCM 入口参数校验 (指针/密钥装载)
 */
static boolean S32K312_Hsm_AesGcmArgsValid(const S32K312_HsmAesContextType* context,
                                           const uint8* input,
                                           uint32 inputLength,
                                           const uint8* iv,
                                           const uint8* tag)
{
    if ((context == NULL_PTR) || (iv == NULL_PTR) || (tag == NULL_PTR))
    {
        return FALSE;
    }
    if ((input == NULL_PTR) && (inputLength > 0U))
    {
        return FALSE;
    }

    return (context->keyLoaded == TRUE) ? TRUE : FALSE;
}

/** @req SWS_Crypto_00109 */
Std_ReturnType S32K312_Hsm_AesGcmEncrypt(const S32K312_HsmAesContextType* context,
                                          const uint8* plaintext,
                                          uint32 plaintextLength,
                                          const uint8* aad,
                                          uint32 aadLength,
                                          const uint8* iv,
                                          uint8* ciphertext,
                                          uint8* tag)
{
    Std_ReturnType result;

    if (S32K312_Hsm_AesGcmArgsValid(context, plaintext, plaintextLength, iv, tag) == FALSE)
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_AES,
                                 S32K312_HSM_SID_AES_ENCRYPT) != E_OK)
    {
        return E_NOT_OK;
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_BUSY;
    result = Crypto_Hw_AesGcm(TRUE, context->key, context->keyLength, iv,
                              aad, aadLength, plaintext, plaintextLength,
                              ciphertext, NULL_PTR, tag);

    return S32K312_Hsm_AesFinish(result, S32K312_HSM_SID_AES_ENCRYPT);
}

/** @req SWS_Crypto_00110 */
Std_ReturnType S32K312_Hsm_AesGcmDecrypt(const S32K312_HsmAesContextType* context,
                                          const uint8* ciphertext,
                                          uint32 ciphertextLength,
                                          const uint8* aad,
                                          uint32 aadLength,
                                          const uint8* iv,
                                          const uint8* tag,
                                          uint8* plaintext)
{
    Std_ReturnType result;

    if (S32K312_Hsm_AesGcmArgsValid(context, ciphertext, ciphertextLength, iv, tag) == FALSE)
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_AES,
                                 S32K312_HSM_SID_AES_DECRYPT) != E_OK)
    {
        return E_NOT_OK;
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_BUSY;

    /* The backend verifies the tag during decryption. E_NOT_OK therefore means
     * "authentication failed or hardware refused" - both are a legitimate
     * negative result, so no DET is raised here. */
    result = Crypto_Hw_AesGcm(FALSE, context->key, context->keyLength, iv,
                              aad, aadLength, ciphertext, ciphertextLength,
                              plaintext, tag, NULL_PTR);

    if (result == E_OK)
    {
        S32K312_Hsm_OperationCount++;
    }
    else
    {
        S32K312_Hsm_LastError = S32K312_HSM_ERROR_VERIFICATION;
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_READY;
    return result;
}

/**********************************************************************************************************************
 * GLOBAL FUNCTIONS - ECC OPERATIONS
 *********************************************************************************************************************/

/** @req SWS_Crypto_00111 */
Std_ReturnType S32K312_Hsm_EccInit(S32K312_HsmEccContextType* context,
                                    S32K312_HsmEccCurveType curve)
{
    uint32 i;

    if (context == NULL_PTR)
    {
        return E_NOT_OK;
    }

    if ((curve != S32K312_HSM_ECC_CURVE_SECP256R1) &&
        (curve != S32K312_HSM_ECC_CURVE_SECP384R1))
    {
        return E_NOT_OK;
    }

    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_ECC,
                                 S32K312_HSM_SID_ECC_SIGN) != E_OK)
    {
        return E_NOT_OK;
    }

    for (i = 0U; i < S32K312_HSM_ECC_P384_KEY_SIZE; i++)
    {
        context->privateKey[i] = 0U;
    }
    for (i = 0U; i < S32K312_HSM_ECC_P384_POINT_SIZE; i++)
    {
        context->publicKey[i] = 0U;
    }

    context->curve = curve;
    context->keyLength = (curve == S32K312_HSM_ECC_CURVE_SECP256R1) ?
                         S32K312_HSM_ECC_P256_KEY_SIZE : S32K312_HSM_ECC_P384_KEY_SIZE;
    context->keyLoaded = FALSE;

    return E_OK;
}

/** @req SWS_Crypto_00112 */
Std_ReturnType S32K312_Hsm_EccLoadPrivateKey(S32K312_HsmEccContextType* context,
                                              const uint8* privateKey,
                                              uint32 keyLength)
{
    uint32 i;

    if ((context == NULL_PTR) || (privateKey == NULL_PTR))
    {
        return E_NOT_OK;
    }
    if (keyLength != context->keyLength)
    {
        CRYPTO_HSM_DET(S32K312_HSM_SID_ECC_SIGN, CRYPTO_E_KEY_SIZE_MISMATCH);
        return E_NOT_OK;
    }

    for (i = 0U; i < keyLength; i++)
    {
        context->privateKey[i] = privateKey[i];
    }

    context->keyLoaded = TRUE;
    return E_OK;
}

/** @req SWS_Crypto_00113 */
Std_ReturnType S32K312_Hsm_EccLoadPublicKey(S32K312_HsmEccContextType* context,
                                             const uint8* publicKey,
                                             uint32 keyLength)
{
    uint32 expectedLength;
    uint32 i;

    if ((context == NULL_PTR) || (publicKey == NULL_PTR))
    {
        return E_NOT_OK;
    }

    expectedLength = (context->curve == S32K312_HSM_ECC_CURVE_SECP256R1) ?
                     S32K312_HSM_ECC_P256_POINT_SIZE : S32K312_HSM_ECC_P384_POINT_SIZE;

    if (keyLength != expectedLength)
    {
        CRYPTO_HSM_DET(S32K312_HSM_SID_ECC_VERIFY, CRYPTO_E_KEY_SIZE_MISMATCH);
        return E_NOT_OK;
    }

    for (i = 0U; i < keyLength; i++)
    {
        context->publicKey[i] = publicKey[i];
    }

    context->keyLoaded = TRUE;
    return E_OK;
}

/** @req SWS_Crypto_00114 */
Std_ReturnType S32K312_Hsm_EccPointMultiply(const S32K312_HsmEccContextType* context,
                                             uint8* resultPoint)
{
    Std_ReturnType result;

    if ((context == NULL_PTR) || (resultPoint == NULL_PTR) || (context->keyLoaded == FALSE))
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_ECC,
                                 S32K312_HSM_SID_ECC_PMULT) != E_OK)
    {
        return E_NOT_OK;
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_BUSY;
    result = Crypto_Hw_EccPointMultiply(S32K312_Hsm_MapCurve(context->curve),
                                        context->privateKey, context->keyLength,
                                        resultPoint);

    if (result == E_OK)
    {
        S32K312_Hsm_OperationCount++;
    }
    else
    {
        S32K312_Hsm_LastError = S32K312_HSM_ERROR_HARDWARE;
        CRYPTO_HSM_DET(S32K312_HSM_SID_ECC_PMULT, CRYPTO_E_HSM_GENERAL_ERROR);
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_READY;
    return result;
}

/** @req SWS_Crypto_00115 */
Std_ReturnType S32K312_Hsm_EccSign(const S32K312_HsmEccContextType* context,
                                    const uint8* digest,
                                    uint32 digestLength,
                                    uint8* signature,
                                    uint32* signatureLength)
{
    Std_ReturnType result;

    if ((context == NULL_PTR) || (digest == NULL_PTR) || (signature == NULL_PTR) ||
        (signatureLength == NULL_PTR) || (context->keyLoaded == FALSE) ||
        (digestLength != S32K312_HSM_SHA256_DIGEST_SIZE))
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_ECC,
                                 S32K312_HSM_SID_ECC_SIGN) != E_OK)
    {
        return E_NOT_OK;
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_BUSY;
    result = Crypto_Hw_EccSign(S32K312_Hsm_MapCurve(context->curve),
                               context->privateKey, context->keyLength,
                               digest, digestLength, signature, signatureLength);

    if (result == E_OK)
    {
        S32K312_Hsm_OperationCount++;
    }
    else
    {
        S32K312_Hsm_LastError = S32K312_HSM_ERROR_HARDWARE;
        CRYPTO_HSM_DET(S32K312_HSM_SID_ECC_SIGN, CRYPTO_E_HSM_GENERAL_ERROR);
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_READY;
    return result;
}

/** @req SWS_Crypto_00116 */
Std_ReturnType S32K312_Hsm_EccVerify(const S32K312_HsmEccContextType* context,
                                      const uint8* digest,
                                      uint32 digestLength,
                                      const uint8* signature,
                                      uint32 signatureLength,
                                      Crypto_VerifyResultType* verifyResult)
{
    Std_ReturnType result;
    boolean verified = FALSE;

    if ((context == NULL_PTR) || (digest == NULL_PTR) || (signature == NULL_PTR) ||
        (verifyResult == NULL_PTR) || (context->keyLoaded == FALSE) ||
        (digestLength != S32K312_HSM_SHA256_DIGEST_SIZE) ||
        (signatureLength != (context->keyLength * 2U)))
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_ECC,
                                 S32K312_HSM_SID_ECC_VERIFY) != E_OK)
    {
        return E_NOT_OK;
    }

    *verifyResult = CRYPTO_VERIFICATION_FAILED;
    S32K312_Hsm_State = S32K312_HSM_STATE_BUSY;

    result = Crypto_Hw_EccVerify(S32K312_Hsm_MapCurve(context->curve),
                                 context->publicKey, context->keyLength * 2U,
                                 digest, digestLength,
                                 signature, signatureLength, &verified);

    if (result == E_OK)
    {
        *verifyResult = (verified == TRUE) ? CRYPTO_VERIFICATION_PASSED
                                           : CRYPTO_VERIFICATION_FAILED;
        S32K312_Hsm_OperationCount++;
    }
    else
    {
        S32K312_Hsm_LastError = S32K312_HSM_ERROR_HARDWARE;
        CRYPTO_HSM_DET(S32K312_HSM_SID_ECC_VERIFY, CRYPTO_E_HSM_GENERAL_ERROR);
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_READY;
    return result;
}

/**********************************************************************************************************************
 * GLOBAL FUNCTIONS - SHA-256 OPERATIONS
 *********************************************************************************************************************/

/** @req SWS_Crypto_00117 */
Std_ReturnType S32K312_Hsm_Sha256Init(S32K312_HsmSha256ContextType* context)
{
    uint32 i;

    if (context == NULL_PTR)
    {
        return E_NOT_OK;
    }

    context->totalLength = 0U;
    context->bufferLength = 0U;
    context->initialized = FALSE;

    for (i = 0U; i < S32K312_HSM_SHA256_BLOCK_SIZE; i++)
    {
        context->buffer[i] = 0U;
    }

    return E_OK;
}

/**
 * @brief 累积数据到单块缓冲
 * @details 上下文只能保存一个 SHA-256 块 (64 字节)。后端契约是一块式接口,
 *          因此跨块累积在此显式拒绝 (CRYPTO_E_SMALL_BUFFER) 而不是静默丢弃
 *          已完成块。需要更大输入时使用一次性 S32K312_Hsm_Sha256。
 */
/** @req SWS_Crypto_00118 */
Std_ReturnType S32K312_Hsm_Sha256Update(S32K312_HsmSha256ContextType* context,
                                         const uint8* data,
                                         uint32 length)
{
    uint32 i;

    if ((context == NULL_PTR) || (data == NULL_PTR))
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_SHA,
                                 S32K312_HSM_SID_SHA256) != E_OK)
    {
        return E_NOT_OK;
    }
    if (length > (S32K312_HSM_SHA256_BLOCK_SIZE - context->bufferLength))
    {
        S32K312_Hsm_LastError = S32K312_HSM_ERROR_BUFFER_TOO_SMALL;
        CRYPTO_HSM_DET(S32K312_HSM_SID_SHA256, CRYPTO_E_SMALL_BUFFER);
        return E_NOT_OK;
    }

    for (i = 0U; i < length; i++)
    {
        context->buffer[context->bufferLength + i] = data[i];
    }

    context->bufferLength += length;
    context->totalLength += length;
    context->initialized = TRUE;
    return E_OK;
}

/** @req SWS_Crypto_00119 */
Std_ReturnType S32K312_Hsm_Sha256Finish(S32K312_HsmSha256ContextType* context,
                                         uint8* digest)
{
    Std_ReturnType result;

    if ((context == NULL_PTR) || (digest == NULL_PTR))
    {
        return E_NOT_OK;
    }

    result = S32K312_Hsm_Sha256(context->buffer, context->bufferLength, digest);
    (void)S32K312_Hsm_Sha256Init(context);

    return result;
}

/** @req SWS_Crypto_00120 */
Std_ReturnType S32K312_Hsm_Sha256(const uint8* data,
                                   uint32 length,
                                   uint8* digest)
{
    Std_ReturnType result;

    if ((data == NULL_PTR) || (digest == NULL_PTR))
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_SHA,
                                 S32K312_HSM_SID_SHA256) != E_OK)
    {
        return E_NOT_OK;
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_BUSY;
    result = Crypto_Hw_Sha256(data, length, digest);

    if (result == E_OK)
    {
        S32K312_Hsm_OperationCount++;
    }
    else
    {
        S32K312_Hsm_LastError = S32K312_HSM_ERROR_HARDWARE;
        CRYPTO_HSM_DET(S32K312_HSM_SID_SHA256, CRYPTO_E_HSM_GENERAL_ERROR);
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_READY;
    return result;
}

/**********************************************************************************************************************
 * GLOBAL FUNCTIONS - KEY STORAGE
 *********************************************************************************************************************/

/** @req SWS_Crypto_00121 */
Std_ReturnType S32K312_Hsm_KeyImport(uint8 slotId,
                                      uint8 keyType,
                                      const uint8* keyData,
                                      uint16 keyLength)
{
    Std_ReturnType result;

    if ((keyData == NULL_PTR) || (keyLength == 0U))
    {
        return E_NOT_OK;
    }
    if (slotId >= S32K312_HSM_MAX_KEY_SLOTS)
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_KEYSTORE,
                                 S32K312_HSM_SID_KEY_IMPORT) != E_OK)
    {
        return E_NOT_OK;
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_BUSY;
    result = Crypto_Hw_KeyImport(slotId, keyType, keyData, keyLength);

    if (result == E_OK)
    {
        S32K312_Hsm_OperationCount++;
    }
    else
    {
        S32K312_Hsm_LastError = S32K312_HSM_ERROR_KEY_NOT_FOUND;
        CRYPTO_HSM_DET(S32K312_HSM_SID_KEY_IMPORT, CRYPTO_E_KEY_WRITE_FAIL);
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_READY;
    return result;
}

/**
 * @brief 密钥导出策略性禁止 (安全限制, 不委托后端)
 */
/** @req SWS_Crypto_00122 */
Std_ReturnType S32K312_Hsm_KeyExport(uint8 slotId,
                                      uint8* keyData,
                                      uint16* keyLength)
{
    (void)slotId;
    (void)keyData;
    (void)keyLength;

    return E_NOT_OK;
}

/** @req SWS_Crypto_00123 */
Std_ReturnType S32K312_Hsm_KeyErase(uint8 slotId)
{
    Std_ReturnType result;

    if (slotId >= S32K312_HSM_MAX_KEY_SLOTS)
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_KEYSTORE,
                                 S32K312_HSM_SID_KEY_ERASE) != E_OK)
    {
        return E_NOT_OK;
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_BUSY;
    result = Crypto_Hw_KeyErase(slotId);

    if (result != E_OK)
    {
        S32K312_Hsm_LastError = S32K312_HSM_ERROR_HARDWARE;
        CRYPTO_HSM_DET(S32K312_HSM_SID_KEY_ERASE, CRYPTO_E_KEY_WRITE_FAIL);
    }

    S32K312_Hsm_State = S32K312_HSM_STATE_READY;
    return result;
}

/** @req SWS_Crypto_00124 */
Std_ReturnType S32K312_Hsm_KeyGetSlotInfo(uint8 slotId,
                                           S32K312_HsmKeySlotType* slotInfo)
{
    Std_ReturnType result;

    if ((slotId >= S32K312_HSM_MAX_KEY_SLOTS) || (slotInfo == NULL_PTR))
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_CheckFeature(S32K312_HSM_FEATURE_KEYSTORE,
                                 S32K312_HSM_SID_KEY_INFO) != E_OK)
    {
        return E_NOT_OK;
    }

    result = Crypto_Hw_KeyGetSlotInfo(slotId, &slotInfo->keyType, &slotInfo->keyLength,
                                      &slotInfo->occupied, &slotInfo->locked);
    if (result == E_OK)
    {
        slotInfo->slotId = slotId;
    }

    return result;
}

/**********************************************************************************************************************
 * GLOBAL FUNCTIONS - UTILITY
 *********************************************************************************************************************/

/** @req SWS_Crypto_00125 */
Std_ReturnType S32K312_Hsm_WaitReady(uint32 timeoutUs)
{
    if (S32K312_Hsm_ConfigPtr == NULL_PTR)
    {
        return E_NOT_OK;
    }

    return Crypto_Hw_WaitReady(timeoutUs);
}

/** @req SWS_Crypto_00126 */
Std_ReturnType S32K312_Hsm_ClearError(void)
{
    Std_ReturnType result = Crypto_Hw_ClearError();

    S32K312_Hsm_LastError = S32K312_HSM_SUCCESS;
    if ((result == E_OK) && (S32K312_Hsm_State == S32K312_HSM_STATE_ERROR))
    {
        S32K312_Hsm_State = S32K312_HSM_STATE_READY;
    }

    return result;
}

/** @req SWS_Crypto_00127 */
Std_ReturnType S32K312_Hsm_GetFirmwareVersion(uint8* version)
{
    Std_ReturnType result;

    if (version == NULL_PTR)
    {
        return E_NOT_OK;
    }

    result = Crypto_Hw_GetFirmwareVersion(version);
    if (result != E_OK)
    {
        version[0] = 0U;
        version[1] = 0U;
        version[2] = 0U;
        version[3] = 0U;
    }

    return result;
}

#define CRYPTO_STOP_SEC_CODE
#include "MemMap.h"

/**********************************************************************************************************************
 * END OF FILE
 **********************************************************************************************************************/
