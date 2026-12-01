/*==================================================================================================
 * Platform_ChipSelect.h - S32K3 family chip selection
 *
 * Selects the target chip within the NXP S32K3 family. Each chip variant
 * has its own set of NXP RTD register definition headers.
 *
 * Supported chips (via YULE_TARGET_CHIP CMake option):
 *   S32K312  (default) - S32K31x: Cortex-M7, 4MB Flash, 512KB SRAM
 *   S32K314            - S32K31x: Cortex-M7, 4MB Flash, 512KB SRAM
 *   S32K322            - S32K32x: Cortex-M7, 2MB Flash, 256KB SRAM
 *   S32K324            - S32K32x: Cortex-M7, 4MB Flash, 512KB SRAM
 *   S32K328            - S32K32x: Cortex-M7, 8MB Flash, 1MB SRAM
 *   S32K344            - S32K34x: Cortex-M7, 4MB Flash, 512KB SRAM
 *   S32K348            - S32K34x: Cortex-M7, 8MB Flash, 1MB SRAM
 *
 * The build system exports YULE_TARGET_CHIP_<CHIP> (see src/platform/
 * CMakeLists.txt). If none is given, S32K312 is selected. The default is only
 * applied when *no* chip macro is present, so an explicitly selected variant
 * can never be overridden by the default.
 *
 * Peripheral counts are family baselines: derivatives within a family may
 * populate fewer instances. Confirm against the derivative datasheet before
 * generating MCAL configuration.
 *
 * Usage:
 *   cmake -DYULE_TARGET_CHIP=S32K344 -DYULE_USE_NXP_RTD=ON ..
 *================================================================================================*/
#ifndef PLATFORM_CHIPSELECT_H
#define PLATFORM_CHIPSELECT_H

/* Default target chip, applied only when no variant was selected explicitly. */
#if !defined(YULE_TARGET_CHIP_S32K312) && !defined(YULE_TARGET_CHIP_S32K314) && \
    !defined(YULE_TARGET_CHIP_S32K322) && !defined(YULE_TARGET_CHIP_S32K324) && \
    !defined(YULE_TARGET_CHIP_S32K328) && !defined(YULE_TARGET_CHIP_S32K344) && \
    !defined(YULE_TARGET_CHIP_S32K348)
#define YULE_TARGET_CHIP_S32K312
#endif

/* Chip family identification */
#if defined(YULE_TARGET_CHIP_S32K312) || defined(YULE_TARGET_CHIP_S32K314)
#define YULE_CHIP_FAMILY_S32K31X
#elif defined(YULE_TARGET_CHIP_S32K322) || defined(YULE_TARGET_CHIP_S32K324) || defined(YULE_TARGET_CHIP_S32K328)
#define YULE_CHIP_FAMILY_S32K32X
#elif defined(YULE_TARGET_CHIP_S32K344) || defined(YULE_TARGET_CHIP_S32K348)
#define YULE_CHIP_FAMILY_S32K34X
#endif

/* Family peripheral baselines */
#if defined(YULE_CHIP_FAMILY_S32K31X) || defined(YULE_CHIP_FAMILY_S32K32X)
#define PLATFORM_CAN_COUNT    6U
#define PLATFORM_ADC_COUNT    2U
#define PLATFORM_LPSPI_COUNT  4U
#define PLATFORM_LPUART_COUNT 8U
#elif defined(YULE_CHIP_FAMILY_S32K34X)
#define PLATFORM_CAN_COUNT    8U
#define PLATFORM_ADC_COUNT    3U
#define PLATFORM_LPSPI_COUNT  6U
#define PLATFORM_LPUART_COUNT 16U
#endif

/* Chip-specific memory sizes and identification */
#if defined(YULE_TARGET_CHIP_S32K312)
#define PLATFORM_CHIP_NAME    "S32K312"
#define PLATFORM_FLASH_SIZE   (4U * 1024U * 1024U)
#define PLATFORM_SRAM_SIZE    (512U * 1024U)
#elif defined(YULE_TARGET_CHIP_S32K314)
#define PLATFORM_CHIP_NAME    "S32K314"
#define PLATFORM_FLASH_SIZE   (4U * 1024U * 1024U)
#define PLATFORM_SRAM_SIZE    (512U * 1024U)
#elif defined(YULE_TARGET_CHIP_S32K322)
#define PLATFORM_CHIP_NAME    "S32K322"
#define PLATFORM_FLASH_SIZE   (2U * 1024U * 1024U)
#define PLATFORM_SRAM_SIZE    (256U * 1024U)
#elif defined(YULE_TARGET_CHIP_S32K324)
#define PLATFORM_CHIP_NAME    "S32K324"
#define PLATFORM_FLASH_SIZE   (4U * 1024U * 1024U)
#define PLATFORM_SRAM_SIZE    (512U * 1024U)
#elif defined(YULE_TARGET_CHIP_S32K328)
#define PLATFORM_CHIP_NAME    "S32K328"
#define PLATFORM_FLASH_SIZE   (8U * 1024U * 1024U)
#define PLATFORM_SRAM_SIZE    (1024U * 1024U)
#elif defined(YULE_TARGET_CHIP_S32K344)
#define PLATFORM_CHIP_NAME    "S32K344"
#define PLATFORM_FLASH_SIZE   (4U * 1024U * 1024U)
#define PLATFORM_SRAM_SIZE    (512U * 1024U)
#elif defined(YULE_TARGET_CHIP_S32K348)
#define PLATFORM_CHIP_NAME    "S32K348"
#define PLATFORM_FLASH_SIZE   (8U * 1024U * 1024U)
#define PLATFORM_SRAM_SIZE    (1024U * 1024U)
#endif

#endif /* PLATFORM_CHIPSELECT_H */
