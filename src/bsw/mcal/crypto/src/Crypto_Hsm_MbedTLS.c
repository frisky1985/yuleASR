/**********************************************************************************************************************
 * @file       Crypto_Hsm_MbedTLS.c
 * @brief      HSM trust-root backend implemented with mbedTLS (host / reference)
 * @author     YuleTech AutoSAR Team
 * @version    1.0.0
 * @date       2026-12-24
 * @copyright  Shanghai Yule Electronics Technology Co., Ltd.
 *
 * @description
 *      Software reference backend for the HSM trust-root contract
 *      (Crypto_Hsm_BackendType).  Used on host builds and as the functional
 *      reference for target backends:
 *
 *        KeyImport    copies key material into a backend-private slot; the
 *                     caller's copy is wiped by the caller (KeyM).
 *        AesGcm*      mbedTLS AES-GCM (tag length CRYPTO_HSM_GCM_TAG_LEN).
 *        MacVerify    HMAC-SHA256 with a constant-time comparison.
 *        Random       mbedTLS CTR_DRBG seeded from the platform entropy
 *                     source (on host: mbedtls_hardware_poll()).
 *        SelfTest     AES-GCM + HMAC-SHA256 known-answer tests.
 *
 *      Key material never leaves this file: no export API is provided.
 *********************************************************************************************************************/

/**********************************************************************************************************************
 * INCLUDES
 *********************************************************************************************************************/
#include "Crypto_Hsm_Backend.h"
#include "MemMap.h"

#include <string.h>

#include "mbedtls/gcm.h"
#include "mbedtls/md.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"

/* STATIC keyword fallback (same convention as Crypto.h) */
#ifndef STATIC
#define STATIC static
#endif

/**********************************************************************************************************************
 * LOCAL MACROS
 *********************************************************************************************************************/
#define HSM_SLOT_COUNT            (8U)
#define HSM_AES_KEY_BITS(len)     ((unsigned int)((len) * 8U))
#define HSM_TAG_LENGTH            (CRYPTO_HSM_GCM_TAG_LEN)
#define HSM_SHA256_LEN            (32U)
#define HSM_KDF_MESSAGE_MAX       (256U)
#define HSM_DRBG_PERSONALIZATION  "yuleasr-hsm-trust-root"

/**********************************************************************************************************************
 * LOCAL DATA TYPES
 *********************************************************************************************************************/
typedef struct
{
    boolean used;
    uint32  length;
    uint8   material[CRYPTO_HSM_MAX_KEY_MATERIAL];
} Hsm_KeySlotType;

/**********************************************************************************************************************
 * LOCAL VARIABLES
 *********************************************************************************************************************/
#define CRYPTO_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"
STATIC Hsm_KeySlotType Hsm_KeySlots[HSM_SLOT_COUNT];
STATIC boolean Hsm_BackendInitialized = FALSE;
STATIC boolean Hsm_DrbgReady = FALSE;
STATIC mbedtls_ctr_drbg_context Hsm_DrbgContext;
STATIC mbedtls_entropy_context Hsm_EntropyContext;
#define CRYPTO_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

/**********************************************************************************************************************
 * LOCAL FUNCTION PROTOTYPES
 *********************************************************************************************************************/
STATIC void Hsm_Zeroize(uint8* buffer, uint32 length);
STATIC uint32 Hsm_ConstantTimeCompare(const uint8* left, const uint8* right, uint32 length);
STATIC Hsm_KeySlotType* Hsm_GetSlot(Crypto_Hsm_KeyHandleType handle);
STATIC Std_ReturnType Hsm_MbedTLS_Init(void);
STATIC void Hsm_MbedTLS_DeInit(void);
STATIC Std_ReturnType Hsm_MbedTLS_LoadKey(Crypto_KeyIdType keyId, Crypto_Hsm_KeyHandleType* handle);
STATIC Std_ReturnType Hsm_MbedTLS_KeyImport(const uint8* keyMaterial, uint32 keyLength,
                                           Crypto_Hsm_KeyHandleType* handle);
