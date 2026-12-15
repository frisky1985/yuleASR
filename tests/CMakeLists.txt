# Tests CMakeLists.txt

cmake_minimum_required(VERSION 3.16)

# Find test framework (Unity)
find_package(Unity QUIET)

if(NOT UNITY_FOUND)
    # Use bundled Unity (tests/unit/framework/unity.c) — 系统无 Unity 包时
    # 编译 bundled 实现为 Unity 库, 保证依赖 Unity 断言的测试可链接
    message(STATUS "Unity not found, using bundled Unity framework")
    add_library(Unity STATIC
        ${CMAKE_CURRENT_SOURCE_DIR}/unit/framework/unity.c
    )
    target_include_directories(Unity PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/unit/framework
    )
    set(TEST_FRAMEWORK_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/unit/framework)
    set(TEST_FRAMEWORK_LIB Unity)
else()
    # 系统 Unity 包 (ThrowTheSwitch) 提供 imported target Unity::unity
    set(TEST_FRAMEWORK_INCLUDE ${UNITY_INCLUDE_DIRS})
    set(TEST_FRAMEWORK_LIB Unity::unity)
endif()

# Enable testing
enable_testing()

# Unit tests
add_subdirectory(unit)

# E2E Protection + ISO-TP core 单元测试 (autosar/e2e + diagnostics/isotp)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/unit/e2eiso)
    add_subdirectory(unit/e2eiso)
endif()

# Substantiated service-layer unit tests (real production source + mocks)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/ecum)
    add_subdirectory(bsw/services/ecum)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/crc)
    add_subdirectory(bsw/services/crc)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/det)
    add_subdirectory(bsw/services/det)
endif()

# ── T-021 Batch 2: substantiated service-layer tests (anchors replaced by workers) ──
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/bswm)
    add_subdirectory(bsw/services/bswm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/canm)
    add_subdirectory(bsw/services/canm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/cansm)
    add_subdirectory(bsw/services/cansm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/cantpsyn)
    add_subdirectory(bsw/services/cantpsyn)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/com)
    add_subdirectory(bsw/services/com)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/comm)
    add_subdirectory(bsw/services/comm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/csm)
    add_subdirectory(bsw/services/csm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/cryif)
    add_subdirectory(bsw/services/cryif)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/dcm)
    add_subdirectory(bsw/services/dcm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/dem)
    add_subdirectory(bsw/services/dem)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/dlt)
    add_subdirectory(bsw/services/dlt)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/e2e)
    add_subdirectory(bsw/services/e2e)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/ecuc)
    add_subdirectory(bsw/services/ecuc)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/ea)
    add_subdirectory(bsw/services/ea)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/fim)
    add_subdirectory(bsw/services/fim)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/flsstst)
    add_subdirectory(bsw/services/flsstst)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/keym)
    add_subdirectory(bsw/services/keym)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/ldcom)
    add_subdirectory(bsw/services/ldcom)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/linsm)
    add_subdirectory(bsw/services/linsm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/lntm)
    add_subdirectory(bsw/services/lntm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/memif)
    add_subdirectory(bsw/services/memif)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/mqtt)
    add_subdirectory(bsw/services/mqtt)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/nm)
    add_subdirectory(bsw/services/nm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/nvm)
    add_subdirectory(bsw/services/nvm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/pdur)
    add_subdirectory(bsw/services/pdur)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/ramsafety)
    add_subdirectory(bsw/services/ramsafety)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/ramtst)
    add_subdirectory(bsw/services/ramtst)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/schm)
    add_subdirectory(bsw/services/schm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/sd)
    add_subdirectory(bsw/services/sd)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/secoc)
    add_subdirectory(bsw/services/secoc)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/stbm)
    add_subdirectory(bsw/services/stbm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/swc)
    add_subdirectory(bsw/services/swc)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/tm)
    add_subdirectory(bsw/services/tm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/udpnm)
    add_subdirectory(bsw/services/udpnm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/wdgm)
    add_subdirectory(bsw/services/wdgm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/services/soad)
    add_subdirectory(bsw/services/soad)
endif()

# ── T-021 Batch 3: substantiated ecual-layer tests (anchors replaced by workers) ──
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/ecual/canif)
    add_subdirectory(bsw/ecual/canif)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/ecual/cantp)
    add_subdirectory(bsw/ecual/cantp)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/ecual/cantrcv)
    add_subdirectory(bsw/ecual/cantrcv)
