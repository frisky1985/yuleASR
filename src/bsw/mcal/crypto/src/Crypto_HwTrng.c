/**********************************************************************************************************************
 * @file       Crypto_HwTrng.c
 * @brief      Hardware True Random Number Generator service layer
 * @author     YuleTech AutoSAR Team
 * @version    1.1.0
 * @date       2025-05-01
 * @copyright  Shanghai Yule Electronics Technology Co., Ltd.
 *
 * @description
 *      Generic TRNG service layer. Owns API validation, DET reporting, the
 *      module state machine and byte/error statistics. Entropy collection is
 *      delegated to the Crypto_Hw provider contract (hw/Crypto_Hw.h): the
 *      ring-oscillator register map, FIFO level decoding and NIST health-test
 *      registers that used to be poked here were vendor specific and had no
 *      matching driver in tree, so they were removed.
 *
 *      A provider that cannot drive an entropy source reports
 *      SupportsTrng = FALSE; every call then reports CRYPTO_E_NOT_SUPPORTED
 *      and returns E_NOT_OK instead of handing out fabricated random bytes.
 *
 * @hardware_reference
 *      NXP S32K3xx Reference Manual - TRNG Module
 *********************************************************************************************************************/

/**********************************************************************************************************************
 * INCLUDES
 *********************************************************************************************************************/
#include "Crypto_HwTrng.h"
#include "Crypto_Hw.h"
#include "Crypto_Cfg.h"
#include "MemMap.h"
#include "Det.h"

/**********************************************************************************************************************
 * LOCAL MACROS
 *********************************************************************************************************************/
#if (CRYPTO_CFG_DEV_ERROR_DETECT == STD_ON)
#define CRYPTO_TRNG_DET(ServiceId, ErrorId) \
    (void)Det_ReportError(CRYPTO_MODULE_ID, 0U, (ServiceId), (ErrorId))
#else
#define CRYPTO_TRNG_DET(ServiceId, ErrorId) \
    do { (void)(ServiceId); (void)(ErrorId); } while (0)
#endif

/* 自检采样长度: 足够发现 "恒定输出" 这类硬失效, 又不拖长启动时间 */
#define TRNG_SELFTEST_BYTES                 (64U)

/**********************************************************************************************************************
 * LOCAL DATA TYPES
 *********************************************************************************************************************/
typedef struct
{
    Crypto_HwTrngStateType state;
    uint32 generatedBytes;
    uint32 errorCount;
} Trng_InternalStateType;

/**********************************************************************************************************************
 * LOCAL VARIABLES
 *********************************************************************************************************************/
#define CRYPTO_START_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

STATIC Trng_InternalStateType Trng_State;
STATIC const Crypto_HwTrngConfigType* Trng_ConfigPtr = NULL_PTR;

#define CRYPTO_STOP_SEC_VAR_CLEARED_UNSPECIFIED
#include "MemMap.h"

/**********************************************************************************************************************
 * LOCAL FUNCTION PROTOTYPES
 *********************************************************************************************************************/
STATIC boolean Trng_ConfigValid(const Crypto_HwTrngConfigType* config);
STATIC boolean Trng_Supported(void);
STATIC Std_ReturnType Trng_CheckReady(uint8 ServiceId);
STATIC boolean Trng_BufferPlausible(const uint8* buffer, uint32 length);
STATIC void Trng_UpdateEntropyLevel(uint32 entropyBits, Crypto_HwTrngStatusType* status);

/**********************************************************************************************************************
 * LOCAL FUNCTIONS
 *********************************************************************************************************************/

STATIC boolean Trng_ConfigValid(const Crypto_HwTrngConfigType* config)
{
    return (config != NULL_PTR) ? TRUE : FALSE;
}

STATIC boolean Trng_Supported(void)
{
    const Crypto_Hw_CapabilitiesType* capabilities = Crypto_Hw_GetCapabilities();

    return ((capabilities != NULL_PTR) && (capabilities->SupportsTrng == TRUE)) ? TRUE : FALSE;
}

/**
 * @brief 操作前置条件: 模块 READY 且后端具备熵源
 */
