/**********************************************************************************************************************
 * @file       test_crypto_hsm.c
 * @brief      Host unit tests for the HSM trust-root front end (Crypto_Hsm.c)
 * @author     YuleTech AutoSAR Team
 * @date       2026-12-24
 * @copyright  Shanghai Yule Electronics Technology Co., Ltd.
 *
 * @description
 *      White-box host tests.  The production source is included directly so
 *      that the internal helpers (handle table, dispatch, DET macro) can be
 *      exercised.  A programmable fake backend drives the state machine:
 *
 *        - no backend installed  -> every service fails closed with DET
 *        - backend Init failure  -> state ERROR, service refused
 *        - backend success       -> job dispatch / key lifecycle / secure boot
 *********************************************************************************************************************/

#include "../src/Crypto_Hsm.c"

#include <string.h>

#include "unity.h"

/**********************************************************************************************************************
 * DET CAPTURE (replaces tests/mock/stubs/Det_stub.c for this target)
 *********************************************************************************************************************/
static uint32 g_det_count = 0U;
static uint8  g_det_last_error = 0U;

Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId)
{
    (void)ModuleId;
    (void)InstanceId;
    (void)ApiId;
    g_det_count++;
    g_det_last_error = ErrorId;
    return E_OK;
}

/**********************************************************************************************************************
 * FAKE BACKEND
 *********************************************************************************************************************/
static uint32         g_backend_init_calls = 0U;
static uint32         g_backend_deinit_calls = 0U;
static uint32         g_backend_encrypt_calls = 0U;
static uint32         g_backend_decrypt_calls = 0U;
static Std_ReturnType g_backend_init_result = E_OK;
static Std_ReturnType g_backend_load_result = E_OK;
static Std_ReturnType g_backend_mac_result = E_OK;
static Std_ReturnType g_backend_derive_result = E_OK;
static uint32         g_backend_derive_calls = 0U;

static Std_ReturnType Fake_Init(void)
{
    g_backend_init_calls++;
    return g_backend_init_result;
}

static void Fake_DeInit(void)
{
    g_backend_deinit_calls++;
}

static Std_ReturnType Fake_LoadKey(Crypto_KeyIdType keyId, Crypto_Hsm_KeyHandleType* handle)
{
    if (g_backend_load_result != E_OK)
    {
        return E_NOT_OK;
    }
    *handle = keyId + 1U;
    return E_OK;
}

static Std_ReturnType Fake_KeyImport(const uint8* keyMaterial, uint32 keyLength,
                                     Crypto_Hsm_KeyHandleType* handle)
{
    if ((keyMaterial == NULL_PTR) || (keyLength == 0U))
    {
        return E_NOT_OK;
    }
    *handle = 7U;
    return E_OK;
}

static Std_ReturnType Fake_KeyRelease(Crypto_Hsm_KeyHandleType handle)
{
    return (handle == CRYPTO_HSM_KEY_HANDLE_INVALID) ? E_NOT_OK : E_OK;
}

static Std_ReturnType Fake_KeyDerive(Crypto_Hsm_KeyHandleType parent,
                                     const Crypto_Hsm_KeyDeriveParamsType* params,
                                     Crypto_Hsm_KeyHandleType* derivedHandle)
{
    if ((parent == CRYPTO_HSM_KEY_HANDLE_INVALID) || (params == NULL_PTR) ||
        (derivedHandle == NULL_PTR))
    {
        return E_NOT_OK;
    }
    g_backend_derive_calls++;
    if (g_backend_derive_result != E_OK)
    {
        return E_NOT_OK;
    }
    *derivedHandle = parent + 1U;
    return E_OK;
}

static Std_ReturnType Fake_AesGcmEncrypt(Crypto_Hsm_KeyHandleType handle,
                                         const uint8* iv, uint32 ivLength,
                                         const uint8* aad, uint32 aadLength,
                                         const uint8* plain, uint32 plainLength,
                                         uint8* cipher, uint8* tag)
{
    uint32 index;

    g_backend_encrypt_calls++;
    if ((handle == CRYPTO_HSM_KEY_HANDLE_INVALID) || (ivLength == 0U))
    {
        return E_NOT_OK;
    }
    for (index = 0U; index < plainLength; index++)
    {
        cipher[index] = plain[index];
    }
    for (index = 0U; index < CRYPTO_HSM_GCM_TAG_LEN; index++)
    {
        tag[index] = (uint8)(aadLength + index);
    }
    return E_OK;
}

