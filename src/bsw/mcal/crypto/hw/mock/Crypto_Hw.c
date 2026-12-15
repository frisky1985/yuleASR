/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Crypto in-memory backend
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "Crypto_Hw.h"
#include "Crypto_Hw_Mock.h"

#define CRYPTO_HW_MOCK_KEY_SLOTS        (32U)
#define CRYPTO_HW_MOCK_GCM_IV_SIZE      (12U)
#define CRYPTO_HW_MOCK_GCM_TAG_SIZE     (16U)
#define CRYPTO_HW_MOCK_CBC_IV_SIZE      (16U)
#define CRYPTO_HW_MOCK_ECB_MASK         (0xA5U)
#define CRYPTO_HW_MOCK_CBC_MASK         (0x3CU)
#define CRYPTO_HW_MOCK_GCM_MASK         (0x5AU)
#define CRYPTO_HW_MOCK_ECC_MASK         (0x5AU)
#define CRYPTO_HW_MOCK_SIGN_MASK        (0xC3U)
#define CRYPTO_HW_MOCK_RANDOM_SEED      (0x40U)
#define CRYPTO_HW_MOCK_FNV_OFFSET       (2166136261UL)
#define CRYPTO_HW_MOCK_FNV_PRIME        (16777619UL)

/* Defaults are valid so a host test that never calls Crypto_Hw_MockReset() still
 * gets a working provider (same rule as the Eth/Lin mock backends). */
static Crypto_Hw_CapabilitiesType Crypto_Hw_MockCapabilities =
{
    TRUE,
    TRUE,
    TRUE,
    TRUE,
    TRUE
};

static boolean Crypto_Hw_MockInitialized = FALSE;
static boolean Crypto_Hw_MockRandomReady = FALSE;
static boolean Crypto_Hw_MockVerifyResult = TRUE;

static uint32 Crypto_Hw_MockEntropyBits = 256U;
static boolean Crypto_Hw_MockEntropyValid = TRUE;

static Std_ReturnType Crypto_Hw_MockInitResult = E_OK;
static Std_ReturnType Crypto_Hw_MockSelfTestResult = E_OK;
static Std_ReturnType Crypto_Hw_MockAesResult = E_OK;
static Std_ReturnType Crypto_Hw_MockEccResult = E_OK;
static Std_ReturnType Crypto_Hw_MockShaResult = E_OK;
static Std_ReturnType Crypto_Hw_MockKeyResult = E_OK;
static Std_ReturnType Crypto_Hw_MockRandomResult = E_OK;
static Std_ReturnType Crypto_Hw_MockRandomInitResult = E_OK;
static Std_ReturnType Crypto_Hw_MockWaitReadyResult = E_OK;
static Std_ReturnType Crypto_Hw_MockFirmwareVersionResult = E_OK;

static uint32 Crypto_Hw_MockInitCount = 0U;
static uint32 Crypto_Hw_MockDeInitCount = 0U;
static uint32 Crypto_Hw_MockSelfTestCount = 0U;
static uint32 Crypto_Hw_MockAesCount = 0U;
static uint32 Crypto_Hw_MockEccSignCount = 0U;
static uint32 Crypto_Hw_MockEccVerifyCount = 0U;
static uint32 Crypto_Hw_MockEccPointMultiplyCount = 0U;
static uint32 Crypto_Hw_MockShaCount = 0U;
static uint32 Crypto_Hw_MockKeyImportCount = 0U;
static uint32 Crypto_Hw_MockKeyEraseCount = 0U;
static uint32 Crypto_Hw_MockRandomInitCount = 0U;
static uint32 Crypto_Hw_MockRandomCount = 0U;
static uint32 Crypto_Hw_MockReseedCount = 0U;
static uint32 Crypto_Hw_MockWaitReadyCount = 0U;

