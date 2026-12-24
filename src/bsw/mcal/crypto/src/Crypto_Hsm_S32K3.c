/**********************************************************************************************************************
 * @file       Crypto_Hsm_S32K3.c
 * @brief      HSM trust-root backend adapter for the NXP S32K3 HSM
 * @author     YuleTech AutoSAR Team
 * @version    1.0.0
 * @date       2026-12-24
 * @copyright  Shanghai Yule Electronics Technology Co., Ltd.
 *
 * @description
 *      Target backend for the trust-root contract (Crypto_Hsm_BackendType).
 *      Key material is kept in the HSM secure key store; it is exported into a
 *      stack buffer only for the duration of one primitive call and wiped
 *      immediately afterwards.  No plaintext key export API is exposed to the
 *      upper layers.
 *
 *      On builds without the HSM hardware provider every operation fails
 *      closed (S32K312_Hsm_* delegates to the Crypto_Hw contract, which
 *      reports "not supported" when no silicon driver is linked).
 *********************************************************************************************************************/

/**********************************************************************************************************************
 * INCLUDES
 *********************************************************************************************************************/
#include "Crypto_Hsm_Backend.h"
#include "Crypto_S32K312_Hsm.h"
#include "Crypto_HwTrng.h"
#include "MemMap.h"

#include <string.h>

/* STATIC keyword fallback (same convention as Crypto.h) */
#ifndef STATIC
#define STATIC static
#endif

/**********************************************************************************************************************
 * LOCAL MACROS
 *********************************************************************************************************************/
#define HSM_S32K3_SLOT_COUNT      (8U)
#define HSM_S32K3_KEY_TYPE_AES    (0U)
#define HSM_S32K3_IPAD            (0x36U)
#define HSM_S32K3_OPAD            (0x5CU)

/**********************************************************************************************************************
 * LOCAL VARIABLES
 *********************************************************************************************************************/
#define CRYPTO_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"
STATIC boolean Hsm_S32K3SlotUsed[HSM_S32K3_SLOT_COUNT];
STATIC boolean Hsm_S32K3Initialized = FALSE;
#define CRYPTO_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

/**********************************************************************************************************************
 * LOCAL FUNCTION PROTOTYPES
 *********************************************************************************************************************/
STATIC void Hsm_S32K3_Zeroize(uint8* buffer, uint32 length);
STATIC uint32 Hsm_S32K3_ConstantTimeCompare(const uint8* left, const uint8* right, uint32 length);
STATIC boolean Hsm_S32K3_SlotFromHandle(Crypto_Hsm_KeyHandleType handle, uint8* slotId);
STATIC Std_ReturnType Hsm_S32K3_ExportKey(Crypto_Hsm_KeyHandleType handle, uint8* keyBuffer,
                                          uint16* keyLength);
STATIC Std_ReturnType Hsm_S32K3_HmacSha256(const uint8* key, uint32 keyLength,
                                           const uint8* data, uint32 dataLength, uint8* mac);
STATIC Std_ReturnType Hsm_S32K3_Init(void);
STATIC void Hsm_S32K3_DeInit(void);
STATIC Std_ReturnType Hsm_S32K3_LoadKey(Crypto_KeyIdType keyId, Crypto_Hsm_KeyHandleType* handle);
STATIC Std_ReturnType Hsm_S32K3_KeyImport(const uint8* keyMaterial, uint32 keyLength,
                                          Crypto_Hsm_KeyHandleType* handle);
STATIC Std_ReturnType Hsm_S32K3_KeyRelease(Crypto_Hsm_KeyHandleType handle);
STATIC Std_ReturnType Hsm_S32K3_KeyDerive(Crypto_Hsm_KeyHandleType parent,
                                          const Crypto_Hsm_KeyDeriveParamsType* params,
                                          Crypto_Hsm_KeyHandleType* derivedHandle);
STATIC Std_ReturnType Hsm_S32K3_AesGcmEncrypt(Crypto_Hsm_KeyHandleType handle,
                                              const uint8* iv, uint32 ivLength,
                                              const uint8* aad, uint32 aadLength,
                                              const uint8* plain, uint32 plainLength,
                                              uint8* cipher, uint8* tag);
