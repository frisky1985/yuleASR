/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Platform             : chip-independent
 * Dependencies         : Std_Types.h
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

/**
 * @file Crypto_Hw.h
 * @brief Cryptographic hardware backend contract.
 *
 * The generic S32K312 HSM / TRNG layer owns API validation, DET reporting,
 * module and operation state, key-material bookkeeping in the caller context
 * and the operation counter. A provider owns only the silicon operations:
 * accelerator bring-up, AES / ECC / SHA-256 block processing, secure key
 * storage and the entropy source.
 *
 * Register maps, accelerator control words, FIFO handshakes and the
 * BUSY/DONE polling loops are vendor-specific and must not be reimplemented
 * in the generic layer (the previous implementation hard-coded a register
 * map that no in-tree driver backed, so every "successful" operation was
 * produced without any hardware access).
 *
 * Capability flags are static per provider. A provider that cannot drive the
 * cryptographic subsystem (no HSM firmware bound, no vendor driver present)
 * reports FALSE and every operation returns E_NOT_OK; the generic layer then
 * reports DET instead of returning fabricated ciphertext, signatures or
 * random bytes.
 *
 * Tags: GCM encryption writes the tag through TagOut (TagIn ignored, pass
 * NULL_PTR). GCM decryption compares the caller's tag (TagIn) against the
 * computed one and returns E_NOT_OK on mismatch (TagOut ignored, pass
 * NULL_PTR).
 */
#ifndef CRYPTO_HW_H
#define CRYPTO_HW_H

#include "Std_Types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    CRYPTO_HW_AES_MODE_ECB = 0,
    CRYPTO_HW_AES_MODE_CBC,
    CRYPTO_HW_AES_MODE_GCM
} Crypto_Hw_AesModeType;

typedef enum
{
    CRYPTO_HW_ECC_CURVE_P256 = 0,
    CRYPTO_HW_ECC_CURVE_P384
} Crypto_Hw_EccCurveType;

typedef struct
{
    boolean SupportsAes;
    boolean SupportsEcc;
    boolean SupportsSha;
    boolean SupportsKeyStore;
    boolean SupportsTrng;
} Crypto_Hw_CapabilitiesType;

typedef struct
{
    boolean EnableAes;
    boolean EnableEcc;
    boolean EnableSha;
    boolean EnableKeyStore;
    uint32  TimeoutUs;
} Crypto_Hw_ConfigType;

/** Returns the static capability descriptor of the selected provider. */
const Crypto_Hw_CapabilitiesType* Crypto_Hw_GetCapabilities(void);

/** Brings up the accelerators and secure key storage selected in ConfigPtr. */
Std_ReturnType Crypto_Hw_Init(const Crypto_Hw_ConfigType* ConfigPtr);

/** Releases the accelerators and wipes provider-side key material. */
Std_ReturnType Crypto_Hw_DeInit(void);

/** Runs the provider's known-answer / health self test. */
Std_ReturnType Crypto_Hw_SelfTest(void);

/** Reads the HSM firmware version (4 bytes). */
Std_ReturnType Crypto_Hw_GetFirmwareVersion(uint8* Version);

/** Clears a latched provider error. */
Std_ReturnType Crypto_Hw_ClearError(void);

/** Waits for the accelerator to become idle. */
Std_ReturnType Crypto_Hw_WaitReady(uint32 TimeoutUs);

/** AES-ECB over complete blocks (Length multiple of 16). */
Std_ReturnType Crypto_Hw_AesEcb(boolean Encrypt,
                                const uint8* Key, uint32 KeyLength,
                                const uint8* Input, uint8* Output, uint32 Length);

/** AES-CBC over complete blocks, starting from the caller's IV. */
Std_ReturnType Crypto_Hw_AesCbc(boolean Encrypt,
                                const uint8* Key, uint32 KeyLength,
                                const uint8* Iv,
                                const uint8* Input, uint8* Output, uint32 Length);

/** AES-GCM (96-bit IV); encrypt writes TagOut, decrypt verifies TagIn. */
Std_ReturnType Crypto_Hw_AesGcm(boolean Encrypt,
                                const uint8* Key, uint32 KeyLength,
                                const uint8* Iv,
                                const uint8* Aad, uint32 AadLength,
                                const uint8* Input, uint32 InputLength,
                                uint8* Output,
                                const uint8* TagIn, uint8* TagOut);

/** ECC scalar multiplication (Q = d * G). */
Std_ReturnType Crypto_Hw_EccPointMultiply(Crypto_Hw_EccCurveType Curve,
                                          const uint8* Scalar, uint32 ScalarLength,
                                          uint8* ResultPoint);

/** ECDSA sign; SignatureLength receives the written length (2 * key length). */
Std_ReturnType Crypto_Hw_EccSign(Crypto_Hw_EccCurveType Curve,
                                 const uint8* PrivateKey, uint32 PrivateKeyLength,
                                 const uint8* Digest, uint32 DigestLength,
                                 uint8* Signature, uint32* SignatureLength);

/** ECDSA verify; VerifyResult receives TRUE only when the signature is valid. */
Std_ReturnType Crypto_Hw_EccVerify(Crypto_Hw_EccCurveType Curve,
                                   const uint8* PublicKey, uint32 PublicKeyLength,
                                   const uint8* Digest, uint32 DigestLength,
                                   const uint8* Signature, uint32 SignatureLength,
                                   boolean* VerifyResult);

/** One-shot SHA-256. */
Std_ReturnType Crypto_Hw_Sha256(const uint8* Data, uint32 Length, uint8* Digest);

/** Stores a key in the secure key storage slot. */
Std_ReturnType Crypto_Hw_KeyImport(uint8 SlotId, uint8 KeyType,
                                   const uint8* KeyData, uint16 KeyLength);

/** Erases a key slot. */
Std_ReturnType Crypto_Hw_KeyErase(uint8 SlotId);

/** Reads the occupancy / lock state of a key slot. */
Std_ReturnType Crypto_Hw_KeyGetSlotInfo(uint8 SlotId,
                                        uint8* KeyType, uint16* KeyLength,
                                        boolean* Occupied, boolean* Locked);

/** Brings up the entropy source. */
Std_ReturnType Crypto_Hw_RandomInit(void);

/** Releases the entropy source. */
Std_ReturnType Crypto_Hw_RandomDeInit(void);

/** Fills Output with Length random bytes, waiting at most TimeoutUs. */
Std_ReturnType Crypto_Hw_RandomGenerate(uint8* Output, uint32 Length, uint32 TimeoutUs);

/** Forces a reseed of the entropy pool. */
Std_ReturnType Crypto_Hw_RandomReseed(void);

/** Reports the available entropy and its validity. */
Std_ReturnType Crypto_Hw_RandomStatus(uint32* EntropyBits, boolean* EntropyValid);

#ifdef __cplusplus
}
#endif

#endif /* CRYPTO_HW_H */
