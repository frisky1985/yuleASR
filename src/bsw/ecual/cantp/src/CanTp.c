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

/**
 * @file CanTp.c
 * @brief CAN Transport Protocol implementation (ISO 15765-2)
 * @version 1.0.0
 * @date 2026-04-14
 * @author Shanghai Yule Electronics Technology Co., Ltd.
 */

#include "CanTp.h"
#include "CanTp_Cfg.h"
#include "CanIf.h"
#include "PduR.h"
#include "Det.h"

#define CANTP_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

/* Channel state definitions */
typedef enum {
    CANTP_CH_IDLE = 0,
    CANTP_CH_TX_SF,         /* Transmitting Single Frame */
    CANTP_CH_TX_FF,         /* Transmitting First Frame */
    CANTP_CH_TX_CF,         /* Transmitting Consecutive Frames */
    CANTP_CH_RX_SF,         /* Receiving Single Frame */
    CANTP_CH_RX_FF,         /* Receiving First Frame */
    CANTP_CH_RX_CF,         /* Receiving Consecutive Frames */
    CANTP_CH_TX_WAIT_FC,    /* Waiting for Flow Control */
    CANTP_CH_RX_WAIT_FC     /* Waiting to send Flow Control */
} CanTp_ChannelStateType;

/* Rx frame queue constants (AD5): CanTp_RxIndication only copies received
 * frames into this queue, CanTp_MainFunction dequeues them and performs the
 * protocol handling - no protocol work happens in ISR context. */
#define CANTP_RX_QUEUE_DEPTH        (4U)
#define CANTP_RX_QUEUE_MAX_SDULEN   (64U)   /* covers the maximum CAN FD payload */
#define CANTP_RX_QUEUE_MAX_METADATA (4U)

/* Channel runtime structure */
typedef struct {
    CanTp_ChannelStateType State;
    PduIdType ActiveNsduId;
    uint16 DataLength;
    uint16 DataIndex;
    uint8 SequenceNumber;
    uint8 BlockSize;
    uint8 STmin;
    uint8 WftCounter;
    uint16 Timer;
    uint16 StMinTimerMs;                           /* STmin (N_Cs) separation countdown in milliseconds */
    boolean StMinActive;                           /* TRUE while the STmin separation time gates the next CF */
    uint8 Buffer[CANTP_CHANNEL_BUFFER_SIZE];       /* Temporary buffer for frame data */
    boolean TxConfirmed;
    boolean RxIndicated;
    const CanTp_TxNsduConfigType* TxNsduConfig;  /* Pointer to Tx NSDU config (for Tx operations) */
    const CanTp_RxNsduConfigType* RxNsduConfig;  /* Pointer to Rx NSDU config (for Rx operations) */
    uint8 TxMetaData[CANTP_RX_QUEUE_MAX_METADATA];  /* MetaData supplied by the upper layer at CanTp_Transmit */
    boolean TxMetaDataValid;
    uint8 RxMetaData[CANTP_RX_QUEUE_MAX_METADATA];  /* MetaData saved from the received FF (MIXED/NORMALFIXED addressing) */
    boolean RxMetaDataValid;
} CanTp_ChannelRuntimeType;

/* Rx frame queue element: one received CAN frame plus its addressing MetaData */
typedef struct {
    PduIdType     RxPduId;
    uint8         SduData[CANTP_RX_QUEUE_MAX_SDULEN];
    PduLengthType SduLength;
    boolean       MetaDataValid;
    uint8         MetaData[CANTP_RX_QUEUE_MAX_METADATA];
} CanTp_RxQueueEntryType;

static boolean CanTp_Initialized = FALSE;
static const CanTp_ConfigType* CanTp_ConfigPtr = NULL_PTR;
static CanTp_ChannelRuntimeType CanTp_ChannelRuntime[CANTP_MAX_CHANNEL_CNT];

/* Rx frame queue state (single producer in CanTp_RxIndication, single consumer in CanTp_MainFunction) */
static CanTp_RxQueueEntryType CanTp_RxQueue[CANTP_RX_QUEUE_DEPTH];
static uint8 CanTp_RxQueueHead = 0U;   /* next write index */
static uint8 CanTp_RxQueueTail = 0U;   /* next read index */
static uint8 CanTp_RxQueueCount = 0U;  /* number of queued entries */

/* Last received addressing MetaData (MIXED / NORMALFIXED formats); the transmit
 * path uses it to construct the reply MetaData for the same addressing format. */
static uint8 CanTp_LastRxMetaData[CANTP_RX_QUEUE_MAX_METADATA] = {0U, 0U, 0U, 0U};
static boolean CanTp_LastRxMetaDataValid = FALSE;

/* ISO-TP Frame Constants */
#define CANTP_PCI_TYPE_MASK             (0xF0U)
#define CANTP_PCI_TYPE_SF               (0x00U)  /* Single Frame */
#define CANTP_PCI_TYPE_FF               (0x10U)  /* First Frame */
#define CANTP_PCI_TYPE_CF               (0x20U)  /* Consecutive Frame */
#define CANTP_PCI_TYPE_FC               (0x30U)  /* Flow Control */
#define CANTP_PCI_SF_DL_MASK            (0x0FU)
#define CANTP_PCI_FF_DL_MASK            (0x0FU)
#define CANTP_PCI_CF_SN_MASK            (0x0FU)
#define CANTP_PCI_FC_FS_MASK            (0x0FU)
#define CANTP_MAX_SF_DATA_LEN           (7U)     /* 7 bytes for standard CAN */
#define CANTP_MAX_FF_DATA_LEN           (6U)     /* 6 bytes in First Frame */
#define CANTP_MAX_CF_DATA_LEN           (7U)     /* 7 bytes per Consecutive Frame */

#define CANTP_START_SEC_CODE
#include "MemMap.h"

/*==================================================================================================
*                                    CONFIGURATION ACCESS HELPERS
*==================================================================================================*/
/**
 * @brief Get Tx NSDU configuration for a given Tx SDU ID
 * @param txSduId Tx SDU ID
 * @return Pointer to Tx NSDU configuration, or NULL_PTR if invalid
 */
/** @req SWS_CanTp_00101 */
static const CanTp_TxNsduConfigType* CanTp_GetTxNsduConfig(PduIdType txSduId)
{
    if (CanTp_ConfigPtr == NULL_PTR) {
        return NULL_PTR;
    }
    
    /* Search through all channels for the matching Tx NSDU config */
    for (uint8 ch = 0U; ch < CanTp_ConfigPtr->NumChannels; ch++) {
        const CanTp_ChannelConfigType* chConfig = &CanTp_ConfigPtr->ChannelConfigs[ch];
        for (uint8 i = 0U; i < chConfig->NumTxNsdu; i++) {
            if (chConfig->TxNsduConfigs[i].CanTpTxNPduConfirmationId == txSduId) {
                return &chConfig->TxNsduConfigs[i];
            }
        }
    }
    return NULL_PTR;
}

/**
 * @brief Get Rx NSDU configuration for a given Rx SDU ID
 * @param rxSduId Rx SDU ID
 * @return Pointer to Rx NSDU configuration, or NULL_PTR if invalid
 */
/** @req SWS_CanTp_00102 */
static const CanTp_RxNsduConfigType* CanTp_GetRxNsduConfig(PduIdType rxSduId)
{
    if (CanTp_ConfigPtr == NULL_PTR) {
        return NULL_PTR;
    }
    
    /* Search through all channels for the matching Rx NSDU config */
    for (uint8 ch = 0U; ch < CanTp_ConfigPtr->NumChannels; ch++) {
        const CanTp_ChannelConfigType* chConfig = &CanTp_ConfigPtr->ChannelConfigs[ch];
        for (uint8 i = 0U; i < chConfig->NumRxNsdu; i++) {
            if (chConfig->RxNsduConfigs[i].CanTpRxNPduId == rxSduId) {
                return &chConfig->RxNsduConfigs[i];
            }
        }
    }
    return NULL_PTR;
}

/**
 * @brief CanTp_ResetChannel - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_ResetChannel function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00103 */
