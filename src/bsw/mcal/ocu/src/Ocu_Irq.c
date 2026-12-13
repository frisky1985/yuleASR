/**
 * @file Ocu_Irq.c
 * @brief OCU (Output Compare Unit) Driver interrupt handling
 * @version 1.0.0
 * @date 2026-04-29
 * @author Shanghai Yule Electronics Technology Co., Ltd.
 * @copyright Copyright (c) 2026 Shanghai Yule Electronics Technology Co., Ltd.
 *
 * AutoSAR Standard: OCU Driver Interrupt Handling
 * Layer: MCAL (Microcontroller Driver Layer)
 * ASIL Level: D
 * MISRA C:2012 Compliant
 *
 * The compare action itself is applied by hardware (see hw/<chip>/Ocu_Hw.c);
 * this file only dispatches the event, mirrors the resulting pin level into
 * the software state and calls the application notification.
 */

/*==================================================================================================
*                                          INCLUDE FILES
==================================================================================================*/
#include "Ocu.h"
#include "Ocu_Private.h"
#include "Ocu_Hw.h"

#if (OCU_DEV_ERROR_DETECT == STD_ON)
#include "Det.h"
#endif

/*==================================================================================================
*                                    LOCAL FUNCTIONS
==================================================================================================*/
#define OCU_START_SEC_CODE
#include "MemMap.h"

/**
 * @brief Common interrupt handler for all channels
 * @param Channel Channel that triggered the interrupt
 */
static void Ocu_IrqHandler(Ocu_ChannelType Channel)
{
    if (Ocu_Hw_IsChannelAvailable(Channel) == FALSE)
    {
        return;
    }

    if (Ocu_Hw_IsCompareEventPending(Channel) == FALSE)
    {
        return;
    }

    /* Acknowledge first so a new match during the callback is not lost. */
    Ocu_Hw_ClearCompareEvent(Channel);

    Ocu_ProcessCompareMatch(Channel);

    #if (OCU_NOTIFICATION_SUPPORTED == STD_ON)
    if ((Ocu_ChannelState[Channel].NotificationEnabled != FALSE) &&
        (Ocu_CurrentConfig != NULL_PTR) &&
        (Ocu_CurrentConfig->Channels[Channel].Notification != NULL_PTR))
    {
        Ocu_CurrentConfig->Channels[Channel].Notification();
    }
    #endif
}

/*==================================================================================================
*                                    GLOBAL FUNCTIONS
==================================================================================================*/

/**
 * @brief Synchronises the channel state with the pin level driven by hardware.
 * @param Channel Channel that triggered compare match
 * @implements Ocu_ProcessCompareMatch
 */
/** @req SWS_Ocu_00007 */
void Ocu_ProcessCompareMatch(Ocu_ChannelType Channel)
{
    Ocu_ChannelState[Channel].CurrentPinState = Ocu_Hw_GetPinState(Channel);
}

/*==================================================================================================
*                                    INTERRUPT SERVICE ROUTINES
==================================================================================================*/

/**
 * @brief OCU Channel 0 Interrupt Handler
 * @implements Ocu_Channel0_IrqHandler
 */
/** @req SWS_Ocu_00011 */
void Ocu_Channel0_IrqHandler(void){
    #if (OCU_CHANNEL_0_ENABLE == STD_ON)
    Ocu_IrqHandler(OCU_CHANNEL_0);
    #endif
}

/**
 * @brief OCU Channel 1 Interrupt Handler
 * @implements Ocu_Channel1_IrqHandler
 */
/** @req SWS_Ocu_00011 */
void Ocu_Channel1_IrqHandler(void){
    #if (OCU_CHANNEL_1_ENABLE == STD_ON)
    Ocu_IrqHandler(OCU_CHANNEL_1);
    #endif
}

/**
 * @brief OCU Channel 2 Interrupt Handler
 * @implements Ocu_Channel2_IrqHandler
 */
/** @req SWS_Ocu_00011 */
void Ocu_Channel2_IrqHandler(void){
    #if (OCU_CHANNEL_2_ENABLE == STD_ON)
    Ocu_IrqHandler(OCU_CHANNEL_2);
    #endif
}

/**
 * @brief OCU Channel 3 Interrupt Handler
 * @implements Ocu_Channel3_IrqHandler
 */
/** @req SWS_Ocu_00011 */
void Ocu_Channel3_IrqHandler(void){
    #if (OCU_CHANNEL_3_ENABLE == STD_ON)
    Ocu_IrqHandler(OCU_CHANNEL_3);
    #endif
}

#define OCU_STOP_SEC_CODE
#include "MemMap.h"