static Crypto_Hw_AesModeType Crypto_Hw_MockLastAesMode = CRYPTO_HW_AES_MODE_ECB;
static boolean Crypto_Hw_MockLastAesEncrypt = FALSE;
static uint32 Crypto_Hw_MockLastAesLength = 0U;
static uint8 Crypto_Hw_MockLastKeySlot = 0xFFU;
static uint16 Crypto_Hw_MockLastKeyLength = 0U;

static boolean Crypto_Hw_MockSlotOccupied[CRYPTO_HW_MOCK_KEY_SLOTS];
static boolean Crypto_Hw_MockSlotLocked[CRYPTO_HW_MOCK_KEY_SLOTS];
static uint8 Crypto_Hw_MockSlotKeyType[CRYPTO_HW_MOCK_KEY_SLOTS];
static uint16 Crypto_Hw_MockSlotKeyLength[CRYPTO_HW_MOCK_KEY_SLOTS];

static uint32 Crypto_Hw_MockRandomCounter = 0U;

/**
 * @brief Deterministic 32-bit FNV-1a hash used to fake a digest / GCM tag
 */
static uint32 Crypto_Hw_MockHash(const uint8* data, uint32 length, uint32 seed)
{
    uint32 hash = (seed == 0U) ? CRYPTO_HW_MOCK_FNV_OFFSET : seed;
    uint32 i;

    for (i = 0U; i < length; i++)
    {
        hash ^= (uint32)data[i];
        hash *= CRYPTO_HW_MOCK_FNV_PRIME;
    }

    return hash;
}

void Crypto_Hw_MockReset(void)
{
    uint32 slot;

    Crypto_Hw_MockCapabilities.SupportsAes = TRUE;
    Crypto_Hw_MockCapabilities.SupportsEcc = TRUE;
    Crypto_Hw_MockCapabilities.SupportsSha = TRUE;
    Crypto_Hw_MockCapabilities.SupportsKeyStore = TRUE;
    Crypto_Hw_MockCapabilities.SupportsTrng = TRUE;

    Crypto_Hw_MockInitialized = FALSE;
    Crypto_Hw_MockRandomReady = FALSE;
    Crypto_Hw_MockVerifyResult = TRUE;
    Crypto_Hw_MockEntropyBits = 256U;
    Crypto_Hw_MockEntropyValid = TRUE;

    Crypto_Hw_MockInitResult = E_OK;
    Crypto_Hw_MockSelfTestResult = E_OK;
    Crypto_Hw_MockAesResult = E_OK;
    Crypto_Hw_MockEccResult = E_OK;
    Crypto_Hw_MockShaResult = E_OK;
    Crypto_Hw_MockKeyResult = E_OK;
    Crypto_Hw_MockRandomResult = E_OK;
    Crypto_Hw_MockRandomInitResult = E_OK;
    Crypto_Hw_MockWaitReadyResult = E_OK;
    Crypto_Hw_MockFirmwareVersionResult = E_OK;

    Crypto_Hw_MockInitCount = 0U;
    Crypto_Hw_MockDeInitCount = 0U;
    Crypto_Hw_MockSelfTestCount = 0U;
    Crypto_Hw_MockAesCount = 0U;
    Crypto_Hw_MockEccSignCount = 0U;
    Crypto_Hw_MockEccVerifyCount = 0U;
    Crypto_Hw_MockEccPointMultiplyCount = 0U;
    Crypto_Hw_MockShaCount = 0U;
    Crypto_Hw_MockKeyImportCount = 0U;
    Crypto_Hw_MockKeyEraseCount = 0U;
    Crypto_Hw_MockRandomInitCount = 0U;
    Crypto_Hw_MockRandomCount = 0U;
    Crypto_Hw_MockReseedCount = 0U;
    Crypto_Hw_MockWaitReadyCount = 0U;

    Crypto_Hw_MockLastAesMode = CRYPTO_HW_AES_MODE_ECB;
    Crypto_Hw_MockLastAesEncrypt = FALSE;
    Crypto_Hw_MockLastAesLength = 0U;
    Crypto_Hw_MockLastKeySlot = 0xFFU;
    Crypto_Hw_MockLastKeyLength = 0U;

    Crypto_Hw_MockRandomCounter = 0U;

    for (slot = 0U; slot < CRYPTO_HW_MOCK_KEY_SLOTS; slot++)
    {
        Crypto_Hw_MockSlotOccupied[slot] = FALSE;
        Crypto_Hw_MockSlotLocked[slot] = FALSE;
        Crypto_Hw_MockSlotKeyType[slot] = 0U;
        Crypto_Hw_MockSlotKeyLength[slot] = 0U;
    }
}

