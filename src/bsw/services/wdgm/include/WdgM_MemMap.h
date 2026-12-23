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

/** @file Wdgm_MemMap.h
 * @brief Watchdog Manager memory mapping
 */

#ifndef WDGM_MEMMAP_H
#define WDGM_MEMMAP_H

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


/*============================================================================
 *  CODE SECTIONS
 *===========================================================================*/

#ifdef WDGM_START_SEC_CODE
    #pragma section ".text.Wdgm" ax
    #undef WDGM_START_SEC_CODE
    #undef MEMMAP_ERROR
#endif

#ifdef WDGM_STOP_SEC_CODE
    #pragma section
    #undef WDGM_STOP_SEC_CODE
    #undef MEMMAP_ERROR
#endif

/*============================================================================
 *  CONFIGURATION DATA SECTIONS
 *===========================================================================*/

#ifdef WDGM_START_SEC_CONFIG_DATA_UNSPECIFIED
    #pragma section ".rodata.Wdgm.cfg" a
    #undef WDGM_START_SEC_CONFIG_DATA_UNSPECIFIED
    #undef MEMMAP_ERROR
#endif

#ifdef WDGM_STOP_SEC_CONFIG_DATA_UNSPECIFIED
    #pragma section
    #undef WDGM_STOP_SEC_CONFIG_DATA_UNSPECIFIED
    #undef MEMMAP_ERROR
#endif

/*============================================================================
 *  VAR SECTIONS
 *===========================================================================*/

#ifdef WDGM_START_SEC_VAR_INIT_UNSPECIFIED
    #pragma section ".data.Wdgm" aw
    #undef WDGM_START_SEC_VAR_INIT_UNSPECIFIED
    #undef MEMMAP_ERROR
#endif

#ifdef WDGM_STOP_SEC_VAR_INIT_UNSPECIFIED
    #pragma section
    #undef WDGM_STOP_SEC_VAR_INIT_UNSPECIFIED
    #undef MEMMAP_ERROR
#endif

#ifdef WDGM_START_SEC_VAR_NOINIT_UNSPECIFIED
    #pragma section ".bss.Wdgm" aw
    #undef WDGM_START_SEC_VAR_NOINIT_UNSPECIFIED
    #undef MEMMAP_ERROR
#endif

#ifdef WDGM_STOP_SEC_VAR_NOINIT_UNSPECIFIED
    #pragma section
    #undef WDGM_STOP_SEC_VAR_NOINIT_UNSPECIFIED
    #undef MEMMAP_ERROR
#endif


#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#endif /* WDGM_MEMMAP_H */