STATIC Std_ReturnType Hsm_S32K3_AesGcmDecrypt(Crypto_Hsm_KeyHandleType handle,
                                              const uint8* iv, uint32 ivLength,
                                              const uint8* aad, uint32 aadLength,
                                              const uint8* cipher, uint32 cipherLength,
                                              const uint8* tag, uint8* plain);
STATIC Std_ReturnType Hsm_S32K3_MacVerify(Crypto_Hsm_KeyHandleType handle,
                                          const uint8* data, uint32 dataLength,
                                          const uint8* mac, uint32 macLength);
STATIC Std_ReturnType Hsm_S32K3_Random(uint8* output, uint32 length);
STATIC Std_ReturnType Hsm_S32K3_SelfTest(void);

/**********************************************************************************************************************
 * LOCAL FUNCTIONS
 *********************************************************************************************************************/
STATIC void Hsm_S32K3_Zeroize(uint8* buffer, uint32 length)
{
    volatile uint8* cursor = buffer;
    uint32 index;

    if (buffer == NULL_PTR)
    {
        return;
    }
    for (index = 0U; index < length; index++)
    {
        cursor[index] = 0U;
    }
}

STATIC uint32 Hsm_S32K3_ConstantTimeCompare(const uint8* left, const uint8* right, uint32 length)
{
    uint32 difference = 0U;
    uint32 index;

    for (index = 0U; index < length; index++)
    {
        difference |= (uint32)(left[index] ^ right[index]);
    }
    return difference;
}

STATIC boolean Hsm_S32K3_SlotFromHandle(Crypto_Hsm_KeyHandleType handle, uint8* slotId)
{
    uint32 index;

    if ((handle == CRYPTO_HSM_KEY_HANDLE_INVALID) || (handle > HSM_S32K3_SLOT_COUNT) ||
        (slotId == NULL_PTR))
    {
        return FALSE;
    }
    index = handle - 1U;
    if (Hsm_S32K3SlotUsed[index] == FALSE)
    {
        return FALSE;
    }
    *slotId = (uint8)index;
    return TRUE;
}

STATIC Std_ReturnType Hsm_S32K3_ExportKey(Crypto_Hsm_KeyHandleType handle, uint8* keyBuffer,
                                          uint16* keyLength)
{
    uint8 slotId;

    if ((keyBuffer == NULL_PTR) || (keyLength == NULL_PTR))
    {
        return E_NOT_OK;
    }
    if (Hsm_S32K3_SlotFromHandle(handle, &slotId) == FALSE)
    {
        return E_NOT_OK;
    }
    return S32K312_Hsm_KeyExport(slotId, keyBuffer, keyLength);
}