const Crypto_Hw_CapabilitiesType* Crypto_Hw_GetCapabilities(void)
{
    return &Crypto_Hw_MockCapabilities;
}

Std_ReturnType Crypto_Hw_Init(const Crypto_Hw_ConfigType* ConfigPtr)
{
    if (ConfigPtr == NULL_PTR)
    {
        return E_NOT_OK;
    }

    Crypto_Hw_MockInitCount++;
    if (Crypto_Hw_MockInitResult != E_OK)
    {
        return Crypto_Hw_MockInitResult;
    }

    Crypto_Hw_MockInitialized = TRUE;
    return E_OK;
}

Std_ReturnType Crypto_Hw_DeInit(void)
{
    Crypto_Hw_MockDeInitCount++;
    Crypto_Hw_MockInitialized = FALSE;
    Crypto_Hw_MockRandomReady = FALSE;
    return E_OK;
}

Std_ReturnType Crypto_Hw_SelfTest(void)
{
    Crypto_Hw_MockSelfTestCount++;
    if (Crypto_Hw_MockInitialized == FALSE)
    {
        return E_NOT_OK;
    }

    return Crypto_Hw_MockSelfTestResult;
}

Std_ReturnType Crypto_Hw_GetFirmwareVersion(uint8* Version)
{
    if (Version == NULL_PTR)
    {
        return E_NOT_OK;
    }
    if (Crypto_Hw_MockFirmwareVersionResult != E_OK)
    {
        return Crypto_Hw_MockFirmwareVersionResult;
    }

    Version[0] = 0x01U;
    Version[1] = 0x00U;
    Version[2] = 0x00U;
    Version[3] = 0x00U;
    return E_OK;
}

Std_ReturnType Crypto_Hw_ClearError(void)
{
    return E_OK;
}

Std_ReturnType Crypto_Hw_WaitReady(uint32 TimeoutUs)
{
    (void)TimeoutUs;

    Crypto_Hw_MockWaitReadyCount++;
    if (Crypto_Hw_MockInitialized == FALSE)
    {
        return E_NOT_OK;
    }

    return Crypto_Hw_MockWaitReadyResult;
}

/**
 * @brief Shared entry validation of the three AES modes
 */
static boolean Crypto_Hw_MockAesArgsValid(const uint8* Key, uint32 KeyLength,
                                          const uint8* Input, const uint8* Output,
                                          uint32 Length)
{
    if ((Crypto_Hw_MockInitialized == FALSE) || (Key == NULL_PTR) ||
        (Input == NULL_PTR) || (Output == NULL_PTR) || (KeyLength == 0U))
    {
        return FALSE;
    }

    return (Length > 0U) ? TRUE : FALSE;
}

Std_ReturnType Crypto_Hw_AesEcb(boolean Encrypt,
                                const uint8* Key, uint32 KeyLength,
                                const uint8* Input, uint8* Output, uint32 Length)
{
    uint32 i;

    if (Crypto_Hw_MockAesArgsValid(Key, KeyLength, Input, Output, Length) == FALSE)
    {
        return E_NOT_OK;
    }

    Crypto_Hw_MockAesCount++;
    Crypto_Hw_MockLastAesMode = CRYPTO_HW_AES_MODE_ECB;
    Crypto_Hw_MockLastAesEncrypt = Encrypt;
    Crypto_Hw_MockLastAesLength = Length;
    if (Crypto_Hw_MockAesResult != E_OK)
    {
        return Crypto_Hw_MockAesResult;
    }

    for (i = 0U; i < Length; i++)
    {
        Output[i] = (uint8)(Input[i] ^ Key[i % KeyLength] ^ CRYPTO_HW_MOCK_ECB_MASK);
    }

    return E_OK;
}