endif()
# @ANCHOR3:cryif
# @ANCHOR3:docan
# @ANCHOR3:doip
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/ecual/eth)
    add_subdirectory(bsw/ecual/eth)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/ecual/ethif)
    add_subdirectory(bsw/ecual/ethif)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/ecual/ethsm)
    add_subdirectory(bsw/ecual/ethsm)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/ecual/ethswt)
    add_subdirectory(bsw/ecual/ethswt)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/ecual/ethtrcv)
    add_subdirectory(bsw/ecual/ethtrcv)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/ecual/ethtsyn)
    add_subdirectory(bsw/ecual/ethtsyn)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/ecual/frif)
    add_subdirectory(bsw/ecual/frif)
endif()
# @ANCHOR3:frtp
# @ANCHOR3:iohwab
# @ANCHOR3:ipdum
# @ANCHOR3:j1939nm
# @ANCHOR3:j1939tp
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/ecual/linif)
    add_subdirectory(bsw/ecual/linif)
endif()
# @ANCHOR3:linm
# @ANCHOR3:linnm
# @ANCHOR3:lintp
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/ecual/lintrcv)
    add_subdirectory(bsw/ecual/lintrcv)
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/ecual/mem)
    add_subdirectory(bsw/ecual/mem)
endif()
# @ANCHOR3:someip
# @ANCHOR3:someiptp
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/ecual/someipsd)
    add_subdirectory(bsw/ecual/someipsd)
endif()
# @ANCHOR3:someipsd2
# @ANCHOR3:someipxf
# @ANCHOR3:srp
# @ANCHOR3:tcpip
# @ANCHOR3:wdgif
# @ANCHOR3:xcp

# Integration tests
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/integration)
    add_subdirectory(integration)
endif()

# E2E tests (P1-4: CI-required test_e2e_{dds,secoc,e2e,uds,ota} binaries)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/e2e)
    add_subdirectory(e2e)
endif()

# Performance benchmarks (P1 Phase 8: test infrastructure & performance
# baseline — OS task switch / IRQ latency / scheduling jitter, communication
# stack dispatch-routing-pack latency, memory stack CRC + NvM job cycles).
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/performance)
    add_subdirectory(performance)
endif()

# P1-4: Security tests (CI-required test_security binary)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/security)
    add_subdirectory(security)
endif()

# MCAL mock tests (links real production source with MockHAL)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/mock/CMakeLists_MCAL_Tests.txt)
    include(${CMAKE_CURRENT_SOURCE_DIR}/mock/CMakeLists_MCAL_Tests.txt)
endif()

# ── S1: S0 smoke test — native runtime verification (FreeRTOS Posix port) ──
# Only on native (non-cross) builds: the Posix port runs on Linux/macOS compile
# but is only *supported* at runtime on Linux (see sprint-contract-next.md).
if(NOT CMAKE_CROSSCOMPILING)
    add_executable(s0_smoke_test
        ${CMAKE_CURRENT_SOURCE_DIR}/s0_smoke_test.c
        # Host stubs for the MCAL UART DMA backend pulled in via UartSx
        ${CMAKE_CURRENT_SOURCE_DIR}/mock/dma_mock.c
    )

    target_link_libraries(s0_smoke_test
        PRIVATE
            Os
            Rte
            service_det
            # Real-product BSW services referenced by the Rte ASW component
            # table (Rte_AswScheduler.c): BswM/Com/Dcm/Dem/NvM MainFunctions.
            # (Tech-debt T1: previously absent - the link only succeeded
            # because a weak Os_GlobalState dropped Os_Cfg.c/Os_TaskEntries/
            # Rte_AswScheduler from the link entirely.)
            service_bswm
            service_com
            service_dcm
            service_dem
            service_nvm
            # MemIf (NvM dependency) and PduR (Com dependency)
            service_memif
            service_pdur
            # ECUAL: CanIf (Com dependency) and MemIf (NvM dependency)
            ecual_canif
            # CanIf indication callbacks -> CanSM (direct-call wiring, same as bus-off path)
            service_cansm
            ecual_memif
            # CanIf_SetTrcvMode -> CanTrcv driver -> Dio/EcuM wakeup path
            ecual_cantrcv
            # UartSx async-log sender task (referenced by the OS task table)
            ecual_uartsx
            mcal_uart
            mcal_gpt
            # MCAL Can + ECUAL Ea/Fee (CanIf and NvM-MemIf hardware backends)
            mcal_can
            mcal_dio
            mcal_mcu
            service_ecum
            cdd
            service_comM
            service_schm
            ecual_ea
            ecual_fee
            # MCAL Eep + Fls (Ea/Fee hardware backends)
            mcal_eep
            mcal_fls
            # ASW components registered in the Rte component table
            engine_control
            vehicle_dynamics
            diagnostic_manager
            communication_manager
            mode_manager
            watchdog_manager
            storage_manager
            io_control
    )

    set_target_properties(s0_smoke_test PROPERTIES
        C_STANDARD 99
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )

    # Phase 2 duplicate-module convergence: ecual_memif is now an empty
    # forwarding-shim target (no symbols); every MemIf symbol has a single
    # definition in service_memif (MemIf_EraseImmediateBlock merged there).
    # The former -Wl,--allow-multiple-definition workaround (YAC-CI-004) is
    # therefore no longer needed and was removed.

    add_test(NAME s0_smoke COMMAND s0_smoke_test)

    # Hard ctest-level timeout: the test has its own watchdog, but this
    # keeps CI from hanging even if the watchdog path regresses.
    set_tests_properties(s0_smoke PROPERTIES TIMEOUT 60)
