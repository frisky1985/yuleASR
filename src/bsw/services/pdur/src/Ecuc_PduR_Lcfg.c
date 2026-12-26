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
/* @req SWS_PduR_00001 @req SWS_PduR_00002 @req SWS_PduR_00003 */

/**
 * @file Ecuc_PduR_Lcfg.c
 * @brief PduR 配置实例（link-time 变体）
 *
 * 由 yuleASR Configurator 依据 config/contracts/PduR.contract.json 生成，请勿手改。
 *
 * 结构说明：契约里 PduRDestPdu 是 PduRRoutingPath 的嵌套容器、路径组通过
 * routing_paths 引用路径实例。生成 C 表时统一扁平化——目的 PDU 与组内路径引用
 * 各自铺成一张顺序表，父记录用 FirstXxxIndex/NumXxx 指向自己的切片；引用取值
 * （如 "PduRRoutingPath.0"）只保留末段实例索引。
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
/** 目的 PDU（字段顺序 = 契约 pdur_dest_pdu.parameters） */
typedef struct
{
    uint16_t DestPduId;
    uint8_t  DestModule;
    uint8_t  TransmitMode;
    uint8_t  TpGateway;
} Ecuc_PduR_DestPduType;

/** 路由路径（字段顺序 = 契约 pdur_routing_path.parameters，后接扁平化索引） */
typedef struct
{
    uint16_t PathId;
    uint16_t SourcePduId;
    uint8_t  SourceModule;
    uint16_t FirstDestIndex;
    uint8_t  NumDestinations;
} Ecuc_PduR_RoutingPathType;

/** 路由路径组 */
typedef struct
{
    uint8_t  GroupId;
    uint8_t  Enabled;
    uint16_t FirstPathRefIndex;
    uint8_t  NumPathRefs;
} Ecuc_PduR_RoutingPathGroupType;

/** link-time 配置聚合 */
typedef struct
{
    const Ecuc_PduR_RoutingPathType      *RoutingPaths;
    uint16_t                              NumRoutingPaths;
    const Ecuc_PduR_DestPduType          *DestPdus;
    uint16_t                              NumDestPdus;
    const Ecuc_PduR_RoutingPathGroupType *RoutingPathGroups;
    uint16_t                              NumRoutingPathGroups;
    const uint16_t                       *GroupPathRefs;
    uint16_t                              NumGroupPathRefs;
} Ecuc_PduR_LcfgType;

/*==================================================================================================
*                                    EXTERN DECLARATIONS
==================================================================================================*/
/* MISRA C:2012 Rule 8.4：外部链接对象必须先声明后定义。 */
extern const Ecuc_PduR_DestPduType Ecuc_PduR_Lcfg_DestPdus[];
extern const Ecuc_PduR_RoutingPathType Ecuc_PduR_Lcfg_RoutingPaths[];
extern const uint16_t Ecuc_PduR_Lcfg_GroupPathRefs[];
extern const Ecuc_PduR_RoutingPathGroupType Ecuc_PduR_Lcfg_RoutingPathGroups[];
extern const Ecuc_PduR_LcfgType Ecuc_PduR_Lcfg;

/*==================================================================================================
*                                    CONFIGURATION INSTANCES
==================================================================================================*/
/** 目的 PDU 扁平表（全部路径的目的 PDU 顺序铺开，共 3 项） */
const Ecuc_PduR_DestPduType Ecuc_PduR_Lcfg_DestPdus[3] =
{
    {
        .DestPduId    = 3U,
        .DestModule   = 60U,
        .TransmitMode = 0U,
        .TpGateway    = 0U
    },
    {
        .DestPduId    = 0U,
        .DestModule   = 100U,
        .TransmitMode = 0U,
        .TpGateway    = 0U
    },
    {
        .DestPduId    = 6U,
        .DestModule   = 61U,
        .TransmitMode = 1U,
        .TpGateway    = 1U
    },
};

/** 路由路径表（共 3 项） */
const Ecuc_PduR_RoutingPathType Ecuc_PduR_Lcfg_RoutingPaths[3] =
{
    {
        .PathId          = 0U,
        .SourcePduId     = 0U,
        .SourceModule    = 100U,
        .FirstDestIndex  = 0U,
        .NumDestinations = 1U
    },
    {
        .PathId          = 1U,
        .SourcePduId     = 3U,
        .SourceModule    = 60U,
        .FirstDestIndex  = 1U,
        .NumDestinations = 1U
    },
    {
        .PathId          = 2U,
        .SourcePduId     = 6U,
        .SourceModule    = 41U,
        .FirstDestIndex  = 2U,
        .NumDestinations = 1U
    },
};

/** 组内路径引用扁平表（引用取末段实例索引，共 3 项） */
const uint16_t Ecuc_PduR_Lcfg_GroupPathRefs[3] =
{
    0U,
    1U,
    2U,
};

/** 路由路径组表（共 1 项） */
const Ecuc_PduR_RoutingPathGroupType Ecuc_PduR_Lcfg_RoutingPathGroups[1] =
{
    {
        .GroupId          = 0U,
        .Enabled          = 1U,
        .FirstPathRefIndex = 0U,
        .NumPathRefs      = 3U
    },
};

/** link-time 配置聚合实例 */
const Ecuc_PduR_LcfgType Ecuc_PduR_Lcfg =
{
    .RoutingPaths        = Ecuc_PduR_Lcfg_RoutingPaths,
    .NumRoutingPaths     = 3U,
    .DestPdus            = Ecuc_PduR_Lcfg_DestPdus,
    .NumDestPdus         = 3U,
    .RoutingPathGroups   = Ecuc_PduR_Lcfg_RoutingPathGroups,
    .NumRoutingPathGroups = 1U,
    .GroupPathRefs       = Ecuc_PduR_Lcfg_GroupPathRefs,
    .NumGroupPathRefs    = 3U
};

/*==================[end of file]===========================================*/