Std_ReturnType Crypto_Hw_AesCbc(boolean Encrypt,
                                const uint8* Key, uint32 KeyLength,
                                const uint8* Iv,
                                const uint8* Input, uint8* Output, uint32 Length)
{
    uint32 i;

    if ((Crypto_Hw_MockAesArgsValid(Key, KeyLength, Input, Output, Length) == FALSE) ||
        (Iv == NULL_PTR))
    {
        return E_NOT_OK;
    }

    Crypto_Hw_MockAesCount++;
    Crypto_Hw_MockLastAesMode = CRYPTO_HW_AES_MODE_CBC;
    Crypto_Hw_MockLastAesEncrypt = Encrypt;
    Crypto_Hw_MockLastAesLength = Length;
    if (Crypto_Hw_MockAesResult != E_OK)
    {
        return Crypto_Hw_MockAesResult;
    }

    for (i = 0U; i < Length; i++)
    {
        Output[i] = (uint8)(Input[i] ^ Key[i % KeyLength] ^
                            Iv[i % CRYPTO_HW_MOCK_CBC_IV_SIZE] ^ CRYPTO_HW_MOCK_CBC_MASK);
    }

    return E_OK;
}

Std_ReturnType Crypto_Hw_AesGcm(boolean Encrypt,
                                const uint8* Key, uint32 KeyLength,
                                const uint8* Iv,
                                const uint8* Aad, uint32 AadLength,
                                const uint8* Input, uint32 InputLength,
                                uint8* Output,
                                const uint8* TagIn, uint8* TagOut)
{
    uint8 computedTag[CRYPTO_HW_MOCK_GCM_TAG_SIZE];
    const uint8* tagSource;
    uint32 hash;
    uint32 i;
    Std_ReturnType result = E_OK;

    if ((Crypto_Hw_MockInitialized == FALSE) || (Key == NULL_PTR) || (Iv == NULL_PTR) ||
        (Output == NULL_PTR) || (KeyLength == 0U))
    {
        return E_NOT_OK;
    }
    if ((InputLength > 0U) && (Input == NULL_PTR))
    {
        return E_NOT_OK;
    }
    if (((Encrypt == TRUE) && (TagOut == NULL_PTR)) ||
        ((Encrypt == FALSE) && (TagIn == NULL_PTR)))
    {
        return E_NOT_OK;
    }

    Crypto_Hw_MockAesCount++;
    Crypto_Hw_MockLastAesMode = CRYPTO_HW_AES_MODE_GCM;
    Crypto_Hw_MockLastAesEncrypt = Encrypt;
    Crypto_Hw_MockLastAesLength = InputLength;
    if (Crypto_Hw_MockAesResult != E_OK)
    {
        return Crypto_Hw_MockAesResult;
    }

    for (i = 0U; i < InputLength; i++)
    {
        Output[i] = (uint8)(Input[i] ^ Key[i % KeyLength] ^
                            Iv[i % CRYPTO_HW_MOCK_GCM_IV_SIZE] ^ CRYPTO_HW_MOCK_GCM_MASK);
    }

    /* The tag always covers the ciphertext operand: the produced output when
     * encrypting, the caller's input when decrypting. */
    tagSource = (Encrypt == TRUE) ? Output : Input;
    hash = Crypto_Hw_MockHash(Key, KeyLength, 0U);
    hash = Crypto_Hw_MockHash(Iv, CRYPTO_HW_MOCK_GCM_IV_SIZE, hash);
    if ((Aad != NULL_PTR) && (AadLength > 0U))
    {
        hash = Crypto_Hw_MockHash(Aad, AadLength, hash);
    }
    hash = Crypto_Hw_MockHash(tagSource, InputLength, hash);

    for (i = 0U; i < CRYPTO_HW_MOCK_GCM_TAG_SIZE; i++)
    {
        computedTag[i] = (uint8)((hash >> ((i % 4U) * 8U)) ^ (uint8)(i * 17U));
    }

    if (Encrypt == TRUE)
    {
        for (i = 0U; i < CRYPTO_HW_MOCK_GCM_TAG_SIZE; i++)
        {
            TagOut[i] = computedTag[i];
        }
    }
    else
    {
        for (i = 0U; i < CRYPTO_HW_MOCK_GCM_TAG_SIZE; i++)
        {
            if (TagIn[i] != computedTag[i])
            {
                result = E_NOT_OK;
                break;
            }
        }
    }

    return result;
}