STATIC Std_ReturnType Hsm_MbedTLS_KeyRelease(Crypto_Hsm_KeyHandleType handle);
STATIC Std_ReturnType Hsm_MbedTLS_KeyDerive(Crypto_Hsm_KeyHandleType parent,
                                           const Crypto_Hsm_KeyDeriveParamsType* params,
                                           Crypto_Hsm_KeyHandleType* derivedHandle);
STATIC Std_ReturnType Hsm_HmacSha256(const uint8* key, uint32 keyLength,
                                     const uint8* message, uint32 messageLength,
                                     uint8* mac);
STATIC Std_ReturnType Hsm_Sp800_108Counter(const uint8* ki, uint32 kiLength,
                                           const Crypto_Hsm_KeyDeriveParamsType* params,
                                           uint8* okm);
STATIC Std_ReturnType Hsm_HkdfSha256(const uint8* ikm, uint32 ikmLength,
                                     const Crypto_Hsm_KeyDeriveParamsType* params,
                                     uint8* okm);
STATIC Std_ReturnType Hsm_MbedTLS_AesGcmEncrypt(Crypto_Hsm_KeyHandleType handle,
                                                const uint8* iv, uint32 ivLength,
                                                const uint8* aad, uint32 aadLength,
                                                const uint8* plain, uint32 plainLength,
                                                uint8* cipher, uint8* tag);
STATIC Std_ReturnType Hsm_MbedTLS_AesGcmDecrypt(Crypto_Hsm_KeyHandleType handle,
                                                const uint8* iv, uint32 ivLength,
                                                const uint8* aad, uint32 aadLength,
                                                const uint8* cipher, uint32 cipherLength,
                                                const uint8* tag, uint8* plain);
STATIC Std_ReturnType Hsm_MbedTLS_MacVerify(Crypto_Hsm_KeyHandleType handle,
                                            const uint8* data, uint32 dataLength,
                                            const uint8* mac, uint32 macLength);
STATIC Std_ReturnType Hsm_MbedTLS_Random(uint8* output, uint32 length);
STATIC Std_ReturnType Hsm_MbedTLS_SelfTest(void);

/**********************************************************************************************************************
 * LOCAL FUNCTIONS
 *********************************************************************************************************************/
/**********************************************************************************************************************
 * * Hsm_Zeroize - volatile write loop (not optimised away)
 *********************************************************************************************************************/
STATIC void Hsm_Zeroize(uint8* buffer, uint32 length)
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

/**********************************************************************************************************************
 * * Hsm_ConstantTimeCompare - 0 when equal
 *********************************************************************************************************************/
STATIC uint32 Hsm_ConstantTimeCompare(const uint8* left, const uint8* right, uint32 length)
{
    uint32 difference = 0U;
    uint32 index;

    for (index = 0U; index < length; index++)
    {
        difference |= (uint32)(left[index] ^ right[index]);
    }
    return difference;
}

/**********************************************************************************************************************
 * * Hsm_GetSlot - handle (index + 1) to slot
 *********************************************************************************************************************/
STATIC Hsm_KeySlotType* Hsm_GetSlot(Crypto_Hsm_KeyHandleType handle)
{
    uint32 index;

    if ((handle == CRYPTO_HSM_KEY_HANDLE_INVALID) || (handle > HSM_SLOT_COUNT))
    {
        return NULL_PTR;
    }
    index = handle - 1U;
    if (Hsm_KeySlots[index].used == FALSE)
    {
        return NULL_PTR;
    }
    return &Hsm_KeySlots[index];
}

/**********************************************************************************************************************
 * * Hsm_MbedTLS_Init
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_MbedTLS_Init(void)
{
    uint32 index;

    for (index = 0U; index < HSM_SLOT_COUNT; index++)
    {
        Hsm_Zeroize(Hsm_KeySlots[index].material, CRYPTO_HSM_MAX_KEY_MATERIAL);
        Hsm_KeySlots[index].length = 0U;
        Hsm_KeySlots[index].used = FALSE;
    }
    Hsm_BackendInitialized = TRUE;
    return E_OK;
}

/**********************************************************************************************************************
 * * Hsm_MbedTLS_DeInit
 *********************************************************************************************************************/
