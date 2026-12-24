/**********************************************************************************************************************
 * @file       test_crypto_hsm_backend.c
 * @brief      Host tests for the mbedTLS HSM trust-root backend
 * @author     YuleTech AutoSAR Team
 * @date       2026-12-24
 * @copyright  Shanghai Yule Electronics Technology Co., Ltd.
 *
 * @description
 *      End-to-end tests of the trust root: Crypto_Hsm.c front end driving the
 *      real mbedTLS reference backend (Crypto_Hsm_MbedTLS.c).
 *
 *      Acceptance coverage (production-readiness-plan §7.1 T1.1):
 *        - success : AES-GCM encrypt/decrypt round trip, valid HMAC accepted
 *        - failure : no backend installed / unknown handle refused (fail-closed)
 *        - tamper  : modified ciphertext or MAC rejected, secure boot stays FAILED
 *********************************************************************************************************************/

#include "../src/Crypto_Hsm.c"
#include "../src/Crypto_Hsm_MbedTLS.c"

#include <string.h>

#include "mbedtls/md.h"

#include "unity.h"

/**********************************************************************************************************************
 * DET CAPTURE
 *********************************************************************************************************************/
static uint32 g_det_count = 0U;

Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId)
{
    (void)ModuleId;
    (void)InstanceId;
    (void)ApiId;
    (void)ErrorId;
    g_det_count++;
    return E_OK;
}

/**********************************************************************************************************************
 * HELPERS
 *********************************************************************************************************************/
static Crypto_HsmConfigType               g_config;
static Crypto_JobPrimitiveInfoType        g_info;
static Crypto_JobPrimitiveInputOutputType g_io;
static Crypto_JobType                     g_job;

static const uint8 g_aesKey[16] = {
    0x00U, 0x01U, 0x02U, 0x03U, 0x04U, 0x05U, 0x06U, 0x07U,
    0x08U, 0x09U, 0x0AU, 0x0BU, 0x0CU, 0x0DU, 0x0EU, 0x0FU
};

static void prepare_job(uint32 service, uint32 keyId)
{
    (void)memset(&g_info, 0, sizeof(g_info));
    (void)memset(&g_io, 0, sizeof(g_io));
    (void)memset(&g_job, 0, sizeof(g_job));
    g_info.service = service;
    g_job.jobPrimitiveInfo = &g_info;
    g_job.jobPrimitiveInputOutput = &g_io;
    g_job.cryptoKeyId = keyId;
}

static void compute_hmac(const uint8* key, uint32 keyLength,
                         const uint8* data, uint32 dataLength, uint8* mac)
{
    const mbedtls_md_info_t* mdInfo = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);

    TEST_ASSERT_NOT_NULL(mdInfo);
    TEST_ASSERT_EQUAL_INT(0, mbedtls_md_hmac(mdInfo, key, (size_t)keyLength, data,
                                             (size_t)dataLength, mac));
}

static Crypto_Hsm_KeyHandleType import_aes_key(void)
{
    Crypto_Hsm_KeyHandleType handle = CRYPTO_HSM_KEY_HANDLE_INVALID;

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_KeyImport(g_aesKey, (uint32)sizeof(g_aesKey),
                                                       &handle));
    TEST_ASSERT_NOT_EQUAL(CRYPTO_HSM_KEY_HANDLE_INVALID, handle);
    return handle;
}

void setUp(void)
{
    (void)memset(&g_config, 0, sizeof(g_config));
    Crypto_Hsm_DeInit();
    Hsm_BackendPtr = NULL_PTR;
    g_det_count = 0U;
}

void tearDown(void)
{
    Crypto_Hsm_DeInit();
}

/**********************************************************************************************************************
 * FAIL-CLOSED (no backend installed)
 *********************************************************************************************************************/
