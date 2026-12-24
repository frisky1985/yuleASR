# 测试构建配置

# Unity源文件

# ── T5.3: 单测目标同样 -Werror（告警即构建失败）──────────────────────────
# 三类既有告警来自测试框架/上游依赖，按类别豁免（只影响本目录测试目标）:
#   -Wno-error=format-truncation    仓库内 vendored 测试框架 (unity.h) 的断言格式化
#   -Wno-error=deprecated-declarations  上游 OpenSSL 3 已弃用 API (测试桩生成密钥)
#   -Wno-error=conversion             共享测试框架 unity.h 的 TEST_ASSERT_* 宏把操作数
#                                     收敛成 int (64 位句柄/uint64 → int), 属框架限制
# 其余告警（含 -Wsign-compare/-Wredundant-decls 等）仍然阻断。
add_compile_options(-Werror -Wno-error=format-truncation -Wno-error=deprecated-declarations
                    -Wno-error=conversion)
set(UNITY_SOURCES
    unity/unity.c
)

# 测试源文件
set(TEST_SOURCES
    unity/test_domain.c
    unity/test_topic.c
    unity/test_publisher.c
    unity/test_subscriber.c
    unity/test_writer.c
    unity/test_reader.c
    unity/test_qos.c
    unity/test_buffer_pool.c
    unity/test_cdr.c
)

# 创建测试可执行文件
foreach(test_source ${TEST_SOURCES})
    get_filename_component(test_name ${test_source} NAME_WE)
    add_executable(${test_name}
        ${test_source}
        ${UNITY_SOURCES}
        ../src/core/domain.c
        ../src/core/topic.c
        ../src/core/publisher.c
        ../src/core/subscriber.c
        ../src/core/writer.c
        ../src/core/reader.c
        ../src/qos/qos_policy.c
        ../src/utils/buffer_pool.c
        ../src/serialization/cdr.c
    )
    
    target_include_directories(${test_name} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../include
        ${CMAKE_CURRENT_SOURCE_DIR}/unity
    )
    
    add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