STATIC void Hsm_MbedTLS_DeInit(void)
{
    uint32 index;

    for (index = 0U; index < HSM_SLOT_COUNT; index++)
    {
        Hsm_Zeroize(Hsm_KeySlots[index].material, CRYPTO_HSM_MAX_KEY_MATERIAL);
        Hsm_KeySlots[index].length = 0U;
        Hsm_KeySlots[index].used = FALSE;
    }
    if (Hsm_DrbgReady == TRUE)
    {
        mbedtls_ctr_drbg_free(&Hsm_DrbgContext);
        mbedtls_entropy_free(&Hsm_EntropyContext);
        Hsm_DrbgReady = FALSE;
    }
    Hsm_BackendInitialized = FALSE;
}

/**********************************************************************************************************************
 * * Hsm_MbedTLS_LoadKey - software backend has no persistent key store
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_MbedTLS_LoadKey(Crypto_KeyIdType keyId, Crypto_Hsm_KeyHandleType* handle)
{
    (void)keyId;
    (void)handle;
    /* Fail-closed: keys must be provisioned through Crypto_Hsm_KeyImport() */
    return E_NOT_OK;
}

/**********************************************************************************************************************
 * * Hsm_MbedTLS_KeyImport
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_MbedTLS_KeyImport(const uint8* keyMaterial, uint32 keyLength,
                                            Crypto_Hsm_KeyHandleType* handle)
{
    uint32 index;

    if ((keyMaterial == NULL_PTR) || (handle == NULL_PTR) ||
        (keyLength == 0U) || (keyLength > CRYPTO_HSM_MAX_KEY_MATERIAL))
    {
        return E_NOT_OK;
    }
    if (Hsm_BackendInitialized == FALSE)
    {
        return E_NOT_OK;
    }

    for (index = 0U; index < HSM_SLOT_COUNT; index++)
    {
        if (Hsm_KeySlots[index].used == FALSE)
        {
            (void)memcpy(Hsm_KeySlots[index].material, keyMaterial, (size_t)keyLength);
            Hsm_KeySlots[index].length = keyLength;
            Hsm_KeySlots[index].used = TRUE;
            *handle = index + 1U;
            return E_OK;
        }
    }
    return E_NOT_OK;
}

/**********************************************************************************************************************
 * * Hsm_MbedTLS_KeyRelease
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_MbedTLS_KeyRelease(Crypto_Hsm_KeyHandleType handle)
{
    Hsm_KeySlotType* slot = Hsm_GetSlot(handle);

    if (slot == NULL_PTR)
    {
        return E_NOT_OK;
    }
    Hsm_Zeroize(slot->material, CRYPTO_HSM_MAX_KEY_MATERIAL);
    slot->length = 0U;
    slot->used = FALSE;
    return E_OK;
}

/**********************************************************************************************************************
 * * Hsm_HmacSha256 - RFC 2104 HMAC over the backend hash engine
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_HmacSha256(const uint8* key, uint32 keyLength,
                                     const uint8* message, uint32 messageLength,
                                     uint8* mac)
{
    const mbedtls_md_info_t* mdInfo = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);

    if ((mdInfo == NULL_PTR) || (mac == NULL_PTR))
    {
        return E_NOT_OK;
    }
    return (mbedtls_md_hmac(mdInfo, key, (size_t)keyLength, message, (size_t)messageLength,
                            mac) == 0) ? E_OK : E_NOT_OK;
}

/**********************************************************************************************************************
 * * Hsm_Sp800_108Counter - NIST SP 800-108 KDF in counter mode (PRF = HMAC-SHA256)
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_Sp800_108Counter(const uint8* ki, uint32 kiLength,
                                           const Crypto_Hsm_KeyDeriveParamsType* params,
                                           uint8* okm)
{
    uint8 message[HSM_KDF_MESSAGE_MAX];
    uint8 block[HSM_SHA256_LEN];
    uint32 produced = 0U;
    uint32 counter = 1U;
    uint32 lengthBits;
    Std_ReturnType result = E_OK;

    if ((4U + params->LabelLength + 1U + params->ContextLength + 4U) > HSM_KDF_MESSAGE_MAX)
    {
        return E_NOT_OK;
    }

    lengthBits = params->OutputLength * 8U;   /* bit length, L in the spec */

    while ((produced < params->OutputLength) && (result == E_OK))
    {
        uint32 offset = 0U;
        uint32 copyLength;

        /* [i]_32 (big endian) */
        message[offset]      = (uint8)(counter >> 24U);
        message[offset + 1U] = (uint8)(counter >> 16U);
        message[offset + 2U] = (uint8)(counter >> 8U);
        message[offset + 3U] = (uint8)counter;
        offset += 4U;

        if (params->LabelLength > 0U)
        {
            (void)memcpy(&message[offset], params->Label, (size_t)params->LabelLength);
            offset += params->LabelLength;
        }
        message[offset] = 0U;   /* fixed separator */
        offset += 1U;
        if (params->ContextLength > 0U)
        {
            (void)memcpy(&message[offset], params->Context, (size_t)params->ContextLength);
            offset += params->ContextLength;
        }
        /* [L]_32 (big endian, in bits) */
        message[offset]      = (uint8)(lengthBits >> 24U);
        message[offset + 1U] = (uint8)(lengthBits >> 16U);
        message[offset + 2U] = (uint8)(lengthBits >> 8U);
        message[offset + 3U] = (uint8)lengthBits;
        offset += 4U;

        result = Hsm_HmacSha256(ki, kiLength, message, offset, block);
        if (result == E_OK)
        {
            copyLength = params->OutputLength - produced;
            if (copyLength > HSM_SHA256_LEN)
            {
                copyLength = HSM_SHA256_LEN;
            }
            (void)memcpy(&okm[produced], block, (size_t)copyLength);
            produced += copyLength;
            counter++;
        }
    }

    Hsm_Zeroize(message, HSM_KDF_MESSAGE_MAX);
    Hsm_Zeroize(block, HSM_SHA256_LEN);
    return result;
}

