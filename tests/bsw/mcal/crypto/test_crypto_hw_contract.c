/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Crypto HSM/TRNG hardware-backend contract tests (mock provider)
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "Crypto_S32K312_Hsm.h"
#include "Crypto_HwTrng.h"
#include "Crypto_Hw_Mock.h"

#define CRYPTO_TEST_SLOT        (3U)
#define CRYPTO_TEST_KEY_TYPE    (1U)
#define CRYPTO_TEST_KEY_LEN     (16U)
#define CRYPTO_TEST_BLOCK_LEN   (16U)
#define CRYPTO_TEST_GCM_LEN     (32U)

/* DET recorder: the service layer reports through Det_ReportError, and the
 * shared mock_det.h cannot be combined with Det.h in one translation unit. */
static uint16 Crypto_TestDetModuleId;
static uint8 Crypto_TestDetApiId;
static uint8 Crypto_TestDetErrorId;
static uint32 Crypto_TestDetCallCount;

static void Crypto_TestDetReset(void)
{
    Crypto_TestDetModuleId = 0xFFFFU;
    Crypto_TestDetApiId = 0xFFU;
    Crypto_TestDetErrorId = 0xFFU;
    Crypto_TestDetCallCount = 0U;
}

Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId)
{
    (void)InstanceId;

    Crypto_TestDetModuleId = ModuleId;
    Crypto_TestDetApiId = ApiId;
    Crypto_TestDetErrorId = ErrorId;
    Crypto_TestDetCallCount++;

    return E_OK;
}

static S32K312_HsmConfigType Crypto_TestConfig;

static uint8 Crypto_TestKey[16U] =
{
    0x00U, 0x01U, 0x02U, 0x03U, 0x04U, 0x05U, 0x06U, 0x07U,
    0x08U, 0x09U, 0x0AU, 0x0BU, 0x0CU, 0x0DU, 0x0EU, 0x0FU
};

static uint8 Crypto_TestIv[16U] =
{
    0x10U, 0x11U, 0x12U, 0x13U, 0x14U, 0x15U, 0x16U, 0x17U,
    0x18U, 0x19U, 0x1AU, 0x1BU, 0x1CU, 0x1DU, 0x1EU, 0x1FU
};

static uint8 Crypto_TestPlain[CRYPTO_TEST_GCM_LEN];
static uint8 Crypto_TestCipher[CRYPTO_TEST_GCM_LEN];
static uint8 Crypto_TestTag[S32K312_HSM_AES_GCM_TAG_SIZE];
static uint8 Crypto_TestDigest[S32K312_HSM_SHA256_DIGEST_SIZE];

static void Crypto_TestFillPlain(void)
{
    uint32 i;

    for (i = 0U; i < CRYPTO_TEST_GCM_LEN; i++)
    {
        Crypto_TestPlain[i] = (uint8)(0x80U + i);
        Crypto_TestCipher[i] = 0U;
    }

    for (i = 0U; i < S32K312_HSM_AES_GCM_TAG_SIZE; i++)
    {
        Crypto_TestTag[i] = 0U;
    }

    for (i = 0U; i < S32K312_HSM_SHA256_DIGEST_SIZE; i++)
    {
        Crypto_TestDigest[i] = 0U;
    }
}

static void Crypto_TestConfigAll(void)
{
    Crypto_TestConfig.enableAes = TRUE;
    Crypto_TestConfig.enableEcc = TRUE;
    Crypto_TestConfig.enableSha = TRUE;
    Crypto_TestConfig.enableTrng = TRUE;
    Crypto_TestConfig.enableKeyStore = TRUE;
    Crypto_TestConfig.timeoutUs = S32K312_HSM_TIMEOUT_DEFAULT;
    Crypto_TestConfig.callback = NULL_PTR;
}

/** Initialise the service layer with the mock backend fully capable. */
static void Crypto_TestInitOk(void)
{
    Crypto_TestConfigAll();
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_Init(&Crypto_TestConfig));
    Crypto_TestDetReset();
}

static void Crypto_TestAssertLastDet(uint8 ApiId, uint8 ErrorId)
{
    TEST_ASSERT_TRUE(Crypto_TestDetCallCount > 0U);
    TEST_ASSERT_EQUAL_UINT(CRYPTO_MODULE_ID, Crypto_TestDetModuleId);
    TEST_ASSERT_EQUAL_UINT8(ApiId, Crypto_TestDetApiId);
    TEST_ASSERT_EQUAL_UINT8(ErrorId, Crypto_TestDetErrorId);
}