Std_ReturnType Crypto_Hw_EccPointMultiply(Crypto_Hw_EccCurveType Curve,
                                          const uint8* Scalar, uint32 ScalarLength,
                                          uint8* ResultPoint)
{
    uint32 pointSize = (Curve == CRYPTO_HW_ECC_CURVE_P256) ? 64U : 96U;
    uint32 i;

    if ((Crypto_Hw_MockInitialized == FALSE) || (Scalar == NULL_PTR) ||
        (ResultPoint == NULL_PTR) || (ScalarLength == 0U))
    {
        return E_NOT_OK;
    }

    Crypto_Hw_MockEccPointMultiplyCount++;
    if (Crypto_Hw_MockEccResult != E_OK)
    {
        return Crypto_Hw_MockEccResult;
    }

    for (i = 0U; i < pointSize; i++)
    {
        ResultPoint[i] = (uint8)(Scalar[i % ScalarLength] ^ CRYPTO_HW_MOCK_ECC_MASK ^ (uint8)i);
    }

    return E_OK;
}

Std_ReturnType Crypto_Hw_EccSign(Crypto_Hw_EccCurveType Curve,
                                 const uint8* PrivateKey, uint32 PrivateKeyLength,
                                 const uint8* Digest, uint32 DigestLength,
                                 uint8* Signature, uint32* SignatureLength)
{
    uint32 signatureSize;
    uint32 i;

    (void)Curve;

    if ((Crypto_Hw_MockInitialized == FALSE) || (PrivateKey == NULL_PTR) ||
        (Digest == NULL_PTR) || (Signature == NULL_PTR) || (SignatureLength == NULL_PTR) ||
        (PrivateKeyLength == 0U) || (DigestLength == 0U))
    {
        return E_NOT_OK;
    }

    Crypto_Hw_MockEccSignCount++;
    if (Crypto_Hw_MockEccResult != E_OK)
    {
        return Crypto_Hw_MockEccResult;
    }

    signatureSize = PrivateKeyLength * 2U;
    for (i = 0U; i < signatureSize; i++)
    {
        Signature[i] = (uint8)(Digest[i % DigestLength] ^
                               PrivateKey[i % PrivateKeyLength] ^ CRYPTO_HW_MOCK_SIGN_MASK);
    }

    *SignatureLength = signatureSize;
    return E_OK;
}

Std_ReturnType Crypto_Hw_EccVerify(Crypto_Hw_EccCurveType Curve,
                                   const uint8* PublicKey, uint32 PublicKeyLength,
                                   const uint8* Digest, uint32 DigestLength,
                                   const uint8* Signature, uint32 SignatureLength,
                                   boolean* VerifyResult)
{
    (void)Curve;
    (void)PublicKeyLength;
    (void)Signature;
    (void)SignatureLength;

    if ((Crypto_Hw_MockInitialized == FALSE) || (PublicKey == NULL_PTR) ||
        (Digest == NULL_PTR) || (VerifyResult == NULL_PTR) || (DigestLength == 0U))
    {
        return E_NOT_OK;
    }

    Crypto_Hw_MockEccVerifyCount++;
    if (Crypto_Hw_MockEccResult != E_OK)
    {
        return Crypto_Hw_MockEccResult;
    }

    *VerifyResult = Crypto_Hw_MockVerifyResult;
    return E_OK;
}

