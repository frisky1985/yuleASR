/**
 * @file fee_test_support.c
 * @brief Host-side support for the Fee unit tests.
 *
 * Provides:
 *  - the Fee_Config instance referenced as `extern const Fee_ConfigType Fee_Config`
 *    by the test cases (the production tree only generates it at integration time);
 *  - Det_ReportError capturing for DET assertions;
 *  - host stubs for the Fls driver (the real Fls driver needs S32K312 registers).
 */

#include "Fee.h"
#include "Fls.h"
#include "Det.h"
#include <string.h>

/*==================================================================================================
*                                  Fls stub behaviour hooks
*================================================================================================*/
Fls_JobResultType  FeeTest_FlsJobResult = MEMIF_JOB_OK;
Std_ReturnType     FeeTest_FlsEraseResult = E_OK;
Std_ReturnType     FeeTest_FlsWriteResult = E_OK;
uint8              FeeTest_FlsReadFillByte = 0xFFu;
uint16             FeeTest_DetCallCount = 0u;
uint8              FeeTest_DetLastApiId = 0xFFu;
uint8              FeeTest_DetLastErrorId = 0xFFu;

/*==================================================================================================
*                                  Fls 伪闪存（保存写入内容）
*
* 只做"读回 0xFF"的桩无法验证 Fee 的写-读数据通路：Fee_Read 异步作业跑完后
* 缓冲区内容是 Fls_Read 给的，若不保存写入数据，任何"写什么读什么"的断言都
* 必然失败或永远得不到验证。这里用一块 RAM 镜像 + 有效位标记实现：
*   - Fls_Erase 把区域标记为未写，读回 FeeTest_FlsReadFillByte
*   - Fls_Write 保存数据并置有效位
*   - Fls_Read  有效位为 1 返回保存的数据，否则返回填充字节
* 语义与真实 FLS 一致（擦除后为擦除态），不改变任何既有用例对"未写区域"的预期。
*================================================================================================*/
#define FEE_TEST_FLASH_BASE  (0x10000000u)
#define FEE_TEST_FLASH_SIZE  (4u * 65536u)

static uint8 FeeTest_FlashData[FEE_TEST_FLASH_SIZE];
static uint8 FeeTest_FlashValid[FEE_TEST_FLASH_SIZE];

static boolean FeeTest_FlashRange(Fls_AddressType Address, Fls_LengthType Length,
                                  uint32* Offset, uint32* Count)
{
    uint32 offset;

    if (Address < FEE_TEST_FLASH_BASE)
    {
        return FALSE;
    }
    offset = (uint32)(Address - FEE_TEST_FLASH_BASE);
    if ((offset >= FEE_TEST_FLASH_SIZE) || ((offset + Length) > FEE_TEST_FLASH_SIZE))
    {
        return FALSE;
    }
    *Offset = offset;
    *Count  = (uint32)Length;
    return TRUE;
}

/*==================================================================================================
*                                  Fee configuration
*================================================================================================*/
#define FEE_TEST_BLOCK_COUNT   (16u)
#define FEE_TEST_SECTOR_COUNT  (4u)

static const Fee_BlockConfigType FeeTest_BlockConfig[FEE_TEST_BLOCK_COUNT] = {
    { 0u,   64u,  0u, 1000u, FALSE, FALSE, FALSE, NULL_PTR },
    { 1u,  256u,  0u, 1000u, FALSE, FALSE, FALSE, NULL_PTR },
    { 2u,  512u,  0u, 1000u, FALSE, FALSE, FALSE, NULL_PTR },
    { 3u,   17u,  0u, 1000u, FALSE, FALSE, FALSE, NULL_PTR },
    { 4u,    8u,  0u, 1000u, FALSE, FALSE, FALSE, NULL_PTR },
    { 5u,  128u, 64u, 1000u, TRUE,  FALSE, TRUE,  NULL_PTR },
    { 6u,  128u,  0u, 1000u, FALSE, FALSE, FALSE, NULL_PTR },
    { 7u,  128u,  0u, 1000u, FALSE, FALSE, FALSE, NULL_PTR },
    { 8u,  256u,  0u, 1000u, FALSE, FALSE, FALSE, NULL_PTR },
    { 9u,   64u,  0u, 1000u, FALSE, FALSE, FALSE, NULL_PTR },
    { 10u,  64u,  0u, 1000u, FALSE, FALSE, FALSE, NULL_PTR },
    { 11u,  64u,  0u, 1000u, FALSE, FALSE, FALSE, NULL_PTR },
    { 12u,  64u,  0u, 1000u, FALSE, FALSE, FALSE, NULL_PTR },
    { 13u,  64u,  0u, 1000u, FALSE, FALSE, FALSE, NULL_PTR },
    { 14u,  64u,  0u, 1000u, FALSE, FALSE, FALSE, NULL_PTR },
    { 15u,  64u,  0u, 1000u, FALSE, FALSE, FALSE, NULL_PTR }
};

