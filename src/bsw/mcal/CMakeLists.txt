# MCAL Layer CMakeLists.txt
# Collects all MCAL driver submodules using file(GLOB)
# Libraries are prefixed with "mcal_" to avoid name conflicts
# across BSW layers (services, mcal, ecual may share module names)

cmake_minimum_required(VERSION 3.16)

# Target chip. Owned by cmake/modules/PlatformConfig.cmake; defaulted here so
# the directory can also be configured standalone. An exact platform dir wins,
# otherwise the shared S32K3 sources are used (same rule as src/platform).
if(NOT DEFINED YULE_TARGET_CHIP)
    set(YULE_TARGET_CHIP "S32K312")
endif()
string(TOLOWER "${YULE_TARGET_CHIP}" _mcal_chip_lower)
set(_mcal_platform_include "${CMAKE_SOURCE_DIR}/src/platform/${_mcal_chip_lower}/include")
if(NOT IS_DIRECTORY "${_mcal_platform_include}")
    set(_mcal_platform_include "${CMAKE_SOURCE_DIR}/src/platform/s32k312/include")
endif()

# Global include directories for all MCAL modules (Std_Types.h, Det.h, MemMap.h, etc.)
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/../os/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../services/det/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../rte/include
    ${CMAKE_SOURCE_DIR}/config/input/mcal
    ${CMAKE_SOURCE_DIR}/config/generated
    ${CMAKE_CURRENT_SOURCE_DIR}/gpt/include
    ${CMAKE_CURRENT_SOURCE_DIR}/spi/include
    ${CMAKE_CURRENT_SOURCE_DIR}/dio/include
    ${_mcal_platform_include}
    ${CMAKE_SOURCE_DIR}/src/common/include
    ${CMAKE_SOURCE_DIR}/include/autosar
    ${CMAKE_SOURCE_DIR}/third_party/crypto/aes_modes/include
    ${CMAKE_SOURCE_DIR}/third_party/mbedtls/include
)

# mbedTLS private-field access is required by the crypto/MQTT backends
add_compile_definitions(MBEDTLS_ALLOW_PRIVATE_ACCESS)

# ── NXP S32K3 RTD driver build switch ───────────────────────────────────────
# OFF (default): build the in-tree S32K3 register-header drivers, unchanged.
# ON: the MCAL drivers are expected to bind to NXP RTD driver sources.  Only
#     RTD register headers are vendored today, so the option is rejected with
#     a warning instead of silently producing a broken build.  The per-module
#     adaptation contract lives in
#     src/platform/s32k312/include/Yule_McalRtdContract.h.
option(YULE_USE_NXP_RTD_DRIVERS "Build MCAL drivers against NXP S32K3 RTD driver sources" OFF)
if(YULE_USE_NXP_RTD_DRIVERS)
    if(NOT DEFINED YULE_TARGET_CHIP)
        set(YULE_TARGET_CHIP "S32K312")
    endif()
    string(TOLOWER "${YULE_TARGET_CHIP}" _mcal_chip_lower)
    set(_mcal_rtd_root "${CMAKE_SOURCE_DIR}/third_party/nxp/${_mcal_chip_lower}")
    if(EXISTS "${_mcal_rtd_root}/drivers")
        add_compile_definitions(YULE_RTD_DRIVER_SOURCES_PRESENT)
        include_directories("${_mcal_rtd_root}/include")
        message(STATUS "MCAL: NXP RTD driver sources enabled (${YULE_TARGET_CHIP})")
    else()
        message(WARNING
            "YULE_USE_NXP_RTD_DRIVERS=ON ignored: no RTD driver sources under "
            "${_mcal_rtd_root}/drivers (only register headers are vendored). "
            "Building with the in-tree MCAL drivers instead.")
        set(YULE_USE_NXP_RTD_DRIVERS OFF CACHE BOOL "" FORCE)
    endif()
endif()