Std_ReturnType Crypto_Hw_Sha256(const uint8* Data, uint32 Length, uint8* Digest)
{
    uint32 hash;
    uint32 i;

    if ((Crypto_Hw_MockInitialized == FALSE) || (Data == NULL_PTR) || (Digest == NULL_PTR))
    {
        return E_NOT_OK;
    }

    Crypto_Hw_MockShaCount++;
    if (Crypto_Hw_MockShaResult != E_OK)
    {
        return Crypto_Hw_MockShaResult;
    }

    hash = Crypto_Hw_MockHash(Data, Length, 0U);
    for (i = 0U; i < 32U; i++)
    {
        Digest[i] = (uint8)((hash >> ((i % 4U) * 8U)) ^ (uint8)(i * 31U));
    }

    return E_OK;
}

Std_ReturnType Crypto_Hw_KeyImport(uint8 SlotId, uint8 KeyType,
                                   const uint8* KeyData, uint16 KeyLength)
{
    if ((Crypto_Hw_MockInitialized == FALSE) || (KeyData == NULL_PTR) ||
        (SlotId >= CRYPTO_HW_MOCK_KEY_SLOTS) || (KeyLength == 0U))
    {
        return E_NOT_OK;
    }

    Crypto_Hw_MockKeyImportCount++;
    Crypto_Hw_MockLastKeySlot = SlotId;
    Crypto_Hw_MockLastKeyLength = KeyLength;
    if (Crypto_Hw_MockKeyResult != E_OK)
    {
        return Crypto_Hw_MockKeyResult;
    }

    Crypto_Hw_MockSlotOccupied[SlotId] = TRUE;
    Crypto_Hw_MockSlotKeyType[SlotId] = KeyType;
    Crypto_Hw_MockSlotKeyLength[SlotId] = KeyLength;
    return E_OK;
}

Std_ReturnType Crypto_Hw_KeyErase(uint8 SlotId)
{
    if ((Crypto_Hw_MockInitialized == FALSE) || (SlotId >= CRYPTO_HW_MOCK_KEY_SLOTS))
    {
        return E_NOT_OK;
    }

    Crypto_Hw_MockKeyEraseCount++;
    Crypto_Hw_MockLastKeySlot = SlotId;
    if (Crypto_Hw_MockKeyResult != E_OK)
    {
        return Crypto_Hw_MockKeyResult;
    }

    Crypto_Hw_MockSlotOccupied[SlotId] = FALSE;
    Crypto_Hw_MockSlotLocked[SlotId] = FALSE;
    Crypto_Hw_MockSlotKeyType[SlotId] = 0U;
    Crypto_Hw_MockSlotKeyLength[SlotId] = 0U;
    return E_OK;
}

Std_ReturnType Crypto_Hw_KeyGetSlotInfo(uint8 SlotId,
                                        uint8* KeyType, uint16* KeyLength,
                                        boolean* Occupied, boolean* Locked)
{
    if ((Crypto_Hw_MockInitialized == FALSE) || (SlotId >= CRYPTO_HW_MOCK_KEY_SLOTS) ||
        (KeyType == NULL_PTR) || (KeyLength == NULL_PTR) ||
        (Occupied == NULL_PTR) || (Locked == NULL_PTR))
    {
        return E_NOT_OK;
    }
    if (Crypto_Hw_MockKeyResult != E_OK)
    {
        return Crypto_Hw_MockKeyResult;
    }

    *KeyType = Crypto_Hw_MockSlotKeyType[SlotId];
    *KeyLength = Crypto_Hw_MockSlotKeyLength[SlotId];
    *Occupied = Crypto_Hw_MockSlotOccupied[SlotId];
    *Locked = Crypto_Hw_MockSlotLocked[SlotId];
    return E_OK;
}