/**********************************************************************************************************************
 * * Hsm_HkdfSha256 - RFC 5869 extract + expand (PRF = HMAC-SHA256)
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_HkdfSha256(const uint8* ikm, uint32 ikmLength,
                                     const Crypto_Hsm_KeyDeriveParamsType* params,
                                     uint8* okm)
{
    static const uint8 defaultSalt[HSM_SHA256_LEN] = {0U};
    uint8 prk[HSM_SHA256_LEN];
    uint8 previous[HSM_SHA256_LEN];
    uint8 block[HSM_SHA256_LEN];
    uint8 message[HSM_KDF_MESSAGE_MAX];
    const uint8* salt = defaultSalt;
    uint32 saltLength = HSM_SHA256_LEN;
    uint32 produced = 0U;
    uint8 counter = 1U;
    Std_ReturnType result;

    if (params->ContextLength > 0U)
    {
        salt = params->Context;
        saltLength = params->ContextLength;
    }
    if ((HSM_SHA256_LEN + params->LabelLength + 1U) > HSM_KDF_MESSAGE_MAX)
    {
        return E_NOT_OK;
    }

    /* Extract: PRK = HMAC-SHA256(salt, IKM) */
    result = Hsm_HmacSha256(salt, saltLength, ikm, ikmLength, prk);

    while ((result == E_OK) && (produced < params->OutputLength))
    {
        uint32 offset = 0U;
        uint32 copyLength;

        if (produced > 0U)
        {
            (void)memcpy(&message[offset], previous, (size_t)HSM_SHA256_LEN);
            offset += HSM_SHA256_LEN;
        }
        if (params->LabelLength > 0U)
        {
            (void)memcpy(&message[offset], params->Label, (size_t)params->LabelLength);
            offset += params->LabelLength;
        }
        message[offset] = counter;   /* single byte counter */
        offset += 1U;

        result = Hsm_HmacSha256(prk, HSM_SHA256_LEN, message, offset, block);
        if (result == E_OK)
        {
            copyLength = params->OutputLength - produced;
            if (copyLength > HSM_SHA256_LEN)
            {
                copyLength = HSM_SHA256_LEN;
            }
            (void)memcpy(&okm[produced], block, (size_t)copyLength);
            (void)memcpy(previous, block, (size_t)HSM_SHA256_LEN);
            produced += copyLength;
            counter++;
        }
    }

    Hsm_Zeroize(prk, HSM_SHA256_LEN);
    Hsm_Zeroize(previous, HSM_SHA256_LEN);
    Hsm_Zeroize(block, HSM_SHA256_LEN);
    Hsm_Zeroize(message, HSM_KDF_MESSAGE_MAX);
    return result;
}