static void CanTp_ResetChannel(CanTp_ChannelType Channel)
{
    if (Channel < CANTP_MAX_CHANNEL_CNT) {
        CanTp_ChannelRuntime[Channel].State = CANTP_CH_IDLE;
        CanTp_ChannelRuntime[Channel].ActiveNsduId = CANTP_INVALID_CHANNEL_ID;
        CanTp_ChannelRuntime[Channel].DataLength = 0U;
        CanTp_ChannelRuntime[Channel].DataIndex = 0U;
        CanTp_ChannelRuntime[Channel].SequenceNumber = 0U;
        CanTp_ChannelRuntime[Channel].BlockSize = 0U;
        CanTp_ChannelRuntime[Channel].STmin = 0U;
        CanTp_ChannelRuntime[Channel].WftCounter = 0U;
        CanTp_ChannelRuntime[Channel].Timer = 0U;
        CanTp_ChannelRuntime[Channel].StMinTimerMs = 0U;
        CanTp_ChannelRuntime[Channel].StMinActive = FALSE;
        CanTp_ChannelRuntime[Channel].TxConfirmed = FALSE;
        CanTp_ChannelRuntime[Channel].RxIndicated = FALSE;
        CanTp_ChannelRuntime[Channel].TxNsduConfig = NULL_PTR;
        CanTp_ChannelRuntime[Channel].RxNsduConfig = NULL_PTR;
        CanTp_ChannelRuntime[Channel].TxMetaDataValid = FALSE;
        CanTp_ChannelRuntime[Channel].RxMetaDataValid = FALSE;
        for (uint8 i = 0U; i < CANTP_RX_QUEUE_MAX_METADATA; i++) {
            CanTp_ChannelRuntime[Channel].TxMetaData[i] = 0U;
            CanTp_ChannelRuntime[Channel].RxMetaData[i] = 0U;
        }
    }
}

static CanTp_ChannelType CanTp_FindFreeChannel(void)
{
    for (uint8 i = 0U; i < CANTP_MAX_CHANNEL_CNT; i++) {
        if (CanTp_ChannelRuntime[i].State == CANTP_CH_IDLE) {
            return (CanTp_ChannelType)i;
        }
    }
    return CANTP_INVALID_CHANNEL_ID;  /* No free channel */
}

/*==================================================================================================
*                                    FRAME LENGTH AND STmin HELPERS
*==================================================================================================*/
/**
 * @brief Check whether a channel is configured for CAN FD frame lengths
 * @param Channel Channel ID
 * @return TRUE if the channel accepts CAN FD frame lengths, FALSE otherwise (classic CAN)
 */
static boolean CanTp_IsChannelFd(CanTp_ChannelType Channel)
{
    if (CanTp_ConfigPtr != NULL_PTR) {
        for (uint8 ch = 0U; ch < CanTp_ConfigPtr->NumChannels; ch++) {
            if (CanTp_ConfigPtr->ChannelConfigs[ch].ChannelId == Channel) {
                return CanTp_ConfigPtr->ChannelConfigs[ch].CanFdEnabled;
            }
        }
    }
    return FALSE;  /* Unconfigured channels use classic CAN semantics */
}

/**
 * @brief Check if a CAN frame payload length is valid
 * @param Length Frame length in bytes
 * @param FdEnabled TRUE for CAN FD channel, FALSE for classic CAN channel
 * @return TRUE if Length is a valid frame length for the channel type
 */
static boolean CanTp_IsValidFrameLength(uint16 Length, boolean FdEnabled)
{
    if (FdEnabled == TRUE) {
        /* CAN FD valid payload lengths: 0..8 bytes plus 12/16/20/24/32/48/64 bytes */
        switch (Length) {
            case 0U:
            case 1U:
            case 2U:
            case 3U:
            case 4U:
            case 5U:
            case 6U:
            case 7U:
            case 8U:
            case 12U:
            case 16U:
            case 20U:
            case 24U:
            case 32U:
            case 48U:
            case 64U:
                return TRUE;
            default:
                return FALSE;
        }
    }
    return (Length <= CANTP_CAN_FRAME_LENGTH) ? TRUE : FALSE;  /* Classic CAN: 0..8 bytes */
}

/**
 * @brief Extract the PCI frame type from the first frame byte
 * @param PciByte First byte of the received frame
 * @return PCI type (CANTP_PCI_TYPE_SF / _FF / _CF / _FC)
 */
static uint8 CanTp_GetFramePCIType(uint8 PciByte)
{
    return (uint8)(PciByte & CANTP_PCI_TYPE_MASK);
}

/**
 * @brief Unified RX frame DLC validation for SF/FF/CF/FC (replaces the scattered length checks)
 * @param FrameType      PCI frame type (CANTP_PCI_TYPE_SF / _FF / _CF / _FC)
 * @param FrameLength    Received frame length (DLC)
 * @param ExpectedDataLen Frame type dependent expectation:
 *                       SF -> SF_DL value, FF -> FF_DL value,
 *                       CF -> number of payload bytes about to be copied,
 *                       FC -> unused (pass 0)
 * @param FdEnabled      TRUE for a CAN FD channel, FALSE for classic CAN
 * @param PaddingActive  TRUE when the related NSDU has padding activation enabled
 * @return TRUE when the frame length is consistent and the frame may be processed
 * @details Centralizes:
 *          - the CAN FD frame length table (via CanTp_IsValidFrameLength), and
 *          - the padding activation rule: with padding activated, the fixed-layout
 *            frames (FF/CF/FC) must fill the classic CAN frame; a shorter frame is
 *            a protocol violation. SF is exempt because SF_DL self-describes the
 *            payload and any trailing bytes are padding regardless of the declared
 *            DLC (legacy acceptance behaviour). For CAN FD, valid DLC values are
 *            already padded to the FD length set, so the first rule covers padding.
 */
static boolean CanTp_CheckRxFrameDL(uint8 FrameType, PduLengthType FrameLength, uint16 ExpectedDataLen,
                                    boolean FdEnabled, boolean PaddingActive)
{
    if (FrameLength > 0xFFFFU) {
        return FALSE;  /* DLC is far beyond any valid CAN / CAN FD frame */
    }
    const uint16 frameLen = (uint16)FrameLength;

    /* Common rule: the DLC must be a valid frame length for the channel type */
    if (CanTp_IsValidFrameLength(frameLen, FdEnabled) != TRUE) {
        return FALSE;
    }

    switch (FrameType) {
        case CANTP_PCI_TYPE_SF:
            /* SF_DL must request 1..7 data bytes (classic layout used by this implementation) */
            if ((ExpectedDataLen == 0U) || (ExpectedDataLen > CANTP_MAX_SF_DATA_LEN)) {
                return FALSE;
            }
            break;

        case CANTP_PCI_TYPE_FF:
            /* FF_DL must exceed the SF capacity and fit the channel message length limit */
            if ((ExpectedDataLen <= CANTP_MAX_SF_DATA_LEN) ||
                (ExpectedDataLen > ((FdEnabled == TRUE) ? CANTP_CANFD_MAX_MESSAGE_LENGTH : CANTP_MAX_MESSAGE_LENGTH))) {
                return FALSE;
            }
            break;

        case CANTP_PCI_TYPE_CF:
            /* The frame must actually carry the payload bytes that are about to be copied */
            if (((PduLengthType)ExpectedDataLen + 1U) > FrameLength) {
                return FALSE;
            }
            break;

        case CANTP_PCI_TYPE_FC:
            /* FS/BS/STmin bytes must be present */
            if (frameLen < 3U) {
                return FALSE;
            }
            break;

        default:
            return FALSE;
    }

    /* Padding activation rule for the fixed-layout frames on classic CAN */
    if ((PaddingActive == TRUE) && (FdEnabled == FALSE) &&
        (FrameType != CANTP_PCI_TYPE_SF) && (frameLen != CANTP_CAN_FRAME_LENGTH)) {
        return FALSE;
    }

    return TRUE;
}

/**
 * @brief Validate the padding area of a received classic CAN frame
 * @param SduDataPtr Frame bytes
 * @param SduLength  Frame DLC
 * @param PadStart   Byte index where the padding area starts
 * @return TRUE when every byte from PadStart to the end of the frame carries
 *         CANTP_PADDING_BYTE_VALUE, or when there is nothing to validate
 * @details Only classic 8-byte frames are validated: CAN FD frames carry
 *          payload in the trailing bytes (no classic padding positions) and
 *          shorter/odd DLCs are already length-checked by
 *          CanTp_CheckRxFrameDL. A padding mismatch is reported by the caller
 *          as CANTP_E_RX_UNEXP_PADDING; whether the frame is dropped is
 *          decided by CANTP_REJECT_INVALID_PADDING.
 */