static void test_no_backend_is_fail_closed(void)
{
    Crypto_Hsm_KeyHandleType handle = CRYPTO_HSM_KEY_HANDLE_INVALID;
    Crypto_VerifyResultType  verifyResult = CRYPTO_VERIFICATION_PASSED;

    TEST_ASSERT_FALSE(Crypto_Hsm_IsAvailable());
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_Init(&g_config));
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_KeyImport(g_aesKey, 16U, &handle));
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_HSM_KEY_HANDLE_INVALID, handle);
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_SecureBootVerify(1U, g_aesKey, 16U,
                                                                  g_aesKey, 16U, &verifyResult));
    TEST_ASSERT_EQUAL_INT(CRYPTO_VERIFICATION_FAILED, (int)verifyResult);
    TEST_ASSERT_TRUE(g_det_count > 0U);
}

/**********************************************************************************************************************
 * SUCCESS PATH: AES-GCM round trip + HMAC accept
 *********************************************************************************************************************/
static void test_aes_gcm_roundtrip(void)
{
    static const uint8 message[16] = {
        0x00U, 0x11U, 0x22U, 0x33U, 0x44U, 0x55U, 0x66U, 0x77U,
        0x88U, 0x99U, 0xAAU, 0xBBU, 0xCCU, 0xDDU, 0xEEU, 0xFFU
    };
    uint8 iv[12] = {0};
    uint8 cipher[16];
    uint8 tag[CRYPTO_HSM_GCM_TAG_LEN];
    uint8 decrypted[16];
    uint8 sealed[16 + CRYPTO_HSM_GCM_TAG_LEN];
    Crypto_Hsm_KeyHandleType handle;

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_InstallBackend(Crypto_Hsm_GetMbedTLSBackend()));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_Init(&g_config));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_SelfTest());

    handle = import_aes_key();
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_BindKeyHandle(0U, handle));

    /* Encrypt */
    prepare_job(CRYPTO_SERVICE_ENCRYPT, 0U);
    g_io.input8Ptr = message;
    g_io.inputLength = (uint32)sizeof(message);
    g_io.tertiaryInputPtr = (uint32*)iv;
    g_io.tertiaryInputLength = (uint32)sizeof(iv);
    g_io.output8Ptr = cipher;
    g_io.secondaryOutputPtr = (uint32*)tag;
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_ProcessJob(&g_job));
    TEST_ASSERT_NOT_EQUAL(message[0], cipher[0]);

    /* Decrypt (tag appended to the ciphertext, as in the Crypto Driver) */
    (void)memcpy(sealed, cipher, sizeof(cipher));
    (void)memcpy(&sealed[sizeof(cipher)], tag, sizeof(tag));

    prepare_job(CRYPTO_SERVICE_DECRYPT, 0U);
    g_io.input8Ptr = sealed;
    g_io.inputLength = (uint32)sizeof(cipher);
    g_io.tertiaryInputPtr = (uint32*)iv;
    g_io.tertiaryInputLength = (uint32)sizeof(iv);
    g_io.output8Ptr = decrypted;
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_ProcessJob(&g_job));
    TEST_ASSERT_EQUAL_MEMORY(message, decrypted, sizeof(message));

    /* Valid MAC is accepted through the job interface */
    prepare_job(CRYPTO_SERVICE_MACVERIFY, 0U);
    {
        uint8 mac[CRYPTO_HSM_MAC_LEN];
        Crypto_VerifyResultType verifyResult = CRYPTO_VERIFICATION_FAILED;

        compute_hmac(g_aesKey, (uint32)sizeof(g_aesKey), message, (uint32)sizeof(message), mac);
        g_io.input8Ptr = message;
        g_io.inputLength = (uint32)sizeof(message);
        g_io.secondaryInputPtr = (uint32*)mac;
        g_io.secondaryInputLength = CRYPTO_HSM_MAC_LEN;
        g_io.verifyPtr = &verifyResult;
        TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_ProcessJob(&g_job));
        TEST_ASSERT_EQUAL_INT(CRYPTO_VERIFICATION_PASSED, (int)verifyResult);
    }
}

/**********************************************************************************************************************
 * TAMPER PATH: modified ciphertext / MAC must be rejected
 *********************************************************************************************************************/
