/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Crypto S32K312 backend
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

#include "Crypto_Hw.h"

/*
 * S32K312 integrates an HSM (Cortex-M7 security core) with AES/ECC/SHA
 * accelerators, a TRNG and secure key storage, but the HSM is driven by
 * firmware through a mailbox/IPC interface - it is not a set of memory
 * mapped accelerator registers that the application core may poll. The
 * register map previously used here (0x4027_0000..0x4027_3FFF) was invented:
 * no in-tree driver, header or mailbox protocol backs it, and S32K312.h only
 * publishes the HSM base address.
 *
 * Until a vendor HSM firmware client is bound, the provider claims nothing:
 * every capability is FALSE and every operation returns E_NOT_OK, so the
 * generic layer reports DET instead of returning ciphertext, signatures or
 * random bytes that no hardware produced.
 *
 * Adding real support later means: bind the HSM firmware client (mailbox
 * transport + command/response codec), implement the functions below against
 * it, then flip the capabilities - the generic Crypto layer stays untouched.
 */
static Crypto_Hw_CapabilitiesType Crypto_Hw_S32K312Capabilities =
{
    FALSE,
    FALSE,
    FALSE,
    FALSE,
    FALSE
};

const Crypto_Hw_CapabilitiesType* Crypto_Hw_GetCapabilities(void)
{
    return &Crypto_Hw_S32K312Capabilities;
}

Std_ReturnType Crypto_Hw_Init(const Crypto_Hw_ConfigType* ConfigPtr)
{
    (void)ConfigPtr;

    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_DeInit(void)
{
    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_SelfTest(void)
{
    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_GetFirmwareVersion(uint8* Version)
{
    (void)Version;

    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_ClearError(void)
{
    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_WaitReady(uint32 TimeoutUs)
{
    (void)TimeoutUs;

    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_AesEcb(boolean Encrypt,
                                const uint8* Key, uint32 KeyLength,
                                const uint8* Input, uint8* Output, uint32 Length)
{
    (void)Encrypt;
    (void)Key;
    (void)KeyLength;
    (void)Input;
    (void)Output;
    (void)Length;

    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_AesCbc(boolean Encrypt,
                                const uint8* Key, uint32 KeyLength,
                                const uint8* Iv,
                                const uint8* Input, uint8* Output, uint32 Length)
{
    (void)Encrypt;
    (void)Key;
    (void)KeyLength;
    (void)Iv;
    (void)Input;
    (void)Output;
    (void)Length;

    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_AesGcm(boolean Encrypt,
                                const uint8* Key, uint32 KeyLength,
                                const uint8* Iv,
                                const uint8* Aad, uint32 AadLength,
                                const uint8* Input, uint32 InputLength,
                                uint8* Output,
                                const uint8* TagIn, uint8* TagOut)
{
    (void)Encrypt;
    (void)Key;
    (void)KeyLength;
    (void)Iv;
    (void)Aad;
    (void)AadLength;
    (void)Input;
    (void)InputLength;
    (void)Output;
    (void)TagIn;
    (void)TagOut;

    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_EccPointMultiply(Crypto_Hw_EccCurveType Curve,
                                          const uint8* Scalar, uint32 ScalarLength,
                                          uint8* ResultPoint)
{
    (void)Curve;
    (void)Scalar;
    (void)ScalarLength;
    (void)ResultPoint;

    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_EccSign(Crypto_Hw_EccCurveType Curve,
                                 const uint8* PrivateKey, uint32 PrivateKeyLength,
                                 const uint8* Digest, uint32 DigestLength,
                                 uint8* Signature, uint32* SignatureLength)
{
    (void)Curve;
    (void)PrivateKey;
    (void)PrivateKeyLength;
    (void)Digest;
    (void)DigestLength;
    (void)Signature;
    (void)SignatureLength;

    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_EccVerify(Crypto_Hw_EccCurveType Curve,
                                   const uint8* PublicKey, uint32 PublicKeyLength,
                                   const uint8* Digest, uint32 DigestLength,
                                   const uint8* Signature, uint32 SignatureLength,
                                   boolean* VerifyResult)
{
    (void)Curve;
    (void)PublicKey;
    (void)PublicKeyLength;
    (void)Digest;
    (void)DigestLength;
    (void)Signature;
    (void)SignatureLength;
    (void)VerifyResult;

    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_Sha256(const uint8* Data, uint32 Length, uint8* Digest)
{
    (void)Data;
    (void)Length;
    (void)Digest;

    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_KeyImport(uint8 SlotId, uint8 KeyType,
                                   const uint8* KeyData, uint16 KeyLength)
{
    (void)SlotId;
    (void)KeyType;
    (void)KeyData;
    (void)KeyLength;

    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_KeyErase(uint8 SlotId)
{
    (void)SlotId;

    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_KeyGetSlotInfo(uint8 SlotId,
                                        uint8* KeyType, uint16* KeyLength,
                                        boolean* Occupied, boolean* Locked)
{
    (void)SlotId;
    (void)KeyType;
    (void)KeyLength;
    (void)Occupied;
    (void)Locked;

    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_RandomInit(void)
{
    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_RandomDeInit(void)
{
    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_RandomGenerate(uint8* Output, uint32 Length, uint32 TimeoutUs)
{
    (void)Output;
    (void)Length;
    (void)TimeoutUs;

    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_RandomReseed(void)
{
    return E_NOT_OK;
}

Std_ReturnType Crypto_Hw_RandomStatus(uint32* EntropyBits, boolean* EntropyValid)
{
    (void)EntropyBits;
    (void)EntropyValid;

    return E_NOT_OK;
}