static boolean CanTp_CheckRxPaddingFrom(const uint8* SduDataPtr, PduLengthType SduLength, PduLengthType PadStart)
{
    if ((SduDataPtr == NULL_PTR) || (SduLength != (PduLengthType)CANTP_CAN_FRAME_LENGTH)) {
        return TRUE;    /* Exempt: only classic 8-byte frames carry padding */
    }
    while (PadStart < SduLength) {
        if (SduDataPtr[PadStart] != (uint8)CANTP_PADDING_BYTE_VALUE) {
            return FALSE;
        }
        PadStart++;
    }
    return TRUE;
}

/**
 * @brief Convert the STmin byte from a Flow Control frame to a separation countdown in ms
 * @param StMin STmin value from the FC frame
 * @return Separation time in ms
 */
static uint16 CanTp_EncodeStMinMs(uint8 StMin)
{
    if ((StMin >= 0xF1U) && (StMin <= 0xF9U)) {
        return 1U;  /* 100..900 us values are rounded up to the 1 ms timer resolution */
    }
    if (StMin <= 0x7FU) {
        return (uint16)StMin;  /* 0..127 ms */
    }
    return 0U;  /* Reserved values: no separation time */
}

/*==================================================================================================
*                                    RX FRAME QUEUE (AD5)
==================================================================================================*/
/**
 * @brief Enqueue a frame received in CanTp_RxIndication (ISR context)
 * @param RxPduId    CAN IF Rx PDU ID
 * @param PduInfoPtr received PDU info (SduDataPtr guaranteed non-NULL by the caller)
 * @return TRUE when the frame was queued, FALSE when the queue is full
 * @details For MIXED / NORMALFIXED addressed Rx NSDUs the addressing MetaData is
 *          extracted from MetaDataPtr and travels with the queue element:
 *          - CANTP_MIXED:       MetaData[0] = target address (1 byte)
 *          - CANTP_NORMALFIXED: MetaData[0..3] = CAN identifier, big-endian
 */
static boolean CanTp_RxQueueEnqueue(PduIdType RxPduId, const PduInfoType* PduInfoPtr)
{
    if (CanTp_RxQueueCount >= CANTP_RX_QUEUE_DEPTH) {
        return FALSE;  /* Queue full */
    }

    CanTp_RxQueueEntryType* entry = &CanTp_RxQueue[CanTp_RxQueueHead];
    entry->RxPduId = RxPduId;
    entry->SduLength = PduInfoPtr->SduLength;

    /* Copy the frame payload, clamped to the queue element capacity */
    const PduLengthType copyLen = (PduInfoPtr->SduLength > (PduLengthType)CANTP_RX_QUEUE_MAX_SDULEN) ?
                                  (PduLengthType)CANTP_RX_QUEUE_MAX_SDULEN : PduInfoPtr->SduLength;
    for (PduLengthType i = 0U; i < copyLen; i++) {
        entry->SduData[i] = PduInfoPtr->SduDataPtr[i];
    }

    entry->MetaDataValid = FALSE;
    if (PduInfoPtr->MetaDataPtr != NULL_PTR) {
        const CanTp_RxNsduConfigType* rxNsduConfig = CanTp_GetRxNsduConfig(RxPduId);
        if (rxNsduConfig != NULL_PTR) {
            if (rxNsduConfig->CanTpRxAddressingFormat == (uint8)CANTP_MIXED) {
                entry->MetaData[0] = PduInfoPtr->MetaDataPtr[0];
                entry->MetaDataValid = TRUE;
            } else if (rxNsduConfig->CanTpRxAddressingFormat == (uint8)CANTP_NORMALFIXED) {
                for (uint8 i = 0U; i < CANTP_RX_QUEUE_MAX_METADATA; i++) {
                    entry->MetaData[i] = PduInfoPtr->MetaDataPtr[i];
                }
                entry->MetaDataValid = TRUE;
            } else {
                /* STANDARD/EXTENDED and other formats carry no addressing MetaData */
            }
        }
    }

    CanTp_RxQueueHead = (uint8)((CanTp_RxQueueHead + 1U) % CANTP_RX_QUEUE_DEPTH);
    CanTp_RxQueueCount++;
    return TRUE;
}

/**
 * @brief Dequeue the oldest received frame for protocol processing in CanTp_MainFunction
 * @param Entry output queue element copy
 * @return TRUE when an element was dequeued, FALSE when the queue is empty
 */
static boolean CanTp_RxQueueDequeue(CanTp_RxQueueEntryType* Entry)
{
    if (CanTp_RxQueueCount == 0U) {
        return FALSE;  /* Queue empty */
    }

    *Entry = CanTp_RxQueue[CanTp_RxQueueTail];
    CanTp_RxQueueTail = (uint8)((CanTp_RxQueueTail + 1U) % CANTP_RX_QUEUE_DEPTH);
    CanTp_RxQueueCount--;
    return TRUE;
}

/**
 * @brief Flush the Rx frame queue (CanTp_Init / CanTp_Shutdown)
 */
static void CanTp_RxQueueFlush(void)
{
    CanTp_RxQueueHead = 0U;
    CanTp_RxQueueTail = 0U;
    CanTp_RxQueueCount = 0U;
}

/*==================================================================================================
*                                    TX METADATA CONSTRUCTION (AD5)
==================================================================================================*/
/**
 * @brief Construct the MetaData for an outgoing frame (SWS CanTp MetaData layout)
 * @param AddressingFormat addressing format of the Tx/Rx NSDU
 * @param UlMetaValid      TRUE when UlMeta carries upper-layer MetaData bytes
 * @param UlMeta           upper-layer MetaData bytes (TA or CAN ID, per format)
 * @param FallbackAddr     configured address byte used when no MetaData is known
 * @param MetaBuf          4-byte output buffer
 * @return Pointer to MetaBuf when the format uses MetaData, NULL_PTR otherwise
 * @details MetaData layout (per SWS CanTp convention):
 *          - CANTP_MIXED:       1 byte, target address (TA)
 *          - CANTP_NORMALFIXED: 4 bytes, CAN identifier in big-endian (network byte order)
 *          Value precedence: upper-layer MetaData (supplied at CanTp_Transmit) >
 *          last received MetaData (a reply echoes the requester's address) >
 *          the configured fallback (CanTpTxAddress / CanTpRxAddress, or CAN ID
 *          0x00000000 when nothing was received yet on a NORMALFIXED NSDU).
 */
static uint8* CanTp_BuildTxMetaData(uint8 AddressingFormat, boolean UlMetaValid, const uint8* UlMeta,
                                    uint8 FallbackAddr, uint8* MetaBuf)
{
    uint8* metaPtr = NULL_PTR;

    if (AddressingFormat == (uint8)CANTP_MIXED) {
        if (UlMetaValid == TRUE) {
            MetaBuf[0] = UlMeta[0];
        } else if (CanTp_LastRxMetaDataValid == TRUE) {
            MetaBuf[0] = CanTp_LastRxMetaData[0];
        } else {
            MetaBuf[0] = FallbackAddr;
        }
        metaPtr = MetaBuf;
    } else if (AddressingFormat == (uint8)CANTP_NORMALFIXED) {
        if (UlMetaValid == TRUE) {
            for (uint8 i = 0U; i < CANTP_RX_QUEUE_MAX_METADATA; i++) {
                MetaBuf[i] = UlMeta[i];
            }
        } else if (CanTp_LastRxMetaDataValid == TRUE) {
            for (uint8 i = 0U; i < CANTP_RX_QUEUE_MAX_METADATA; i++) {
                MetaBuf[i] = CanTp_LastRxMetaData[i];
            }
        } else {
            for (uint8 i = 0U; i < CANTP_RX_QUEUE_MAX_METADATA; i++) {
                MetaBuf[i] = 0U;
            }
        }
        metaPtr = MetaBuf;
    } else {
        /* STANDARD/EXTENDED/MIXED29BIT/CUSTOM: no MetaData is used on the Tx path */
    }

    return metaPtr;
}

/**
 * @brief CanTp_SendFlowControl - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_SendFlowControl function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00105 */