static void test_tampered_ciphertext_rejected(void)
{
    static const uint8 message[16] = {0x5AU};
    uint8 iv[12] = {0};
    uint8 cipher[16];
    uint8 tag[CRYPTO_HSM_GCM_TAG_LEN];
    uint8 sealed[16 + CRYPTO_HSM_GCM_TAG_LEN];
    uint8 decrypted[16];
    Crypto_Hsm_KeyHandleType handle;

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_InstallBackend(Crypto_Hsm_GetMbedTLSBackend()));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_Init(&g_config));
    handle = import_aes_key();
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_BindKeyHandle(0U, handle));

    prepare_job(CRYPTO_SERVICE_ENCRYPT, 0U);
    g_io.input8Ptr = message;
    g_io.inputLength = (uint32)sizeof(message);
    g_io.tertiaryInputPtr = (uint32*)iv;
    g_io.tertiaryInputLength = (uint32)sizeof(iv);
    g_io.output8Ptr = cipher;
    g_io.secondaryOutputPtr = (uint32*)tag;
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_ProcessJob(&g_job));

    (void)memcpy(sealed, cipher, sizeof(cipher));
    (void)memcpy(&sealed[sizeof(cipher)], tag, sizeof(tag));

    /* Flip one ciphertext bit: the GCM tag check must fail */
    sealed[0] = (uint8)(sealed[0] ^ 0x01U);

    prepare_job(CRYPTO_SERVICE_DECRYPT, 0U);
    g_io.input8Ptr = sealed;
    g_io.inputLength = (uint32)sizeof(cipher);
    g_io.tertiaryInputPtr = (uint32*)iv;
    g_io.tertiaryInputLength = (uint32)sizeof(iv);
    g_io.output8Ptr = decrypted;
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_ProcessJob(&g_job));
}

static void test_tampered_mac_rejected(void)
{
    static const uint8 message[8] = {1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U};
    uint8 mac[CRYPTO_HSM_MAC_LEN];
    Crypto_VerifyResultType verifyResult = CRYPTO_VERIFICATION_FAILED;
    Crypto_Hsm_KeyHandleType handle;

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_InstallBackend(Crypto_Hsm_GetMbedTLSBackend()));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_Init(&g_config));
    handle = import_aes_key();

    compute_hmac(g_aesKey, (uint32)sizeof(g_aesKey), message, (uint32)sizeof(message), mac);

    /* Secure boot accepts the genuine MAC */
    TEST_ASSERT_EQUAL_UINT8(E_OK,
        Crypto_Hsm_SecureBootVerify(handle, message, (uint32)sizeof(message), mac,
                                    CRYPTO_HSM_MAC_LEN, &verifyResult));
    TEST_ASSERT_EQUAL_INT(CRYPTO_VERIFICATION_PASSED, (int)verifyResult);

    /* Any MAC modification must be rejected and leave the result FAILED */
    mac[0] = (uint8)(mac[0] ^ 0xFFU);
    verifyResult = CRYPTO_VERIFICATION_PASSED;
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK,
        Crypto_Hsm_SecureBootVerify(handle, message, (uint32)sizeof(message), mac,
                                    CRYPTO_HSM_MAC_LEN, &verifyResult));
    TEST_ASSERT_EQUAL_INT(CRYPTO_VERIFICATION_FAILED, (int)verifyResult);

    /* Truncated MAC length is rejected as well */
    mac[0] = (uint8)(mac[0] ^ 0xFFU);
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK,
        Crypto_Hsm_SecureBootVerify(handle, message, (uint32)sizeof(message), mac,
                                    CRYPTO_HSM_MAC_LEN - 1U, &verifyResult));
    TEST_ASSERT_EQUAL_INT(CRYPTO_VERIFICATION_FAILED, (int)verifyResult);
}

/**********************************************************************************************************************
 * KEY OWNERSHIP: released handles cannot be used again
 *********************************************************************************************************************/
