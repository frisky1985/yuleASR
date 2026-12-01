/**********************************************************************************************************************
 * @file       test_platform_chipselect.c
 * @brief      Host unit tests for Platform_ChipSelect.h variant resolution
 * @author     YuleTech AutoSAR Team
 * @date       2026-12-01
 * @copyright  Shanghai Yule Electronics Technology Co., Ltd.
 *
 * @description
 *      The same source is built several times with different
 *      YULE_TARGET_CHIP_<CHIP> definitions (see CMakeLists.txt). Each build
 *      checks that exactly one variant is selected, that the default is only
 *      applied when nothing was selected, and that memory/peripheral values
 *      match the chosen derivative.
 *********************************************************************************************************************/

#include <stdint.h>

#include "unity.h"
#include "Platform_ChipSelect.h"

/* Expectations for this build's variant */
#if defined(YULE_TARGET_CHIP_S32K348)
#define EXPECT_CHIP_NAME  "S32K348"
#define EXPECT_FLASH      (8U * 1024U * 1024U)
#define EXPECT_SRAM       (1024U * 1024U)
#define EXPECT_CAN        8U
#elif defined(YULE_TARGET_CHIP_S32K344)
#define EXPECT_CHIP_NAME  "S32K344"
#define EXPECT_FLASH      (4U * 1024U * 1024U)
#define EXPECT_SRAM       (512U * 1024U)
#define EXPECT_CAN        8U
#elif defined(YULE_TARGET_CHIP_S32K322)
#define EXPECT_CHIP_NAME  "S32K322"
#define EXPECT_FLASH      (2U * 1024U * 1024U)
#define EXPECT_SRAM       (256U * 1024U)
#define EXPECT_CAN        6U
#else
/* No chip macro passed on the command line: the header must default to 312. */
#define EXPECT_CHIP_NAME  "S32K312"
#define EXPECT_FLASH      (4U * 1024U * 1024U)
#define EXPECT_SRAM       (512U * 1024U)
#define EXPECT_CAN        6U
#endif

void setUp(void)
{
}

void tearDown(void)
{
}

static uint32_t selected_variant_count(void)
{
    uint32_t count = 0U;
#if defined(YULE_TARGET_CHIP_S32K312)
    count++;
#endif
#if defined(YULE_TARGET_CHIP_S32K314)
    count++;
#endif
#if defined(YULE_TARGET_CHIP_S32K322)
    count++;
#endif
#if defined(YULE_TARGET_CHIP_S32K324)
    count++;
#endif
#if defined(YULE_TARGET_CHIP_S32K328)
    count++;
#endif
#if defined(YULE_TARGET_CHIP_S32K344)
    count++;
#endif
#if defined(YULE_TARGET_CHIP_S32K348)
    count++;
#endif
    return count;
}

static uint32_t selected_family_count(void)
{
    uint32_t count = 0U;
#if defined(YULE_CHIP_FAMILY_S32K31X)
    count++;
#endif
#if defined(YULE_CHIP_FAMILY_S32K32X)
    count++;
#endif
#if defined(YULE_CHIP_FAMILY_S32K34X)
    count++;
#endif
    return count;
}

static void test_exactly_one_variant_and_family_selected(void)
{
    TEST_ASSERT_EQUAL_UINT32(1U, selected_variant_count());
    TEST_ASSERT_EQUAL_UINT32(1U, selected_family_count());
}

static void test_chip_identity_matches_selection(void)
{
    TEST_ASSERT_EQUAL_STRING(EXPECT_CHIP_NAME, PLATFORM_CHIP_NAME);
    TEST_ASSERT_EQUAL_UINT32(EXPECT_FLASH, PLATFORM_FLASH_SIZE);
    TEST_ASSERT_EQUAL_UINT32(EXPECT_SRAM, PLATFORM_SRAM_SIZE);
}

static void test_family_peripheral_baseline(void)
{
    TEST_ASSERT_EQUAL_UINT32(EXPECT_CAN, PLATFORM_CAN_COUNT);
    TEST_ASSERT_TRUE(PLATFORM_ADC_COUNT > 0U);
    TEST_ASSERT_TRUE(PLATFORM_LPSPI_COUNT > 0U);
    TEST_ASSERT_TRUE(PLATFORM_LPUART_COUNT > 0U);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_exactly_one_variant_and_family_selected);
    RUN_TEST(test_chip_identity_matches_selection);
    RUN_TEST(test_family_peripheral_baseline);
    return UNITY_END();
}