endif()

message(STATUS "Tests configured")

# -----------------------------------------------------------------------------
# DDS middleware batch-1 unit tests (cdr / rtps / pubsub / core+runtime)
# Appended by dds1 agent; self-guarded so it is inert if the dir is absent.
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/unit/dds1)
    add_subdirectory(unit/dds1)
endif()

# -----------------------------------------------------------------------------
# DDS-Security submodule unit tests (crypto / auth / access / security_manager)
# Appended by ddssec agent; self-guarded so it is inert if the dir is absent.
# Links the 4 real security sources + Crypto_MbedTLS_Mem + third_party mbedcrypto.
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/unit/ddssec)
    add_subdirectory(unit/ddssec)
endif()

# -----------------------------------------------------------------------------
# microdds UDP 传输层单元测试 (真实 POSIX 回环 socket 收发往返)
# Appended by ddsudp agent; self-guarded so it is inert if the dir is absent.
# Compiles src/middleware/microdds/src/transport/udp.c directly into the test
# binary; NULL_PTR is injected via compile definition (udp.c include chain has
# no definition for it).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/unit/ddsudp)
    add_subdirectory(unit/ddsudp)
endif()

# -----------------------------------------------------------------------------
# microdds core/QoS/buffer_pool 单元测试 (自带 standalone unity 测试包装接入)
# Appended by ddscore agent; self-guarded so it is inert if the dir is absent.
# Compiles microdds 自带 tests/unity 测试 + 真实产品源 (core 6 文件 +
# qos_policy + buffer_pool + cdr); 驱动宏缺失与 NULL_PTR 由 -include 垫片
# 补齐, 不改产品代码。
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/unit/ddscore)
    add_subdirectory(unit/ddscore)
endif()

# -----------------------------------------------------------------------------
# DDS 以太网/TSN/SoAd 传输层单元测试 (eth_transport / eth_discovery / tsn / soad)
# Appended by ddstrans agent; self-guarded so it is inert if the dir is absent.
# Links the 4 real transport sources; tcpip_types.h/soad.h resolve to real
# headers via include-dir redirection, eth_manager.h/tsn_stack.h use minimal
# stubs; tcpip_*/SoAd_* functions are stubbed in the test files.
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/unit/ddstrans)
    add_subdirectory(unit/ddstrans)
endif()

# -----------------------------------------------------------------------------
# MCAL Dio hardware-backend contract test.
# Links the real chip-independent src/Dio.c against hw/mock/Dio_Hw.c, so the
# same test body can validate any new chip provider.
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/dio/CMakeLists.txt)
    add_subdirectory(bsw/mcal/dio)
endif()

# -----------------------------------------------------------------------------
# MCAL Port hardware-backend contract test (real Port.c + hw/mock backend).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/port/CMakeLists.txt)
    add_subdirectory(bsw/mcal/port)
endif()