static void Crypto_TestAssertDet(uint8 ApiId, uint8 ErrorId)
{
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_TestDetCallCount);
    TEST_ASSERT_EQUAL_UINT(CRYPTO_MODULE_ID, Crypto_TestDetModuleId);
    TEST_ASSERT_EQUAL_UINT8(ApiId, Crypto_TestDetApiId);
    TEST_ASSERT_EQUAL_UINT8(ErrorId, Crypto_TestDetErrorId);
}

void setUp(void)
{
    S32K312_Hsm_DeInit();
    Crypto_HwTrng_DeInit();
    Crypto_Hw_MockReset();
    Crypto_TestDetReset();
    Crypto_TestFillPlain();
}

void tearDown(void)
{
}

/*--------------------------------------------------------------------------------------------------
 * Lifecycle
 *------------------------------------------------------------------------------------------------*/

static void test_CryptoInit_NullConfig_ShouldFailWithoutTouchingBackend(void)
{
    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_Init(NULL_PTR));
    TEST_ASSERT_EQUAL_UINT32(0U, Crypto_Hw_MockGetInitCount());
}

static void test_CryptoInit_WithoutAesCapability_ShouldReportNotSupported(void)
{
    S32K312_HsmStatusType status;

    Crypto_Hw_MockSetCapabilities(FALSE, TRUE, TRUE, TRUE, TRUE);

    Crypto_TestConfigAll();
    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_Init(&Crypto_TestConfig));

    Crypto_TestAssertDet(S32K312_HSM_SID_INIT, CRYPTO_E_NOT_SUPPORTED);
    TEST_ASSERT_EQUAL_UINT32(0U, Crypto_Hw_MockGetInitCount());

    /* Nothing may pretend to work once initialization was rejected. */
    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_GetStatus(&status));
}

static void test_CryptoInit_BackendFailure_ShouldStayUninitialised(void)
{
    Crypto_Hw_MockSetInitResult(E_NOT_OK);

    Crypto_TestConfigAll();
    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_Init(&Crypto_TestConfig));

    Crypto_TestAssertDet(S32K312_HSM_SID_INIT, CRYPTO_E_HSM_GENERAL_ERROR);
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetInitCount());
    TEST_ASSERT_EQUAL_UINT32(0U, Crypto_Hw_MockGetAesCount());
}

static void test_CryptoInit_TrngFailure_ShouldRollBackBackend(void)
{
    Crypto_Hw_MockSetRandomInitResult(E_NOT_OK);

    Crypto_TestConfigAll();
    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_Init(&Crypto_TestConfig));

    /* The TRNG module reports its own backend failure first; the HSM layer
     * reports the aborted initialization last. */
    Crypto_TestAssertLastDet(S32K312_HSM_SID_INIT, CRYPTO_E_HSM_GENERAL_ERROR);
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetDeInitCount());
    TEST_ASSERT_FALSE(Crypto_Hw_MockIsInitialized());
}

static void test_CryptoInit_Success_ShouldReportCapabilitiesAndFirmware(void)
{
    S32K312_HsmStatusType status;

    Crypto_TestInitOk();
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetInitCount());
    TEST_ASSERT_TRUE(Crypto_Hw_MockIsInitialized());
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetRandomInitCount());

    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_GetStatus(&status));
    TEST_ASSERT_EQUAL(S32K312_HSM_STATE_READY, status.state);
    TEST_ASSERT_TRUE(status.aesAvailable);
    TEST_ASSERT_TRUE(status.eccAvailable);
    TEST_ASSERT_TRUE(status.shaAvailable);
    TEST_ASSERT_TRUE(status.trngAvailable);
    TEST_ASSERT_TRUE(status.keyStoreAvailable);
    TEST_ASSERT_EQUAL_UINT8(0x01U, status.firmwareVersion[0]);
    TEST_ASSERT_EQUAL_UINT32(0U, Crypto_TestDetCallCount);
}

static void test_CryptoInit_Twice_ShouldFail(void)
{
    Crypto_TestInitOk();

    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_Init(&Crypto_TestConfig));
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetInitCount());
}

