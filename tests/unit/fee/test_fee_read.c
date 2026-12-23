/**
 * @file test_fee_read.c
 * @brief Fee Read Operation Tests
 */

#include "unity.h"
#include "test_framework.h"
#include "Fee.h"

static uint8 test_buffer[256];

void setUp(void) {
    Fee_Init(&Fee_Config);
}

void tearDown(void) {
    Fee_DeInit();
}

void test_Fee_Read_ValidParams(void) {
    uint8 writeBuffer[32];
    Std_ReturnType result;

    memset(writeBuffer, 0x5A, sizeof(writeBuffer));
    memset(test_buffer, 0, sizeof(test_buffer));

    /* AUTOSAR SWS_Fee: 未写入过的块属于无效数据, Fee_Read 必须先有写入才能返回 E_OK。
     * 原用例直接读块 0 并期望 E_OK, 与实现语义不符 (HEAD 即已失败)。 */
    TEST_ASSERT_EQUAL(E_OK, Fee_Write(0, writeBuffer));
    /* Fee 的写作业是异步的: 需要驱动主函数把 Fls 作业跑完, 块才可读 */
    for (uint8 i = 0U; i < 20U; i++) {
        Fee_MainFunction();
    }

    result = Fee_Read(0, 0, test_buffer, 32);
    TEST_ASSERT_EQUAL(E_OK, result);
    /* Fee_Read 同样是异步作业：必须驱动主函数把 Fls 读作业跑完之后缓冲区才有数据 */
    for (uint8 i = 0U; (i < 20U) && (Fee_GetJobResult() == FEE_JOB_PENDING); i++) {
        Fee_MainFunction();
    }
    TEST_ASSERT_EQUAL(FEE_JOB_OK, Fee_GetJobResult());
    /* 读回的数据必须与写入一致 —— 只断言 E_OK 无法发现"返回成功但内容为空/错块" */
    TEST_ASSERT_EQUAL_UINT8_ARRAY(writeBuffer, test_buffer, sizeof(writeBuffer));
}

void test_Fee_Read_InvalidBlock(void) {
    memset(test_buffer, 0, sizeof(test_buffer));
    Std_ReturnType result = Fee_Read(999, 0, test_buffer, 32);
    TEST_ASSERT_EQUAL(E_NOT_OK, result);
}

void test_Fee_Read_NullBuffer(void) {
    Std_ReturnType result = Fee_Read(0, 0, NULL_PTR, 32);
    TEST_ASSERT_EQUAL(E_NOT_OK, result);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_Fee_Read_ValidParams);
    RUN_TEST(test_Fee_Read_InvalidBlock);
    RUN_TEST(test_Fee_Read_NullBuffer);
    return UNITY_END();
}