static Std_ReturnType Fake_AesGcmDecrypt(Crypto_Hsm_KeyHandleType handle,
                                         const uint8* iv, uint32 ivLength,
                                         const uint8* aad, uint32 aadLength,
                                         const uint8* cipher, uint32 cipherLength,
                                         const uint8* tag, uint8* plain)
{
    uint32 index;

    (void)aad;
    (void)aadLength;
    g_backend_decrypt_calls++;
    if ((handle == CRYPTO_HSM_KEY_HANDLE_INVALID) || (ivLength == 0U) || (tag == NULL_PTR))
    {
        return E_NOT_OK;
    }
    for (index = 0U; index < cipherLength; index++)
    {
        plain[index] = cipher[index];
    }
    return E_OK;
}

static Std_ReturnType Fake_MacVerify(Crypto_Hsm_KeyHandleType handle,
                                     const uint8* data, uint32 dataLength,
                                     const uint8* mac, uint32 macLength)
{
    (void)handle;
    (void)data;
    (void)dataLength;
    (void)mac;
    (void)macLength;
    return g_backend_mac_result;
}

static Std_ReturnType Fake_Random(uint8* output, uint32 length)
{
    uint32 index;

    for (index = 0U; index < length; index++)
    {
        output[index] = 0xA5U;
    }
    return E_OK;
}

static Std_ReturnType Fake_SelfTest(void)
{
    return E_OK;
}

static const Crypto_Hsm_BackendType FakeBackend =
{
    "fake",
    Fake_Init,
    Fake_DeInit,
    Fake_LoadKey,
    Fake_KeyImport,
    Fake_KeyRelease,
    Fake_KeyDerive,
    Fake_AesGcmEncrypt,
    Fake_AesGcmDecrypt,
    Fake_MacVerify,
    Fake_Random,
    Fake_SelfTest
};

/* Backend with one operation missing: install must reject it */
static const Crypto_Hsm_BackendType IncompleteBackend =
{
    "incomplete",
    Fake_Init,
    Fake_DeInit,
    NULL_PTR, /* LoadKey missing */
    Fake_KeyImport,
    Fake_KeyRelease,
    Fake_KeyDerive,
    Fake_AesGcmEncrypt,
    Fake_AesGcmDecrypt,
    Fake_MacVerify,
    Fake_Random,
    Fake_SelfTest
};

/**********************************************************************************************************************
 * HELPERS
 *********************************************************************************************************************/
static Crypto_HsmConfigType   g_config;
static Crypto_JobPrimitiveInfoType g_info;
static Crypto_JobPrimitiveInputOutputType g_io;
static Crypto_JobType         g_job;

static void reset_module(void)
{
    Crypto_Hsm_DeInit();
    Hsm_BackendPtr = NULL_PTR;
    g_backend_init_calls = 0U;
    g_backend_deinit_calls = 0U;
    g_backend_encrypt_calls = 0U;
    g_backend_decrypt_calls = 0U;
    g_backend_init_result = E_OK;
    g_backend_load_result = E_OK;
    g_backend_mac_result = E_OK;
    g_det_count = 0U;
    g_det_last_error = 0U;
}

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

void setUp(void)
{
    (void)memset(&g_config, 0, sizeof(g_config));
    reset_module();
}

void tearDown(void)
{
    reset_module();
}

/**********************************************************************************************************************
 * BACKEND INSTALLATION / INIT
 *********************************************************************************************************************/
static void test_install_backend(void)
{
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_InstallBackend(NULL_PTR));
    TEST_ASSERT_EQUAL_UINT32(1U, g_det_count);
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_PARAM_POINTER, g_det_last_error);

    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_InstallBackend(&IncompleteBackend));
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_PARAM_HANDLE, g_det_last_error);
    TEST_ASSERT_NULL(Crypto_Hsm_GetBackend());

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_InstallBackend(&FakeBackend));
    TEST_ASSERT_EQUAL_PTR(&FakeBackend, Crypto_Hsm_GetBackend());

    /* A second install while initialised is rejected */
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_Init(&g_config));
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_InstallBackend(&FakeBackend));
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_PARAM_STATE, g_det_last_error);
}