static void test_CryptoDeInit_ShouldReleaseBackend(void)
{
    S32K312_HsmStatusType status;

    Crypto_TestInitOk();
    S32K312_Hsm_DeInit();

    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetDeInitCount());
    TEST_ASSERT_FALSE(Crypto_Hw_MockIsInitialized());
    TEST_ASSERT_FALSE(Crypto_Hw_MockIsRandomReady());
    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_GetStatus(&status));
}

/*--------------------------------------------------------------------------------------------------
 * AES
 *------------------------------------------------------------------------------------------------*/

static void test_CryptoAesEcb_RoundTrip_ShouldReachBackend(void)
{
    S32K312_HsmAesContextType context;
    uint8 restored[CRYPTO_TEST_BLOCK_LEN];
    uint32 i;

    Crypto_TestInitOk();
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_AesInit(&context, Crypto_TestKey,
                                                CRYPTO_TEST_KEY_LEN,
                                                S32K312_HSM_AES_MODE_ECB, NULL_PTR));

    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_AesEcbEncrypt(&context, Crypto_TestPlain,
                                                      Crypto_TestCipher, CRYPTO_TEST_BLOCK_LEN));
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetAesCount());
    TEST_ASSERT_EQUAL(CRYPTO_HW_AES_MODE_ECB, Crypto_Hw_MockGetLastAesMode());
    TEST_ASSERT_TRUE(Crypto_Hw_MockGetLastAesEncrypt());

    for (i = 0U; i < CRYPTO_TEST_BLOCK_LEN; i++)
    {
        TEST_ASSERT_TRUE(Crypto_TestCipher[i] != Crypto_TestPlain[i]);
        restored[i] = 0U;
    }

    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_AesEcbDecrypt(&context, Crypto_TestCipher,
                                                      restored, CRYPTO_TEST_BLOCK_LEN));
    TEST_ASSERT_FALSE(Crypto_Hw_MockGetLastAesEncrypt());
    TEST_ASSERT_EQUAL_UINT8_ARRAY(Crypto_TestPlain, restored, CRYPTO_TEST_BLOCK_LEN);
}

static void test_CryptoAesEcb_BlockMisalignedLength_ShouldNotReachBackend(void)
{
    S32K312_HsmAesContextType context;

    Crypto_TestInitOk();
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_AesInit(&context, Crypto_TestKey,
                                                CRYPTO_TEST_KEY_LEN,
                                                S32K312_HSM_AES_MODE_ECB, NULL_PTR));

    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_AesEcbEncrypt(&context, Crypto_TestPlain,
                                                          Crypto_TestCipher,
                                                          (CRYPTO_TEST_BLOCK_LEN - 1U)));
    TEST_ASSERT_EQUAL_UINT32(0U, Crypto_Hw_MockGetAesCount());
}

static void test_CryptoAes_WithoutCapability_ShouldReportNotSupported(void)
{
    S32K312_HsmAesContextType context;

    Crypto_TestInitOk();
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_AesInit(&context, Crypto_TestKey,
                                                CRYPTO_TEST_KEY_LEN,
                                                S32K312_HSM_AES_MODE_ECB, NULL_PTR));

    Crypto_Hw_MockSetCapabilities(FALSE, TRUE, TRUE, TRUE, TRUE);
    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_AesEcbEncrypt(&context, Crypto_TestPlain,
                                                          Crypto_TestCipher,
                                                          CRYPTO_TEST_BLOCK_LEN));

    Crypto_TestAssertDet(S32K312_HSM_SID_AES_ENCRYPT, CRYPTO_E_NOT_SUPPORTED);
    TEST_ASSERT_EQUAL_UINT32(0U, Crypto_Hw_MockGetAesCount());
}

static void test_CryptoAes_BackendFailure_ShouldKeepOperationCount(void)
{
    S32K312_HsmAesContextType context;
    S32K312_HsmStatusType status;

    Crypto_TestInitOk();
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_AesInit(&context, Crypto_TestKey,
                                                CRYPTO_TEST_KEY_LEN,
                                                S32K312_HSM_AES_MODE_ECB, NULL_PTR));

    Crypto_Hw_MockSetAesResult(E_NOT_OK);
    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_AesEcbEncrypt(&context, Crypto_TestPlain,
                                                          Crypto_TestCipher,
                                                          CRYPTO_TEST_BLOCK_LEN));

    Crypto_TestAssertDet(S32K312_HSM_SID_AES_ENCRYPT, CRYPTO_E_HSM_GENERAL_ERROR);

    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_GetStatus(&status));
    TEST_ASSERT_EQUAL_UINT32(0U, status.operationCount);
    TEST_ASSERT_EQUAL(S32K312_HSM_STATE_READY, status.state);
}