Std_ReturnType Crypto_Hw_RandomInit(void)
{
    Crypto_Hw_MockRandomInitCount++;
    if (Crypto_Hw_MockRandomInitResult != E_OK)
    {
        return Crypto_Hw_MockRandomInitResult;
    }

    Crypto_Hw_MockRandomReady = TRUE;
    return E_OK;
}

Std_ReturnType Crypto_Hw_RandomDeInit(void)
{
    Crypto_Hw_MockRandomReady = FALSE;
    return E_OK;
}

Std_ReturnType Crypto_Hw_RandomGenerate(uint8* Output, uint32 Length, uint32 TimeoutUs)
{
    uint32 i;

    (void)TimeoutUs;

    if ((Output == NULL_PTR) || (Length == 0U) || (Crypto_Hw_MockRandomReady == FALSE))
    {
        return E_NOT_OK;
    }

    Crypto_Hw_MockRandomCount++;
    if (Crypto_Hw_MockRandomResult != E_OK)
    {
        return Crypto_Hw_MockRandomResult;
    }

    for (i = 0U; i < Length; i++)
    {
        Output[i] = (uint8)(CRYPTO_HW_MOCK_RANDOM_SEED + Crypto_Hw_MockRandomCounter);
        Crypto_Hw_MockRandomCounter++;
    }

    return E_OK;
}

Std_ReturnType Crypto_Hw_RandomReseed(void)
{
    if (Crypto_Hw_MockRandomReady == FALSE)
    {
        return E_NOT_OK;
    }

    Crypto_Hw_MockReseedCount++;
    if (Crypto_Hw_MockRandomResult != E_OK)
    {
        return Crypto_Hw_MockRandomResult;
    }

    return E_OK;
}

Std_ReturnType Crypto_Hw_RandomStatus(uint32* EntropyBits, boolean* EntropyValid)
{
    if ((EntropyBits == NULL_PTR) || (EntropyValid == NULL_PTR))
    {
        return E_NOT_OK;
    }
    if (Crypto_Hw_MockRandomReady == FALSE)
    {
        return E_NOT_OK;
    }

    *EntropyBits = Crypto_Hw_MockEntropyBits;
    *EntropyValid = Crypto_Hw_MockEntropyValid;
    return E_OK;
}

void Crypto_Hw_MockSetCapabilities(boolean SupportsAes, boolean SupportsEcc,
                                   boolean SupportsSha, boolean SupportsKeyStore,
                                   boolean SupportsTrng)
{
    Crypto_Hw_MockCapabilities.SupportsAes = SupportsAes;
    Crypto_Hw_MockCapabilities.SupportsEcc = SupportsEcc;
    Crypto_Hw_MockCapabilities.SupportsSha = SupportsSha;
    Crypto_Hw_MockCapabilities.SupportsKeyStore = SupportsKeyStore;
    Crypto_Hw_MockCapabilities.SupportsTrng = SupportsTrng;
}

void Crypto_Hw_MockSetInitResult(Std_ReturnType Result)
{
    Crypto_Hw_MockInitResult = Result;
}

void Crypto_Hw_MockSetSelfTestResult(Std_ReturnType Result)
{
    Crypto_Hw_MockSelfTestResult = Result;
}

void Crypto_Hw_MockSetAesResult(Std_ReturnType Result)
{
    Crypto_Hw_MockAesResult = Result;
}

void Crypto_Hw_MockSetEccResult(Std_ReturnType Result)
{
    Crypto_Hw_MockEccResult = Result;
}

void Crypto_Hw_MockSetShaResult(Std_ReturnType Result)
{
    Crypto_Hw_MockShaResult = Result;
}

void Crypto_Hw_MockSetKeyResult(Std_ReturnType Result)
{
    Crypto_Hw_MockKeyResult = Result;
}

