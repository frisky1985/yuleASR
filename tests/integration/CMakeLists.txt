# Integration Test CMakeLists.txt
# 集成测试构建配置
#
# 每个测试套件独立成可执行文件 (runner_single.c + 编译宏选择套件)：
#   integration_comm_tests / integration_diag_tests / integration_safety_tests / integration_mem_tests
# 独立链接避免多个套件的测试替身 (mock) 重复符号冲突
#   (如 test_communication_stack.c 与 test_diagnostic_stack.c 各自定义 PduR_Transmit)。
#
# Unity 框架引导统一收敛: 由上级 tests/CMakeLists.txt 单一来源提供
# (find_package(Unity) 或 bundled tests/unit/framework/unity.c → Unity 库 +
# TEST_FRAMEWORK_LIB/TEST_FRAMEWORK_INCLUDE 变量), 本目录不再自行 add_subdirectory
# (原 ../unity 死路径, 实际框架位于 ../unit/framework)。

cmake_minimum_required(VERSION 3.14)
project(autosar_integration_tests C)

# 框架头冲突收口：include/autosar 下还有一份旧版 test_framework.h（无 TEST_CASE 等宏），
# 且由上层 tests/CMakeLists 的全局 include_directories 排在 tests/unit 之前。
# 这里把 tests/unit 提到本目录包含路径最前，保证 `#include "test_framework.h"`
# 命中 tests/unit/test_framework.h（复活的两个集成测试依赖它）。
include_directories(BEFORE ${CMAKE_SOURCE_DIR}/tests/unit)

# 共用头文件路径
set(INTEGRATION_INCLUDES
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/common/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/services/com/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/services/pdur/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/ecual/canif/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/mcal/can/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/services/dcm/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/services/doip/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/services/cantsyn/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/services/stbm/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/mcal/eth/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/services/e2e/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/services/crc/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/os/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/services/nvm/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/ecual/fee/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/mcal/fls/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/ecual/ea/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/platform/s32k312/include
    ${TEST_FRAMEWORK_INCLUDE}
)

# 为每个套件创建独立可执行文件
function(add_integration_suite TARGET_NAME RUN_MACRO)
    add_executable(${TARGET_NAME} ${ARGN} runner_single.c)
    target_include_directories(${TARGET_NAME} PRIVATE ${INTEGRATION_INCLUDES})
    target_compile_definitions(${TARGET_NAME} PRIVATE ${RUN_MACRO})
    if(TEST_FRAMEWORK_LIB)
        target_link_libraries(${TARGET_NAME} PRIVATE ${TEST_FRAMEWORK_LIB})
    endif()
    add_test(NAME ${TARGET_NAME} COMMAND ${TARGET_NAME})
endfunction()

# 说明: E2E_P01.c 为生产源码 (src/bsw/services/e2e/src), 自包含、无硬件依赖,
#       仅安全栈测试链接, 对真实生产实现做 E2E 保护/校验验证。
add_integration_suite(integration_comm_tests RUN_COMM
    test_communication_stack.c)
add_integration_suite(integration_diag_tests RUN_DIAG
    test_diagnostic_stack.c)
add_integration_suite(integration_safety_tests RUN_SAFETY
    test_safety_stack.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/services/e2e/src/E2E_P01.c)
add_integration_suite(integration_mem_tests RUN_MEM
    test_memory_stack.c)

# ── P1 Phase 8: SecOC + Csm + KeyM full-chain integration test ────────────────
# Real production code on both sides of every interface: keys are provisioned
# through the real KeyM, mirrored into the real Csm keystore (mbedTLS
# HMAC-SHA256 backend) and consumed by the real SecOC Tx-auth/Rx-verify
# pipeline. Only PduR/Det/SchM are test doubles provided by the test file
# itself (self-contained, own main() — hence not an add_integration_suite).
add_executable(secoc_chain_test
    ${CMAKE_CURRENT_SOURCE_DIR}/test_secoc_chain.c
)