static void test_init_without_backend_fails_closed(void)
{
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_Init(&g_config));
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_UNINIT, g_det_last_error);
    TEST_ASSERT_FALSE(Crypto_Hsm_IsAvailable());
    TEST_ASSERT_EQUAL_INT(CRYPTO_HSM_UNINIT, (int)Crypto_Hsm_GetState());
    TEST_ASSERT_EQUAL_UINT32(0U, g_backend_init_calls);
}

static void test_init_state_machine(void)
{
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_InstallBackend(&FakeBackend));

    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_Init(NULL_PTR));
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_PARAM_POINTER, g_det_last_error);

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_Init(&g_config));
    TEST_ASSERT_EQUAL_UINT32(1U, g_backend_init_calls);
    TEST_ASSERT_EQUAL_INT(CRYPTO_HSM_IDLE, (int)Crypto_Hsm_GetState());
    TEST_ASSERT_TRUE(Crypto_Hsm_IsAvailable());

    /* Re-initialisation de-initialises the previous instance first */
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_Init(&g_config));
    TEST_ASSERT_EQUAL_UINT32(1U, g_backend_deinit_calls);

    Crypto_Hsm_DeInit();
    TEST_ASSERT_EQUAL_UINT32(2U, g_backend_deinit_calls);
    TEST_ASSERT_EQUAL_INT(CRYPTO_HSM_UNINIT, (int)Crypto_Hsm_GetState());
}

static void test_init_backend_failure(void)
{
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_InstallBackend(&FakeBackend));
    g_backend_init_result = E_NOT_OK;

    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_Init(&g_config));
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_PARAM_STATE, g_det_last_error);
    TEST_ASSERT_EQUAL_INT(CRYPTO_HSM_ERROR, (int)Crypto_Hsm_GetState());
    TEST_ASSERT_FALSE(Crypto_Hsm_IsAvailable());
}

/**********************************************************************************************************************
 * KEY LIFECYCLE
 *********************************************************************************************************************/
static void test_key_lifecycle(void)
{
    Crypto_Hsm_KeyHandleType handle = CRYPTO_HSM_KEY_HANDLE_INVALID;
    static const uint8 key[16] = {0};

    /* Uninitialised module refuses key handling */
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_KeyImport(key, 16U, &handle));
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_UNINIT, g_det_last_error);

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_InstallBackend(&FakeBackend));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_Init(&g_config));

    /* Import -> opaque handle, no plaintext pointer returned */
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_KeyImport(key, 16U, &handle));
    TEST_ASSERT_EQUAL_UINT32(7U, handle);

    /* Invalid import arguments */
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_KeyImport(NULL_PTR, 16U, &handle));
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_KeyImport(key, 0U, &handle));
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_KeyImport(key, CRYPTO_HSM_MAX_KEY_MATERIAL + 1U,
                                                           &handle));

    /* LoadKey binds keyId -> handle, UnloadKey releases it */
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_LoadKey(2U));
    TEST_ASSERT_EQUAL_UINT32(3U, Hsm_FindHandle(2U));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_UnloadKey(2U));
    TEST_ASSERT_EQUAL_UINT32(CRYPTO_HSM_KEY_HANDLE_INVALID, Hsm_FindHandle(2U));

    /* Out of range key id and unknown handle are refused */
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_LoadKey(CRYPTO_HSM_MAX_KEY_SLOTS));
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_PARAM_HANDLE, g_det_last_error);
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_UnloadKey(5U));

    /* Backend without key store -> LoadKey fails (software fallback path) */
    g_backend_load_result = E_NOT_OK;
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_LoadKey(1U));

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_KeyRelease(handle));
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_KeyRelease(CRYPTO_HSM_KEY_HANDLE_INVALID));
}

/**********************************************************************************************************************
 * JOB DISPATCH
 *********************************************************************************************************************/