void Crypto_Hw_MockSetRandomResult(Std_ReturnType Result)
{
    Crypto_Hw_MockRandomResult = Result;
}

void Crypto_Hw_MockSetRandomInitResult(Std_ReturnType Result)
{
    Crypto_Hw_MockRandomInitResult = Result;
}

void Crypto_Hw_MockSetWaitReadyResult(Std_ReturnType Result)
{
    Crypto_Hw_MockWaitReadyResult = Result;
}

void Crypto_Hw_MockSetFirmwareVersionResult(Std_ReturnType Result)
{
    Crypto_Hw_MockFirmwareVersionResult = Result;
}

void Crypto_Hw_MockSetVerifyResult(boolean VerifyResult)
{
    Crypto_Hw_MockVerifyResult = VerifyResult;
}

void Crypto_Hw_MockSetEntropy(uint32 EntropyBits, boolean EntropyValid)
{
    Crypto_Hw_MockEntropyBits = EntropyBits;
    Crypto_Hw_MockEntropyValid = EntropyValid;
}

uint32 Crypto_Hw_MockGetInitCount(void)
{
    return Crypto_Hw_MockInitCount;
}

uint32 Crypto_Hw_MockGetDeInitCount(void)
{
    return Crypto_Hw_MockDeInitCount;
}

uint32 Crypto_Hw_MockGetSelfTestCount(void)
{
    return Crypto_Hw_MockSelfTestCount;
}

uint32 Crypto_Hw_MockGetAesCount(void)
{
    return Crypto_Hw_MockAesCount;
}

uint32 Crypto_Hw_MockGetEccSignCount(void)
{
    return Crypto_Hw_MockEccSignCount;
}

uint32 Crypto_Hw_MockGetEccVerifyCount(void)
{
    return Crypto_Hw_MockEccVerifyCount;
}

uint32 Crypto_Hw_MockGetEccPointMultiplyCount(void)
{
    return Crypto_Hw_MockEccPointMultiplyCount;
}

uint32 Crypto_Hw_MockGetShaCount(void)
{
    return Crypto_Hw_MockShaCount;
}

uint32 Crypto_Hw_MockGetKeyImportCount(void)
{
    return Crypto_Hw_MockKeyImportCount;
}

uint32 Crypto_Hw_MockGetKeyEraseCount(void)
{
    return Crypto_Hw_MockKeyEraseCount;
}

uint32 Crypto_Hw_MockGetRandomInitCount(void)
{
    return Crypto_Hw_MockRandomInitCount;
}

uint32 Crypto_Hw_MockGetRandomCount(void)
{
    return Crypto_Hw_MockRandomCount;
}

uint32 Crypto_Hw_MockGetReseedCount(void)
{
    return Crypto_Hw_MockReseedCount;
}

uint32 Crypto_Hw_MockGetWaitReadyCount(void)
{
    return Crypto_Hw_MockWaitReadyCount;
}

boolean Crypto_Hw_MockIsInitialized(void)
{
    return Crypto_Hw_MockInitialized;
}

boolean Crypto_Hw_MockIsRandomReady(void)
{
    return Crypto_Hw_MockRandomReady;
}

Crypto_Hw_AesModeType Crypto_Hw_MockGetLastAesMode(void)
{
    return Crypto_Hw_MockLastAesMode;
}

boolean Crypto_Hw_MockGetLastAesEncrypt(void)
{
    return Crypto_Hw_MockLastAesEncrypt;
}

uint32 Crypto_Hw_MockGetLastAesLength(void)
{
    return Crypto_Hw_MockLastAesLength;
}

uint8 Crypto_Hw_MockGetLastKeySlot(void)
{
    return Crypto_Hw_MockLastKeySlot;
}

uint16 Crypto_Hw_MockGetLastKeyLength(void)
{
    return Crypto_Hw_MockLastKeyLength;
}
