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
* @file SecOC_MemMap.h
* @brief SecOC memory mapping
*================================================================================================*/

/*==================================================================================================
 *                              SECURE ONBOARD COMMUNICATION (SecOC)
 *==================================================================================================
 * FILENAME: SecOC_MemMap.h
 * AUTOSAR VERSION: R22-11
 *==================================================================================================
 * PROJECT: yuleASR Classic AUTOSAR BSW
 * DESCRIPTION: Memory mapping header file for Secure Onboard Communication module
 *==================================================================================================
 */

#ifndef SECOC_MEMMAP_H
#define SECOC_MEMMAP_H

/* `#pragma section` 为目标编译器 (Tasking/GHS) 专用; 与 clang 分支一致,
 * 仅在主机 GCC 的本头文件范围内抑制 -Wunknown-pragmas (不放宽全局告警)。 */
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunknown-pragmas"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunknown-pragmas"
#endif


/*==================================================================================================
 *                                    MEMORY SECTION MAPPING
 *==================================================================================================*/

#ifdef SECOC_START_SEC_VAR_CLEARED_UNSPECIFIED
    #undef SECOC_START_SEC_VAR_CLEARED_UNSPECIFIED
    #pragma section ".bss.SecOC"
#endif

#ifdef SECOC_STOP_SEC_VAR_CLEARED_UNSPECIFIED
    #undef SECOC_STOP_SEC_VAR_CLEARED_UNSPECIFIED
    #pragma section
#endif

#ifdef SECOC_START_SEC_VAR_INIT_UNSPECIFIED
    #undef SECOC_START_SEC_VAR_INIT_UNSPECIFIED
    #pragma section ".data.SecOC"
#endif

#ifdef SECOC_STOP_SEC_VAR_INIT_UNSPECIFIED
    #undef SECOC_STOP_SEC_VAR_INIT_UNSPECIFIED
    #pragma section
#endif

#ifdef SECOC_START_SEC_CONST_UNSPECIFIED
    #undef SECOC_START_SEC_CONST_UNSPECIFIED
    #pragma section ".rodata.SecOC"
#endif

#ifdef SECOC_STOP_SEC_CONST_UNSPECIFIED
    #undef SECOC_STOP_SEC_CONST_UNSPECIFIED
    #pragma section
#endif

#ifdef SECOC_START_SEC_CODE
    #undef SECOC_START_SEC_CODE
    #pragma section ".text.SecOC"
#endif

#ifdef SECOC_STOP_SEC_CODE
    #undef SECOC_STOP_SEC_CODE
    #pragma section
#endif

#ifdef SECOC_START_SEC_CONFIG_DATA_UNSPECIFIED
    #undef SECOC_START_SEC_CONFIG_DATA_UNSPECIFIED
    #pragma section ".rodata.SecOC.Config"
#endif

#ifdef SECOC_STOP_SEC_CONFIG_DATA_UNSPECIFIED
    #undef SECOC_STOP_SEC_CONFIG_DATA_UNSPECIFIED
    #pragma section
#endif


#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#endif /* SECOC_MEMMAP_H */