static void CanTp_SendFlowControl(CanTp_ChannelType Channel, CanTp_FlowStatusType Fs, uint8 Bs, uint8 Stmin)
{
    uint8 fcFrame[CANTP_CAN_FRAME_LENGTH];
    uint8 metaBuf[CANTP_RX_QUEUE_MAX_METADATA];
    const CanTp_ChannelRuntimeType* runtime = &CanTp_ChannelRuntime[Channel];

    fcFrame[0] = (uint8)(CANTP_PCI_TYPE_FC | (uint8)Fs);
    fcFrame[1] = Bs;
    fcFrame[2] = Stmin;

    /* Pad remaining bytes */
    for (uint8 i = 3U; i < CANTP_CAN_FRAME_LENGTH; i++) {
        fcFrame[i] = CANTP_PADDING_BYTE_VALUE;
    }

    PduInfoType pduInfo;
    pduInfo.SduDataPtr = fcFrame;
    pduInfo.SduLength = CANTP_CAN_FRAME_LENGTH;
    pduInfo.MetaDataPtr = CanTp_BuildTxMetaData(
        (runtime->RxNsduConfig != NULL_PTR) ? runtime->RxNsduConfig->CanTpRxAddressingFormat : (uint8)CANTP_STANDARD,
        FALSE,
        NULL_PTR,
        (runtime->RxNsduConfig != NULL_PTR) ? runtime->RxNsduConfig->CanTpRxAddress : 0x00U,
        metaBuf);

    /* Send via CAN Interface */
    (void)CanIf_Transmit(CANTP_CANIF_FC_TX_PDU_ID, &pduInfo);
}

/**
 * @brief CanTp_SendSingleFrame - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_SendSingleFrame function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00106 */
static void CanTp_SendSingleFrame(CanTp_ChannelType Channel, const uint8* Data, uint8 Length)
{
    uint8 sfFrame[CANTP_CAN_FRAME_LENGTH];
    uint8 metaBuf[CANTP_RX_QUEUE_MAX_METADATA];
    const CanTp_ChannelRuntimeType* runtime = &CanTp_ChannelRuntime[Channel];

    sfFrame[0] = (uint8)(CANTP_PCI_TYPE_SF | (Length & CANTP_PCI_SF_DL_MASK));

    for (uint8 i = 0U; i < Length; i++) {
        sfFrame[i + 1U] = Data[i];
    }

    /* Pad remaining bytes */
    for (uint8 i = (Length + 1U); i < CANTP_CAN_FRAME_LENGTH; i++) {
        sfFrame[i] = CANTP_PADDING_BYTE_VALUE;
    }

    PduInfoType pduInfo;
    pduInfo.SduDataPtr = sfFrame;
    pduInfo.SduLength = CANTP_CAN_FRAME_LENGTH;
    pduInfo.MetaDataPtr = CanTp_BuildTxMetaData(
        (runtime->TxNsduConfig != NULL_PTR) ? runtime->TxNsduConfig->CanTpTxAddressingFormat : (uint8)CANTP_STANDARD,
        runtime->TxMetaDataValid,
        runtime->TxMetaData,
        (runtime->TxNsduConfig != NULL_PTR) ? runtime->TxNsduConfig->CanTpTxAddress : 0x00U,
        metaBuf);

    (void)CanIf_Transmit(CANTP_CANIF_TX_PDU_ID, &pduInfo);
}

/**
 * @brief CanTp_SendFirstFrame - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_SendFirstFrame function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00107 */
static void CanTp_SendFirstFrame(CanTp_ChannelType Channel, uint16 MessageLength)
{
    uint8 ffFrame[CANTP_CAN_FRAME_LENGTH];
    uint8 metaBuf[CANTP_RX_QUEUE_MAX_METADATA];

    ffFrame[0] = (uint8)(CANTP_PCI_TYPE_FF | ((MessageLength >> 8) & CANTP_PCI_FF_DL_MASK));
    ffFrame[1] = (uint8)(MessageLength & 0xFFU);

    CanTp_ChannelRuntimeType* runtime = &CanTp_ChannelRuntime[Channel];

    /* Copy first 6 bytes of data */
    for (uint8 i = 0U; i < CANTP_MAX_FF_DATA_LEN; i++) {
        ffFrame[i + 2U] = runtime->Buffer[i];
    }

    PduInfoType pduInfo;
    pduInfo.SduDataPtr = ffFrame;
    pduInfo.SduLength = CANTP_CAN_FRAME_LENGTH;
    pduInfo.MetaDataPtr = CanTp_BuildTxMetaData(
        (runtime->TxNsduConfig != NULL_PTR) ? runtime->TxNsduConfig->CanTpTxAddressingFormat : (uint8)CANTP_STANDARD,
        runtime->TxMetaDataValid,
        runtime->TxMetaData,
        (runtime->TxNsduConfig != NULL_PTR) ? runtime->TxNsduConfig->CanTpTxAddress : 0x00U,
        metaBuf);

    runtime->DataIndex = CANTP_MAX_FF_DATA_LEN;
    runtime->SequenceNumber = 1U;

    (void)CanIf_Transmit(CANTP_CANIF_TX_PDU_ID, &pduInfo);
}

/**
 * @brief CanTp_SendConsecutiveFrame - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_SendConsecutiveFrame function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00108 */
static void CanTp_SendConsecutiveFrame(CanTp_ChannelType Channel)
{
    uint8 cfFrame[CANTP_CAN_FRAME_LENGTH];
    uint8 metaBuf[CANTP_RX_QUEUE_MAX_METADATA];
    CanTp_ChannelRuntimeType* runtime = &CanTp_ChannelRuntime[Channel];

    cfFrame[0] = (uint8)(CANTP_PCI_TYPE_CF | (runtime->SequenceNumber & CANTP_PCI_CF_SN_MASK));

    uint16 remainingBytes = runtime->DataLength - runtime->DataIndex;
    uint8 bytesToSend = (remainingBytes > CANTP_MAX_CF_DATA_LEN) ? CANTP_MAX_CF_DATA_LEN : (uint8)remainingBytes;

    /* The assembled CF length must be legal for the channel type */
    if (CanTp_IsValidFrameLength((uint16)(bytesToSend + 1U), CanTp_IsChannelFd(Channel)) != TRUE) {
        return;
    }

    for (uint8 i = 0U; i < bytesToSend; i++) {
        cfFrame[i + 1U] = runtime->Buffer[runtime->DataIndex + i];
    }

    /* Pad remaining bytes */
    for (uint8 i = (bytesToSend + 1U); i < CANTP_CAN_FRAME_LENGTH; i++) {
        cfFrame[i] = CANTP_PADDING_BYTE_VALUE;
    }

    PduInfoType pduInfo;
    pduInfo.SduDataPtr = cfFrame;
    pduInfo.SduLength = CANTP_CAN_FRAME_LENGTH;
    pduInfo.MetaDataPtr = CanTp_BuildTxMetaData(
        (runtime->TxNsduConfig != NULL_PTR) ? runtime->TxNsduConfig->CanTpTxAddressingFormat : (uint8)CANTP_STANDARD,
        runtime->TxMetaDataValid,
        runtime->TxMetaData,
        (runtime->TxNsduConfig != NULL_PTR) ? runtime->TxNsduConfig->CanTpTxAddress : 0x00U,
        metaBuf);

    runtime->DataIndex += bytesToSend;
    runtime->SequenceNumber = (runtime->SequenceNumber + 1U) & 0x0FU;

    /* Arm the STmin separation time for the next Consecutive Frame */
    runtime->StMinTimerMs = CanTp_EncodeStMinMs(runtime->STmin);
    runtime->StMinActive = TRUE;

    (void)CanIf_Transmit(CANTP_CANIF_TX_PDU_ID, &pduInfo);
}

/**
 * @brief CanTp_Init - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_Init function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00001 */
void CanTp_Init(const CanTp_ConfigType* CfgPtr)
{
    #if (CANTP_DEV_ERROR_DETECT == STD_ON)
    if (CfgPtr == NULL_PTR) {
        (void)Det_ReportError(CANTP_MODULE_ID, 0U, CANTP_SID_INIT, CANTP_E_PARAM_CONFIG);
        return;
    }
    #endif

    CanTp_ConfigPtr = CfgPtr;

    /* Reset all channels */
    for (uint8 i = 0U; i < CANTP_MAX_CHANNEL_CNT; i++) {
        CanTp_ResetChannel((CanTp_ChannelType)i);
    }

    /* Flush the Rx frame queue and the addressing MetaData runtime */
    CanTp_RxQueueFlush();
    CanTp_LastRxMetaDataValid = FALSE;
    for (uint8 i = 0U; i < CANTP_RX_QUEUE_MAX_METADATA; i++) {
        CanTp_LastRxMetaData[i] = 0U;
    }

    CanTp_Initialized = TRUE;
}

/**
 * @brief CanTp_Shutdown - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_Shutdown function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00002 */