target_include_directories(secoc_chain_test PRIVATE
    ${TEST_FRAMEWORK_INCLUDE}
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/services/secoc/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/services/csm/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/bsw/services/keym/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/common/include
    ${CMAKE_SOURCE_DIR}/include/autosar
)

target_compile_options(secoc_chain_test PRIVATE -Wall -Wextra -g -O0)

set_target_properties(secoc_chain_test PROPERTIES
    C_STANDARD 99
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests
)

target_link_libraries(secoc_chain_test PRIVATE
    service_secoc
    service_csm
    service_keym
)

if(TEST_FRAMEWORK_LIB)
    target_link_libraries(secoc_chain_test PRIVATE ${TEST_FRAMEWORK_LIB})
endif()

add_test(NAME secoc_chain_test COMMAND secoc_chain_test)

message(STATUS "  Integration test: secoc_chain_test (SecOC+Csm+KeyM full chain, P1 Phase 8)")

# ── P1-12: DoIP full-chain integration test ────────────────────────────────────
# Self-contained test with mock SoAd/EthIf/Eth layers validating the DoIP
# protocol flow: Vehicle Announcement + Diagnostic Message routing.
add_executable(test_doip_chain
    ${CMAKE_CURRENT_SOURCE_DIR}/test_doip_chain.c
)

target_include_directories(test_doip_chain PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../src/common/include
)

target_compile_options(test_doip_chain PRIVATE -Wall -Wextra -g -O0)