static const Fee_SectorConfigType FeeTest_SectorConfig[FEE_TEST_SECTOR_COUNT] = {
    { 0x10000000u, 65536u, 0u, TRUE  },
    { 0x10010000u, 65536u, 0u, TRUE  },
    { 0x10020000u, 65536u, 0u, FALSE },
    { 0x10030000u, 65536u, 0u, FALSE }
};

const Fee_ConfigType Fee_Config = {
    FeeTest_BlockConfig,
    FeeTest_SectorConfig,
    FEE_TEST_BLOCK_COUNT,
    FEE_TEST_SECTOR_COUNT,
    8u,
    10u,
    10000u,
    100000u,
    100000u,
    FALSE,
    FALSE,
    FALSE,
    TRUE,
    TRUE,
    TRUE,
    TRUE
};

/*==================================================================================================
*                                  Det stub
*================================================================================================*/
Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId)
{
    (void)ModuleId;
    (void)InstanceId;
    FeeTest_DetCallCount++;
    FeeTest_DetLastApiId = ApiId;
    FeeTest_DetLastErrorId = ErrorId;
    return E_OK;
}

/*==================================================================================================
*                                  Fls stubs
*================================================================================================*/
void Fls_Init(const Fls_ConfigType* ConfigPtr)
{
    (void)ConfigPtr;
}

Std_ReturnType Fls_Erase(Fls_AddressType TargetAddress, Fls_LengthType Length)
{
    uint32 offset = 0u;
    uint32 count = 0u;

    if (FeeTest_FlashRange(TargetAddress, Length, &offset, &count) == TRUE)
    {
        (void)memset(&FeeTest_FlashValid[offset], 0, (size_t)count);
    }
    return FeeTest_FlsEraseResult;
}

Std_ReturnType Fls_Write(Fls_AddressType TargetAddress, const uint8* SourceAddress, Fls_LengthType Length)
{
    uint32 offset = 0u;
    uint32 count = 0u;

    if ((SourceAddress != NULL_PTR) &&
        (FeeTest_FlashRange(TargetAddress, Length, &offset, &count) == TRUE))
    {
        (void)memcpy(&FeeTest_FlashData[offset], SourceAddress, (size_t)count);
        (void)memset(&FeeTest_FlashValid[offset], 1, (size_t)count);
    }
    return FeeTest_FlsWriteResult;
}

void Fls_Read(Fls_AddressType SourceAddress, uint8* TargetAddressPtr, Fls_LengthType Length)
{
    uint32 offset = 0u;
    uint32 count = 0u;
    uint32 i;

    if (TargetAddressPtr == NULL_PTR)
    {
        return;
    }
    if (FeeTest_FlashRange(SourceAddress, Length, &offset, &count) == FALSE)
    {
        (void)memset(TargetAddressPtr, FeeTest_FlsReadFillByte, (size_t)Length);
        return;
    }
    for (i = 0u; i < count; i++)
    {
        TargetAddressPtr[i] = (FeeTest_FlashValid[offset + i] != 0u)
                                ? FeeTest_FlashData[offset + i]
                                : FeeTest_FlsReadFillByte;
    }
}

void Fls_Compare(Fls_AddressType SourceAddress, const uint8* TargetAddressPtr, Fls_LengthType Length)
{
    (void)SourceAddress;
    (void)TargetAddressPtr;
    (void)Length;
}

void Fls_SetMode(MemIf_ModeType Mode)
{
    (void)Mode;
}

Fls_JobResultType Fls_GetJobResult(void)
{
    return FeeTest_FlsJobResult;
}

void Fls_Cancel(void)
{
    FeeTest_FlsJobResult = MEMIF_JOB_CANCELED;
}

void Fls_MainFunction(void)
{
}

void Fls_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
    if (versioninfo != NULL_PTR)
    {
        (void)memset(versioninfo, 0, sizeof(*versioninfo));
    }
}

/* NvM completion callbacks invoked by Fee_JobEndNotification/ErrorNotification.
 * (Fls_JobEndNotification/Fls_JobErrorNotification are defined by Fee.c itself.) */
void NvM_JobEndNotification(void)
{
}

void NvM_JobErrorNotification(void)
{
}