static void test_process_job_dispatch(void)
{
    uint8 plain[4 + CRYPTO_HSM_GCM_TAG_LEN];
    uint8 cipher[4];
    uint8 tag[CRYPTO_HSM_GCM_TAG_LEN];
    uint8 aad[2];
    uint8 iv[12];
    uint32 outLength = 8U;
    uint8 randomBuffer[8];

    (void)memset(plain, 0x11, sizeof(plain));
    (void)memset(cipher, 0, sizeof(cipher));
    (void)memset(tag, 0, sizeof(tag));
    (void)memset(aad, 0, sizeof(aad));
    (void)memset(iv, 0, sizeof(iv));
    (void)memset(randomBuffer, 0, sizeof(randomBuffer));

    /* Uninitialised -> DET + E_NOT_OK */
    prepare_job(CRYPTO_SERVICE_ENCRYPT, 0U);
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_ProcessJob(&g_job));
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_UNINIT, g_det_last_error);

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_InstallBackend(&FakeBackend));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_Init(&g_config));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_LoadKey(0U));

    /* NULL guards */
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_ProcessJob(NULL_PTR));
    g_job.jobPrimitiveInfo = NULL_PTR;
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_ProcessJob(&g_job));
    g_job.jobPrimitiveInfo = &g_info;
    g_job.jobPrimitiveInputOutput = NULL_PTR;
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_ProcessJob(&g_job));

    /* ENCRYPT */
    prepare_job(CRYPTO_SERVICE_ENCRYPT, 0U);
    g_io.input8Ptr = plain;
    g_io.inputLength = 4U;
    g_io.secondaryInputPtr = (uint32*)aad;
    g_io.secondaryInputLength = (uint32)sizeof(aad);
    g_io.tertiaryInputPtr = (uint32*)iv;
    g_io.tertiaryInputLength = (uint32)sizeof(iv);
    g_io.output8Ptr = cipher;
    g_io.secondaryOutputPtr = (uint32*)tag;
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_ProcessJob(&g_job));
    TEST_ASSERT_EQUAL_UINT32(1U, g_backend_encrypt_calls);
    TEST_ASSERT_EQUAL_INT(CRYPTO_HSM_IDLE, (int)Crypto_Hsm_GetState());

    /* Missing tag buffer is refused */
    g_io.secondaryOutputPtr = NULL_PTR;
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_ProcessJob(&g_job));
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_PARAM_POINTER, g_det_last_error);
    g_io.secondaryOutputPtr = (uint32*)tag;

    /* Unknown key id -> handle lookup failure */
    g_job.cryptoKeyId = 6U;
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_ProcessJob(&g_job));
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_PARAM_HANDLE, g_det_last_error);
    g_job.cryptoKeyId = 0U;

    /* DECRYPT (tag is appended to the input buffer) */
    prepare_job(CRYPTO_SERVICE_DECRYPT, 0U);
    g_io.input8Ptr = plain;
    g_io.inputLength = 4U;
    g_io.secondaryInputPtr = (uint32*)aad;
    g_io.secondaryInputLength = (uint32)sizeof(aad);
    g_io.tertiaryInputPtr = (uint32*)iv;
    g_io.tertiaryInputLength = (uint32)sizeof(iv);
    g_io.output8Ptr = cipher;
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_ProcessJob(&g_job));
    TEST_ASSERT_EQUAL_UINT32(1U, g_backend_decrypt_calls);

    /* MACVERIFY -> PASSED / FAILED */
    prepare_job(CRYPTO_SERVICE_MACVERIFY, 0U);
    {
        Crypto_VerifyResultType verifyResult = CRYPTO_VERIFICATION_FAILED;

        g_io.input8Ptr = plain;
        g_io.inputLength = 4U;
        g_io.secondaryInputPtr = (uint32*)tag;
        g_io.secondaryInputLength = CRYPTO_HSM_MAC_LEN;
        g_io.verifyPtr = &verifyResult;
        TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_ProcessJob(&g_job));
        TEST_ASSERT_EQUAL_INT(CRYPTO_VERIFICATION_PASSED, (int)verifyResult);

        g_backend_mac_result = E_NOT_OK;
        verifyResult = CRYPTO_VERIFICATION_PASSED;
        TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_ProcessJob(&g_job));
        TEST_ASSERT_EQUAL_INT(CRYPTO_VERIFICATION_FAILED, (int)verifyResult);
        g_backend_mac_result = E_OK;

        g_io.verifyPtr = NULL_PTR;
        TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_ProcessJob(&g_job));
    }

    /* RANDOMGENERATE */
    prepare_job(CRYPTO_SERVICE_RANDOMGENERATE, 0U);
    g_io.output8Ptr = randomBuffer;
    g_io.outputLengthPtr = &outLength;
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_ProcessJob(&g_job));
    TEST_ASSERT_EQUAL_UINT8(0xA5U, randomBuffer[0]);

    g_io.outputLengthPtr = NULL_PTR;
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_ProcessJob(&g_job));

    /* Unsupported trust-root primitive -> DET NOT_SUPPORTED */
    prepare_job(CRYPTO_SERVICE_HASH, 0U);
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_ProcessJob(&g_job));
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_NOT_SUPPORTED, g_det_last_error);
    TEST_ASSERT_EQUAL_INT(CRYPTO_HSM_IDLE, (int)Crypto_Hsm_GetState());
}

