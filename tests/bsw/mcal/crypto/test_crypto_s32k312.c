/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Crypto S32K312 provider tests (capability refusal)
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "unity.h"
#include "Crypto_S32K312_Hsm.h"
#include "Crypto_HwTrng.h"
#include "Crypto_Hw.h"

/* No HSM firmware client is bound on S32K312, so the provider must claim
 * nothing and the generic service layer must refuse to initialize. */

static uint16 Crypto_TestDetModuleId;
static uint8 Crypto_TestDetErrorId;
static uint8 Crypto_TestDetApiId;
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

void setUp(void)
{
    S32K312_Hsm_DeInit();
    Crypto_HwTrng_DeInit();
    Crypto_TestDetReset();
}

void tearDown(void)
{
}

static void test_CryptoS32K312_Capabilities_ShouldClaimNothing(void)
{
    const Crypto_Hw_CapabilitiesType* capabilities = Crypto_Hw_GetCapabilities();

    TEST_ASSERT_NOT_NULL(capabilities);
    TEST_ASSERT_FALSE(capabilities->SupportsAes);
    TEST_ASSERT_FALSE(capabilities->SupportsEcc);
    TEST_ASSERT_FALSE(capabilities->SupportsSha);
    TEST_ASSERT_FALSE(capabilities->SupportsKeyStore);
    TEST_ASSERT_FALSE(capabilities->SupportsTrng);
}

static void test_CryptoS32K312_BackendOperations_ShouldFail(void)
{
    Crypto_Hw_ConfigType config;
    Crypto_Hw_EccCurveType curve = CRYPTO_HW_ECC_CURVE_P256;
    uint8 key[16U] = { 0U };
    uint8 buffer[32U] = { 0U };
    uint8 slotKeyType = 0U;
    uint16 slotKeyLength = 0U;
    boolean slotOccupied = FALSE;
    boolean slotLocked = FALSE;
    boolean verified = FALSE;
    uint32 signatureLength = 0U;
    uint32 entropyBits = 0U;
    boolean entropyValid = FALSE;

    config.EnableAes = TRUE;
    config.EnableEcc = TRUE;
    config.EnableSha = TRUE;
    config.EnableKeyStore = TRUE;
    config.TimeoutUs = S32K312_HSM_TIMEOUT_DEFAULT;

    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_Init(&config));
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_SelfTest());
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_GetFirmwareVersion(buffer));
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_ClearError());
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_WaitReady(S32K312_HSM_TIMEOUT_DEFAULT));
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_AesEcb(TRUE, key, sizeof(key),
                                                 buffer, buffer, sizeof(buffer)));
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_AesCbc(TRUE, key, sizeof(key), key,
                                                 buffer, buffer, sizeof(buffer)));
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_AesGcm(TRUE, key, sizeof(key), key,
                                                 NULL_PTR, 0U, buffer, sizeof(buffer),
                                                 buffer, NULL_PTR, key));
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_EccPointMultiply(curve, key, sizeof(key), buffer));
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_EccSign(curve, key, sizeof(key),
                                                  buffer, sizeof(buffer),
                                                  buffer, &signatureLength));
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_EccVerify(curve, key, sizeof(key),
                                                    buffer, sizeof(buffer),
                                                    buffer, sizeof(buffer), &verified));
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_Sha256(buffer, sizeof(buffer), buffer));
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_KeyImport(0U, 1U, key, sizeof(key)));
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_KeyErase(0U));
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_KeyGetSlotInfo(0U, &slotKeyType, &slotKeyLength,
                                                         &slotOccupied, &slotLocked));
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_RandomInit());
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_RandomGenerate(buffer, sizeof(buffer),
                                                         CRYPTO_HWTRNG_TIMEOUT_DEFAULT));
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_RandomReseed());
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_RandomStatus(&entropyBits, &entropyValid));
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_RandomDeInit());
    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_Hw_DeInit());
}

static void test_CryptoS32K312_HsmInit_ShouldReportNotSupported(void)
{
    S32K312_HsmStatusType status;

    Crypto_TestConfigAll();
    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_Init(&Crypto_TestConfig));

    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_TestDetCallCount);
    TEST_ASSERT_EQUAL_UINT(CRYPTO_MODULE_ID, Crypto_TestDetModuleId);
    TEST_ASSERT_EQUAL_UINT8(S32K312_HSM_SID_INIT, Crypto_TestDetApiId);
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_NOT_SUPPORTED, Crypto_TestDetErrorId);

    /* Module stays uninitialised: the status API keeps refusing. */
    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_GetStatus(&status));
}

static void test_CryptoS32K312_TrngInit_ShouldReportNotSupported(void)
{
    Crypto_HwTrngConfigType config;
    uint8 random[8U];

    config.enableHealthTests = TRUE;
    config.enableConditioning = TRUE;
    config.sampleCount = 0U;
    config.timeoutUs = CRYPTO_HWTRNG_TIMEOUT_DEFAULT;

    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_HwTrng_Init(&config));
    TEST_ASSERT_EQUAL_UINT32(1U, Crypto_TestDetCallCount);
    TEST_ASSERT_EQUAL_UINT8(CRYPTO_E_NOT_SUPPORTED, Crypto_TestDetErrorId);

    TEST_ASSERT_EQUAL(E_NOT_OK, Crypto_HwTrng_Generate(random, sizeof(random)));
    TEST_ASSERT_FALSE(Crypto_HwTrng_IsEntropyAvailable());
}

static void test_CryptoS32K312_Sha256_ShouldNotFabricateDigest(void)
{
    uint8 data[4U] = { 1U, 2U, 3U, 4U };
    uint8 digest[S32K312_HSM_SHA256_DIGEST_SIZE];
    uint32 i;

    for (i = 0U; i < S32K312_HSM_SHA256_DIGEST_SIZE; i++)
    {
        digest[i] = 0xAAU;
    }

    TEST_ASSERT_EQUAL(E_NOT_OK, S32K312_Hsm_Sha256(data, sizeof(data), digest));
    for (i = 0U; i < S32K312_HSM_SHA256_DIGEST_SIZE; i++)
    {
        TEST_ASSERT_EQUAL_UINT8(0xAAU, digest[i]);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_CryptoS32K312_Capabilities_ShouldClaimNothing);
    RUN_TEST(test_CryptoS32K312_BackendOperations_ShouldFail);
    RUN_TEST(test_CryptoS32K312_HsmInit_ShouldReportNotSupported);
    RUN_TEST(test_CryptoS32K312_TrngInit_ShouldReportNotSupported);
    RUN_TEST(test_CryptoS32K312_Sha256_ShouldNotFabricateDigest);
    return UNITY_END();
}