/**********************************************************************************************************************
 * * Hsm_MbedTLS_KeyDerive - KDF inside the backend, result becomes a new slot
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_MbedTLS_KeyDerive(Crypto_Hsm_KeyHandleType parent,
                                            const Crypto_Hsm_KeyDeriveParamsType* params,
                                            Crypto_Hsm_KeyHandleType* derivedHandle)
{
    Hsm_KeySlotType* slot = Hsm_GetSlot(parent);
    uint8 okm[CRYPTO_HSM_MAX_KEY_MATERIAL];
    Std_ReturnType result;

    if ((slot == NULL_PTR) || (params == NULL_PTR) || (derivedHandle == NULL_PTR))
    {
        return E_NOT_OK;
    }
    if ((params->OutputLength == 0U) || (params->OutputLength > CRYPTO_HSM_MAX_KEY_MATERIAL))
    {
        return E_NOT_OK;
    }

    (void)memset(okm, 0, sizeof(okm));
    if (params->kdf == CRYPTO_HSM_KDF_SP800_108_COUNTER)
    {
        result = Hsm_Sp800_108Counter(slot->material, slot->length, params, okm);
    }
    else if (params->kdf == CRYPTO_HSM_KDF_HKDF_SHA256)
    {
        result = Hsm_HkdfSha256(slot->material, slot->length, params, okm);
    }
    else
    {
        result = E_NOT_OK;
    }

    if (result == E_OK)
    {
        result = Hsm_MbedTLS_KeyImport(okm, params->OutputLength, derivedHandle);
    }
    Hsm_Zeroize(okm, CRYPTO_HSM_MAX_KEY_MATERIAL);
    return result;
}

/**********************************************************************************************************************
 * * Hsm_MbedTLS_AesGcmEncrypt
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_MbedTLS_AesGcmEncrypt(Crypto_Hsm_KeyHandleType handle,
                                                const uint8* iv, uint32 ivLength,
                                                const uint8* aad, uint32 aadLength,
                                                const uint8* plain, uint32 plainLength,
                                                uint8* cipher, uint8* tag)
{
    Hsm_KeySlotType* slot = Hsm_GetSlot(handle);
    mbedtls_gcm_context context;
    int mbedtlsResult;
    Std_ReturnType result = E_NOT_OK;

    if ((slot == NULL_PTR) || (iv == NULL_PTR) || (tag == NULL_PTR) ||
        ((plainLength > 0U) && (plain == NULL_PTR)) ||
        ((plainLength > 0U) && (cipher == NULL_PTR)) ||
        ((aadLength > 0U) && (aad == NULL_PTR)))
    {
        return E_NOT_OK;
    }

    mbedtls_gcm_init(&context);
    mbedtlsResult = mbedtls_gcm_setkey(&context, MBEDTLS_CIPHER_ID_AES, slot->material,
                                       HSM_AES_KEY_BITS(slot->length));
    if (mbedtlsResult == 0)
    {
        mbedtlsResult = mbedtls_gcm_crypt_and_tag(&context, MBEDTLS_GCM_ENCRYPT,
                                                  (size_t)plainLength, iv, (size_t)ivLength,
                                                  aad, (size_t)aadLength, plain, cipher,
                                                  (size_t)HSM_TAG_LENGTH, tag);
    }
    mbedtls_gcm_free(&context);

    if (mbedtlsResult == 0)
    {
        result = E_OK;
    }
    return result;
}

/**********************************************************************************************************************
 * * Hsm_MbedTLS_AesGcmDecrypt
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_MbedTLS_AesGcmDecrypt(Crypto_Hsm_KeyHandleType handle,
                                                const uint8* iv, uint32 ivLength,
                                                const uint8* aad, uint32 aadLength,
                                                const uint8* cipher, uint32 cipherLength,
                                                const uint8* tag, uint8* plain)
{
    Hsm_KeySlotType* slot = Hsm_GetSlot(handle);
    mbedtls_gcm_context context;
    int mbedtlsResult;
    Std_ReturnType result = E_NOT_OK;

    if ((slot == NULL_PTR) || (iv == NULL_PTR) || (tag == NULL_PTR) ||
        ((cipherLength > 0U) && (cipher == NULL_PTR)) ||
        ((cipherLength > 0U) && (plain == NULL_PTR)) ||
        ((aadLength > 0U) && (aad == NULL_PTR)))
    {
        return E_NOT_OK;
    }

    mbedtls_gcm_init(&context);
    mbedtlsResult = mbedtls_gcm_setkey(&context, MBEDTLS_CIPHER_ID_AES, slot->material,
                                       HSM_AES_KEY_BITS(slot->length));
    if (mbedtlsResult == 0)
    {
        mbedtlsResult = mbedtls_gcm_auth_decrypt(&context, (size_t)cipherLength,
                                                 iv, (size_t)ivLength, aad, (size_t)aadLength,
                                                 tag, (size_t)HSM_TAG_LENGTH, cipher, plain);
    }
    mbedtls_gcm_free(&context);

    if (mbedtlsResult == 0)
    {
        result = E_OK;
    }
    return result;
}

/**********************************************************************************************************************
 * * Hsm_MbedTLS_MacVerify
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_MbedTLS_MacVerify(Crypto_Hsm_KeyHandleType handle,
                                            const uint8* data, uint32 dataLength,
                                            const uint8* mac, uint32 macLength)
{
    Hsm_KeySlotType* slot = Hsm_GetSlot(handle);
    const mbedtls_md_info_t* mdInfo;
    uint8 computed[CRYPTO_HSM_MAC_LEN];
    Std_ReturnType result = E_NOT_OK;

    if ((slot == NULL_PTR) || (data == NULL_PTR) || (mac == NULL_PTR) ||
        (macLength != CRYPTO_HSM_MAC_LEN))
    {
        return E_NOT_OK;
    }

    mdInfo = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    if (mdInfo == NULL_PTR)
    {
        return E_NOT_OK;
    }

    if (mbedtls_md_hmac(mdInfo, slot->material, (size_t)slot->length, data, (size_t)dataLength,
                        computed) == 0)
    {
        if (Hsm_ConstantTimeCompare(computed, mac, CRYPTO_HSM_MAC_LEN) == 0U)
        {
            result = E_OK;
        }
    }
    Hsm_Zeroize(computed, CRYPTO_HSM_MAC_LEN);
    return result;
}

/**********************************************************************************************************************
 * * Hsm_MbedTLS_Random
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_MbedTLS_Random(uint8* output, uint32 length)
{
    int mbedtlsResult;

    if ((output == NULL_PTR) || (length == 0U))
    {
        return E_NOT_OK;
    }

    if (Hsm_DrbgReady == FALSE)
    {
        mbedtls_entropy_init(&Hsm_EntropyContext);
        mbedtls_ctr_drbg_init(&Hsm_DrbgContext);
        mbedtlsResult = mbedtls_ctr_drbg_seed(&Hsm_DrbgContext, mbedtls_entropy_func,
                                              &Hsm_EntropyContext,
                                              (const unsigned char*)HSM_DRBG_PERSONALIZATION,
                                              (size_t)(sizeof(HSM_DRBG_PERSONALIZATION) - 1U));
        if (mbedtlsResult != 0)
        {
            mbedtls_ctr_drbg_free(&Hsm_DrbgContext);
            mbedtls_entropy_free(&Hsm_EntropyContext);
            return E_NOT_OK;
        }
        Hsm_DrbgReady = TRUE;
    }

    mbedtlsResult = mbedtls_ctr_drbg_random(&Hsm_DrbgContext, output, (size_t)length);
    return (mbedtlsResult == 0) ? E_OK : E_NOT_OK;
}

/**********************************************************************************************************************
 * * Hsm_MbedTLS_SelfTest - NIST known-answer tests
 *********************************************************************************************************************/