static void test_released_key_is_unusable(void)
{
    uint8 output[16];
    uint8 iv[12] = {0};
    uint8 tag[CRYPTO_HSM_GCM_TAG_LEN];
    static const uint8 message[16] = {0};
    Crypto_Hsm_KeyHandleType handle;

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_InstallBackend(Crypto_Hsm_GetMbedTLSBackend()));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_Init(&g_config));
    handle = import_aes_key();

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_KeyRelease(handle));
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_KeyRelease(handle));

    prepare_job(CRYPTO_SERVICE_ENCRYPT, 0U);
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_BindKeyHandle(0U, handle));
    g_io.input8Ptr = message;
    g_io.inputLength = (uint32)sizeof(message);
    g_io.tertiaryInputPtr = (uint32*)iv;
    g_io.tertiaryInputLength = (uint32)sizeof(iv);
    g_io.output8Ptr = output;
    g_io.secondaryOutputPtr = (uint32*)tag;
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_ProcessJob(&g_job));
}

/**********************************************************************************************************************
 * RANDOM: two draws differ and are not constant
 *********************************************************************************************************************/
static void test_random_is_not_constant(void)
{
    uint8 first[32];
    uint8 second[32];
    uint32 index;
    uint32 differences = 0U;

    (void)memset(first, 0, sizeof(first));
    (void)memset(second, 0, sizeof(second));

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_InstallBackend(Crypto_Hsm_GetMbedTLSBackend()));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_Init(&g_config));

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_GenerateRandom(first, (uint32)sizeof(first)));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_GenerateRandom(second, (uint32)sizeof(second)));

    for (index = 0U; index < (uint32)sizeof(first); index++)
    {
        if (first[index] != second[index])
        {
            differences++;
        }
    }
    TEST_ASSERT_TRUE(differences > 0U);
}

/**********************************************************************************************************************
 * KEY DERIVATION: KDF runs inside the backend, result is a new slot
 *********************************************************************************************************************/
static void test_derive_sp800_108_matches_known_vector(void)
{
    /* Same vector as KeyM unit test (Python hashlib/hmac cross-check):
     * KI=0123..ef, label="SP800-108-test", context="counter-mode", L=256bit */
    static const uint8 ki[16] = {0x01U, 0x23U, 0x45U, 0x67U, 0x89U, 0xABU, 0xCDU, 0xEFU,
                                 0x01U, 0x23U, 0x45U, 0x67U, 0x89U, 0xABU, 0xCDU, 0xEFU};
    static const uint8 label[] = "SP800-108-test";
    static const uint8 context[] = "counter-mode";
    static const uint8 expected[32] = {
        0xCFU, 0xE0U, 0x12U, 0xFFU, 0xBEU, 0x94U, 0x44U, 0x3BU,
        0x8CU, 0x81U, 0xEAU, 0x2CU, 0xA7U, 0x77U, 0x1EU, 0xA9U,
        0x8CU, 0xE6U, 0x3EU, 0xB8U, 0x23U, 0x6AU, 0xEEU, 0xC8U,
        0x50U, 0xECU, 0x19U, 0x9DU, 0x15U, 0x6CU, 0x81U, 0x40U
    };
    Crypto_Hsm_KeyDeriveParamsType params;
    Crypto_Hsm_KeyHandleType parent = CRYPTO_HSM_KEY_HANDLE_INVALID;
    Crypto_Hsm_KeyHandleType derived = CRYPTO_HSM_KEY_HANDLE_INVALID;
    Hsm_KeySlotType* derivedSlot;

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_InstallBackend(Crypto_Hsm_GetMbedTLSBackend()));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_Init(&g_config));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_KeyImport(ki, (uint32)sizeof(ki), &parent));

    (void)memset(&params, 0, sizeof(params));
    params.kdf = CRYPTO_HSM_KDF_SP800_108_COUNTER;
    params.Label = label;
    params.LabelLength = (uint32)(sizeof(label) - 1U);
    params.Context = context;
    params.ContextLength = (uint32)(sizeof(context) - 1U);
    params.OutputLength = (uint32)sizeof(expected);

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_KeyDerive(parent, &params, &derived));
    TEST_ASSERT_TRUE(derived != parent);

    /* 派生材料是后端新条目, 内容与已知向量一致; 父密钥未被改动 */
    derivedSlot = Hsm_GetSlot(derived);
    TEST_ASSERT_NOT_NULL(derivedSlot);
    TEST_ASSERT_EQUAL_UINT32((uint32)sizeof(expected), derivedSlot->length);
    TEST_ASSERT_EQUAL_MEMORY(expected, derivedSlot->material, sizeof(expected));
    TEST_ASSERT_EQUAL_MEMORY(ki, Hsm_KeySlots[parent - 1U].material, sizeof(ki));

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_KeyRelease(derived));
}