static void test_CryptoAesCbc_RequiresCbcContext(void)
{
    S32K312_HsmAesContextType context;

    Crypto_TestInitOk();
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_AesInit(&context, Crypto_TestKey,
                                                CRYPTO_TEST_KEY_LEN,
                                                S32K312_HSM_AES_MODE_ECB, NULL_PTR));
    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_AesCbcEncrypt(&context, Crypto_TestPlain,
                                                          Crypto_TestCipher,
                                                          CRYPTO_TEST_BLOCK_LEN));
    TEST_ASSERT_EQUAL_UINT32(0U, Crypto_Hw_MockGetAesCount());

    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_AesInit(&context, Crypto_TestKey,
                                                CRYPTO_TEST_KEY_LEN,
                                                S32K312_HSM_AES_MODE_CBC, Crypto_TestIv));
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_AesCbcEncrypt(&context, Crypto_TestPlain,
                                                      Crypto_TestCipher,
                                                      CRYPTO_TEST_BLOCK_LEN));
    TEST_ASSERT_EQUAL(CRYPTO_HW_AES_MODE_CBC, Crypto_Hw_MockGetLastAesMode());
}

static void test_CryptoAesGcm_ShouldVerifyTag(void)
{
    S32K312_HsmAesContextType context;
    uint8 restored[CRYPTO_TEST_GCM_LEN];

    Crypto_TestInitOk();
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_AesInit(&context, Crypto_TestKey,
                                                CRYPTO_TEST_KEY_LEN,
                                                S32K312_HSM_AES_MODE_GCM, Crypto_TestIv));

    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_AesGcmEncrypt(&context, Crypto_TestPlain,
                                                      CRYPTO_TEST_GCM_LEN,
                                                      NULL_PTR, 0U, Crypto_TestIv,
                                                      Crypto_TestCipher, Crypto_TestTag));
    TEST_ASSERT_EQUAL(CRYPTO_HW_AES_MODE_GCM, Crypto_Hw_MockGetLastAesMode());
    TEST_ASSERT_TRUE(Crypto_TestTag[0] != 0U || Crypto_TestTag[1] != 0U);

    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_AesGcmDecrypt(&context, Crypto_TestCipher,
                                                      CRYPTO_TEST_GCM_LEN,
                                                      NULL_PTR, 0U, Crypto_TestIv,
                                                      Crypto_TestTag, restored));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(Crypto_TestPlain, restored, CRYPTO_TEST_GCM_LEN);

    /* A modified tag must be rejected by the backend, not accepted. */
    Crypto_TestTag[0] = (uint8)(Crypto_TestTag[0] ^ 0xFFU);
    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_AesGcmDecrypt(&context, Crypto_TestCipher,
                                                          CRYPTO_TEST_GCM_LEN,
                                                          NULL_PTR, 0U, Crypto_TestIv,
                                                          Crypto_TestTag, restored));
}

/*--------------------------------------------------------------------------------------------------
 * ECC
 *------------------------------------------------------------------------------------------------*/

