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
/* @req SWS_NvM_00001 @req SWS_NvM_00002 @req SWS_NvM_00003 */

/**
 * @file Ecuc_NvM_Lcfg.c
 * @brief NvM 配置实例（link-time 变体）
 *
 * 由 yuleASR Configurator 依据 config/contracts/NvM.contract.json 生成，请勿手改。
 *
 * 变体边界（T3.1 元模型）：NvM 模块变体为 link-time，NvMBlock 容器实例在本文件
 * 展开成块描述表；block_size / management_type / priority / immediate_data 四个
 * 参数在契约中显式标注 variant=link-time，同样只出现在这里，不回写 NvM_Cfg.h 宏。
 *
 * 独立性：刻意只依赖 <stdint.h>，使生成物可脱离目标 include 路径独立编译。
 */

/*==================================================================================================
*                                             INCLUDES
==================================================================================================*/
#include <stdint.h>

/*==================================================================================================
*                                    CONFIGURATION TYPES
==================================================================================================*/
/** 块描述（字段顺序 = 契约 nvm_block.parameters） */
typedef struct
{
    uint16_t BlockId;
    uint16_t BlockSize;
    uint8_t  DatasetIndex;
    uint8_t  ManagementType;
    uint8_t  Priority;
    uint8_t  WriteProtection;
    uint8_t  CrcEnabled;
    uint8_t  RamBlockCrc;
    uint8_t  ImmediateData;
    uint8_t  ResistantToChangedSoftware;
} Ecuc_NvM_BlockType;

/** link-time 配置聚合 */
typedef struct
{
    const Ecuc_NvM_BlockType *Blocks;
    uint16_t                  NumBlocks;
} Ecuc_NvM_LcfgType;

/*==================================================================================================
*                                    EXTERN DECLARATIONS
==================================================================================================*/
/* MISRA C:2012 Rule 8.4：外部链接对象必须先声明后定义。 */
extern const Ecuc_NvM_BlockType Ecuc_NvM_Lcfg_Blocks[];
extern const Ecuc_NvM_LcfgType Ecuc_NvM_Lcfg;

/*==================================================================================================
*                                    CONFIGURATION INSTANCES
==================================================================================================*/
/** 块实例（配置实例数 3，上限见 NVM_NUM_BLOCKS） */
const Ecuc_NvM_BlockType Ecuc_NvM_Lcfg_Blocks[3] =
{
    {
        .BlockId                   = 1U,
        .BlockSize                 = 64U,
        .DatasetIndex              = 0U,
        .ManagementType            = 0U,
        .Priority                  = 1U,
        .WriteProtection           = 0U,
        .CrcEnabled                = 1U,
        .RamBlockCrc               = 1U,
        .ImmediateData             = 0U,
        .ResistantToChangedSoftware = 0U
    },
    {
        .BlockId                   = 2U,
        .BlockSize                 = 256U,
        .DatasetIndex              = 0U,
        .ManagementType            = 0U,
        .Priority                  = 2U,
        .WriteProtection           = 0U,
        .CrcEnabled                = 1U,
        .RamBlockCrc               = 1U,
        .ImmediateData             = 0U,
        .ResistantToChangedSoftware = 1U
    },
    {
        .BlockId                   = 3U,
        .BlockSize                 = 512U,
        .DatasetIndex              = 0U,
        .ManagementType            = 0U,
        .Priority                  = 1U,
        .WriteProtection           = 0U,
        .CrcEnabled                = 1U,
        .RamBlockCrc               = 1U,
        .ImmediateData             = 1U,
        .ResistantToChangedSoftware = 0U
    }
};

/** link-time 配置聚合实例 */
const Ecuc_NvM_LcfgType Ecuc_NvM_Lcfg =
{
    .Blocks    = Ecuc_NvM_Lcfg_Blocks,
    .NumBlocks = 3U
};

/*==================[end of file]===========================================*/
