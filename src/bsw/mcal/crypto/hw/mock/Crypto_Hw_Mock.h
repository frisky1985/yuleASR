/*==================================================================================================
 * Project              : YuleTech AutoSAR BSW
 * Module               : Crypto in-memory backend (test control interface)
 *
 * Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 * SPDX-License-Identifier: MIT
 *================================================================================================*/

/**
 * @file Crypto_Hw_Mock.h
 * @brief Control surface of the in-memory Crypto_Hw provider.
 *
 * The mock never implements real cryptography: it records calls and returns
 * deterministic byte transforms so that a host test can prove which arguments
 * reached the backend and that the generic layer only reports success when
 * the backend did. Every override is reset by Crypto_Hw_MockReset().
 */
#ifndef CRYPTO_HW_MOCK_H
#define CRYPTO_HW_MOCK_H

#include "Std_Types.h"
#include "Crypto_Hw.h"

#ifdef __cplusplus
extern "C" {
#endif

void Crypto_Hw_MockReset(void);

void Crypto_Hw_MockSetCapabilities(boolean SupportsAes, boolean SupportsEcc,
                                   boolean SupportsSha, boolean SupportsKeyStore,
                                   boolean SupportsTrng);

void Crypto_Hw_MockSetInitResult(Std_ReturnType Result);
void Crypto_Hw_MockSetSelfTestResult(Std_ReturnType Result);
void Crypto_Hw_MockSetAesResult(Std_ReturnType Result);
void Crypto_Hw_MockSetEccResult(Std_ReturnType Result);
void Crypto_Hw_MockSetShaResult(Std_ReturnType Result);
void Crypto_Hw_MockSetKeyResult(Std_ReturnType Result);
void Crypto_Hw_MockSetRandomResult(Std_ReturnType Result);
void Crypto_Hw_MockSetRandomInitResult(Std_ReturnType Result);
void Crypto_Hw_MockSetWaitReadyResult(Std_ReturnType Result);
void Crypto_Hw_MockSetFirmwareVersionResult(Std_ReturnType Result);
void Crypto_Hw_MockSetVerifyResult(boolean VerifyResult);
void Crypto_Hw_MockSetEntropy(uint32 EntropyBits, boolean EntropyValid);

uint32 Crypto_Hw_MockGetInitCount(void);
uint32 Crypto_Hw_MockGetDeInitCount(void);
uint32 Crypto_Hw_MockGetSelfTestCount(void);
uint32 Crypto_Hw_MockGetAesCount(void);
uint32 Crypto_Hw_MockGetEccSignCount(void);
uint32 Crypto_Hw_MockGetEccVerifyCount(void);
uint32 Crypto_Hw_MockGetEccPointMultiplyCount(void);
uint32 Crypto_Hw_MockGetShaCount(void);
uint32 Crypto_Hw_MockGetKeyImportCount(void);
uint32 Crypto_Hw_MockGetKeyEraseCount(void);
uint32 Crypto_Hw_MockGetRandomInitCount(void);
uint32 Crypto_Hw_MockGetRandomCount(void);
uint32 Crypto_Hw_MockGetReseedCount(void);
uint32 Crypto_Hw_MockGetWaitReadyCount(void);

boolean Crypto_Hw_MockIsInitialized(void);
boolean Crypto_Hw_MockIsRandomReady(void);

Crypto_Hw_AesModeType Crypto_Hw_MockGetLastAesMode(void);
boolean Crypto_Hw_MockGetLastAesEncrypt(void);
uint32 Crypto_Hw_MockGetLastAesLength(void);
uint8 Crypto_Hw_MockGetLastKeySlot(void);
uint16 Crypto_Hw_MockGetLastKeyLength(void);

#ifdef __cplusplus
}
#endif

#endif /* CRYPTO_HW_MOCK_H */
