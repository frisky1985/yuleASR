/**********************************************************************************************************************
 * @file       Crypto_Hsm_Backend.h
 * @brief      HSM trust-root backend contract
 * @author     YuleTech AutoSAR Team
 * @version    1.0.0
 * @date       2026-12-24
 * @copyright  Shanghai Yule Electronics Technology Co., Ltd.
 *
 * @description
 *      Function-pointer table (vtable) that a trust-root provider must
 *      implement.  Crypto_Hsm.c owns the state machine and the DET reporting,
 *      the backend owns the key material and the primitives:
 *
 *        - Crypto_Hsm_GetMbedTLSBackend()  host / software reference backend
 *                                          (mbedTLS: AES-GCM, HMAC-SHA256,
 *                                          CTR_DRBG).  Keys are imported into
 *                                          backend-internal slots and zeroized
 *                                          on release.
 *        - Crypto_Hsm_GetS32K3Backend()    NXP S32K3 HSM/HSE driver adapter.
 *
 *      Fail-closed contract: when no backend is installed Crypto_Hsm_Init()
 *      returns E_NOT_OK and every operation is refused with a DET entry.
 *      There is no silent success path.
 *********************************************************************************************************************/

#ifndef CRYPTO_HSM_BACKEND_H
#define CRYPTO_HSM_BACKEND_H

#ifdef __cplusplus
extern "C" {
#endif

/**********************************************************************************************************************
 * INCLUDES
 *********************************************************************************************************************/
#include "Std_Types.h"
#include "Crypto_Types.h"

/**********************************************************************************************************************
 * GLOBAL DATA TYPES AND STRUCTURES
 *********************************************************************************************************************/

/**
 * @brief Trust-root primitives implemented by an HSM backend.
 *
 * All operations receive an opaque handle returned by KeyImport(); plaintext
 * key material never travels through this interface after import.
 */
typedef struct
{
    const char* name; /**< Human readable backend name (diagnostics only) */

    /** @brief Powers up the trust root; E_NOT_OK means "not usable". */
    Std_ReturnType (*Init)(void);

    /** @brief Powers down the trust root and wipes every key slot. */
    void (*DeInit)(void);

    /**
     * @brief Loads an already provisioned key (secure key store) into a slot.
     * @param keyId  Configured Crypto key id.
     * @param handle Receives the opaque handle.
     * @return E_NOT_OK when the backend has no persistent key store.
     */
    Std_ReturnType (*LoadKey)(Crypto_KeyIdType keyId, Crypto_Hsm_KeyHandleType* handle);

    /**
     * @brief Imports plaintext key material into backend-owned storage.
     * @param keyMaterial Key bytes (copied by the backend, caller wipes its copy).
     * @param keyLength   Key length in bytes (1..CRYPTO_HSM_MAX_KEY_MATERIAL).
     * @param handle      Receives the opaque handle.
     */
    Std_ReturnType (*KeyImport)(const uint8* keyMaterial, uint32 keyLength,
                                Crypto_Hsm_KeyHandleType* handle);

    /** @brief Wipes the key slot referenced by @p handle. */
    Std_ReturnType (*KeyRelease)(Crypto_Hsm_KeyHandleType handle);

    /** @brief AES-GCM encryption; @p tag receives CRYPTO_HSM_GCM_TAG_LEN bytes. */
    Std_ReturnType (*AesGcmEncrypt)(Crypto_Hsm_KeyHandleType handle,
                                    const uint8* iv, uint32 ivLength,
                                    const uint8* aad, uint32 aadLength,
                                    const uint8* plain, uint32 plainLength,
                                    uint8* cipher, uint8* tag);

    /** @brief AES-GCM decryption; returns E_NOT_OK when the tag does not verify. */
    Std_ReturnType (*AesGcmDecrypt)(Crypto_Hsm_KeyHandleType handle,
                                    const uint8* iv, uint32 ivLength,
                                    const uint8* aad, uint32 aadLength,
                                    const uint8* cipher, uint32 cipherLength,
                                    const uint8* tag, uint8* plain);

    /**
     * @brief Verifies a MAC over @p data with the key behind @p handle.
     * @return E_OK only when the MAC matches (constant-time comparison).
     */
    Std_ReturnType (*MacVerify)(Crypto_Hsm_KeyHandleType handle,
                                const uint8* data, uint32 dataLength,
                                const uint8* mac, uint32 macLength);

    /** @brief Fills @p output with @p length cryptographically secure random bytes. */
    Std_ReturnType (*Random)(uint8* output, uint32 length);

    /** @brief Known-answer self test; E_NOT_OK means "do not trust this root". */
    Std_ReturnType (*SelfTest)(void);
} Crypto_Hsm_BackendType;

/**********************************************************************************************************************
 * GLOBAL FUNCTION PROTOTYPES
 *********************************************************************************************************************/

/**
 * @brief Installs the trust-root backend (must be called before Crypto_Hsm_Init).
 * @param backend Backend table; every operation pointer must be non-NULL.
 * @return E_OK when installed, E_NOT_OK when NULL/incomplete or already initialised.
 */
Std_ReturnType Crypto_Hsm_InstallBackend(const Crypto_Hsm_BackendType* backend);

/** @brief Returns the installed backend, or NULL_PTR when none was installed. */
const Crypto_Hsm_BackendType* Crypto_Hsm_GetBackend(void);

/** @brief Host/software reference backend (mbedTLS). */
const Crypto_Hsm_BackendType* Crypto_Hsm_GetMbedTLSBackend(void);

/** @brief NXP S32K3 HSM adapter backend. */
const Crypto_Hsm_BackendType* Crypto_Hsm_GetS32K3Backend(void);

#ifdef __cplusplus
}
#endif

#endif /* CRYPTO_HSM_BACKEND_H */