/**********************************************************************************************************************
 * * Hsm_S32K3_HmacSha256 - HMAC built on the HSM SHA-256 engine
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_S32K3_HmacSha256(const uint8* key, uint32 keyLength,
                                           const uint8* data, uint32 dataLength, uint8* mac)
{
    S32K312_HsmSha256ContextType context;
    uint8 keyBlock[S32K312_HSM_SHA256_BLOCK_SIZE];
    uint8 innerDigest[S32K312_HSM_SHA256_DIGEST_SIZE];
    Std_ReturnType result = E_NOT_OK;
    uint32 index;

    if ((key == NULL_PTR) || (data == NULL_PTR) || (mac == NULL_PTR) ||
        (keyLength == 0U) || (keyLength > S32K312_HSM_SHA256_BLOCK_SIZE))
    {
        return E_NOT_OK;
    }

    (void)memset(keyBlock, 0, sizeof(keyBlock));
    (void)memcpy(keyBlock, key, (size_t)keyLength);

    for (index = 0U; index < S32K312_HSM_SHA256_BLOCK_SIZE; index++)
    {
        keyBlock[index] ^= HSM_S32K3_IPAD;
    }
    if (S32K312_Hsm_Sha256Init(&context) == E_OK)
    {
        if ((S32K312_Hsm_Sha256Update(&context, keyBlock, S32K312_HSM_SHA256_BLOCK_SIZE) == E_OK) &&
            (S32K312_Hsm_Sha256Update(&context, data, dataLength) == E_OK) &&
            (S32K312_Hsm_Sha256Finish(&context, innerDigest) == E_OK))
        {
            result = E_OK;
        }
    }

    if (result == E_OK)
    {
        result = E_NOT_OK;
        for (index = 0U; index < S32K312_HSM_SHA256_BLOCK_SIZE; index++)
        {
            keyBlock[index] ^= (uint8)(HSM_S32K3_IPAD ^ HSM_S32K3_OPAD);
        }
        if (S32K312_Hsm_Sha256Init(&context) == E_OK)
        {
            if ((S32K312_Hsm_Sha256Update(&context, keyBlock,
                                          S32K312_HSM_SHA256_BLOCK_SIZE) == E_OK) &&
                (S32K312_Hsm_Sha256Update(&context, innerDigest,
                                          S32K312_HSM_SHA256_DIGEST_SIZE) == E_OK) &&
                (S32K312_Hsm_Sha256Finish(&context, mac) == E_OK))
            {
                result = E_OK;
            }
        }
    }

    Hsm_S32K3_Zeroize(keyBlock, S32K312_HSM_SHA256_BLOCK_SIZE);
    Hsm_S32K3_Zeroize(innerDigest, S32K312_HSM_SHA256_DIGEST_SIZE);
    return result;
}

/**********************************************************************************************************************
 * * Backend operations
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_S32K3_Init(void)
{
    S32K312_HsmConfigType config;
    uint32 index;

    (void)memset(&config, 0, sizeof(config));
    config.enableAes = TRUE;
    config.enableEcc = TRUE;
    config.enableSha = TRUE;
    config.enableTrng = TRUE;
    config.enableKeyStore = TRUE;
    config.timeoutUs = S32K312_HSM_TIMEOUT_DEFAULT;
    config.callback = NULL_PTR;

    if (S32K312_Hsm_Init(&config) != E_OK)
    {
        Hsm_S32K3Initialized = FALSE;
        return E_NOT_OK;
    }
    for (index = 0U; index < HSM_S32K3_SLOT_COUNT; index++)
    {
        Hsm_S32K3SlotUsed[index] = FALSE;
    }
    Hsm_S32K3Initialized = TRUE;
    return E_OK;
}

STATIC void Hsm_S32K3_DeInit(void)
{
    uint32 index;

    for (index = 0U; index < HSM_S32K3_SLOT_COUNT; index++)
    {
        if (Hsm_S32K3SlotUsed[index] == TRUE)
        {
            (void)S32K312_Hsm_KeyErase((uint8)index);
            Hsm_S32K3SlotUsed[index] = FALSE;
        }
    }
    S32K312_Hsm_DeInit();
    Hsm_S32K3Initialized = FALSE;
}

STATIC Std_ReturnType Hsm_S32K3_LoadKey(Crypto_KeyIdType keyId, Crypto_Hsm_KeyHandleType* handle)
{
    (void)keyId;
    (void)handle;
    /* Provisioning goes through KeyImport(); there is no implicit key store */
    return E_NOT_OK;
}

STATIC Std_ReturnType Hsm_S32K3_KeyImport(const uint8* keyMaterial, uint32 keyLength,
                                          Crypto_Hsm_KeyHandleType* handle)
{
    uint32 index;
    Std_ReturnType result = E_NOT_OK;

    if ((keyMaterial == NULL_PTR) || (handle == NULL_PTR) || (keyLength == 0U) ||
        (keyLength > CRYPTO_HSM_MAX_KEY_MATERIAL) ||
        (Hsm_S32K3Initialized == FALSE))
    {
        return E_NOT_OK;
    }

    for (index = 0U; (index < HSM_S32K3_SLOT_COUNT) && (result == E_NOT_OK); index++)
    {
        if (Hsm_S32K3SlotUsed[index] == FALSE)
        {
            if (S32K312_Hsm_KeyImport((uint8)index, HSM_S32K3_KEY_TYPE_AES, keyMaterial,
                                      (uint16)keyLength) == E_OK)
            {
                Hsm_S32K3SlotUsed[index] = TRUE;
                *handle = index + 1U;
                result = E_OK;
            }
        }
    }
    return result;
}

