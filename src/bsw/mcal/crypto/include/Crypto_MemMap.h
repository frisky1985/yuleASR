/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP i.MX8M Mini
* Dependencies         : ...
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**=================================================================================================
 * @file Crypto_MemMap.h
 * @brief Memory mapping for Crypto Driver
 * @version 1.0.0
 * @date 2026-04-30
 * @author Shanghai Yule Electronics Technology Co., Ltd.
 *==================================================================================================*/

#ifndef CRYPTO_MEMMAP_H
#define CRYPTO_MEMMAP_H

/* `#pragma section` 是 AUTOSAR MemMap 的目标编译器 (Tasking/GHS) 专用写法;
 * 主机 GCC 在 -Werror 下会因未知 pragma 阻断, 故与 clang 分支一样在本头文件
 * 范围内抑制 (不外溢到调用方)。 */
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunknown-pragmas"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunknown-pragmas"
#endif


#ifdef __cplusplus
extern "C" {
#endif

/*==================================================================================================
 *                                        START SECTIONS
 *==================================================================================================*/

#ifdef CRYPTO_START_SEC_CODE
    #undef CRYPTO_START_SEC_CODE
    #undef MEMMAP_ERROR
    /* Map to actual compiler/linker directives */
    #pragma section ".text.Crypto" ax
#endif

#ifdef CRYPTO_START_SEC_CONST_UNSPECIFIED
    #undef CRYPTO_START_SEC_CONST_UNSPECIFIED
    #undef MEMMAP_ERROR
    #pragma section ".rodata.Crypto" a
#endif

#ifdef CRYPTO_START_SEC_VAR_CLEARED_UNSPECIFIED
    #undef CRYPTO_START_SEC_VAR_CLEARED_UNSPECIFIED
    #undef MEMMAP_ERROR
    #pragma section ".bss.Crypto" aw
#endif

#ifdef CRYPTO_START_SEC_VAR_INIT_UNSPECIFIED
    #undef CRYPTO_START_SEC_VAR_INIT_UNSPECIFIED
    #undef MEMMAP_ERROR
    #pragma section ".data.Crypto" aw
#endif

#ifdef CRYPTO_START_SEC_CONFIG_DATA_UNSPECIFIED
    #undef CRYPTO_START_SEC_CONFIG_DATA_UNSPECIFIED
    #undef MEMMAP_ERROR
    #pragma section ".rodata.Crypto.Config" a
#endif

/*==================================================================================================
 *                                        STOP SECTIONS
 *==================================================================================================*/

#ifdef CRYPTO_STOP_SEC_CODE
    #undef CRYPTO_STOP_SEC_CODE
    #undef MEMMAP_ERROR
    #pragma section
#endif

#ifdef CRYPTO_STOP_SEC_CONST_UNSPECIFIED
    #undef CRYPTO_STOP_SEC_CONST_UNSPECIFIED
    #undef MEMMAP_ERROR
    #pragma section
#endif

#ifdef CRYPTO_STOP_SEC_VAR_CLEARED_UNSPECIFIED
    #undef CRYPTO_STOP_SEC_VAR_CLEARED_UNSPECIFIED
    #undef MEMMAP_ERROR
    #pragma section
#endif

#ifdef CRYPTO_STOP_SEC_VAR_INIT_UNSPECIFIED
    #undef CRYPTO_STOP_SEC_VAR_INIT_UNSPECIFIED
    #undef MEMMAP_ERROR
    #pragma section
#endif

#ifdef CRYPTO_STOP_SEC_CONFIG_DATA_UNSPECIFIED
    #undef CRYPTO_STOP_SEC_CONFIG_DATA_UNSPECIFIED
    #undef MEMMAP_ERROR
    #pragma section
#endif

/*==================================================================================================
 *                                        ERROR CHECK
 *==================================================================================================*/
#ifdef MEMMAP_ERROR
    #error "Crypto_MemMap.h: Wrong pragma command or unknown section name"
#endif

#ifdef __cplusplus
}
#endif


#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#endif /* CRYPTO_MEMMAP_H */
