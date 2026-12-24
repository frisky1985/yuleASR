/**
 * @file Boot_Hsm.h
 * @brief Boot loader hsm component
 */
#ifndef BOOT_HSM_H
#define BOOT_HSM_H

#include "Boot_Types.h"
#include <stdint.h>

/* Trust-root sizing: the HSM backend authenticates a SHA-256 image digest with
 * an HMAC-SHA256 tag keyed by the device trust root. */
#define BOOT_HSM_HASH_LEN           (32U)
#define BOOT_HSM_SIGNATURE_LEN      (32U)

/**
 * @brief Signature verification backend injected by the platform integrator.
 *        NULL (the default) is fail-closed: Boot_Hsm_VerifySignature() returns
 *        BOOT_E_HSM_INIT instead of claiming a verification result.
 */
typedef Boot_Result (*Boot_Hsm_VerifyBackendType)(const uint8_t *digest,
                                                 uint32_t       digest_len,
                                                 const uint8_t *signature,
                                                 uint32_t       signature_len,
                                                 uint32_t       key_slot);

void Boot_Hsm_InstallVerifyBackend(Boot_Hsm_VerifyBackendType backend);

Boot_Result Boot_Hsm_Init(void);
Boot_Result Boot_Hsm_VerifySignature(const uint8_t *hash,
                                     const uint8_t *signature,
                                     uint32_t       key_slot);
Boot_Result Boot_Hsm_Random(uint8_t *buf, uint32_t len);
boolean Boot_Hsm_IsAvailable(void);


#endif /* BOOT_HSM_H */