static void test_CryptoEcc_SignAndVerify_ShouldReachBackend(void)
{
    S32K312_HsmEccContextType context;
    uint8 privateKey[S32K312_HSM_ECC_P256_KEY_SIZE];
    uint8 publicKey[S32K312_HSM_ECC_P256_POINT_SIZE];
    uint8 signature[S32K312_HSM_ECC_MAX_SIG_SIZE];
    uint32 signatureLength = 0U;
    Crypto_VerifyResultType verifyResult = CRYPTO_VERIFICATION_NOT_OK;
    uint32 i;

    for (i = 0U; i < S32K312_HSM_ECC_P256_KEY_SIZE; i++)
    {
        privateKey[i] = (uint8)(i + 1U);
    }
    for (i = 0U; i < S32K312_HSM_ECC_P256_POINT_SIZE; i++)
    {
        publicKey[i] = (uint8)(0x40U + i);
    }

    Crypto_TestInitOk();
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_EccInit(&context, S32K312_HSM_ECC_CURVE_SECP256R1));
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_EccLoadPrivateKey(&context, privateKey,
                                                          S32K312_HSM_ECC_P256_KEY_SIZE));
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_EccSign(&context, Crypto_TestDigest,
                                                S32K312_HSM_SHA256_DIGEST_SIZE,
                                                signature, &signatureLength));
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetEccSignCount());
    TEST_ASSERT_EQUAL_UINT32(2U * S32K312_HSM_ECC_P256_KEY_SIZE, signatureLength);

    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_EccLoadPublicKey(&context, publicKey,
                                                         S32K312_HSM_ECC_P256_POINT_SIZE));
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_EccVerify(&context, Crypto_TestDigest,
                                                  S32K312_HSM_SHA256_DIGEST_SIZE,
                                                  signature, signatureLength, &verifyResult));
    TEST_ASSERT_EQUAL(CRYPTO_VERIFICATION_PASSED, verifyResult);

    Crypto_Hw_MockSetVerifyResult(FALSE);
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_EccVerify(&context, Crypto_TestDigest,
                                                  S32K312_HSM_SHA256_DIGEST_SIZE,
                                                  signature, signatureLength, &verifyResult));
    TEST_ASSERT_EQUAL(CRYPTO_VERIFICATION_FAILED, verifyResult);
}

static void test_CryptoEcc_WithoutCapability_ShouldReportNotSupported(void)
{
    S32K312_HsmEccContextType context;

    Crypto_TestInitOk();
    Crypto_Hw_MockSetCapabilities(TRUE, FALSE, TRUE, TRUE, TRUE);

    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_EccInit(&context, S32K312_HSM_ECC_CURVE_SECP256R1));
    Crypto_TestAssertDet(S32K312_HSM_SID_ECC_SIGN, CRYPTO_E_NOT_SUPPORTED);
    TEST_ASSERT_EQUAL_UINT32(0U, Crypto_Hw_MockGetEccSignCount());
}

static void test_CryptoEccSign_BackendFailure_ShouldNotReportSignature(void)
{
    S32K312_HsmEccContextType context;
    uint8 privateKey[S32K312_HSM_ECC_P256_KEY_SIZE];
    uint8 signature[S32K312_HSM_ECC_MAX_SIG_SIZE];
    uint32 signatureLength = 0U;
    uint32 i;

    for (i = 0U; i < S32K312_HSM_ECC_P256_KEY_SIZE; i++)
    {
        privateKey[i] = (uint8)(i + 1U);
    }

    Crypto_TestInitOk();
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_EccInit(&context, S32K312_HSM_ECC_CURVE_SECP256R1));
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_EccLoadPrivateKey(&context, privateKey,
                                                          S32K312_HSM_ECC_P256_KEY_SIZE));

    Crypto_Hw_MockSetEccResult(E_NOT_OK);
    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_EccSign(&context, Crypto_TestDigest,
                                                    S32K312_HSM_SHA256_DIGEST_SIZE,
                                                    signature, &signatureLength));
    Crypto_TestAssertDet(S32K312_HSM_SID_ECC_SIGN, CRYPTO_E_HSM_GENERAL_ERROR);
    TEST_ASSERT_EQUAL_UINT32(0U, signatureLength);
}

/*--------------------------------------------------------------------------------------------------
 * SHA-256
 *------------------------------------------------------------------------------------------------*/

static void test_CryptoSha256_OneShot_ShouldReachBackend(void)
{
    Crypto_TestInitOk();

    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_Sha256(Crypto_TestPlain, 3U, Crypto_TestDigest));
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetShaCount());
    TEST_ASSERT_TRUE(Crypto_TestDigest[0] != Crypto_TestDigest[1]);
}

static void test_CryptoSha256_StreamingOverflow_ShouldBeRejected(void)
{
    S32K312_HsmSha256ContextType context;
    uint8 block[S32K312_HSM_SHA256_BLOCK_SIZE];
    uint32 i;

    for (i = 0U; i < S32K312_HSM_SHA256_BLOCK_SIZE; i++)
    {
        block[i] = (uint8)i;
    }

    Crypto_TestInitOk();
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_Sha256Init(&context));
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_Sha256Update(&context, block,
                                                     S32K312_HSM_SHA256_BLOCK_SIZE));

    /* One byte more than one block: the context cannot hold it, and silently
     * dropping a completed block would report a wrong digest. */
    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_Sha256Update(&context, block, 1U));
    Crypto_TestAssertDet(S32K312_HSM_SID_SHA256, CRYPTO_E_SMALL_BUFFER);

    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_Sha256Finish(&context, Crypto_TestDigest));
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetShaCount());
}