STATIC Std_ReturnType Hsm_MbedTLS_SelfTest(void)
{
    /* NIST AES-128-GCM test case 2: zero key, zero IV, 16 zero plaintext bytes */
    static const uint8 testKey[16] = {0U};
    static const uint8 testIv[12] = {0U};
    static const uint8 expectedCipher[16] = {
        0x03U, 0x88U, 0xDAU, 0xCEU, 0x60U, 0xB6U, 0xA3U, 0x92U,
        0xF3U, 0x28U, 0xC2U, 0xB9U, 0x71U, 0xB2U, 0xFEU, 0x78U
    };
    static const uint8 expectedTag[CRYPTO_HSM_GCM_TAG_LEN] = {
        0xABU, 0x6EU, 0x47U, 0xD4U, 0x2CU, 0xECU, 0x13U, 0xBDU,
        0xF5U, 0x3AU, 0x67U, 0xB2U, 0x12U, 0x57U, 0xBDU, 0xDFU
    };
    uint8 plain[16] = {0U};
    uint8 cipher[16];
    uint8 tag[CRYPTO_HSM_GCM_TAG_LEN];
    mbedtls_gcm_context context;
    Std_ReturnType result = E_NOT_OK;

    mbedtls_gcm_init(&context);
    if (mbedtls_gcm_setkey(&context, MBEDTLS_CIPHER_ID_AES, testKey, 128U) == 0)
    {
        if (mbedtls_gcm_crypt_and_tag(&context, MBEDTLS_GCM_ENCRYPT, 16U, testIv,
                                      (size_t)sizeof(testIv), NULL_PTR, 0U, plain, cipher,
                                      (size_t)HSM_TAG_LENGTH, tag) == 0)
        {
            if ((Hsm_ConstantTimeCompare(cipher, expectedCipher, 16U) == 0U) &&
                (Hsm_ConstantTimeCompare(tag, expectedTag, CRYPTO_HSM_GCM_TAG_LEN) == 0U))
            {
                result = E_OK;
            }
        }
    }
    mbedtls_gcm_free(&context);
    Hsm_Zeroize(cipher, 16U);
    Hsm_Zeroize(tag, CRYPTO_HSM_GCM_TAG_LEN);
    Hsm_Zeroize(plain, 16U);
    return result;
}

