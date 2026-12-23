/*==================================================================================================
* Project              : YuleTech AutoSAR BSW
* Platform             : NXP i.MX8M Mini
* Dependencies         : Can
*
* Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
* All rights reserved.
*
* SPDX-License-Identifier: MIT
*
*================================================================================================*/

/**
 * @file CanIf_Lcfg.c
 * @brief CAN Interface Link-Time Configuration
 */

#include "CanIf.h"
#include "CanIf_Cfg.h"

/* Controller Configuration */
static const CanIf_ControllerConfigType CanIf_Controllers[1] = {
    {
        .ControllerId = 0U,
        .BaudRate = 500000U,
        .BaudRateConfig = 0U,
        .DefaultMode = CANIF_CS_STOPPED,
        .WakeupSupport = TRUE,
        .WakeupNotification = FALSE,
        .BusOffNotification = FALSE,
        .ErrorNotification = FALSE
    }
};

/* Receive Hardware Object Handles */
static const CanIf_HrhConfigType CanIf_HrhConfigs[2] = {
    {
        .Hrh = 0U,
        .ControllerId = 0U,
        .SoftwareFiltering = TRUE
    },
    {
        .Hrh = 1U,
        .ControllerId = 0U,
        .SoftwareFiltering = TRUE
    }
};

/* Transmit Hardware Object Handles */
static const CanIf_HthConfigType CanIf_HthConfigs[2] = {
    {
        .Hth = 0U,
        .ControllerId = 0U
    },
    {
        .Hth = 1U,
        .ControllerId = 0U
    }
};

/* Transmit L-PDU Configuration */
static const CanIf_TxPduConfigType CanIf_TxPdus[4] = {
    {
        .PduId = 0U,
        .CanId = 256U,
        .CanIdType = CANIF_CANID_TYPE_STANDARD,
        .Hth = 0U,
        .ControllerId = 0U,
        .Length = 8U,
        .TxConfirmation = TRUE,
        .UserType = FALSE,
        .FdFrame = FALSE
    },
    {
        .PduId = 1U,
        .CanId = 512U,
        .CanIdType = CANIF_CANID_TYPE_STANDARD,
        .Hth = 0U,
        .ControllerId = 0U,
        .Length = 4U,
        .TxConfirmation = TRUE,
        .UserType = FALSE,
        .FdFrame = FALSE
    },
    {
        .PduId = 2U,
        .CanId = 768U,
        .CanIdType = CANIF_CANID_TYPE_STANDARD,
        .Hth = 1U,
        .ControllerId = 0U,
        .Length = 2U,
        .TxConfirmation = TRUE,
        .UserType = FALSE,
        .FdFrame = FALSE
    },
    {
        .PduId = 3U,
        .CanId = 1792U,
        .CanIdType = CANIF_CANID_TYPE_STANDARD,
        .Hth = 1U,
        .ControllerId = 0U,
        .Length = 8U,
        .TxConfirmation = TRUE,
        .UserType = FALSE,
        .FdFrame = FALSE
    }
};

/* Receive L-PDU Configuration */
static const CanIf_RxPduConfigType CanIf_RxPdus[4] = {
    {
        .PduId = 0U,
        .CanId = 336U,
        .CanIdMask = 2047U,
        .CanIdType = CANIF_CANID_TYPE_STANDARD,
        .Hrh = 0U,
        .ControllerId = 0U,
        .Length = 2U,
        .RxIndication = TRUE
    },
    {
        .PduId = 1U,
        .CanId = 592U,
        .CanIdMask = 2047U,
        .CanIdType = CANIF_CANID_TYPE_STANDARD,
        .Hrh = 0U,
        .ControllerId = 0U,
        .Length = 4U,
        .RxIndication = TRUE
    },
    {
        .PduId = 2U,
        .CanId = 848U,
        .CanIdMask = 2047U,
        .CanIdType = CANIF_CANID_TYPE_STANDARD,
        .Hrh = 1U,
        .ControllerId = 0U,
        .Length = 4U,
        .RxIndication = TRUE
    },
    {
        .PduId = 3U,
        .CanId = 1536U,
        .CanIdMask = 2047U,
        .CanIdType = CANIF_CANID_TYPE_STANDARD,
        .Hrh = 1U,
        .ControllerId = 0U,
        .Length = 8U,
        .RxIndication = TRUE
    }
};

/* Configuration */
const CanIf_ConfigType CanIf_Config = {
    .Controllers = CanIf_Controllers,
    .NumControllers = 1U,
    .HrhConfigs = CanIf_HrhConfigs,
    .NumHrhConfigs = 2U,
    .HthConfigs = CanIf_HthConfigs,
    .NumHthConfigs = 2U,
    .TxPdus = CanIf_TxPdus,
    .NumTxPdus = 4U,
    .RxPdus = CanIf_RxPdus,
    .NumRxPdus = 4U,
    .DevErrorDetect = TRUE,
    .VersionInfoApi = TRUE,
    .DLCCheck = TRUE,
    .SoftwareFilter = TRUE,
    .ReadRxPduDataApi = TRUE,
    .ReadTxPduNotifyStatusApi = FALSE,
    .ReadRxPduNotifyStatusApi = FALSE
};