static void test_CryptoSha256_WithoutCapability_ShouldReportNotSupported(void)
{
    Crypto_TestInitOk();
    Crypto_Hw_MockSetCapabilities(TRUE, TRUE, FALSE, TRUE, TRUE);

    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_Sha256(Crypto_TestPlain, 3U, Crypto_TestDigest));
    Crypto_TestAssertDet(S32K312_HSM_SID_SHA256, CRYPTO_E_NOT_SUPPORTED);
    TEST_ASSERT_EQUAL_UINT32(0U, Crypto_Hw_MockGetShaCount());
}

/*--------------------------------------------------------------------------------------------------
 * Key storage
 *------------------------------------------------------------------------------------------------*/

static void test_CryptoKeyStore_ImportSlotInfoAndErase(void)
{
    S32K312_HsmKeySlotType slotInfo;

    Crypto_TestInitOk();
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_KeyImport(CRYPTO_TEST_SLOT, CRYPTO_TEST_KEY_TYPE,
                                                  Crypto_TestKey, CRYPTO_TEST_KEY_LEN));
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetKeyImportCount());
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_TEST_SLOT, Crypto_Hw_MockGetLastKeySlot());

    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_KeyGetSlotInfo(CRYPTO_TEST_SLOT, &slotInfo));
    TEST_ASSERT_TRUE(slotInfo.occupied);
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_TEST_KEY_TYPE, slotInfo.keyType);
    TEST_ASSERT_EQUAL_UINT16(CRYPTO_TEST_KEY_LEN, slotInfo.keyLength);

    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_KeyErase(CRYPTO_TEST_SLOT));
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetKeyEraseCount());
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_KeyGetSlotInfo(CRYPTO_TEST_SLOT, &slotInfo));
    TEST_ASSERT_FALSE(slotInfo.occupied);
}

static void test_CryptoKeyStore_WithoutCapability_ShouldReportNotSupported(void)
{
    Crypto_TestInitOk();
    Crypto_Hw_MockSetCapabilities(TRUE, TRUE, TRUE, FALSE, TRUE);

    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_KeyImport(CRYPTO_TEST_SLOT, CRYPTO_TEST_KEY_TYPE,
                                                      Crypto_TestKey, CRYPTO_TEST_KEY_LEN));
    Crypto_TestAssertDet(S32K312_HSM_SID_KEY_IMPORT, CRYPTO_E_NOT_SUPPORTED);
    TEST_ASSERT_EQUAL_UINT32(0U, Crypto_Hw_MockGetKeyImportCount());
}

static void test_CryptoKeyImport_BackendFailure_ShouldReportWriteFailure(void)
{
    Crypto_TestInitOk();
    Crypto_Hw_MockSetKeyResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_KeyImport(CRYPTO_TEST_SLOT, CRYPTO_TEST_KEY_TYPE,
                                                      Crypto_TestKey, CRYPTO_TEST_KEY_LEN));
    Crypto_TestAssertDet(S32K312_HSM_SID_KEY_IMPORT, CRYPTO_E_KEY_WRITE_FAIL);
}

/*--------------------------------------------------------------------------------------------------
 * Self test / utility
 *------------------------------------------------------------------------------------------------*/

static void test_CryptoSelfTest_BackendFailure_ShouldEnterErrorState(void)
{
    S32K312_HsmStatusType status;

    Crypto_TestInitOk();
    Crypto_Hw_MockSetSelfTestResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_SelfTest());
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetSelfTestCount());

    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_GetStatus(&status));
    TEST_ASSERT_EQUAL(S32K312_HSM_STATE_ERROR, status.state);

    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_ClearError());
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_GetStatus(&status));
    TEST_ASSERT_EQUAL(S32K312_HSM_STATE_READY, status.state);
}

static void test_CryptoWaitReady_ShouldDelegate(void)
{
    Crypto_TestInitOk();
    TEST_ASSERT_EQUAL(E_OK, S32K312_Hsm_WaitReady(S32K312_HSM_TIMEOUT_DEFAULT));
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetWaitReadyCount());

    Crypto_Hw_MockSetWaitReadyResult(E_NOT_OK);
    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_WaitReady(S32K312_HSM_TIMEOUT_DEFAULT));
}