STATIC Std_ReturnType Hsm_S32K3_KeyRelease(Crypto_Hsm_KeyHandleType handle)
{
    uint8 slotId;

    if (Hsm_S32K3_SlotFromHandle(handle, &slotId) == FALSE)
    {
        return E_NOT_OK;
    }
    if (S32K312_Hsm_KeyErase(slotId) != E_OK)
    {
        return E_NOT_OK;
    }
    Hsm_S32K3SlotUsed[slotId] = FALSE;
    return E_OK;
}

STATIC Std_ReturnType Hsm_S32K3_KeyDerive(Crypto_Hsm_KeyHandleType parent,
                                          const Crypto_Hsm_KeyDeriveParamsType* params,
                                          Crypto_Hsm_KeyHandleType* derivedHandle)
{
    (void)parent;
    (void)params;
    (void)derivedHandle;
    /* S32K3 HSM 固件不提供 KDF 服务 (Crypto_S32K312_Hsm.h 无派生原语)。
     * 若在驱动外自行派生, 必须先把父密钥导出到 CPU 内存, 违背"明文不出
     * 信任根"的原则; 因此这里 fail-closed, 派生需求只能走 host 后端或
     * 升级 HSM 固件。KeyM 侧表现: 派生返回 E_NOT_OK, 不产生派生句柄。 */
    return E_NOT_OK;
}

STATIC Std_ReturnType Hsm_S32K3_AesGcmEncrypt(Crypto_Hsm_KeyHandleType handle,
                                              const uint8* iv, uint32 ivLength,
                                              const uint8* aad, uint32 aadLength,
                                              const uint8* plain, uint32 plainLength,
                                              uint8* cipher, uint8* tag)
{
    S32K312_HsmAesContextType context;
    uint8 keyBuffer[S32K312_HSM_AES_KEY_SIZE_256];
    uint16 keyLength = 0U;
    Std_ReturnType result;

    (void)ivLength;
    if ((iv == NULL_PTR) || (tag == NULL_PTR) ||
        ((plainLength > 0U) && ((plain == NULL_PTR) || (cipher == NULL_PTR))) ||
        ((aadLength > 0U) && (aad == NULL_PTR)))
    {
        return E_NOT_OK;
    }
    if (Hsm_S32K3_ExportKey(handle, keyBuffer, &keyLength) != E_OK)
    {
        return E_NOT_OK;
    }
    if ((keyLength != S32K312_HSM_AES_KEY_SIZE_128) &&
        (keyLength != S32K312_HSM_AES_KEY_SIZE_256))
    {
        Hsm_S32K3_Zeroize(keyBuffer, S32K312_HSM_AES_KEY_SIZE_256);
        return E_NOT_OK;
    }

    (void)memset(&context, 0, sizeof(context));
    context.keyLength = (uint32)keyLength;
    context.mode = S32K312_HSM_AES_MODE_GCM;
    (void)memcpy(context.key, keyBuffer, (size_t)keyLength);
    context.keyLoaded = TRUE;

    result = S32K312_Hsm_AesGcmEncrypt(&context, plain, plainLength, aad, aadLength, iv,
                                       cipher, tag);
    Hsm_S32K3_Zeroize(keyBuffer, S32K312_HSM_AES_KEY_SIZE_256);
    Hsm_S32K3_Zeroize(context.key, S32K312_HSM_AES_KEY_SIZE_256);
    return result;
}

