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
/* @req SWS_Dem_00001 @req SWS_Dem_00002 @req SWS_Dem_00003 */

/**
 * @file Ecuc_Dem_PBcfg.c
 * @brief Dem 配置实例（PB 变体）
 *
 * 由 yuleASR Configurator 依据 config/contracts/Dem.contract.json 生成，请勿手改。
 *
 * 变体边界（T3.1 元模型）：Dem 模块变体为 post-build，契约中显式标注
 * variant=post-build 的 post_build.* 参数全部落在本文件；link-time 的容器实例
 * 见 Ecuc_Dem_Lcfg.c，两者互不重复。
 *
 * 独立性：刻意只依赖 <stdint.h>，不使用 Std_Types.h 的别名，使生成物可脱离目标
 * include 路径独立编译（配置实例自洽性门禁）。
 */

/*==================================================================================================
*                                             INCLUDES
==================================================================================================*/
#include <stdint.h>

/*==================================================================================================
*                                    CONFIGURATION TYPES
==================================================================================================*/
/** PB 配置：NvM 持久化块号与存储策略（字段顺序 = 契约 post_build.* 声明顺序） */
typedef struct
{
    uint16_t NvMBlockIdEventStatus;
    uint16_t NvMBlockIdDtcData;
    uint16_t NvMBlockIdFreezeFrame;
    uint16_t NvMBlockIdExtendedData;
    uint8_t  NvMStorageEnabled;
    uint8_t  NvMImmediateStorageThreshold;
} Ecuc_Dem_PBcfgType;

/*==================================================================================================
*                                    EXTERN DECLARATIONS
==================================================================================================*/
/* MISRA C:2012 Rule 8.4：外部链接对象必须先声明后定义。 */
extern const Ecuc_Dem_PBcfgType Ecuc_Dem_PBcfg;

/*==================================================================================================
*                                    CONFIGURATION INSTANCE
==================================================================================================*/
const Ecuc_Dem_PBcfgType Ecuc_Dem_PBcfg =
{
    .NvMBlockIdEventStatus        = 1U,
    .NvMBlockIdDtcData            = 2U,
    .NvMBlockIdFreezeFrame        = 3U,
    .NvMBlockIdExtendedData       = 4U,
    .NvMStorageEnabled            = 1U,
    .NvMImmediateStorageThreshold = 2U
};

/*==================[end of file]===========================================*/