/*--------------------------------------------------------------------------------------------------
 * TRNG
 *------------------------------------------------------------------------------------------------*/

static void test_CryptoTrng_Generate_ShouldReturnBackendBytes(void)
{
    Crypto_HwTrngConfigType config;
    uint8 random[32U];

    config.enableHealthTests = TRUE;
    config.enableConditioning = TRUE;
    config.sampleCount = 0U;
    config.timeoutUs = CRYPTO_HWTRNG_TIMEOUT_DEFAULT;

    TEST_ASSERT_EQUAL(E_OK, Crypto_HwTrng_Init(&config));
    TEST_ASSERT_TRUE(Crypto_Hw_MockIsRandomReady());

    TEST_ASSERT_EQUAL(E_OK, Crypto_HwTrng_Generate(random, sizeof(random)));
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetRandomCount());
    TEST_ASSERT_TRUE(random[0] != random[1]);
}

static void test_CryptoTrng_WithoutCapability_ShouldReportNotSupported(void)
{
    Crypto_HwTrngConfigType config;
    uint8 random[8U];

    Crypto_Hw_MockSetCapabilities(TRUE, TRUE, TRUE, TRUE, FALSE);
    config.enableHealthTests = TRUE;
    config.enableConditioning = FALSE;
    config.sampleCount = 0U;
    config.timeoutUs = CRYPTO_HWTRNG_TIMEOUT_DEFAULT;

    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_HwTrng_Init(&config));
    Crypto_TestAssertDet(CRYPTO_HWTRNG_SID_INIT, CRYPTO_E_NOT_SUPPORTED);
    TEST_ASSERT_EQUAL_UINT32(0U, Crypto_Hw_MockGetRandomInitCount());

    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_HwTrng_Generate(random, sizeof(random)));
    TEST_ASSERT_EQUAL_UINT32(0U, Crypto_Hw_MockGetRandomCount());
}

static void test_CryptoTrng_BackendFailure_ShouldEnterErrorState(void)
{
    Crypto_HwTrngConfigType config;
    Crypto_HwTrngStatusType status;
    uint8 random[8U];

    config.enableHealthTests = TRUE;
    config.enableConditioning = TRUE;
    config.sampleCount = 0U;
    config.timeoutUs = CRYPTO_HWTRNG_TIMEOUT_DEFAULT;

    TEST_ASSERT_EQUAL(E_OK, Crypto_HwTrng_Init(&config));
    Crypto_Hw_MockSetRandomResult(E_NOT_OK);

    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_HwTrng_Generate(random, sizeof(random)));
    Crypto_TestAssertDet(CRYPTO_HWTRNG_SID_GENERATE, CRYPTO_E_HSM_GENERAL_ERROR);

    TEST_ASSERT_EQUAL(E_OK, Crypto_HwTrng_GetStatus(&status));
    TEST_ASSERT_EQUAL(CRYPTO_HWTRNG_STATE_ERROR, status.state);
    TEST_ASSERT_EQUAL_UINT32(1U, status.errorCount);

    /* A module in ERROR state must stay refused until it is re-initialised. */
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_HwTrng_Generate(random, sizeof(random)));
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetRandomCount());
}

static void test_CryptoTrng_Status_ShouldReportProviderEntropy(void)
{
    Crypto_HwTrngConfigType config;
    Crypto_HwTrngStatusType status;
    uint32 entropyBits = 0U;

    config.enableHealthTests = TRUE;
    config.enableConditioning = TRUE;
    config.sampleCount = 0U;
    config.timeoutUs = CRYPTO_HWTRNG_TIMEOUT_DEFAULT;

    TEST_ASSERT_EQUAL(E_OK, Crypto_HwTrng_Init(&config));
    TEST_ASSERT_TRUE(Crypto_HwTrng_IsEntropyAvailable());

    Crypto_Hw_MockSetEntropy(CRYPTO_HWTRNG_ENTROPY_BITS, TRUE);
    TEST_ASSERT_EQUAL(E_OK, Crypto_HwTrng_GetStatus(&status));
    TEST_ASSERT_EQUAL(CRYPTO_HWTRNG_ENTROPY_MEDIUM, status.entropyLevel);
    TEST_ASSERT_TRUE(status.entropyValid);
    TEST_ASSERT_TRUE(status.healthTestPassed);

    TEST_ASSERT_EQUAL(E_OK, Crypto_HwTrng_GetEntropyEstimate(&entropyBits));
    TEST_ASSERT_EQUAL_UINT32(CRYPTO_HWTRNG_ENTROPY_BITS, entropyBits);

    Crypto_Hw_MockSetEntropy(0U, FALSE);
    TEST_ASSERT_EQUAL(E_OK, Crypto_HwTrng_GetStatus(&status));
    TEST_ASSERT_EQUAL(CRYPTO_HWTRNG_ENTROPY_LOW, status.entropyLevel);
    TEST_ASSERT_FALSE(status.entropyValid);
    TEST_ASSERT_FALSE(status.healthTestPassed);
    TEST_ASSERT_FALSE(Crypto_HwTrng_IsEntropyAvailable());
}

