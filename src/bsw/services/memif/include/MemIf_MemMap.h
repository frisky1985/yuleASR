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
* @file MemIf_MemMap.h
* @brief MemIf memory mapping
*================================================================================================*/

/*==================================================================================================
 *                                MEMORY INTERFACE (MemIf)
 *==================================================================================================
 * FILENAME: MemIf_MemMap.h
 * AUTOSAR VERSION: R22-11
 *==================================================================================================
 * PROJECT: yuleASR Classic AUTOSAR BSW
 * DESCRIPTION: Memory mapping header file for Memory Interface module
 *==================================================================================================
 */

#ifndef MEMIF_MEMMAP_H
#define MEMIF_MEMMAP_H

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


/*==================================================================================================
 *                                    MEMORY SECTION MAPPING
 *==================================================================================================*/

#ifdef MEMIF_START_SEC_VAR_CLEARED_UNSPECIFIED
    #undef MEMIF_START_SEC_VAR_CLEARED_UNSPECIFIED
    #pragma section ".bss.MemIf"
#endif

#ifdef MEMIF_STOP_SEC_VAR_CLEARED_UNSPECIFIED
    #undef MEMIF_STOP_SEC_VAR_CLEARED_UNSPECIFIED
    #pragma section
#endif

#ifdef MEMIF_START_SEC_VAR_INIT_UNSPECIFIED
    #undef MEMIF_START_SEC_VAR_INIT_UNSPECIFIED
    #pragma section ".data.MemIf"
#endif

#ifdef MEMIF_STOP_SEC_VAR_INIT_UNSPECIFIED
    #undef MEMIF_STOP_SEC_VAR_INIT_UNSPECIFIED
    #pragma section
#endif

#ifdef MEMIF_START_SEC_CONST_UNSPECIFIED
    #undef MEMIF_START_SEC_CONST_UNSPECIFIED
    #pragma section ".rodata.MemIf"
#endif

#ifdef MEMIF_STOP_SEC_CONST_UNSPECIFIED
    #undef MEMIF_STOP_SEC_CONST_UNSPECIFIED
    #pragma section
#endif

#ifdef MEMIF_START_SEC_CODE
    #undef MEMIF_START_SEC_CODE
    #pragma section ".text.MemIf"
#endif

#ifdef MEMIF_STOP_SEC_CODE
    #undef MEMIF_STOP_SEC_CODE
    #pragma section
#endif

#ifdef MEMIF_START_SEC_CONFIG_DATA_UNSPECIFIED
    #undef MEMIF_START_SEC_CONFIG_DATA_UNSPECIFIED
    #pragma section ".rodata.MemIf.Config"
#endif

#ifdef MEMIF_STOP_SEC_CONFIG_DATA_UNSPECIFIED
    #undef MEMIF_STOP_SEC_CONFIG_DATA_UNSPECIFIED
    #pragma section
#endif


#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#endif /* MEMIF_MEMMAP_H */