/**********************************************************************************************************************
 * GLOBAL DATA
 *********************************************************************************************************************/
#define CRYPTO_START_SEC_CONST_UNSPECIFIED
#include "MemMap.h"
STATIC const Crypto_Hsm_BackendType Hsm_MbedTLSBackend =
{
    "mbedtls-reference",
    Hsm_MbedTLS_Init,
    Hsm_MbedTLS_DeInit,
    Hsm_MbedTLS_LoadKey,
    Hsm_MbedTLS_KeyImport,
    Hsm_MbedTLS_KeyRelease,
    Hsm_MbedTLS_KeyDerive,
    Hsm_MbedTLS_AesGcmEncrypt,
    Hsm_MbedTLS_AesGcmDecrypt,
    Hsm_MbedTLS_MacVerify,
    Hsm_MbedTLS_Random,
    Hsm_MbedTLS_SelfTest
};
#define CRYPTO_STOP_SEC_CONST_UNSPECIFIED
#include "MemMap.h"

/**********************************************************************************************************************
 * * Crypto_Hsm_GetMbedTLSBackend
 *********************************************************************************************************************/
const Crypto_Hsm_BackendType* Crypto_Hsm_GetMbedTLSBackend(void)
{
    return &Hsm_MbedTLSBackend;
}

/**********************************************************************************************************************
 * * END OF FILE
 **********************************************************************************************************************/