# -----------------------------------------------------------------------------
# MCAL Gpt hardware-backend contract test (real Gpt.c + hw/mock backend).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/gpt/CMakeLists.txt)
    add_subdirectory(bsw/mcal/gpt)
endif()

# -----------------------------------------------------------------------------
# MCAL Pwm hardware-backend contract test (real Pwm.c + hw/mock backend).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/pwm/CMakeLists.txt)
    add_subdirectory(bsw/mcal/pwm)
endif()

# -----------------------------------------------------------------------------
# MCAL Spi hardware-backend contract test (real Spi.c + hw/mock backend).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/spi/CMakeLists.txt)
    add_subdirectory(bsw/mcal/spi)
endif()

# -----------------------------------------------------------------------------
# MCAL Adc hardware-backend contract test (real Adc.c + hw/mock backend).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/adc/CMakeLists.txt)
    add_subdirectory(bsw/mcal/adc)
endif()

# -----------------------------------------------------------------------------
# MCAL Can hardware-backend contract test (real Can.c + hw/mock backend).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/can/CMakeLists.txt)
    add_subdirectory(bsw/mcal/can)
endif()

# -----------------------------------------------------------------------------
# MCAL Uart hardware-backend contract test (real Uart.c + hw/mock backend).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/uart/CMakeLists.txt)
    add_subdirectory(bsw/mcal/uart)
endif()

# -----------------------------------------------------------------------------
# MCAL Wdg hardware-backend contract test (real Wdg.c + hw/mock backend).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/wdg/CMakeLists.txt)
    add_subdirectory(bsw/mcal/wdg)
endif()

# -----------------------------------------------------------------------------
# MCAL I2c hardware-backend contract test (real I2c.c + hw/mock backend).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/i2c/CMakeLists.txt)
    add_subdirectory(bsw/mcal/i2c)
endif()

# -----------------------------------------------------------------------------
# MCAL Icu hardware-backend contract test (real Icu.c + hw/mock backend).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/icu/CMakeLists.txt)
    add_subdirectory(bsw/mcal/icu)
endif()

# -----------------------------------------------------------------------------
# MCAL Ocu hardware-backend contract test (real Ocu.c + hw/mock backend).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/ocu/CMakeLists.txt)
    add_subdirectory(bsw/mcal/ocu)
endif()

# -----------------------------------------------------------------------------
# MCAL Fls hardware-backend contract test (real Fls.c + hw/mock backend).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/fls/CMakeLists.txt)
    add_subdirectory(bsw/mcal/fls)
endif()

# Flash compatibility-port tests (Flash delegates to Fls; no Flash hw backend).
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/flash/CMakeLists.txt)
    add_subdirectory(bsw/mcal/flash)
endif()

# Eep backing-store tests (Eep delegates to Fls; no Eep hw backend).
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/eep/CMakeLists.txt)
    add_subdirectory(bsw/mcal/eep)
endif()

# -----------------------------------------------------------------------------
# MCAL Mcu hardware-backend contract test (real Mcu.c + hw/mock backend).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/mcu/CMakeLists.txt)
    add_subdirectory(bsw/mcal/mcu)
endif()

# -----------------------------------------------------------------------------
# MCAL RamTst hardware-backend contract test (real RamTst.c + hw/mock backend)
# plus the S32K312 provider's SRAM address qualification.
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/ramtst/CMakeLists.txt)
    add_subdirectory(bsw/mcal/ramtst)
endif()

# -----------------------------------------------------------------------------
# MCAL Eth hardware-backend contract test (real Eth.c + hw/mock backend) plus
# the S32K312 provider's capability refusal (chip has no on-chip MAC).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/eth/CMakeLists.txt)
    add_subdirectory(bsw/mcal/eth)
endif()

# -----------------------------------------------------------------------------
# MCAL Lin hardware-backend contract test (real Lin.c + hw/mock backend) plus
# the S32K312 provider's capability refusal (no vendor LIN driver bound).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/lin/CMakeLists.txt)
    add_subdirectory(bsw/mcal/lin)
endif()

# -----------------------------------------------------------------------------
# MCAL Crypto hardware-backend contract test (real HSM/TRNG service layer +
# hw/mock backend) plus the S32K312 provider's capability refusal (no HSM
# firmware client is bound on that chip).
# -----------------------------------------------------------------------------
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/bsw/mcal/crypto/CMakeLists.txt)
    add_subdirectory(bsw/mcal/crypto)
endif()