STATIC Std_ReturnType Hsm_S32K3_AesGcmDecrypt(Crypto_Hsm_KeyHandleType handle,
                                              const uint8* iv, uint32 ivLength,
                                              const uint8* aad, uint32 aadLength,
                                              const uint8* cipher, uint32 cipherLength,
                                              const uint8* tag, uint8* plain)
{
    S32K312_HsmAesContextType context;
    uint8 keyBuffer[S32K312_HSM_AES_KEY_SIZE_256];
    uint16 keyLength = 0U;
    Std_ReturnType result;

    (void)ivLength;
    if ((iv == NULL_PTR) || (tag == NULL_PTR) ||
        ((cipherLength > 0U) && ((cipher == NULL_PTR) || (plain == NULL_PTR))) ||
        ((aadLength > 0U) && (aad == NULL_PTR)))
    {
        return E_NOT_OK;
    }
    if (Hsm_S32K3_ExportKey(handle, keyBuffer, &keyLength) != E_OK)
    {
        return E_NOT_OK;
    }
    if ((keyLength != S32K312_HSM_AES_KEY_SIZE_128) &&
        (keyLength != S32K312_HSM_AES_KEY_SIZE_256))
    {
        Hsm_S32K3_Zeroize(keyBuffer, S32K312_HSM_AES_KEY_SIZE_256);
        return E_NOT_OK;
    }

    (void)memset(&context, 0, sizeof(context));
    context.keyLength = (uint32)keyLength;
    context.mode = S32K312_HSM_AES_MODE_GCM;
    (void)memcpy(context.key, keyBuffer, (size_t)keyLength);
    context.keyLoaded = TRUE;

    result = S32K312_Hsm_AesGcmDecrypt(&context, cipher, cipherLength, aad, aadLength, iv,
                                       tag, plain);
    Hsm_S32K3_Zeroize(keyBuffer, S32K312_HSM_AES_KEY_SIZE_256);
    Hsm_S32K3_Zeroize(context.key, S32K312_HSM_AES_KEY_SIZE_256);
    return result;
}

STATIC Std_ReturnType Hsm_S32K3_MacVerify(Crypto_Hsm_KeyHandleType handle,
                                          const uint8* data, uint32 dataLength,
                                          const uint8* mac, uint32 macLength)
{
    uint8 keyBuffer[S32K312_HSM_AES_KEY_SIZE_256];
    uint8 computed[CRYPTO_HSM_MAC_LEN];
    uint16 keyLength = 0U;
    Std_ReturnType result = E_NOT_OK;

    if ((data == NULL_PTR) || (mac == NULL_PTR) || (macLength != CRYPTO_HSM_MAC_LEN))
    {
        return E_NOT_OK;
    }
    if (Hsm_S32K3_ExportKey(handle, keyBuffer, &keyLength) != E_OK)
    {
        return E_NOT_OK;
    }
    if (Hsm_S32K3_HmacSha256(keyBuffer, (uint32)keyLength, data, dataLength, computed) == E_OK)
    {
        if (Hsm_S32K3_ConstantTimeCompare(computed, mac, CRYPTO_HSM_MAC_LEN) == 0U)
        {
            result = E_OK;
        }
    }
    Hsm_S32K3_Zeroize(computed, CRYPTO_HSM_MAC_LEN);
    Hsm_S32K3_Zeroize(keyBuffer, S32K312_HSM_AES_KEY_SIZE_256);
    return result;
}

STATIC Std_ReturnType Hsm_S32K3_Random(uint8* output, uint32 length)
{
    return Crypto_HwTrng_Generate(output, length);
}

STATIC Std_ReturnType Hsm_S32K3_SelfTest(void)
{
    return S32K312_Hsm_SelfTest();
}

/**********************************************************************************************************************
 * GLOBAL DATA
 *********************************************************************************************************************/
#define CRYPTO_START_SEC_CONST_UNSPECIFIED
#include "MemMap.h"
STATIC const Crypto_Hsm_BackendType Hsm_S32K3Backend =
{
    "s32k3-hsm",
    Hsm_S32K3_Init,
    Hsm_S32K3_DeInit,
    Hsm_S32K3_LoadKey,
    Hsm_S32K3_KeyImport,
    Hsm_S32K3_KeyRelease,
    Hsm_S32K3_KeyDerive,
    Hsm_S32K3_AesGcmEncrypt,
    Hsm_S32K3_AesGcmDecrypt,
    Hsm_S32K3_MacVerify,
    Hsm_S32K3_Random,
    Hsm_S32K3_SelfTest
};
#define CRYPTO_STOP_SEC_CONST_UNSPECIFIED
#include "MemMap.h"

/**********************************************************************************************************************
 * * Crypto_Hsm_GetS32K3Backend
 *********************************************************************************************************************/
const Crypto_Hsm_BackendType* Crypto_Hsm_GetS32K3Backend(void)
{
    return &Hsm_S32K3Backend;
}

/**********************************************************************************************************************
 * * END OF FILE
 **********************************************************************************************************************/
