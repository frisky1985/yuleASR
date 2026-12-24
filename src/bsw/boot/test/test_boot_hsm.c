/**
 * @file test_boot_hsm.c
 * @brief Unit tests for Boot_Hsm — fail-closed trust root + injected verifier
 *
 * Acceptance (production-readiness-plan §7.1 T1.1): Boot_Hsm_VerifySignature
 * must never fabricate BOOT_E_HSM_VERIFY.  Without a registered backend it
 * fails closed with BOOT_E_HSM_INIT; with a backend the result is relayed.
 */

#include <stdio.h>
#include <string.h>
#include <stdint.h>

#include "boot_platform.h"
#include "Std_Types.h"
#include "Boot_Hsm.h"

static int g_failures = 0;

#define TEST_ASSERT(cond)                                                       \
    do {                                                                        \
        if (!(cond)) {                                                          \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);              \
            g_failures++;                                                       \
        }                                                                       \
    } while (0)

#define TEST_ASSERT_EQ(expected, actual) TEST_ASSERT((expected) == (actual))

/* ---- Target HAL stubs required by Boot_Hsm.c ---- */
typedef struct
{
    boolean enableAes;
    boolean enableEcc;
    boolean enableSha;
    boolean enableTrng;
    boolean enableKeyStore;
    uint32  timeoutUs;
    void*   callback;
} TestHsmConfigType;

static Std_ReturnType g_hsm_init_result = E_OK;

Std_ReturnType S32K312_Hsm_Init(const TestHsmConfigType* config);
Std_ReturnType Crypto_HwTrng_Generate(uint8* output, uint32 length);

Std_ReturnType S32K312_Hsm_Init(const TestHsmConfigType* config)
{
    TEST_ASSERT(config != NULL_PTR);
    return g_hsm_init_result;
}

Std_ReturnType Crypto_HwTrng_Generate(uint8* output, uint32 length)
{
    uint32 index;

    if ((output == NULL_PTR) || (length == 0U)) {
        return E_NOT_OK;
    }
    for (index = 0U; index < length; index++) {
        output[index] = (uint8)(index + 1U);
    }
    return E_OK;
}

/* ---- Injected verification backends ---- */
static uint32 g_backend_calls = 0U;

static Boot_Result AcceptBackend(const uint8_t* digest, uint32_t digest_len,
                                 const uint8_t* signature, uint32_t signature_len,
                                 uint32_t key_slot)
{
    (void)digest;
    (void)signature;
    g_backend_calls++;
    if ((digest_len != BOOT_HSM_HASH_LEN) ||
        (signature_len != BOOT_HSM_SIGNATURE_LEN) || (key_slot != 3U)) {
        return BOOT_E_PARAM;
    }
    return BOOT_OK;
}

static Boot_Result RejectBackend(const uint8_t* digest, uint32_t digest_len,
                                 const uint8_t* signature, uint32_t signature_len,
                                 uint32_t key_slot)
{
    (void)digest;
    (void)digest_len;
    (void)signature;
    (void)signature_len;
    (void)key_slot;
    g_backend_calls++;
    return BOOT_E_SIGNATURE;
}

/* ---- Tests ---- */
static void test_verify_before_init(void)
{
    uint8_t hash[BOOT_HSM_HASH_LEN] = {0};
    uint8_t signature[BOOT_HSM_SIGNATURE_LEN] = {0};

    TEST_ASSERT_EQ(0U, Boot_Hsm_IsAvailable());
    TEST_ASSERT_EQ(BOOT_E_HSM_INIT, Boot_Hsm_VerifySignature(hash, signature, 0U));
}

static void test_init_failure(void)
{
    g_hsm_init_result = E_NOT_OK;
    TEST_ASSERT_EQ(BOOT_E_HSM_INIT, Boot_Hsm_Init());
    TEST_ASSERT_EQ(0U, Boot_Hsm_IsAvailable());
}

static void test_init_and_verify(void)
{
    uint8_t hash[BOOT_HSM_HASH_LEN] = {0};
    uint8_t signature[BOOT_HSM_SIGNATURE_LEN] = {0};
    uint8_t random[8] = {0};

    g_hsm_init_result = E_OK;
    TEST_ASSERT_EQ(BOOT_OK, Boot_Hsm_Init());
    TEST_ASSERT_EQ(1U, Boot_Hsm_IsAvailable());
    /* Second init is idempotent */
    TEST_ASSERT_EQ(BOOT_OK, Boot_Hsm_Init());

    /* No backend registered: fail-closed, never BOOT_E_HSM_VERIFY */
    TEST_ASSERT_EQ(BOOT_E_HSM_INIT, Boot_Hsm_VerifySignature(hash, signature, 3U));
    TEST_ASSERT_EQ(0U, g_backend_calls);

    /* NULL arguments are rejected before the backend is consulted */
    Boot_Hsm_InstallVerifyBackend(AcceptBackend);
    TEST_ASSERT_EQ(BOOT_E_PARAM, Boot_Hsm_VerifySignature(NULL_PTR, signature, 3U));
    TEST_ASSERT_EQ(BOOT_E_PARAM, Boot_Hsm_VerifySignature(hash, NULL_PTR, 3U));

    /* Accepted by the trust root */
    TEST_ASSERT_EQ(BOOT_OK, Boot_Hsm_VerifySignature(hash, signature, 3U));
    TEST_ASSERT_EQ(1U, g_backend_calls);

    /* Rejected by the trust root: the reason is relayed, not swallowed */
    Boot_Hsm_InstallVerifyBackend(RejectBackend);
    TEST_ASSERT_EQ(BOOT_E_SIGNATURE, Boot_Hsm_VerifySignature(hash, signature, 3U));
    TEST_ASSERT_EQ(2U, g_backend_calls);

    /* HSM TRNG path */
    TEST_ASSERT_EQ(BOOT_OK, Boot_Hsm_Random(random, (uint32_t)sizeof(random)));
    TEST_ASSERT_EQ(BOOT_E_PARAM, Boot_Hsm_Random(NULL_PTR, 8U));
    TEST_ASSERT_EQ(BOOT_E_PARAM, Boot_Hsm_Random(random, 0U));
}

int main(void)
{
    test_verify_before_init();
    test_init_failure();
    test_init_and_verify();

    if (g_failures == 0) {
        printf("test_boot_hsm: all tests passed\n");
        return 0;
    }
    printf("test_boot_hsm: %d failure(s)\n", g_failures);
    return 1;
}