STATIC Std_ReturnType Trng_CheckReady(uint8 ServiceId)
{
    if (Trng_State.state != CRYPTO_HWTRNG_STATE_READY)
    {
        return E_NOT_OK;
    }
    if (Trng_Supported() == FALSE)
    {
        CRYPTO_TRNG_DET(ServiceId, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }

    return E_OK;
}

/**
 * @brief 硬失效判别: 全 0 或全部字节相同的输出不可能是合格熵源
 */
STATIC boolean Trng_BufferPlausible(const uint8* buffer, uint32 length)
{
    uint32 i;
    boolean varies = FALSE;

    if (length == 0U)
    {
        return FALSE;
    }

    for (i = 1U; i < length; i++)
    {
        if (buffer[i] != buffer[0])
        {
            varies = TRUE;
            break;
        }
    }

    return varies;
}

/**
 * @brief 熵估计值 → 分级
 */
STATIC void Trng_UpdateEntropyLevel(uint32 entropyBits, Crypto_HwTrngStatusType* status)
{
    if (entropyBits >= 192U)
    {
        status->entropyLevel = CRYPTO_HWTRNG_ENTROPY_HIGH;
    }
    else if (entropyBits >= CRYPTO_HWTRNG_ENTROPY_BITS)
    {
        status->entropyLevel = CRYPTO_HWTRNG_ENTROPY_MEDIUM;
    }
    else
    {
        status->entropyLevel = CRYPTO_HWTRNG_ENTROPY_LOW;
    }
}

/**********************************************************************************************************************
 * GLOBAL FUNCTIONS
 *********************************************************************************************************************/

#define CRYPTO_START_SEC_CODE
#include "MemMap.h"

/** @req SWS_Crypto_00040 */
Std_ReturnType Crypto_HwTrng_Init(const Crypto_HwTrngConfigType* config)
{
    if (Trng_State.state != CRYPTO_HWTRNG_STATE_UNINIT)
    {
        return E_NOT_OK;
    }

    if (Trng_ConfigValid(config) == FALSE)
    {
        return E_NOT_OK;
    }

    if (Trng_Supported() == FALSE)
    {
        CRYPTO_TRNG_DET(CRYPTO_HWTRNG_SID_INIT, CRYPTO_E_NOT_SUPPORTED);
        return E_NOT_OK;
    }

    if (Crypto_Hw_RandomInit() != E_OK)
    {
        CRYPTO_TRNG_DET(CRYPTO_HWTRNG_SID_INIT, CRYPTO_E_HSM_GENERAL_ERROR);
        return E_NOT_OK;
    }

    Trng_ConfigPtr = config;
    Trng_State.state = CRYPTO_HWTRNG_STATE_READY;
    Trng_State.generatedBytes = 0U;
    Trng_State.errorCount = 0U;

    return E_OK;
}

/** @req SWS_Crypto_00041 */
void Crypto_HwTrng_DeInit(void)
{
    if (Trng_State.state == CRYPTO_HWTRNG_STATE_UNINIT)
    {
        return;
    }

    (void)Crypto_Hw_RandomDeInit();

    Trng_State.state = CRYPTO_HWTRNG_STATE_UNINIT;
    Trng_State.generatedBytes = 0U;
    Trng_State.errorCount = 0U;
    Trng_ConfigPtr = NULL_PTR;
}

/**
 * @brief 自检: 采样一段熵并做硬失效判别
 * @details 统计类测试由后端 (厂商例程/固件) 负责; 这里只拒绝明显不可能
 *          来自真实熵源的输出, 因此不会把 "没测" 报告成 "通过了统计测试"。
 */
/** @req SWS_Crypto_00042 */
Std_ReturnType Crypto_HwTrng_SelfTest(void)
{
    uint8 sample[TRNG_SELFTEST_BYTES];
    Std_ReturnType result;

    if (Trng_CheckReady(CRYPTO_HWTRNG_SID_SELFTEST) != E_OK)
    {
        return E_NOT_OK;
    }

    Trng_State.state = CRYPTO_HWTRNG_STATE_BUSY;

    result = Crypto_Hw_RandomGenerate(sample, TRNG_SELFTEST_BYTES,
                                      CRYPTO_HWTRNG_TIMEOUT_SELFTEST);
    if (result != E_OK)
    {
        Trng_State.errorCount++;
        CRYPTO_TRNG_DET(CRYPTO_HWTRNG_SID_SELFTEST, CRYPTO_E_HSM_GENERAL_ERROR);
        Trng_State.state = CRYPTO_HWTRNG_STATE_ERROR;
        return E_NOT_OK;
    }

    if (Trng_BufferPlausible(sample, TRNG_SELFTEST_BYTES) == FALSE)
    {
        Trng_State.errorCount++;
        CRYPTO_TRNG_DET(CRYPTO_HWTRNG_SID_SELFTEST, CRYPTO_E_ENTROPY_EXHAUSTION);
        Trng_State.state = CRYPTO_HWTRNG_STATE_ERROR;
        return E_NOT_OK;
    }

    Trng_State.generatedBytes += TRNG_SELFTEST_BYTES;
    Trng_State.state = CRYPTO_HWTRNG_STATE_READY;

    return E_OK;
}

/** @req SWS_Crypto_00043 */
Std_ReturnType Crypto_HwTrng_GetStatus(Crypto_HwTrngStatusType* status)
{
    uint32 entropyBits = 0U;
    boolean entropyValid = FALSE;
    Std_ReturnType result;

    if (status == NULL_PTR)
    {
        return E_NOT_OK;
    }
    if (Trng_State.state == CRYPTO_HWTRNG_STATE_UNINIT)
    {
        return E_NOT_OK;
    }

    status->state = Trng_State.state;
    status->generatedBytes = Trng_State.generatedBytes;
    status->errorCount = Trng_State.errorCount;

    result = Crypto_Hw_RandomStatus(&entropyBits, &entropyValid);
    if (result == E_OK)
    {
        /* The provider is the only authority on entropy quality: the driver
         * reports exactly what the backend claims, never a default "passed". */
        status->healthTestPassed = entropyValid;
        status->entropyValid = entropyValid;
        Trng_UpdateEntropyLevel(entropyBits, status);
    }
    else
    {
        status->healthTestPassed = FALSE;
        status->entropyValid = FALSE;
        status->entropyLevel = CRYPTO_HWTRNG_ENTROPY_LOW;
    }

    return E_OK;
}

/** @req SWS_Crypto_00044 */
Std_ReturnType Crypto_HwTrng_Generate(uint8* output, uint32 length)
{
    return Crypto_HwTrng_GenerateBlocking(output, length, CRYPTO_HWTRNG_TIMEOUT_DEFAULT);
}

/** @req SWS_Crypto_00045 */
Std_ReturnType Crypto_HwTrng_GenerateBlocking(uint8* output,
                                               uint32 length,
                                               uint32 timeoutUs)
{
    Std_ReturnType result;

    if ((output == NULL_PTR) || (length == 0U) ||
        (length > CRYPTO_HWTRNG_MAX_REQUEST_SIZE))
    {
        return E_NOT_OK;
    }

    if (Trng_CheckReady(CRYPTO_HWTRNG_SID_GENERATE) != E_OK)
    {
        return E_NOT_OK;
    }

    Trng_State.state = CRYPTO_HWTRNG_STATE_BUSY;
    result = Crypto_Hw_RandomGenerate(output, length, timeoutUs);

    if (result == E_OK)
    {
        Trng_State.generatedBytes += length;
        Trng_State.state = CRYPTO_HWTRNG_STATE_READY;
    }
    else
    {
        Trng_State.errorCount++;
        CRYPTO_TRNG_DET(CRYPTO_HWTRNG_SID_GENERATE, CRYPTO_E_HSM_GENERAL_ERROR);
        Trng_State.state = CRYPTO_HWTRNG_STATE_ERROR;
    }

    return result;
}

/** @req SWS_Crypto_00046 */
Std_ReturnType Crypto_HwTrng_GetEntropyEstimate(uint32* entropyBits)
{
    boolean entropyValid = FALSE;
    Std_ReturnType result;

    if (entropyBits == NULL_PTR)
    {
        return E_NOT_OK;
    }
    if (Trng_State.state == CRYPTO_HWTRNG_STATE_UNINIT)
    {
        return E_NOT_OK;
    }

    result = Crypto_Hw_RandomStatus(entropyBits, &entropyValid);
    if (result != E_OK)
    {
        *entropyBits = 0U;
    }

    return result;
}

/** @req SWS_Crypto_00047 */
Std_ReturnType Crypto_HwTrng_Reseed(const uint8* seedData, uint32 seedLength)
{
    Std_ReturnType result;

    (void)seedData;
    (void)seedLength;

    if (Trng_CheckReady(CRYPTO_HWTRNG_SID_RESEED) != E_OK)
    {
        return E_NOT_OK;
    }

    Trng_State.state = CRYPTO_HWTRNG_STATE_BUSY;
    result = Crypto_Hw_RandomReseed();

    if (result == E_OK)
    {
        Trng_State.state = CRYPTO_HWTRNG_STATE_READY;
    }
    else
    {
        Trng_State.errorCount++;
        CRYPTO_TRNG_DET(CRYPTO_HWTRNG_SID_RESEED, CRYPTO_E_HSM_GENERAL_ERROR);
        Trng_State.state = CRYPTO_HWTRNG_STATE_ERROR;
    }

    return result;
}

/** @req SWS_Crypto_00048 */
boolean Crypto_HwTrng_IsEntropyAvailable(void)
{
    uint32 entropyBits = 0U;
    boolean entropyValid = FALSE;

    if (Trng_CheckReady(CRYPTO_HWTRNG_SID_GETENTROPY) != E_OK)
    {
        return FALSE;
    }

    if (Crypto_Hw_RandomStatus(&entropyBits, &entropyValid) != E_OK)
    {
        return FALSE;
    }

    return entropyValid;
}

/** @req SWS_Crypto_00049 */
Std_ReturnType Crypto_HwTrng_WaitReady(uint32 timeoutUs)
{
    if (Trng_ConfigPtr == NULL_PTR)
    {
        return E_NOT_OK;
    }

    return Crypto_Hw_WaitReady(timeoutUs);
}

#define CRYPTO_STOP_SEC_CODE
#include "MemMap.h"

/**********************************************************************************************************************
 * END OF FILE
 **********************************************************************************************************************/
