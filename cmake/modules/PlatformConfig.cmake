# PlatformConfig.cmake
# Platform-specific configuration.
#
# The target chip is selected once with -DYULE_TARGET_CHIP=<Chip> (default
# S32K312) and drives everything else:
#   * <CHIP>                           concrete chip define used by MCAL
#                                      register access (#ifdef S32K312)
#   * YULE_TARGET_CHIP_<CHIP>          variant macro used by Platform_ChipSelect.h
#   * YULE_FLASH_SIZE / YULE_SRAM_SIZE memory map used by the linker generator

# Include guard
if(__YULETECH_PLATFORM_CONFIG__)
    return()
endif()
set(__YULETECH_PLATFORM_CONFIG__ TRUE)

# Platform options
option(YULE_PLATFORM_S32K312 "Enable S32K3 platform support" ON)
option(YULE_ENABLE_MCAL "Enable MCAL driver compilation" ON)
option(YULE_ENABLE_SAFETY "Enable safety features" ON)

set(YULE_TARGET_CHIP "S32K312" CACHE STRING
    "Target chip within S32K3 family (S32K312/S32K314/S32K322/S32K324/S32K328/S32K344/S32K348)")

# Per-chip memory map. Keep in sync with Platform_ChipSelect.h (guarded by
# ChipSelect_* unit tests) and with the derivative datasheet.
function(yule_chip_memory_map chip out_flash out_sram)
    if(chip STREQUAL "S32K312")
        set(f 0x200000)
        set(s 0x80000)
    elseif(chip STREQUAL "S32K314")
        set(f 0x400000)
        set(s 0x80000)
    elseif(chip STREQUAL "S32K322")
        set(f 0x200000)
        set(s 0x40000)
    elseif(chip STREQUAL "S32K324")
        set(f 0x400000)
        set(s 0x80000)
    elseif(chip STREQUAL "S32K328")
        set(f 0x800000)
        set(s 0x100000)
    elseif(chip STREQUAL "S32K344")
        set(f 0x400000)
        set(s 0x80000)
    elseif(chip STREQUAL "S32K348")
        set(f 0x800000)
        set(s 0x100000)
    else()
        message(FATAL_ERROR
            "Unsupported YULE_TARGET_CHIP '${chip}'. "
            "Supported: S32K312 S32K314 S32K322 S32K324 S32K328 S32K344 S32K348")
    endif()
    set(${out_flash} ${f} PARENT_SCOPE)
    set(${out_sram} ${s} PARENT_SCOPE)
endfunction()

yule_chip_memory_map(${YULE_TARGET_CHIP} YULE_FLASH_SIZE YULE_SRAM_SIZE)

# Platform definitions
if(YULE_PLATFORM_S32K312)
    # The concrete chip define selects the MCAL register path (#ifdef S32K312).
    # YULE_TARGET_CHIP_<CHIP> is exported by the Platform target (PUBLIC) so
    # that variant tests can compile Platform_ChipSelect.h with their own chip.
    add_compile_definitions(
        ${YULE_TARGET_CHIP}
        S32K3XX
        CORE_CM33
        ARMV8M_MAIN
        __FPU_PRESENT=1
        __MPU_PRESENT=1
    )
endif()

# MCAL configuration
if(YULE_ENABLE_MCAL)
    add_compile_definitions(
        MCAL_ENABLE
        STD_ON=1U
        STD_OFF=0U
    )
endif()

# Safety features
if(YULE_ENABLE_SAFETY)
    add_compile_definitions(
        SAFETY_ENABLE
        RAM_SAFETY_ENABLE
        ECC_ENABLE
    )
endif()

# Compiler-specific optimizations
if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    # GCC specific
    add_compile_options(
        -fomit-frame-pointer
        -fno-strict-aliasing
        $<$<CONFIG:Release>:-flto>
    )
    add_link_options(
        $<$<CONFIG:Release>:-flto>
    )
elseif(CMAKE_C_COMPILER_ID STREQUAL "Clang")
    # Clang specific
    add_compile_options(
        -fomit-frame-pointer
        -fno-strict-aliasing
    )
endif()

# Function to generate linker script from template
function(yule_generate_linker_script TEMPLATE OUTPUT)
    configure_file(
        ${TEMPLATE}
        ${OUTPUT}
        @ONLY
    )
    message(STATUS "Generated linker script: ${OUTPUT}")
endfunction()
