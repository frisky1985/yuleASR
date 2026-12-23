# src/middleware/dds/CMakeLists.txt
# DDS middleware components
# 集成主线: 由顶层 add_subdirectory(src/middleware/dds) 挂载

cmake_minimum_required(VERSION 3.16)

# ── T5.3: 全量 -Werror（告警即构建失败）────────────────────────────────────
# 覆盖本目录及其后 add_subdirectory 的所有目标（生产库 + 本目录内单测）。
# third_party/（mbedtls / FreeRTOS 上游代码）不在本仓库可修改范围内，不注入。
add_compile_options(-Werror)

# 构建选项 (顶层可覆盖)
option(ENABLE_DDS "Enable DDS middleware" ON)
option(ENABLE_DDS_SECURITY "Enable DDS Security" ON)
option(ENABLE_DDS_RUNTIME "Enable DDS Runtime monitoring" ON)

set(DDS_CORE_SOURCES
    core/dds_domain.c
    core/dds_entity.c
    core/dds_qos.c
    rtps/rtps_message.c
    rtps/rtps_discovery.c
    rtps/rtps_state.c
    rtps/rtps_wire.c
    pubsub/dds_publisher.c
    pubsub/dds_subscriber.c
    pubsub/dds_topic.c
    pubsub/dds_writer.c
    pubsub/dds_reader.c
)

set(DDS_CORE_HEADERS
    core/dds_core.h
    core/dds_domain.h
    core/dds_entity.h
    core/dds_qos.h
    rtps/rtps_message.h
    rtps/rtps_discovery.h
    rtps/rtps_state.h
    rtps/rtps_wire.h
    pubsub/dds_publisher.h
    pubsub/dds_subscriber.h
    pubsub/dds_topic.h
    pubsub/dds_writer.h
    pubsub/dds_reader.h
    pubsub/dds_pubsub.h
)

# DDS Security
if(ENABLE_DDS_SECURITY)
    list(APPEND DDS_CORE_SOURCES
        security/dds_security_manager.c
        security/dds_auth.c
        security/dds_crypto.c
        security/dds_access.c
    )
    list(APPEND DDS_CORE_HEADERS
        security/dds_security_manager.h
        security/dds_security_types.h
        security/dds_auth.h
        security/dds_crypto.h
        security/dds_access.h
    )
endif()

# DDS Runtime monitoring
if(ENABLE_DDS_RUNTIME)
    list(APPEND DDS_CORE_SOURCES
        runtime/dds_runtime.c
    )
    list(APPEND DDS_CORE_HEADERS
        runtime/dds_runtime.h
    )
endif()

# 传输层 (eth/soad/tsn transport + compat)
file(GLOB DDS_TRANSPORT_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/transport/eth/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/transport/soad/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/transport/tsn/*.c
)

# 公共依赖 (eth_types, dds_log) — 作为源文件纳入, 避免悬空库
file(GLOB DDS_COMMON_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/../../common/types/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../common/log/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../common/utils/*.c
)

# Create DDS library
add_library(eth_dds_middleware STATIC
    ${DDS_CORE_SOURCES}
    ${DDS_TRANSPORT_SOURCES}
)

target_include_directories(eth_dds_middleware PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core
    ${CMAKE_CURRENT_SOURCE_DIR}/rtps
    ${CMAKE_CURRENT_SOURCE_DIR}/pubsub
    ${CMAKE_CURRENT_SOURCE_DIR}/security
    ${CMAKE_CURRENT_SOURCE_DIR}/runtime
    ${CMAKE_CURRENT_SOURCE_DIR}/transport/eth
    ${CMAKE_CURRENT_SOURCE_DIR}/transport/soad
    ${CMAKE_CURRENT_SOURCE_DIR}/transport/tsn
    ${CMAKE_CURRENT_SOURCE_DIR}/../../common/types
    ${CMAKE_CURRENT_SOURCE_DIR}/../../common/log
    ${CMAKE_CURRENT_SOURCE_DIR}/../../common/utils
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tcpip
    ${CMAKE_CURRENT_SOURCE_DIR}/../../ethernet
    ${CMAKE_CURRENT_SOURCE_DIR}/../../soad
    ${CMAKE_CURRENT_SOURCE_DIR}/../../tsn
    ${CMAKE_CURRENT_SOURCE_DIR}/../../bsw/mcal/crypto/include
    ${CMAKE_SOURCE_DIR}/include/autosar
)

# Security 依赖 mbedTLS (主线 third_party 提供) + mbedTLS 静态内存池 (mcal_crypto)
if(ENABLE_DDS_SECURITY)
    target_link_libraries(eth_dds_middleware PRIVATE mbedtls mcal_crypto)
endif()

# common 工具库 (dds_log/eth_utils) — 由 src/common 提供, 替代失效的 GLOB 编译
target_link_libraries(eth_dds_middleware PRIVATE eth_dds_common)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(eth_dds_middleware PRIVATE
        -Wall
        -Wextra
    )
endif()

# Install headers
install(FILES ${DDS_CORE_HEADERS}
    DESTINATION include/eth_dds/dds
    COMPONENT headers
)

# 单元测试 (BUILD_TESTING 门控)
if(BUILD_TESTING)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt)
        add_subdirectory(tests)
    endif()
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/security/tests/CMakeLists.txt)
        add_subdirectory(security/tests)
    endif()
endif()