/**********************************************************************************************************************
 * SECURE BOOT / RANDOM / SELF TEST
 *********************************************************************************************************************/
static void test_secure_boot_verify(void)
{
    uint8 hash[32];
    uint8 signature[CRYPTO_HSM_MAC_LEN];
    Crypto_VerifyResultType verifyResult = CRYPTO_VERIFICATION_PASSED;

    (void)memset(hash, 0x5A, sizeof(hash));
    (void)memset(signature, 0x3C, sizeof(signature));

    /* Uninitialised -> E_NOT_OK and the result becomes FAILED (fail-closed) */
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK,
        Crypto_Hsm_SecureBootVerify(1U, hash, (uint32)sizeof(hash), signature,
                                    (uint32)sizeof(signature), &verifyResult));
    TEST_ASSERT_EQUAL_INT(CRYPTO_VERIFICATION_FAILED, (int)verifyResult);

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_InstallBackend(&FakeBackend));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_Init(&g_config));

    /* Backend PASS */
    verifyResult = CRYPTO_VERIFICATION_FAILED;
    TEST_ASSERT_EQUAL_UINT8(E_OK,
        Crypto_Hsm_SecureBootVerify(1U, hash, (uint32)sizeof(hash), signature,
                                    (uint32)sizeof(signature), &verifyResult));
    TEST_ASSERT_EQUAL_INT(CRYPTO_VERIFICATION_PASSED, (int)verifyResult);

    /* Tampered signature -> backend rejects, result stays FAILED */
    g_backend_mac_result = E_NOT_OK;
    verifyResult = CRYPTO_VERIFICATION_PASSED;
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK,
        Crypto_Hsm_SecureBootVerify(1U, hash, (uint32)sizeof(hash), signature,
                                    (uint32)sizeof(signature), &verifyResult));
    TEST_ASSERT_EQUAL_INT(CRYPTO_VERIFICATION_FAILED, (int)verifyResult);

    /* Argument guards */
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK,
        Crypto_Hsm_SecureBootVerify(CRYPTO_HSM_KEY_HANDLE_INVALID, hash, (uint32)sizeof(hash),
                                    signature, (uint32)sizeof(signature), &verifyResult));
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_PARAM_POINTER, g_det_last_error);
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK,
        Crypto_Hsm_SecureBootVerify(1U, NULL_PTR, (uint32)sizeof(hash), signature,
                                    (uint32)sizeof(signature), &verifyResult));
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK,
        Crypto_Hsm_SecureBootVerify(1U, hash, (uint32)sizeof(hash), signature,
                                    (uint32)sizeof(signature), NULL_PTR));
}

static void test_random_and_self_test(void)
{
    uint8 buffer[8];
    static const uint8 key[16] = {0};

    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_GenerateRandom(buffer, 8U));
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_SelfTest());

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_InstallBackend(&FakeBackend));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_Init(&g_config));

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_GenerateRandom(buffer, 8U));
    TEST_ASSERT_EQUAL_UINT8(0xA5U, buffer[0]);
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_GenerateRandom(NULL_PTR, 8U));
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_GenerateRandom(buffer, 0U));

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_SelfTest());

    /* DeInit wipes the keyId -> handle table */
    {
        Crypto_Hsm_KeyHandleType importedHandle = CRYPTO_HSM_KEY_HANDLE_INVALID;

        TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_KeyImport(key, 16U, &importedHandle));
    }
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_LoadKey(3U));
    TEST_ASSERT_EQUAL_UINT32(4U, Hsm_FindHandle(3U));
    Crypto_Hsm_DeInit();
    TEST_ASSERT_EQUAL_UINT32(CRYPTO_HSM_KEY_HANDLE_INVALID, Hsm_FindHandle(3U));
}