static void test_CryptoTrng_Reseed_ShouldReachBackend(void)
{
    Crypto_HwTrngConfigType config;

    config.enableHealthTests = TRUE;
    config.enableConditioning = TRUE;
    config.sampleCount = 0U;
    config.timeoutUs = CRYPTO_HWTRNG_TIMEOUT_DEFAULT;

    TEST_ASSERT_EQUAL(E_OK, Crypto_HwTrng_Init(&config));
    TEST_ASSERT_EQUAL(E_OK, Crypto_HwTrng_Reseed(NULL_PTR, 0U));
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_Hw_MockGetReseedCount());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_CryptoInit_NullConfig_ShouldFailWithoutTouchingBackend);
    RUN_TEST(test_CryptoInit_WithoutAesCapability_ShouldReportNotSupported);
    RUN_TEST(test_CryptoInit_BackendFailure_ShouldStayUninitialised);
    RUN_TEST(test_CryptoInit_TrngFailure_ShouldRollBackBackend);
    RUN_TEST(test_CryptoInit_Success_ShouldReportCapabilitiesAndFirmware);
    RUN_TEST(test_CryptoInit_Twice_ShouldFail);
    RUN_TEST(test_CryptoDeInit_ShouldReleaseBackend);
    RUN_TEST(test_CryptoAesEcb_RoundTrip_ShouldReachBackend);
    RUN_TEST(test_CryptoAesEcb_BlockMisalignedLength_ShouldNotReachBackend);
    RUN_TEST(test_CryptoAes_WithoutCapability_ShouldReportNotSupported);
    RUN_TEST(test_CryptoAes_BackendFailure_ShouldKeepOperationCount);
    RUN_TEST(test_CryptoAesCbc_RequiresCbcContext);
    RUN_TEST(test_CryptoAesGcm_ShouldVerifyTag);
    RUN_TEST(test_CryptoEcc_SignAndVerify_ShouldReachBackend);
    RUN_TEST(test_CryptoEcc_WithoutCapability_ShouldReportNotSupported);
    RUN_TEST(test_CryptoEccSign_BackendFailure_ShouldNotReportSignature);
    RUN_TEST(test_CryptoSha256_OneShot_ShouldReachBackend);
    RUN_TEST(test_CryptoSha256_StreamingOverflow_ShouldBeRejected);
    RUN_TEST(test_CryptoSha256_WithoutCapability_ShouldReportNotSupported);
    RUN_TEST(test_CryptoKeyStore_ImportSlotInfoAndErase);
    RUN_TEST(test_CryptoKeyStore_WithoutCapability_ShouldReportNotSupported);
    RUN_TEST(test_CryptoKeyImport_BackendFailure_ShouldReportWriteFailure);
    RUN_TEST(test_CryptoSelfTest_BackendFailure_ShouldEnterErrorState);
    RUN_TEST(test_CryptoWaitReady_ShouldDelegate);
    RUN_TEST(test_CryptoTrng_Generate_ShouldReturnBackendBytes);
    RUN_TEST(test_CryptoTrng_WithoutCapability_ShouldReportNotSupported);
    RUN_TEST(test_CryptoTrng_BackendFailure_ShouldEnterErrorState);
    RUN_TEST(test_CryptoTrng_Status_ShouldReportProviderEntropy);
    RUN_TEST(test_CryptoTrng_Reseed_ShouldReachBackend);
    return UNITY_END();
}