static void test_derive_hkdf_matches_rfc5869_tc1(void)
{
    /* RFC 5869 Appendix A.1 test case 1 */
    uint8 ikm[22];
    uint8 salt[13];
    uint8 info[10];
    static const uint8 expected[42] = {
        0x3CU, 0xB2U, 0x5FU, 0x25U, 0xFAU, 0xACU, 0xD5U, 0x7AU,
        0x90U, 0x43U, 0x4FU, 0x64U, 0xD0U, 0x36U, 0x2FU, 0x2AU,
        0x2DU, 0x2DU, 0x0AU, 0x90U, 0xCFU, 0x1AU, 0x5AU, 0x4CU,
        0x5DU, 0xB0U, 0x2DU, 0x56U, 0xECU, 0xC4U, 0xC5U, 0xBFU,
        0x34U, 0x00U, 0x72U, 0x08U, 0xD5U, 0xB8U, 0x87U, 0x18U,
        0x58U, 0x65U
    };
    Crypto_Hsm_KeyDeriveParamsType params;
    Crypto_Hsm_KeyHandleType parent = CRYPTO_HSM_KEY_HANDLE_INVALID;
    Crypto_Hsm_KeyHandleType derived = CRYPTO_HSM_KEY_HANDLE_INVALID;
    Hsm_KeySlotType* derivedSlot;
    uint32 index;

    (void)memset(ikm, 0x0B, sizeof(ikm));
    for (index = 0U; index < (uint32)sizeof(salt); index++)
    {
        salt[index] = (uint8)index;
    }
    for (index = 0U; index < (uint32)sizeof(info); index++)
    {
        info[index] = (uint8)(0xF0U + index);
    }

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_InstallBackend(Crypto_Hsm_GetMbedTLSBackend()));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_Init(&g_config));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_KeyImport(ikm, (uint32)sizeof(ikm), &parent));

    (void)memset(&params, 0, sizeof(params));
    params.kdf = CRYPTO_HSM_KDF_HKDF_SHA256;
    params.Label = info;                     /* HKDF: info */
    params.LabelLength = (uint32)sizeof(info);
    params.Context = salt;                   /* HKDF: salt */
    params.ContextLength = (uint32)sizeof(salt);
    params.OutputLength = (uint32)sizeof(expected);

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_KeyDerive(parent, &params, &derived));

    derivedSlot = Hsm_GetSlot(derived);
    TEST_ASSERT_NOT_NULL(derivedSlot);
    TEST_ASSERT_EQUAL_UINT32((uint32)sizeof(expected), derivedSlot->length);
    TEST_ASSERT_EQUAL_MEMORY(expected, derivedSlot->material, sizeof(expected));

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_KeyRelease(derived));
}

/**********************************************************************************************************************
 * MAIN
 *********************************************************************************************************************/
int main(void)
{
    UnityBegin();

    RUN_TEST(test_no_backend_is_fail_closed);
    RUN_TEST(test_aes_gcm_roundtrip);
    RUN_TEST(test_tampered_ciphertext_rejected);
    RUN_TEST(test_tampered_mac_rejected);
    RUN_TEST(test_released_key_is_unusable);
    RUN_TEST(test_random_is_not_constant);
    RUN_TEST(test_derive_sp800_108_matches_known_vector);
    RUN_TEST(test_derive_hkdf_matches_rfc5869_tc1);

    return UnityEnd();
}

/**********************************************************************************************************************
 * END OF FILE
 **********************************************************************************************************************/