/**********************************************************************************************************************
 * KEY DERIVATION (T1.3 follow-up: backend KDF primitive)
 *********************************************************************************************************************/
static void test_key_derive(void)
{
    Crypto_Hsm_KeyHandleType derived = CRYPTO_HSM_KEY_HANDLE_INVALID;
    Crypto_Hsm_KeyDeriveParamsType params;
    static const uint8 label[] = "key-derive";
    static const uint8 context[] = "ctx";

    (void)memset(&params, 0, sizeof(params));
    params.kdf = CRYPTO_HSM_KDF_SP800_108_COUNTER;
    params.Label = label;
    params.LabelLength = (uint32)(sizeof(label) - 1U);
    params.Context = context;
    params.ContextLength = (uint32)(sizeof(context) - 1U);
    params.OutputLength = 16U;

    /* Uninitialised module refuses derivation and reports DET */
    Crypto_Hsm_DeInit();
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_KeyDerive(1U, &params, &derived));
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_UNINIT, g_det_last_error);

    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_InstallBackend(&FakeBackend));
    TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_Init(&g_config));

    /* Argument validation is fail-closed */
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_KeyDerive(1U, NULL_PTR, &derived));
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_KeyDerive(1U, &params, NULL_PTR));
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK,
        Crypto_Hsm_KeyDerive(CRYPTO_HSM_KEY_HANDLE_INVALID, &params, &derived));
    params.OutputLength = 0U;
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_KeyDerive(1U, &params, &derived));
    params.OutputLength = CRYPTO_HSM_MAX_KEY_MATERIAL + 1U;
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_KeyDerive(1U, &params, &derived));
    params.OutputLength = 16U;
    params.Label = NULL_PTR;
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_KeyDerive(1U, &params, &derived));
    params.Label = label;
    params.kdf = (Crypto_Hsm_KdfType)0x7FU;   /* unknown KDF */
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_KeyDerive(1U, &params, &derived));
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_NOT_SUPPORTED, g_det_last_error);
    params.kdf = CRYPTO_HSM_KDF_HKDF_SHA256;

    /* Backend refusal (e.g. S32K3 HSM has no KDF) leaves no stale handle */
    g_backend_derive_result = E_NOT_OK;
    derived = 0xDEADBEEFU;
    TEST_ASSERT_EQUAL_UINT8(E_NOT_OK, Crypto_Hsm_KeyDerive(1U, &params, &derived));
    TEST_ASSERT_EQUAL_UINT32(CRYPTO_HSM_KEY_HANDLE_INVALID, derived);
    g_backend_derive_result = E_OK;

    /* Happy path: backend handle is propagated and no plaintext is returned */
    derived = CRYPTO_HSM_KEY_HANDLE_INVALID;
    {
        uint32 callsBefore = g_backend_derive_calls;

        TEST_ASSERT_EQUAL_UINT8(E_OK, Crypto_Hsm_KeyDerive(3U, &params, &derived));
        TEST_ASSERT_EQUAL_UINT32(4U, derived);
        TEST_ASSERT_EQUAL_UINT32(callsBefore + 1U, g_backend_derive_calls);
    }
}

/**********************************************************************************************************************
 * MAIN
 *********************************************************************************************************************/
int main(void)
{
    UnityBegin();

    RUN_TEST(test_install_backend);
    RUN_TEST(test_init_without_backend_fails_closed);
    RUN_TEST(test_init_state_machine);
    RUN_TEST(test_init_backend_failure);
    RUN_TEST(test_key_lifecycle);
    RUN_TEST(test_process_job_dispatch);
    RUN_TEST(test_secure_boot_verify);
    RUN_TEST(test_random_and_self_test);
    RUN_TEST(test_key_derive);

    return UnityEnd();
}

/**********************************************************************************************************************
 * END OF FILE
 **********************************************************************************************************************/