# Get all submodule directories
file(GLOB MCAL_SUBDIRS LIST_DIRECTORIES true ${CMAKE_CURRENT_SOURCE_DIR}/*)

# ── Phase 3 duplicate-module convergence (forwarding shims) ─────────────────
# These MCAL modules are thin duplicates whose canonical implementation
# lives in the ECUAL layer. Their src/*.c files are excluded from compilation
# to avoid duplicate symbol definitions at link time; the CMake target itself
# is kept (fed with a generated comment-only stub) so target names, PUBLIC
# include paths and existing link references stay valid.
# Currently no modules are shimmed: Fee (the last one) was removed because
# it belongs to the ECU Abstraction Layer (AUTOSAR SWS_Fee) and its canonical
# implementation is src/bsw/ecual/fee/. The mcal/fee copy only held an
# address-based implementation at the wrong abstraction level.
set(MCAL_SHIMMED_MODULES "")

file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/generated/shim-stubs")

foreach(subdir ${MCAL_SUBDIRS})
    get_filename_component(module_name ${subdir} NAME)

    list(FIND MCAL_SHIMMED_MODULES "${module_name}" _shimmed_idx)
    if(NOT _shimmed_idx EQUAL -1)
        # Shimmed module: exclude real sources, keep target alive with an
        # empty (comment-only) stub translation unit.
        set(module_sources "${CMAKE_BINARY_DIR}/generated/shim-stubs/mcal_${module_name}_shim.c")
        file(WRITE "${module_sources}"
            "/* Phase 3 duplicate-module convergence: forwarding shim for mcal_${module_name}.\n"
            " * Canonical implementation lives in the ECUAL layer; the sources of\n"
            " * this module are excluded from the build to avoid duplicate symbols.\n"
            " */\n")
    else()
        # Collect source files
        file(GLOB_RECURSE module_sources ${subdir}/src/*.c)
    endif()

    # ── Per-chip hardware backend selection ─────────────────────────────────
    # A module with a backend contract (hw/<Module>_Hw.h) ships one provider
    # directory per supported chip. Exactly one is compiled, selected from
    # YULE_TARGET_CHIP. Missing providers are a hard error: silently falling
    # back to another chip's register map produces a bootable-looking image
    # that drives the wrong hardware.
    set(_hw_backed_modules adc can dio port gpt pwm spi uart wdg i2c icu ocu fls mcu ramtst eth lin crypto)
    list(FIND _hw_backed_modules "${module_name}" _hw_module_idx)
    if(NOT _hw_module_idx EQUAL -1)
        # dio -> Dio, port -> Port
        string(SUBSTRING "${module_name}" 0 1 _hw_first)
        string(TOUPPER "${_hw_first}" _hw_first_up)
        string(SUBSTRING "${module_name}" 1 -1 _hw_rest)
        set(_hw_module_camel "${_hw_first_up}${_hw_rest}")
        # ramtst -> RamTst (AUTOSAR spelling)
        if(module_name STREQUAL "ramtst")
            set(_hw_module_camel "RamTst")
        endif()

        set(_hw_dir "${subdir}/hw/${_mcal_chip_lower}")
        set(_hw_source "${_hw_dir}/${_hw_module_camel}_Hw.c")
        if(NOT EXISTS "${_hw_source}")
            message(FATAL_ERROR
                "MCAL/${_hw_module_camel}: no hardware backend for YULE_TARGET_CHIP='${YULE_TARGET_CHIP}'.\n"
                "  Expected: ${_hw_source}\n"
                "  Add a provider implementing ${subdir}/hw/${_hw_module_camel}_Hw.h, then re-run CMake.\n"
                "  Existing providers: s32k312, mock")
        endif()
        list(APPEND module_sources "${_hw_source}")
        message(STATUS "  ${_hw_module_camel} hardware backend: ${_hw_dir}")

        # The Lin module also ships the LinMaster/LinSlave demonstration stacks.
        # Each stack owns a small UART/bus backend contract next to the Lin
        # driver backend, so its provider file must be selected the same way.
        if(module_name STREQUAL "lin")
            foreach(_lin_stack LinMaster_Hw LinSlave_Hw)
                set(_lin_stack_source "${_hw_dir}/${_lin_stack}.c")
                if(NOT EXISTS "${_lin_stack_source}")
                    message(FATAL_ERROR
                        "MCAL/Lin: no ${_lin_stack} backend for YULE_TARGET_CHIP='${YULE_TARGET_CHIP}'.\n"
                        "  Expected: ${_lin_stack_source}\n"
                        "  Add a provider implementing ${subdir}/hw/${_lin_stack}.h, then re-run CMake.")
                endif()
                list(APPEND module_sources "${_lin_stack_source}")
            endforeach()
        endif()
    endif()

    # Exclude *_impl.c files. 历史遗留实现已随 P0-5 删除（原 <module>/legacy/），
    # 此处 FILTER 作为防守保留, 防止误编译 unity-build 风格文件
    list(FILTER module_sources EXCLUDE REGEX ".*_impl\\.c$")

    # Flash: the STM32 absolute-address driver is replaced by the Fls-backed
    # legacy shim (Flash_LegacyShim.c + Flash_FlsPort.c) so that Flash_* no
    # longer pokes 0x40023C14 on the target/host.
    if(module_name STREQUAL "flash")
        list(FILTER module_sources EXCLUDE REGEX ".*/src/Flash\\.c$")
    endif()
    
    if(module_sources)
        # Create library with mcal_ prefix to avoid name conflicts
        set(target_name "mcal_${module_name}")
        add_library(${target_name} STATIC ${module_sources})
        
        # Add include directory
        if(IS_DIRECTORY ${subdir}/include)
            target_include_directories(${target_name}
                PUBLIC ${subdir}/include
            )
        endif()

        # Hardware backend contract (Dio_Hw.h). Chip-specific providers live
        # in hw/<chip>/ and are added to the source list above. The header is
        # intentionally PRIVATE: backend contracts are an internal detail and
        # must not leak into the AUTOSAR public include surface.
        if(IS_DIRECTORY ${subdir}/hw)
            target_include_directories(${target_name}
                PRIVATE ${subdir}/hw
            )
        endif()

        # Flash legacy shim and the optional EEP Fls backend need the Fls
        # public header (its Fls_* typedefs are kept out of Flash.h).
        if(module_name STREQUAL "flash" OR module_name STREQUAL "eep")
            target_include_directories(${target_name}
                PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/fls/include
            )
        endif()

        # The target S32K312 has no native EEPROM at the configured flash
        # address. Production Eep therefore uses Fls; standalone host tests can
        # still select the RAM-mapped implementation with EEP_USE_FLS_BACKEND=STD_OFF.
        if(module_name STREQUAL "eep")
            target_compile_definitions(${target_name} PRIVATE EEP_USE_FLS_BACKEND=STD_ON)
        endif()
        
        set_target_properties(${target_name} PROPERTIES
            C_STANDARD 99
            ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib/bsw/mcal
        )

        # Crypto driver links the real mbedTLS library
        if(module_name STREQUAL "crypto")
            target_link_libraries(${target_name}
                PUBLIC mbedtls mbedx509 mbedcrypto blake2
            )
        endif()
        
        message(STATUS "  MCAL driver: ${module_name} (target: ${target_name})")
    endif()
endforeach()

# ── Flash -> Fls link (legacy shim delegates to the Fls driver) ─────────────
if(TARGET mcal_flash AND TARGET mcal_fls)
    target_link_libraries(mcal_flash PUBLIC mcal_fls)
endif()
if(TARGET mcal_eep AND TARGET mcal_fls)
    target_link_libraries(mcal_eep PUBLIC mcal_fls)
endif()

# ── Configurator ECUC generated sources ──────────────────────────────────────
# Generated by yuleASR-Configurator: scripts/generate-from-yuleasr.mjs reads
# config/bsw_config.json and drives @yuletech/core EcucCodeGenerator.
#
# Enable with:
#   cmake -DENABLE_ECUC_GENERATED=ON \
#         -DYULE_CONFIGURATOR_DIR=/path/to/yuleASR-Configurator
# Regenerate on demand:
#   cmake --build <build> --target generate_ecuc_config
option(ENABLE_ECUC_GENERATED "Build ECUC generated configuration files" OFF)

set(YULE_CONFIGURATOR_DIR "" CACHE PATH
    "Path to a yuleASR-Configurator checkout (required for ENABLE_ECUC_GENERATED)")
set(YULE_CONFIGURATOR_MODULES "Can;Mcu;Port;Dio;Adc;Spi;Gpt;Pwm" CACHE STRING
    "Modules generated by yuleASR-Configurator")
set(YULE_ECUC_GENERATED_DIR "${CMAKE_SOURCE_DIR}/config/generated" CACHE PATH
    "Output directory for Ecuc_<Module>*.{c,h}")
option(YULE_REQUIRE_ECUC_MANIFEST
    "Fail when the generated ECUC manifest is missing or does not match the project/artifacts" OFF)

# ── ECUC manifest verification ───────────────────────────────────────────────
# The configurator records project / contract / artifact SHA256 hashes in
# manifest.json. CMake < 3.19 has no string(JSON), so the check is hash-presence
# based: the project hash and every artifact hash must appear in the manifest.
# Callers pass the artifact list via ARGN.
function(yule_verify_ecuc_manifest manifest_path project_file)
    if(NOT EXISTS "${manifest_path}")
        message(FATAL_ERROR
            "ECUC manifest missing: ${manifest_path}\n"
            "  Regenerate with: cmake -DENABLE_ECUC_GENERATED=ON "
            "-DYULE_CONFIGURATOR_DIR=<checkout> (adds --contracts)")
    endif()
    file(READ "${manifest_path}" _manifest)
    file(SHA256 "${project_file}" _project_hash)
    string(FIND "${_manifest}" "${_project_hash}" _project_pos)
    if(_project_pos EQUAL -1)
        message(FATAL_ERROR
            "ECUC manifest is stale: project hash ${_project_hash} is not recorded in "
            "${manifest_path}")
    endif()
    foreach(_artifact IN LISTS ARGN)
        if(NOT EXISTS "${_artifact}")
            message(FATAL_ERROR "ECUC artifact missing: ${_artifact}")
        endif()
        file(SHA256 "${_artifact}" _artifact_hash)
        string(FIND "${_manifest}" "${_artifact_hash}" _artifact_pos)
        if(_artifact_pos EQUAL -1)
            message(FATAL_ERROR
                "ECUC artifact drifted: ${_artifact}\n"
                "  hash ${_artifact_hash} is not recorded in ${manifest_path}\n"
                "  Regenerate with: cmake --build <build> --target generate_ecuc_config")
        endif()
    endforeach()
endfunction()

if(ENABLE_ECUC_GENERATED)
    set(GENERATED_DIR ${YULE_ECUC_GENERATED_DIR})
    set(ECUC_GENERATED_SOURCES
        ${GENERATED_DIR}/Ecuc_Can.c
        ${GENERATED_DIR}/Ecuc_Can_PBcfg.c
        ${GENERATED_DIR}/Ecuc_Can_Lcfg.c
        ${GENERATED_DIR}/Ecuc_Mcu.c
        ${GENERATED_DIR}/Ecuc_Mcu_PBcfg.c
        ${GENERATED_DIR}/Ecuc_Mcu_Lcfg.c
        ${GENERATED_DIR}/Ecuc_Port.c
        ${GENERATED_DIR}/Ecuc_Port_PBcfg.c
        ${GENERATED_DIR}/Ecuc_Port_Lcfg.c
        ${GENERATED_DIR}/Ecuc_Dio.c
        ${GENERATED_DIR}/Ecuc_Dio_PBcfg.c
        ${GENERATED_DIR}/Ecuc_Dio_Lcfg.c
        ${GENERATED_DIR}/Ecuc_Adc.c
        ${GENERATED_DIR}/Ecuc_Adc_PBcfg.c
        ${GENERATED_DIR}/Ecuc_Adc_Lcfg.c
        ${GENERATED_DIR}/Ecuc_Spi.c
        ${GENERATED_DIR}/Ecuc_Spi_PBcfg.c
        ${GENERATED_DIR}/Ecuc_Spi_Lcfg.c
        ${GENERATED_DIR}/Ecuc_Gpt.c
        ${GENERATED_DIR}/Ecuc_Gpt_PBcfg.c
        ${GENERATED_DIR}/Ecuc_Gpt_Lcfg.c
        ${GENERATED_DIR}/Ecuc_Pwm.c
        ${GENERATED_DIR}/Ecuc_Pwm_PBcfg.c
        ${GENERATED_DIR}/Ecuc_Pwm_Lcfg.c
    )

    # ── Locate the configurator checkout ──────────────────────────────
    if(NOT YULE_CONFIGURATOR_DIR)
        set(_yule_cfg_candidate "${CMAKE_SOURCE_DIR}/../yuleASR-Configurator")
        if(EXISTS "${_yule_cfg_candidate}/scripts/generate-from-yuleasr.mjs")
            set(YULE_CONFIGURATOR_DIR "${_yule_cfg_candidate}" CACHE PATH
                "Path to a yuleASR-Configurator checkout (auto-detected)" FORCE)
        endif()
    endif()

    set(_ecuc_script "${YULE_CONFIGURATOR_DIR}/scripts/generate-from-yuleasr.mjs")
    if(NOT EXISTS "${_ecuc_script}")
        message(FATAL_ERROR
            "ENABLE_ECUC_GENERATED=ON but no yuleASR-Configurator checkout was found.\n"
            "  Pass -DYULE_CONFIGURATOR_DIR=/path/to/yuleASR-Configurator\n"
            "  Expected script: ${_ecuc_script}")
    endif()

    # ── Pick the TS runner ────────────────────────────────────────────
    # The bridge statically imports @yuletech/core, so the checkout must have
    # its dependencies installed (pnpm). Prefer that checkout's own tsx so
    # configuring never reaches the network; accept a tsx on PATH as well.
    # `npx -y tsx` is deliberately NOT used: on a bare checkout it would fetch
    # tsx but still fail on the missing core dependencies.
    find_program(YULE_CONFIGURATOR_TSX
        NAMES tsx
        HINTS "${YULE_CONFIGURATOR_DIR}/node_modules/.bin"
        NO_DEFAULT_PATH)
    if(NOT YULE_CONFIGURATOR_TSX)
        find_program(YULE_CONFIGURATOR_TSX NAMES tsx)
    endif()
    if(NOT YULE_CONFIGURATOR_TSX)
        message(FATAL_ERROR
            "ENABLE_ECUC_GENERATED=ON needs a runnable tsx plus the configurator dependencies.\n"
            "  Run: cd ${YULE_CONFIGURATOR_DIR} && pnpm install --frozen-lockfile "
            "--filter . --filter \"@yuletech/core...\"\n"
            "  or turn ENABLE_ECUC_GENERATED off.")
    endif()
    message(STATUS "  ECUC runner: ${YULE_CONFIGURATOR_TSX}")
    set(_ecuc_runner "${YULE_CONFIGURATOR_TSX}")

    string(REPLACE ";" "," _ecuc_module_list "${YULE_CONFIGURATOR_MODULES}")
    set(_ecuc_command
        ${_ecuc_runner} "${_ecuc_script}"
        --yuleasr "${CMAKE_SOURCE_DIR}"
        --out "${GENERATED_DIR}"
        --modules "${_ecuc_module_list}")

    # Contract validation + manifest are enabled when ASR publishes contracts.
    set(_ecuc_contracts_dir "${CMAKE_SOURCE_DIR}/config/contracts")
    if(EXISTS "${_ecuc_contracts_dir}")
        list(APPEND _ecuc_command --contracts "${_ecuc_contracts_dir}")
        file(GLOB _ecuc_contract_files "${_ecuc_contracts_dir}/*.contract.json")
    endif()

    # ── Configure-time generation (stamp-gated) ───────────────────────
    set(_ecuc_stamp "${CMAKE_CURRENT_BINARY_DIR}/ecuc_generation.stamp")
    set(_ecuc_inputs
        "${_ecuc_script}"
        "${CMAKE_SOURCE_DIR}/config/bsw_config.json"
        ${_ecuc_contract_files}
    )
    set(_ecuc_regen FALSE)
    if(NOT EXISTS "${_ecuc_stamp}")
        set(_ecuc_regen TRUE)
    else()
        foreach(_ecuc_input IN LISTS _ecuc_inputs)
            if(${_ecuc_input} IS_NEWER_THAN ${_ecuc_stamp})
                set(_ecuc_regen TRUE)
                break()
            endif()
        endforeach()
    endif()

    if(_ecuc_regen)
        message(STATUS "Generating ECUC configuration (yuleASR-Configurator) ...")
        execute_process(
            COMMAND ${_ecuc_command}
            WORKING_DIRECTORY "${YULE_CONFIGURATOR_DIR}"
            RESULT_VARIABLE _ecuc_result
            OUTPUT_VARIABLE _ecuc_stdout
            ERROR_VARIABLE  _ecuc_stderr
        )
        if(NOT _ecuc_result EQUAL 0)
            message(FATAL_ERROR
                "ECUC generation failed (exit ${_ecuc_result}).\n"
                "${_ecuc_stdout}${_ecuc_stderr}")
        endif()
        file(TOUCH "${_ecuc_stamp}")
    endif()

    foreach(_ecuc_source IN LISTS ECUC_GENERATED_SOURCES)
        if(NOT EXISTS "${_ecuc_source}")
            message(FATAL_ERROR
                "ECUC source missing: ${_ecuc_source}\n"
                "  Regenerate with: cmake --build <build> --target generate_ecuc_config")
        endif()
    endforeach()

    if(YULE_REQUIRE_ECUC_MANIFEST)
        yule_verify_ecuc_manifest(
            "${GENERATED_DIR}/manifest.json"
            "${CMAKE_SOURCE_DIR}/config/bsw_config.json"
            ${ECUC_GENERATED_SOURCES})
    endif()

    add_custom_target(generate_ecuc_config
        COMMAND ${_ecuc_command}
        WORKING_DIRECTORY "${YULE_CONFIGURATOR_DIR}"
        COMMENT "Regenerating ECUC configuration via yuleASR-Configurator"
        VERBATIM
    )

    if(ECUC_GENERATED_SOURCES)
        add_library(yule_ecuc STATIC ${ECUC_GENERATED_SOURCES})
        target_include_directories(yule_ecuc
            PUBLIC ${GENERATED_DIR}
        )
        # The ECUC code depends on AUTOSAR types from MCAL layer
        target_include_directories(yule_ecuc
            PUBLIC
                ${CMAKE_SOURCE_DIR}/include/autosar
                ${CMAKE_CURRENT_SOURCE_DIR}/../os/include
        )
        # ── yuleASR Bridge include paths ───────────────────────────────
        # ECUC bridge code (#include "Can.h" / "Mcu.h" / "Port.h") needs
        # to find the BSW driver headers for the flat ConfigType definitions.
        file(GLOB MCAL_INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/*/include)
        foreach(incdir ${MCAL_INCLUDE_DIRS})
            target_include_directories(yule_ecuc PRIVATE ${incdir})
        endforeach()
        message(STATUS "  ECUC generated: yule_ecuc (${ECUC_GENERATED_SOURCES})")
    endif()
endif()

# ── Module-level host unit tests ─────────────────────────────────────────────
# Modules that keep their tests next to the sources mount them via their own
# CMakeLists.txt (gated on BUILD_TESTING). Currently only crypto does.
if(BUILD_TESTING AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/crypto/CMakeLists.txt)
    add_subdirectory(crypto)
endif()

message(STATUS "MCAL layer configured")