set_target_properties(test_doip_chain PROPERTIES
    C_STANDARD 99
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

add_test(NAME test_doip_chain COMMAND test_doip_chain)

message(STATUS "  Integration test: test_doip_chain (DoIP->SoAd->EthIf->Eth, P1-12)")

# ── 复活的历史遗留集成测试（本轮由"未接入构建"转为真实 target）──────────────
# 两个文件此前引用旧版 include/autosar/test_framework.h、API 早于当前签名、
# 且 Can 直接落到 s32k312 寄存器后端，宿主机不可运行。本轮已完成：
#   1) 迁移到 tests/unit/test_framework.h（include 顺序：tests/unit 必须最先）；
#   2) 修正全部 API/mock 签名；
#   3) Can 改用 mock 硬件后端（hw/mock/Can_Hw.c）；
#   4) 补套件注册与 Unity runner（失败能正确返回非 0）。
# 注意：这两个目标各自自带 mock/配置，**不能**再链接 service_*/ecual_* 库，
# 也不要链各自的 *_Lcfg.c（会与测试内配置重复定义）。

file(GLOB IT_MODULE_INCLUDES LIST_DIRECTORIES true
    ${CMAKE_SOURCE_DIR}/src/bsw/*/include
    ${CMAKE_SOURCE_DIR}/src/bsw/*/*/include
    ${CMAKE_SOURCE_DIR}/src/middleware/*/include
    ${CMAKE_SOURCE_DIR}/src/platform/*/include
)

set(IT_COMMON_INCLUDES
    ${CMAKE_SOURCE_DIR}/tests/unit            # 必须最先：新框架 test_framework.h
    ${CMAKE_SOURCE_DIR}/include/autosar
    ${CMAKE_SOURCE_DIR}/src/common/include
    ${CMAKE_SOURCE_DIR}/tests/mocks
    ${IT_MODULE_INCLUDES}
    ${TEST_FRAMEWORK_INCLUDE}
)

find_package(Threads REQUIRED)

# ── CanIf ↔ MCAL Can 集成测试（真实 CanIf.c + 真实 Can.c + mock Can_Hw）─────
add_executable(it_canif_mcal
    ${CMAKE_CURRENT_SOURCE_DIR}/ecual/test_mcal_canif_integration.c
    ${CMAKE_SOURCE_DIR}/src/bsw/ecual/canif/src/CanIf.c
    ${CMAKE_SOURCE_DIR}/src/bsw/ecual/canif/src/CanIf_Lcfg.c
    ${CMAKE_SOURCE_DIR}/src/bsw/mcal/can/src/Can.c
    ${CMAKE_SOURCE_DIR}/src/bsw/mcal/can/src/Can_Lcfg.c
    ${CMAKE_SOURCE_DIR}/src/bsw/mcal/can/hw/mock/Can_Hw.c
    ${CMAKE_SOURCE_DIR}/tests/mocks/mock_det.c
    ${CMAKE_SOURCE_DIR}/tests/unit/framework/unity.c
)
target_include_directories(it_canif_mcal PRIVATE
    ${IT_COMMON_INCLUDES}
    ${CMAKE_SOURCE_DIR}/src/bsw/mcal/can/hw
    ${CMAKE_SOURCE_DIR}/src/bsw/mcal/can/hw/mock
)
target_compile_options(it_canif_mcal PRIVATE -Wall -Wextra -g -O0)
set_target_properties(it_canif_mcal PROPERTIES C_STANDARD 99)
target_link_libraries(it_canif_mcal PRIVATE Threads::Threads)
if(TEST_FRAMEWORK_LIB)
    target_link_libraries(it_canif_mcal PRIVATE ${TEST_FRAMEWORK_LIB})
endif()
add_test(NAME it_canif_mcal COMMAND $<TARGET_FILE:it_canif_mcal>)
message(STATUS "  Integration test: it_canif_mcal (CanIf -> Can -> mock Can_Hw)")

# ── BSW 全栈集成测试（真实 CanIf/CanTp/PduR/Com/NvM/Dcm/Dem/BswM/EcuM）─────
add_executable(it_bsw_stack
    ${CMAKE_CURRENT_SOURCE_DIR}/bsw/integration_test.c
    ${CMAKE_SOURCE_DIR}/src/bsw/ecual/canif/src/CanIf.c
    ${CMAKE_SOURCE_DIR}/src/bsw/ecual/cantp/src/CanTp.c
    ${CMAKE_SOURCE_DIR}/src/bsw/services/pdur/src/PduR.c
    ${CMAKE_SOURCE_DIR}/src/bsw/services/com/src/Com.c
    ${CMAKE_SOURCE_DIR}/src/bsw/services/nvm/src/NvM.c
    ${CMAKE_SOURCE_DIR}/src/bsw/services/dcm/src/Dcm.c
    ${CMAKE_SOURCE_DIR}/src/bsw/services/dem/src/Dem.c
    ${CMAKE_SOURCE_DIR}/src/bsw/services/dem/src/Dem_Int.c
    ${CMAKE_SOURCE_DIR}/src/bsw/services/bswm/src/BswM.c
    ${CMAKE_SOURCE_DIR}/src/bsw/services/ecum/src/EcuM.c
    ${CMAKE_SOURCE_DIR}/tests/unit/framework/unity.c
)
target_include_directories(it_bsw_stack PRIVATE ${IT_COMMON_INCLUDES})
# ComM.h 在 `#ifndef STD_VERSIONINFO_TYPE_DEFINED` 下自带一份 Std_VersionInfoType，
# 与 include/autosar/Std_Types.h 无条件 typedef 冲突；且部分模块头（Can/CanTp/PduR/Det）
# 假设 Std_Types.h 已被先包含。这里统一强制先包含 Std_Types.h，并置位 guard 让 ComM 跳过。
target_compile_definitions(it_bsw_stack PRIVATE STD_VERSIONINFO_TYPE_DEFINED)
target_compile_options(it_bsw_stack PRIVATE -include ${CMAKE_SOURCE_DIR}/include/autosar/Std_Types.h)
target_compile_options(it_bsw_stack PRIVATE -Wall -Wextra -g -O0)
set_target_properties(it_bsw_stack PROPERTIES C_STANDARD 99)
target_link_libraries(it_bsw_stack PRIVATE Threads::Threads)
if(TEST_FRAMEWORK_LIB)
    target_link_libraries(it_bsw_stack PRIVATE ${TEST_FRAMEWORK_LIB})
endif()
add_test(NAME it_bsw_stack COMMAND $<TARGET_FILE:it_bsw_stack>)
message(STATUS "  Integration test: it_bsw_stack (Com/Dcm/Dem/NvM/BswM/EcuM/CanTp chain)")