void CanTp_Shutdown(void)
{
    #if (CANTP_DEV_ERROR_DETECT == STD_ON)
    if (CanTp_Initialized == FALSE) {
        (void)Det_ReportError(CANTP_MODULE_ID, 0U, CANTP_SID_SHUTDOWN, CANTP_E_UNINIT);
        return;
    }
    #endif

    /* Reset all channels */
    for (uint8 i = 0U; i < CANTP_MAX_CHANNEL_CNT; i++) {
        CanTp_ResetChannel((CanTp_ChannelType)i);
    }

    /* Flush the Rx frame queue and the addressing MetaData runtime */
    CanTp_RxQueueFlush();
    CanTp_LastRxMetaDataValid = FALSE;
    for (uint8 i = 0U; i < CANTP_RX_QUEUE_MAX_METADATA; i++) {
        CanTp_LastRxMetaData[i] = 0U;
    }

    CanTp_ConfigPtr = NULL_PTR;
    CanTp_Initialized = FALSE;
}

/**
 * @brief CanTp_Transmit - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_Transmit function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00003 */
Std_ReturnType CanTp_Transmit(PduIdType CanTpTxSduId, const PduInfoType* CanTpTxInfoPtr)
{
    #if (CANTP_DEV_ERROR_DETECT == STD_ON)
    if (CanTp_Initialized == FALSE) {
        (void)Det_ReportError(CANTP_MODULE_ID, 0U, CANTP_SID_TRANSMIT, CANTP_E_UNINIT);
        return E_NOT_OK;
    }
    if (CanTpTxSduId >= CANTP_NUM_TX_NSDU) {
        (void)Det_ReportError(CANTP_MODULE_ID, 0U, CANTP_SID_TRANSMIT, CANTP_E_INVALID_TX_ID);
        return E_NOT_OK;
    }
    if (CanTpTxInfoPtr == NULL_PTR) {
        (void)Det_ReportError(CANTP_MODULE_ID, 0U, CANTP_SID_TRANSMIT, CANTP_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    #endif

    uint16 dataLength = (uint16)(CanTpTxInfoPtr->SduLength);

    if (dataLength == 0U) {
        return E_NOT_OK;
    }

    if (dataLength > CANTP_CANFD_MAX_MESSAGE_LENGTH) {
        #if (CANTP_DEV_ERROR_DETECT == STD_ON)
        (void)Det_ReportError(CANTP_MODULE_ID, 0U, CANTP_SID_TRANSMIT, CANTP_E_INVALID_TX_LENGTH);
        #endif
        return E_NOT_OK;  /* Message exceeds the maximum TP message length */
    }

    /* Find free channel */
    CanTp_ChannelType channel = CanTp_FindFreeChannel();
    if (channel == CANTP_INVALID_CHANNEL_ID) {
        return E_NOT_OK;  /* No free channel */
    }

    /* Get Tx NSDU configuration for timing parameters */
    const CanTp_TxNsduConfigType* txNsduConfig = CanTp_GetTxNsduConfig(CanTpTxSduId);
    if (txNsduConfig == NULL_PTR) {
        return E_NOT_OK;  /* Invalid configuration */
    }

    CanTp_ChannelRuntimeType* runtime = &CanTp_ChannelRuntime[channel];
    runtime->ActiveNsduId = CanTpTxSduId;
    runtime->TxNsduConfig = txNsduConfig;  /* Store config pointer for timer access */
    runtime->DataLength = dataLength;

    /* For MIXED / NORMALFIXED addressing the upper layer may supply the target
     * address / CAN ID via MetaData; keep it for the CanIf_Transmit calls. */
    runtime->TxMetaDataValid = FALSE;
    if (CanTpTxInfoPtr->MetaDataPtr != NULL_PTR) {
        if (txNsduConfig->CanTpTxAddressingFormat == (uint8)CANTP_MIXED) {
            runtime->TxMetaData[0] = CanTpTxInfoPtr->MetaDataPtr[0];
            runtime->TxMetaDataValid = TRUE;
        } else if (txNsduConfig->CanTpTxAddressingFormat == (uint8)CANTP_NORMALFIXED) {
            for (uint8 i = 0U; i < CANTP_RX_QUEUE_MAX_METADATA; i++) {
                runtime->TxMetaData[i] = CanTpTxInfoPtr->MetaDataPtr[i];
            }
            runtime->TxMetaDataValid = TRUE;
        } else {
            /* Other addressing formats do not use MetaData on the Tx path */
        }
    }

    /* Copy data to internal buffer */
    for (uint16 i = 0U; i < dataLength; i++) {
        runtime->Buffer[i] = CanTpTxInfoPtr->SduDataPtr[i];
    }

    if (dataLength <= CANTP_MAX_SF_DATA_LEN) {
        /* Single Frame transmission */
        runtime->State = CANTP_CH_TX_SF;
        CanTp_SendSingleFrame(channel, runtime->Buffer, (uint8)dataLength);
        runtime->Timer = txNsduConfig->CanTpNas;  /* N_As from config table */
    } else {
        /* Multi-frame transmission */
        runtime->State = CANTP_CH_TX_FF;
        CanTp_SendFirstFrame(channel, dataLength);
        runtime->State = CANTP_CH_TX_WAIT_FC;
        runtime->Timer = txNsduConfig->CanTpNbs;  /* N_Bs from config table */
    }

    return E_OK;
}

/**
 * @brief CanTp_CancelTransmit - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_CancelTransmit function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00004 */
Std_ReturnType CanTp_CancelTransmit(PduIdType CanTpTxSduId)
{
    #if (CANTP_DEV_ERROR_DETECT == STD_ON)
    if (CanTp_Initialized == FALSE) {
        (void)Det_ReportError(CANTP_MODULE_ID, 0U, CANTP_SID_CANCELTRANSMIT, CANTP_E_UNINIT);
        return E_NOT_OK;
    }
    #endif

    /* Find channel with matching Tx SDU ID */
    for (uint8 i = 0U; i < CANTP_MAX_CHANNEL_CNT; i++) {
        if ((CanTp_ChannelRuntime[i].ActiveNsduId == CanTpTxSduId) &&
            ((CanTp_ChannelRuntime[i].State == CANTP_CH_TX_SF) ||
             ((CanTp_ChannelRuntime[i].State == CANTP_CH_TX_FF)) ||
             ((CanTp_ChannelRuntime[i].State == CANTP_CH_TX_CF)) ||
             (CanTp_ChannelRuntime[i].State == CANTP_CH_TX_WAIT_FC))) {

            CanTp_ResetChannel((CanTp_ChannelType)i);
            return E_OK;
        }
    }

    return E_NOT_OK;
}

/**
 * @brief CanTp_CancelReceive - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_CancelReceive function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00005 */
Std_ReturnType CanTp_CancelReceive(PduIdType CanTpRxSduId)
{
    #if (CANTP_DEV_ERROR_DETECT == STD_ON)
    if (CanTp_Initialized == FALSE) {
        (void)Det_ReportError(CANTP_MODULE_ID, 0U, CANTP_SID_CANCELRECEIVE, CANTP_E_UNINIT);
        return E_NOT_OK;
    }
    #endif

    /* Find channel with matching Rx SDU ID */
    for (uint8 i = 0U; i < CANTP_MAX_CHANNEL_CNT; i++) {
        if ((CanTp_ChannelRuntime[i].ActiveNsduId == CanTpRxSduId) &&
            ((CanTp_ChannelRuntime[i].State == CANTP_CH_RX_SF) ||
             ((CanTp_ChannelRuntime[i].State == CANTP_CH_RX_FF)) ||
             (CanTp_ChannelRuntime[i].State == CANTP_CH_RX_CF))) {

            CanTp_ResetChannel((CanTp_ChannelType)i);
            return E_OK;
        }
    }

    return E_NOT_OK;
}

/**
 * @brief CanTp_ChangeParameter - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_ChangeParameter function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00006 */
Std_ReturnType CanTp_ChangeParameter(PduIdType id, TPParameterType parameter, uint16 value)
{
    #if (CANTP_DEV_ERROR_DETECT == STD_ON)
    if (CanTp_Initialized == FALSE) {
        (void)Det_ReportError(CANTP_MODULE_ID, 0U, CANTP_SID_CHANGEPARAMETER, CANTP_E_UNINIT);
        return E_NOT_OK;
    }
    #endif

    #if (CANTP_CHANGE_PARAMETER_API == STD_ON)
    /* Find channel and update parameter */
    for (uint8 i = 0U; i < CANTP_MAX_CHANNEL_CNT; i++) {
        if (CanTp_ChannelRuntime[i].ActiveNsduId == id) {
            if (parameter == TP_STMIN) {
                CanTp_ChannelRuntime[i].STmin = (uint8)value;
                return E_OK;
            } else if (parameter == TP_BS) {
                CanTp_ChannelRuntime[i].BlockSize = (uint8)value;
                return E_OK;
            }
        }
    }
    #else
    (void)id;
    (void)parameter;
    (void)value;
    #endif

    return E_NOT_OK;
}

/**
 * @brief CanTp_ReadParameter - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_ReadParameter function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00007 */
Std_ReturnType CanTp_ReadParameter(PduIdType id, TPParameterType parameter, uint16* value)
{
    #if (CANTP_DEV_ERROR_DETECT == STD_ON)
    if (CanTp_Initialized == FALSE) {
        (void)Det_ReportError(CANTP_MODULE_ID, 0U, CANTP_SID_READPARAMETER, CANTP_E_UNINIT);
        return E_NOT_OK;
    }
    if (value == NULL_PTR) {
        (void)Det_ReportError(CANTP_MODULE_ID, 0U, CANTP_SID_READPARAMETER, CANTP_E_PARAM_POINTER);
        return E_NOT_OK;
    }
    #endif

    #if (CANTP_READ_PARAMETER_API == STD_ON)
    /* Find channel and read parameter */
    for (uint8 i = 0U; i < CANTP_MAX_CHANNEL_CNT; i++) {
        if (CanTp_ChannelRuntime[i].ActiveNsduId == id) {
            if (parameter == TP_STMIN) {
                *value = CanTp_ChannelRuntime[i].STmin;
                return E_OK;
            } else if (parameter == TP_BS) {
                *value = CanTp_ChannelRuntime[i].BlockSize;
                return E_OK;
            }
        }
    }
    #else
    (void)id;
    (void)parameter;
    (void)value;
    #endif

    return E_NOT_OK;
}

/**
 * @brief CanTp_GetVersionInfo - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_GetVersionInfo function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00008 */
void CanTp_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
    #if (CANTP_DEV_ERROR_DETECT == STD_ON)
    if (versioninfo == NULL_PTR) {
        (void)Det_ReportError(CANTP_MODULE_ID, 0U, CANTP_SID_GETVERSIONINFO, CANTP_E_PARAM_POINTER);
        return;
    }
    #endif

    versioninfo->vendorID = CANTP_VENDOR_ID;
    versioninfo->moduleID = CANTP_MODULE_ID;
    versioninfo->sw_major_version = CANTP_SW_MAJOR_VERSION;
    versioninfo->sw_minor_version = CANTP_SW_MINOR_VERSION;
    versioninfo->sw_patch_version = CANTP_SW_PATCH_VERSION;
}

/**
 * @brief Persist received addressing MetaData (MIXED / NORMALFIXED formats)
 */
static void CanTp_StoreRxMetaData(const CanTp_RxNsduConfigType* rxNsduConfig,
                                  boolean MetaDataValid, const uint8* MetaData)
{
    if ((MetaDataValid == TRUE) && (rxNsduConfig != NULL_PTR) &&
        ((rxNsduConfig->CanTpRxAddressingFormat == (uint8)CANTP_MIXED) ||
         (rxNsduConfig->CanTpRxAddressingFormat == (uint8)CANTP_NORMALFIXED))) {
        for (uint8 i = 0U; i < CANTP_RX_QUEUE_MAX_METADATA; i++) {
            CanTp_LastRxMetaData[i] = MetaData[i];
        }
        CanTp_LastRxMetaDataValid = TRUE;
    }
}

/**
 * @brief Handle a received Single Frame
 */
static void CanTp_ProcessRxSF(const uint8* SduDataPtr, PduLengthType SduLength, boolean paddingActive)
{
    const uint8 sfDl = SduDataPtr[0] & CANTP_PCI_SF_DL_MASK;

    /* Padding validation: the bytes after 1 + SF_DL must carry the
     * configured padding value (ISO 15765-2). Report-only unless
     * CANTP_REJECT_INVALID_PADDING is enabled. */
    if ((paddingActive == TRUE) &&
                        (CanTp_CheckRxPaddingFrom(SduDataPtr, SduLength, (PduLengthType)sfDl + 1U) == FALSE)) {
        (void)Det_ReportRuntimeError(CANTP_MODULE_ID, 0U, CANTP_SID_RXINDICATION, CANTP_E_RX_UNEXP_PADDING);
#if (CANTP_REJECT_INVALID_PADDING == STD_ON)
        return;  /* Drop the frame: no channel is allocated */
#endif
    }

    /* Find free channel */
    const CanTp_ChannelType channel = CanTp_FindFreeChannel();
    if (channel != CANTP_INVALID_CHANNEL_ID) {
        const boolean channelFd = CanTp_IsChannelFd(channel);

        if (CanTp_CheckRxFrameDL(CANTP_PCI_TYPE_SF, SduLength, (uint16)sfDl, channelFd, paddingActive) == TRUE) {
            CanTp_ChannelRuntimeType* runtime = &CanTp_ChannelRuntime[channel];
            runtime->State = CANTP_CH_RX_SF;
            runtime->DataLength = sfDl;

            /* Copy data */
            for (uint8 i = 0U; i < sfDl; i++) {
                runtime->Buffer[i] = SduDataPtr[i + 1U];
            }

            /* Forward to PduR */
            PduInfoType pduInfo;
            pduInfo.SduDataPtr = runtime->Buffer;
            pduInfo.SduLength = sfDl;
            pduInfo.MetaDataPtr = NULL_PTR;

            PduR_RxIndication(CANTP_RX_DIAG_PHYSICAL, &pduInfo);

            CanTp_ResetChannel(channel);
        } else {
            /* DLC / SF_DL validation failed: report and drop the frame */
            (void)Det_ReportRuntimeError(CANTP_MODULE_ID, 0U, CANTP_SID_RXINDICATION, CANTP_E_RX_SF_UNEXPECTED_LEN);
        }
    }
}

/**
 * @brief Handle a received First Frame
 */
static void CanTp_ProcessRxFF(const uint8* SduDataPtr, PduLengthType SduLength,
                              const CanTp_RxNsduConfigType* rxNsduConfig, boolean paddingActive,
                              boolean MetaDataValid, const uint8* MetaData)
{
    const uint16 ffDl = (uint16)(((uint16)(SduDataPtr[0] & CANTP_PCI_FF_DL_MASK) << 8) | (uint16)SduDataPtr[1]);

    /* Find free channel */
    const CanTp_ChannelType channel = CanTp_FindFreeChannel();
    if (channel != CANTP_INVALID_CHANNEL_ID) {
        const boolean channelFd = CanTp_IsChannelFd(channel);

        /* FF DL and frame length must be consistent with the channel capability */
        if (CanTp_CheckRxFrameDL(CANTP_PCI_TYPE_FF, SduLength, ffDl, channelFd, paddingActive) == TRUE) {
            if (rxNsduConfig == NULL_PTR) {
                return;  /* Invalid configuration */
            }

            CanTp_ChannelRuntimeType* runtime = &CanTp_ChannelRuntime[channel];
            runtime->State = CANTP_CH_RX_FF;
            runtime->DataLength = ffDl;
            runtime->DataIndex = CANTP_MAX_FF_DATA_LEN;
            runtime->SequenceNumber = 1U;
            runtime->RxNsduConfig = rxNsduConfig;  /* Store config pointer */

            /* Store the addressing MetaData in the channel runtime */
            if ((MetaDataValid == TRUE) &&
                ((rxNsduConfig->CanTpRxAddressingFormat == (uint8)CANTP_MIXED) ||
                 (rxNsduConfig->CanTpRxAddressingFormat == (uint8)CANTP_NORMALFIXED))) {
                for (uint8 i = 0U; i < CANTP_RX_QUEUE_MAX_METADATA; i++) {
                    runtime->RxMetaData[i] = MetaData[i];
                }
                runtime->RxMetaDataValid = TRUE;
            }

            /* Copy first 6 bytes */
            for (uint8 i = 0U; i < CANTP_MAX_FF_DATA_LEN; i++) {
                runtime->Buffer[i] = SduDataPtr[i + 2U];
            }

            /* Send Flow Control - Continue To Send */
            CanTp_SendFlowControl(channel, CANTP_FLOWSTATUS_CTS, CANTP_BS_DEFAULT, CANTP_STMIN_DEFAULT);
            runtime->State = CANTP_CH_RX_CF;
            runtime->Timer = rxNsduConfig->CanTpNcr;  /* N_Cr from config table */
        } else {
            /* DLC / FF_DL validation failed: report and drop the frame */
            (void)Det_ReportRuntimeError(CANTP_MODULE_ID, 0U, CANTP_SID_RXINDICATION, CANTP_E_RX_FF_UNEXPECTED_LEN);
        }
    }
}

/**
 * @brief Handle a received Consecutive Frame
 */
static void CanTp_ProcessRxCF(uint8 pci, const uint8* SduDataPtr, PduLengthType SduLength)
{
    const uint8 sn = pci & CANTP_PCI_CF_SN_MASK;

    /* Find active receive channel */
    for (uint8 i = 0U; i < CANTP_MAX_CHANNEL_CNT; i++) {
        CanTp_ChannelRuntimeType* runtime = &CanTp_ChannelRuntime[i];

        if ((runtime->State == CANTP_CH_RX_CF) && (runtime->SequenceNumber == sn)) {
            const uint16 remainingBytes = runtime->DataLength - runtime->DataIndex;
            const uint8 bytesToCopy = (remainingBytes > CANTP_MAX_CF_DATA_LEN) ?
                                      CANTP_MAX_CF_DATA_LEN : (uint8)remainingBytes;
            const boolean channelFd = CanTp_IsChannelFd((CanTp_ChannelType)i);
            const boolean rxPaddingActive = (runtime->RxNsduConfig != NULL_PTR) ?
                                            ((runtime->RxNsduConfig->CanTpRxPaddingActivation == TRUE) ? TRUE : FALSE) :
                                            ((CANTP_PADDING_BYTE == STD_ON) ? TRUE : FALSE);

            if (CanTp_CheckRxFrameDL(CANTP_PCI_TYPE_CF, SduLength, (uint16)bytesToCopy, channelFd, rxPaddingActive) == TRUE) {
                /* Padding validation: the bytes after PCI + copied
                 * payload must carry the configured padding value.
                 * Report-only unless CANTP_REJECT_INVALID_PADDING is
                 * enabled (FC frames are exempt per ISO 15765-2). */
                if ((rxPaddingActive == TRUE) &&
                                    (CanTp_CheckRxPaddingFrom(SduDataPtr, SduLength, (PduLengthType)bytesToCopy + 1U) == FALSE)) {
                    (void)Det_ReportRuntimeError(CANTP_MODULE_ID, 0U, CANTP_SID_RXINDICATION, CANTP_E_RX_UNEXP_PADDING);
#if (CANTP_REJECT_INVALID_PADDING == STD_ON)
                    return;  /* Drop the frame: reception not advanced */
#endif
                }

                /* Copy data */
                for (uint8 j = 0U; j < bytesToCopy; j++) {
                    runtime->Buffer[runtime->DataIndex + j] = SduDataPtr[j + 1U];
                }

                runtime->DataIndex += bytesToCopy;
                runtime->SequenceNumber = (runtime->SequenceNumber + 1U) & 0x0FU;
                /* Reset N_Cr timer from config if available, otherwise use default */
                if (runtime->RxNsduConfig != NULL_PTR) {
                    runtime->Timer = runtime->RxNsduConfig->CanTpNcr;
                } else {
                    runtime->Timer = CANTP_NCR_DEFAULT;
                }

                /* Check if reception complete */
                if (runtime->DataIndex >= runtime->DataLength) {
                    /* Forward to PduR */
                    PduInfoType pduInfo;
                    pduInfo.SduDataPtr = runtime->Buffer;
                    pduInfo.SduLength = runtime->DataLength;
                    pduInfo.MetaDataPtr = NULL_PTR;

                    PduR_RxIndication(CANTP_RX_DIAG_PHYSICAL, &pduInfo);

                    CanTp_ResetChannel((CanTp_ChannelType)i);
                }
            } else {
                /* DLC validation failed: report and drop the frame */
                (void)Det_ReportRuntimeError(CANTP_MODULE_ID, 0U, CANTP_SID_RXINDICATION, CANTP_E_RX_CF_UNEXPECTED_LEN);
            }
            return;
        }
    }
}

/**
 * @brief Handle a received Flow Control frame
 */
static void CanTp_ProcessRxFC(const uint8* SduDataPtr, PduLengthType SduLength)
{
    const uint8 fs = SduDataPtr[0] & CANTP_PCI_FC_FS_MASK;

    /* Find active transmit channel waiting for FC */
    for (uint8 i = 0U; i < CANTP_MAX_CHANNEL_CNT; i++) {
        CanTp_ChannelRuntimeType* runtime = &CanTp_ChannelRuntime[i];

        if (runtime->State == CANTP_CH_TX_WAIT_FC) {
            const boolean channelFd = CanTp_IsChannelFd((CanTp_ChannelType)i);
            const boolean txPaddingActive = (runtime->TxNsduConfig != NULL_PTR) ?
                                            ((runtime->TxNsduConfig->CanTpTxPaddingActivation == TRUE) ? TRUE : FALSE) :
                                            ((CANTP_PADDING_BYTE == STD_ON) ? TRUE : FALSE);

            if (CanTp_CheckRxFrameDL(CANTP_PCI_TYPE_FC, SduLength, 0U, channelFd, txPaddingActive) == TRUE) {
                const uint8 bs = SduDataPtr[1];
                const uint8 stmin = SduDataPtr[2];

                if (fs == (uint8)CANTP_FLOWSTATUS_CTS) {
                    /* Continue To Send */
                    runtime->BlockSize = bs;
                    runtime->STmin = stmin;
                    runtime->State = CANTP_CH_TX_CF;
                    /* Use N_Cs from config if available */
                    if (runtime->TxNsduConfig != NULL_PTR) {
                        runtime->Timer = runtime->TxNsduConfig->CanTpNcs;
                    } else {
                        runtime->Timer = CANTP_NCS_DEFAULT;
                    }

                    /* Send first Consecutive Frame */
                    CanTp_SendConsecutiveFrame((CanTp_ChannelType)i);
                } else if (fs == (uint8)CANTP_FLOWSTATUS_WT) {
                    /* Wait */
                    /* Use N_Bs from config if available */
                    if (runtime->TxNsduConfig != NULL_PTR) {
                        runtime->Timer = runtime->TxNsduConfig->CanTpNbs;
                    } else {
                        runtime->Timer = CANTP_NBS_DEFAULT;
                    }
                } else if (fs == (uint8)CANTP_FLOWSTATUS_OVFLW) {
                    /* Overflow - abort transmission */
                    CanTp_ResetChannel((CanTp_ChannelType)i);
                } else {
                    /* Reserved flow status: ignore */
                }
            } else {
                /* DLC validation failed: report and drop the frame */
                (void)Det_ReportRuntimeError(CANTP_MODULE_ID, 0U, CANTP_SID_RXINDICATION, CANTP_E_RX_FC_UNEXPECTED_LEN);
            }
            return;
        }
    }
}

/**
 * @brief Process one dequeued Rx frame (protocol handling, task context)
 * @param RxPduId      CAN IF Rx PDU ID of the dequeued frame
 * @param SduDataPtr   frame payload (guaranteed non-NULL, at least 1 byte)
 * @param SduLength    frame DLC
 * @param MetaDataValid TRUE when MetaData carries the addressing information
 * @param MetaData     addressing MetaData saved at enqueue time
 * @details This is the former CanTp_RxIndication protocol logic, moved here so
 *          that CanTp_RxIndication (ISR context) only enqueues. Frame length
 *          validation is centralized in CanTp_CheckRxFrameDL; a validation
 *          failure reports the frame-type specific runtime error and drops the
 *          frame. Received MIXED/NORMALFIXED MetaData is persisted so the
 *          transmit path can construct the reply MetaData.
 */
static void CanTp_ProcessRxFrame(PduIdType RxPduId, const uint8* SduDataPtr, PduLengthType SduLength,
                                 boolean MetaDataValid, const uint8* MetaData)
{
    const uint8 pci = SduDataPtr[0];
    const uint8 frameType = CanTp_GetFramePCIType(pci);
    const CanTp_RxNsduConfigType* rxNsduConfig = CanTp_GetRxNsduConfig(RxPduId);
    const boolean paddingActive = (rxNsduConfig != NULL_PTR) ?
                                  ((rxNsduConfig->CanTpRxPaddingActivation == TRUE) ? TRUE : FALSE) :
                                  ((CANTP_PADDING_BYTE == STD_ON) ? TRUE : FALSE);

    /* Persist received addressing MetaData (MIXED / NORMALFIXED formats) */
    CanTp_StoreRxMetaData(rxNsduConfig, MetaDataValid, MetaData);

    switch (frameType) {
        case CANTP_PCI_TYPE_SF: {
            /* Single Frame received */
            CanTp_ProcessRxSF(SduDataPtr, SduLength, paddingActive);
            break;
        }

        case CANTP_PCI_TYPE_FF: {
            /* First Frame received */
            CanTp_ProcessRxFF(SduDataPtr, SduLength, rxNsduConfig, paddingActive, MetaDataValid, MetaData);
            break;
        }

        case CANTP_PCI_TYPE_CF: {
            /* Consecutive Frame received */
            CanTp_ProcessRxCF(pci, SduDataPtr, SduLength);
            break;
        }

        case CANTP_PCI_TYPE_FC: {
            /* Flow Control received */
            CanTp_ProcessRxFC(SduDataPtr, SduLength);
            break;
        }

        default:
            /* Invalid frame type */
            break;
    }
}

/**
 * @brief CanTp_RxIndication - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_RxIndication function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00009 */
void CanTp_RxIndication(PduIdType RxPduId, const PduInfoType* PduInfoPtr)
{
    if (CanTp_Initialized == FALSE) {
        return;
    }

    if ((PduInfoPtr == NULL_PTR) || (PduInfoPtr->SduDataPtr == NULL_PTR)) {
        return;  /* Legacy NULL handling: the frame is dropped */
    }

    /* ISR context: only copy the frame into the queue. Protocol processing
     * happens in CanTp_MainFunction (CanTp_ProcessRxFrame). */
    if (CanTp_RxQueueEnqueue(RxPduId, PduInfoPtr) == FALSE) {
        /* Queue full: report the runtime error and drop the frame.
         * Frames already queued and receptions in progress are not affected. */
        (void)Det_ReportRuntimeError(CANTP_MODULE_ID, 0U, CANTP_SID_RXINDICATION, CANTP_E_RX_COM);
    }
}

/**
 * @brief CanTp_TxConfirmation - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_TxConfirmation function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00010 */
void CanTp_TxConfirmation(PduIdType TxPduId)
{
    if (CanTp_Initialized == FALSE) {
        return;
    }

    /* Handle Tx confirmation for active channels */
    for (uint8 i = 0U; i < CANTP_MAX_CHANNEL_CNT; i++) {
        CanTp_ChannelRuntimeType* runtime = &CanTp_ChannelRuntime[i];

        if (runtime->State == CANTP_CH_TX_SF) {
            /* Single Frame transmission complete */
            PduR_TxConfirmation(runtime->ActiveNsduId, E_OK);
            CanTp_ResetChannel((CanTp_ChannelType)i);
        } else if (runtime->State == CANTP_CH_TX_FF) {
            /* First Frame sent, waiting for FC */
            runtime->State = CANTP_CH_TX_WAIT_FC;
            /* Use N_Bs from config if available */
            if (runtime->TxNsduConfig != NULL_PTR) {
                runtime->Timer = runtime->TxNsduConfig->CanTpNbs;
            } else {
                runtime->Timer = CANTP_NBS_DEFAULT;
            }
        } else if (runtime->State == CANTP_CH_TX_CF) {
            /* Consecutive Frame sent */
            if (runtime->DataIndex >= runtime->DataLength) {
                /* All data sent */
                PduR_TxConfirmation(runtime->ActiveNsduId, E_OK);
                CanTp_ResetChannel((CanTp_ChannelType)i);
            } else {
                /* More frames to send */
                /* Use N_Cs from config if available */
                if (runtime->TxNsduConfig != NULL_PTR) {
                    runtime->Timer = runtime->TxNsduConfig->CanTpNcs;
                } else {
                    runtime->Timer = CANTP_NCS_DEFAULT;
                }
            }
        }
    }

    (void)TxPduId;
}

/* CanTp_MainFunction 通道处理等价重构助手: 定时器/超时/STmin 发送逐路径保留 */

/**
 * @brief 通道定时器递减 (等价重构助手)
 */
static void CanTp_ProcessChannelTimers(CanTp_ChannelRuntimeType* runtime)
{
    /* Decrement timers */
    if (runtime->Timer > 0U) {
        runtime->Timer--;
    }
    if ((runtime->StMinActive == TRUE) && (runtime->StMinTimerMs > 0U)) {
        runtime->StMinTimerMs--;
    }
}

/**
 * @brief 通道超时检查: N_As/N_Bs/N_Cs/N_Cr (等价重构助手)
 */
static void CanTp_HandleChannelTimeout(CanTp_ChannelRuntimeType* runtime, uint8 chIdx)
{
    /* Check for timeouts */
    if (runtime->Timer == 0U) {
        switch (runtime->State) {
            case CANTP_CH_TX_SF:
            case CANTP_CH_TX_FF:
                /* N_As timeout */
                CanTp_ResetChannel((CanTp_ChannelType)chIdx);
                break;

            case CANTP_CH_TX_WAIT_FC:
                /* N_Bs timeout */
                CanTp_ResetChannel((CanTp_ChannelType)chIdx);
                break;

            case CANTP_CH_TX_CF:
                /* N_Cs timeout: abort only if a next CF is still gated by the STmin separation */
                if ((runtime->DataIndex < runtime->DataLength) &&
                    (runtime->StMinActive == TRUE) &&
                    (runtime->StMinTimerMs > 0U)) {
                    CanTp_ResetChannel((CanTp_ChannelType)chIdx);
                }
                break;

            case CANTP_CH_RX_CF:
                /* N_Cr timeout */
                CanTp_ResetChannel((CanTp_ChannelType)chIdx);
                break;

            default:
                break;
        }
    }
}

/**
 * @brief STmin 分隔时间到达后发送下一连续帧并重装 N_Cs (等价重构助手)
 */
static void CanTp_SendNextCfIfDue(CanTp_ChannelRuntimeType* runtime, uint8 chIdx)
{
    /* Send the next Consecutive Frame once the STmin separation time has elapsed */
    if ((runtime->State == CANTP_CH_TX_CF) &&
        (runtime->StMinActive == TRUE) &&
        (runtime->StMinTimerMs == 0U) &&
        (runtime->DataIndex < runtime->DataLength)) {
        CanTp_SendConsecutiveFrame((CanTp_ChannelType)chIdx);
        /* Use N_Cs from config if available */
        if (runtime->TxNsduConfig != NULL_PTR) {
            runtime->Timer = runtime->TxNsduConfig->CanTpNcs;
        } else {
            runtime->Timer = CANTP_NCS_DEFAULT;
        }
    }
}

/**
 * @brief CanTp_MainFunction - AUTOSAR CAN Transport Layer API
 * @details Implements the AUTOSAR CanTp_MainFunction function for CAN TP segmentation/reassembly
 * @return Std_ReturnType or void per AUTOSAR specification
 */
/** @req SWS_CanTp_00011 */
void CanTp_MainFunction(void)
{
    if (CanTp_Initialized == FALSE) {
        return;
    }

    /* Process all channels */
    for (uint8 i = 0U; i < CANTP_MAX_CHANNEL_CNT; i++) {
        CanTp_ChannelRuntimeType* runtime = &CanTp_ChannelRuntime[i];

        if (runtime->State == CANTP_CH_IDLE) {
            continue;
        }

        CanTp_ProcessChannelTimers(runtime);
        CanTp_HandleChannelTimeout(runtime, i);
        CanTp_SendNextCfIfDue(runtime, i);
    }

    /* Drain the Rx frame queue: the protocol handling of received frames runs
     * here in task context (never in CanTp_RxIndication / ISR context).
     * Draining after the channel processing keeps the timeout and STmin gating
     * timing of frames processed in this cycle identical to the legacy
     * behaviour where protocol work happened between MainFunction calls. */
    CanTp_RxQueueEntryType rxEntry;
    while (CanTp_RxQueueDequeue(&rxEntry) == TRUE) {
        CanTp_ProcessRxFrame(rxEntry.RxPduId, rxEntry.SduData, rxEntry.SduLength, rxEntry.MetaDataValid, rxEntry.MetaData);
    }
}

#define CANTP_STOP_SEC_CODE
#include "MemMap.h"
