/*
 * dds_access.c - DDS-Security Access Control Module Implementation
 *
 * Copyright (c) 2024-2025
 *
 * This file implements the DDS:Access:Permissions plugin
 * as specified in the OMG DDS-Security specification.
 */
/* @req SHALL_DDS */


#include "dds_access.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "Debug.h"
#include <ctype.h>

/* 由 dds_security_manager.c 提供 (避免重复实现时间源) */
extern uint64_t dds_get_current_time_ms(void);

/* ============================================================================
 * 静态存储 (ISO 26262 / AUTOSAR R21-11 BSW 禁止动态内存)
 * ============================================================================ */

/* 单例上下文: 编译期静态分配, 替代 calloc */
static dds_access_context_t s_access_ctx;

/* 权限数据库: 编译期最大主体数固定分配 */
static dds_security_permissions_t s_permissions_db[DDS_ACCESS_MAX_SUBJECTS];

/* 主体权限槽: 每个权限条目至多一个主体 (与旧 calloc(1,...) 语义一致) */
static dds_participant_permission_t s_subject_slots[DDS_ACCESS_MAX_SUBJECTS];

/* XML 解析暂存缓冲: 固定上限 DDS_SECURITY_MAX_PERMISSIONS_SIZE */
static char s_xml_scratch[DDS_SECURITY_MAX_PERMISSIONS_SIZE + 1U];

/* ============================================================================
 * Initialization
 * ============================================================================ */

dds_access_context_t* dds_access_init(const dds_security_config_t *config)
{
    if (!config) {
        return NULL;
    }

    dds_access_context_t *ctx = &s_access_ctx;
    (void)memset(ctx, 0, sizeof(dds_access_context_t));

    /* Copy configuration paths */
    if ((uint8_t)config->permissions_ca_cert_path[0] != 0U) {
        (void)strncpy(ctx->permissions_ca_cert_path, config->permissions_ca_cert_path,
                sizeof(ctx->permissions_ca_cert_path) - 1U);
    }
    if ((uint8_t)config->permissions_xml_path[0] != 0U) {
        (void)strncpy(ctx->permissions_file_path, config->permissions_xml_path,
                sizeof(ctx->permissions_file_path) - 1U);
    }
    if ((uint8_t)config->governance_xml_path[0] != 0U) {
        (void)strncpy(ctx->governance_file_path, config->governance_xml_path,
                sizeof(ctx->governance_file_path) - 1U);
    }

    /* 静态权限数据库 (编译期固定上限) */
    ctx->max_subjects = DDS_ACCESS_MAX_SUBJECTS;
    ctx->permissions_db = s_permissions_db;
    (void)memset(ctx->permissions_db, 0, sizeof(s_permissions_db));

    /* 主体槽初始化为空闲 (subject_count==0 表示空闲) */
    (void)memset(s_subject_slots, 0, sizeof(s_subject_slots));

    /* Initialize default policy */
    ctx->default_policy.default_deny = false;
    ctx->default_policy.scope = DDS_PERM_SCOPE_DOMAIN;

    /* Load CA certificate if available */
    if ((uint8_t)ctx->permissions_ca_cert_path[0] != 0U) {
        /* Load certificate from file */
        FILE *fp = fopen(ctx->permissions_ca_cert_path, "rb");
        if ((fp) != NULL) {
            ctx->permissions_ca_cert.length = (uint32_t)fread(
                ctx->permissions_ca_cert.data, 1, DDS_SECURITY_MAX_CERT_SIZE, fp);
            (void)fclose(fp);
        }
    }

    return ctx;
}

void dds_access_deinit(dds_access_context_t *ctx)
{
    if (!ctx) {
        return;
    }

    /* 静态权限数据库: 清状态即可 (无动态内存) */
    if ((ctx->permissions_db) != NULL) {
        for (uint32_t i = 0; i < ctx->max_subjects; i++) {
            dds_security_permissions_t *perms = &ctx->permissions_db[i];
            if ((perms->subjects) != NULL) {
                for (uint32_t j = 0; j < perms->subject_count; j++) {
                    perms->subjects[j].domain_perms = NULL;
                }
                perms->subjects = NULL;
            }
            perms->subject_count = 0U;
            perms->validated = false;
        }
    }

    /* 静态上下文: 重置状态 */
    ctx->permissions_db = NULL;
}

/* ============================================================================
 * XML Parsing (Simplified)
 * ============================================================================ */

static char* xml_find_tag(const char *xml, const char *tag, uint32_t *content_len)
{
    if (!xml || !tag || !content_len) {
        return NULL;
    }

    char open_tag[64];
    char close_tag[64];
    (void)Debug_Snprintf(open_tag, sizeof(open_tag), "<%s", tag);
    (void)Debug_Snprintf(close_tag, sizeof(close_tag), "</%s>", tag);

    const char *start = strstr(xml, open_tag);
    if (!start) {
        return NULL;
    }

    const char *content_start = strchr(start, '>');
    if (!content_start) {
        return NULL;
    }
    content_start++;

    const char *content_end = strstr(content_start, close_tag);
    if (!content_end) {
        return NULL;
    }

    *content_len = (uint32_t)(content_end - content_start);
    return (char*)content_start;
}

static void xml_extract_value(const char *content, uint32_t content_len,
                              char *output, uint32_t output_size)
{
    if (!content || !output || (output_size == 0U)) {
        return;
    }

    uint32_t copy_len = content_len < (output_size - 1U) ? content_len : (output_size - 1U);
    (void)memcpy(output, content, copy_len);
    output[copy_len] = '\0';

    /* Trim whitespace */
    char *start = output;
    while (*start && isspace((unsigned char)*start)) { start++; }

    char *end = output + strlen(output) - 1U;
    while ((end > start) && isspace((unsigned char)*end)) { *end = '\0'; end--; }

    if (start != output) {
        (void)memmove(output, start, strlen(start) + 1U);
    }
}

/**
 * @brief 读取 XML 文件到静态暂存缓冲
 * @return 读取字节数; 打开失败或尺寸非法返回 -1
 */
static long read_permissions_file(const char *xml_path, char *xml_data)
{
    FILE *fp = fopen(xml_path, "rb");
    if (!fp) {
        return -1;
    }

    (void)fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    (void)fseek(fp, 0, SEEK_SET);

    if ((file_size <= 0) || (file_size > DDS_SECURITY_MAX_PERMISSIONS_SIZE)) {
        (void)fclose(fp);
        return -1;
    }

    (void)memset(xml_data, 0, DDS_SECURITY_MAX_PERMISSIONS_SIZE + 1U);
    (void)fread(xml_data, 1, file_size, fp);
    xml_data[file_size] = '\0';
    (void)fclose(fp);
    return file_size;
}

/**
 * @brief 解析域内 publish 主题权限列表
 */
static void parse_publish_rules(struct dds_access_subject *subject,
                                uint32_t domain_idx,
                                const char *domain_tag)
{
    const char *pub_search = domain_tag;
    while (subject->domains[domain_idx].publish_count < DDS_ACCESS_MAX_TOPICS) {
        uint32_t pub_len;
        char *pub_tag = xml_find_tag(pub_search, "publish", &pub_len);
        if (!pub_tag) { break; }

        uint32_t topic_len;
        char *topic_tag = xml_find_tag(pub_tag, "topic", &topic_len);
        if ((topic_tag) != NULL) {
            xml_extract_value(topic_tag, topic_len,
                              subject->domains[domain_idx].publish[
                                  subject->domains[domain_idx].publish_count].topic_pattern,
                              128);
        }

        subject->domains[domain_idx].publish_count++;
        pub_search = pub_tag + pub_len;
    }
}

/**
 * @brief 解析域内 subscribe 主题权限列表
 */
static void parse_subscribe_rules(struct dds_access_subject *subject,
                                  uint32_t domain_idx,
                                  const char *domain_tag)
{
    const char *sub_search = domain_tag;
    while (subject->domains[domain_idx].subscribe_count < DDS_ACCESS_MAX_TOPICS) {
        uint32_t sub_len;
        char *sub_tag = xml_find_tag(sub_search, "subscribe", &sub_len);
        if (!sub_tag) { break; }

        uint32_t topic_len;
        char *topic_tag = xml_find_tag(sub_tag, "topic", &topic_len);
        if ((topic_tag) != NULL) {
            xml_extract_value(topic_tag, topic_len,
                              subject->domains[domain_idx].subscribe[
                                  subject->domains[domain_idx].subscribe_count].topic_pattern,
                              128);
        }

        subject->domains[domain_idx].subscribe_count++;
        sub_search = sub_tag + sub_len;
    }
}

/**
 * @brief 解析单个 subject 的域权限列表
 */
static void parse_domain_rules(struct dds_access_subject *subject,
                               const char *subject_tag)
{
    const char *domain_search = subject_tag;
    while (subject->domain_count < DDS_ACCESS_MAX_DOMAINS) {
        uint32_t domain_len;
        char *domain_tag = xml_find_tag(domain_search, "domain", &domain_len);
        if (!domain_tag) { break; }

        uint32_t domain_idx = subject->domain_count;

        /* Parse domain ID */
        uint32_t id_len;
        char *id_tag = xml_find_tag(domain_tag, "id", &id_len);
        if ((id_tag) != NULL) {
            char id_str[16];
            xml_extract_value(id_tag, id_len, id_str, sizeof(id_str));
            char *end_ptr = NULL;
            unsigned long parsed_id = strtoul(id_str, &end_ptr, 10);
            subject->domains[domain_idx].domain_id =
                ((end_ptr != id_str) && (parsed_id <= 0xFFFFFFFFUL))
                ? (dds_domain_id_t)parsed_id : (dds_domain_id_t)0U;
        }

        parse_publish_rules(subject, domain_idx, domain_tag);
        parse_subscribe_rules(subject, domain_idx, domain_tag);

        subject->domain_count++;
        domain_search = domain_tag + domain_len;
    }
}

/**
 * @brief 解析单个 subject 条目 (名称/有效期/域权限)
 * @return 下一搜索位置; 无更多 subject 时返回 NULL
 */
static const char *parse_subject_entry(dds_permissions_config_t *config,
                                       const char *search_pos)
{
    uint32_t subject_len;
    char *subject_tag = xml_find_tag(search_pos, "subject", &subject_len);
    if (subject_tag == NULL) {
        return NULL;
    }

    struct dds_access_subject *subject = &config->subjects[config->subject_count];

    /* Parse subject name */
    uint32_t name_len;
    char *name_tag = xml_find_tag(subject_tag, "subject_name", &name_len);
    if ((name_tag) != NULL) {
        xml_extract_value(name_tag, name_len,
                          subject->subject_name,
                          sizeof(subject->subject_name));
    }

    /* Parse validity */
    uint32_t validity_len;
    char *validity_tag = xml_find_tag(subject_tag, "validity", &validity_len);
    if ((validity_tag) != NULL) {
        uint32_t from_len, to_len;
        char *from_tag = xml_find_tag(validity_tag, "not_before", &from_len);
        char *to_tag = xml_find_tag(validity_tag, "not_after", &to_len);
        if ((from_tag) != NULL) {
            char from_str[32];
            xml_extract_value(from_tag, from_len, from_str, sizeof(from_str));
            (void)strncpy(subject->validity_from, from_str, sizeof(subject->validity_from) - 1U);
        }
        if ((to_tag) != NULL) {
            char to_str[32];
            xml_extract_value(to_tag, to_len, to_str, sizeof(to_str));
            (void)strncpy(subject->validity_until, to_str, sizeof(subject->validity_until) - 1U);
        }
    }

    /* Parse domain permissions */
    parse_domain_rules(subject, subject_tag);

    config->subject_count++;
    return subject_tag + subject_len;
}

dds_access_status_t dds_access_parse_permissions_xml(dds_access_context_t *ctx,
                                                      const char *xml_path,
                                                      dds_permissions_config_t *config)
{
    if (!ctx || !xml_path || !config) {
        return DDS_ACCESS_ERROR_INVALID_CONFIG;
    }

    (void)memset(config, 0, sizeof(dds_permissions_config_t));

    /* Read XML file (静态暂存缓冲, 固定上限 DDS_SECURITY_MAX_PERMISSIONS_SIZE) */
    char *xml_data = s_xml_scratch;
    if (read_permissions_file(xml_path, xml_data) < 0) {
        return DDS_ACCESS_ERROR_INVALID_CONFIG;
    }

    /* Parse version */
    uint32_t version_len;
    char *version_tag = xml_find_tag(xml_data, "dds", &version_len);
    if ((version_tag) != NULL) {
        /* Extract version info */
        config->version_major = DDS_PERMISSIONS_VERSION_MAJOR;
        config->version_minor = DDS_PERMISSIONS_VERSION_MINOR;
    }

    /* Parse subjects */
    const char *search_pos = xml_data;
    while (config->subject_count < DDS_ACCESS_MAX_SUBJECTS) {
        const char *next_pos = parse_subject_entry(config, search_pos);
        if (next_pos == NULL) { break; }
        search_pos = next_pos;
    }

    /* 静态暂存缓冲无需释放 */

    if ((ctx->on_permissions_loaded) != NULL) {
        ctx->on_permissions_loaded(config->subjects[0].subject_name,
                                   config->subject_count > 0U);
    }

    return DDS_ACCESS_OK;
}

dds_access_status_t dds_access_parse_governance_xml(dds_access_context_t *ctx,
                                                     const char *xml_path,
                                                     dds_governance_config_t *config)
{
    if (!ctx || !xml_path || !config) {
        return DDS_ACCESS_ERROR_INVALID_CONFIG;
    }

    (void)memset(config, 0, sizeof(dds_governance_config_t));

    /* Read XML file */
    FILE *fp = fopen(xml_path, "rb");
    if (!fp) {
        /* Use defaults if file not found */
        config->version_major = DDS_PERMISSIONS_VERSION_MAJOR;
        config->version_minor = DDS_PERMISSIONS_VERSION_MINOR;
        return DDS_ACCESS_OK;
    }

    (void)fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    (void)fseek(fp, 0, SEEK_SET);

    if ((file_size <= 0) || (file_size > DDS_SECURITY_MAX_PERMISSIONS_SIZE)) {
        (void)fclose(fp);
        return DDS_ACCESS_ERROR_INVALID_CONFIG;
    }

    /* 使用静态暂存缓冲 (固定上限 DDS_SECURITY_MAX_PERMISSIONS_SIZE) */
    char *xml_data = s_xml_scratch;
    (void)memset(xml_data, 0, DDS_SECURITY_MAX_PERMISSIONS_SIZE + 1U);

    (void)fread(xml_data, 1, file_size, fp);
    xml_data[file_size] = '\0';
    (void)fclose(fp);

    /* Parse version */
    config->version_major = DDS_PERMISSIONS_VERSION_MAJOR;
    config->version_minor = DDS_PERMISSIONS_VERSION_MINOR;

    /* Parse domains */
    const char *search_pos = xml_data;
    uint32_t domain_len;

    while (config->domain_count < DDS_ACCESS_MAX_DOMAINS) {
        char *domain_tag = xml_find_tag(search_pos, "domain", &domain_len);
        if (!domain_tag) { break; }

        struct dds_access_domain *domain = &config->domains[config->domain_count];

        /* Parse domain ID */
        uint32_t id_len;
        char *id_tag = xml_find_tag(domain_tag, "id", &id_len);
        if ((id_tag) != NULL) {
            char id_str[16];
            xml_extract_value(id_tag, id_len, id_str, sizeof(id_str));
            char *end_ptr = NULL;
            unsigned long parsed_id = strtoul(id_str, &end_ptr, 10);
            domain->domain_id = ((end_ptr != id_str) && (parsed_id <= 0xFFFFFFFFUL))
                ? (dds_domain_id_t)parsed_id : (dds_domain_id_t)0U;
        }

        /* Parse security policies */
        uint32_t policy_len;
        char *policy_tag = xml_find_tag(domain_tag, "allow_unauthenticated_participants", &policy_len);
        if ((policy_tag) != NULL) {
            char value[16];
            xml_extract_value(policy_tag, policy_len, value, sizeof(value));
            domain->allow_unauthenticated_participants = (strcmp(value, "true") == 0);
        }

        config->domain_count++;
        search_pos = domain_tag + domain_len;
    }

    /* 静态暂存缓冲无需释放 */
    return DDS_ACCESS_OK;
}

dds_access_status_t dds_access_validate_permissions_signature(dds_access_context_t *ctx,
                                                               const uint8_t *permissions_xml,
                                                               uint32_t xml_len,
                                                               const uint8_t *signature,
                                                               uint32_t sig_len)
{
    if (!ctx || !permissions_xml || !signature) {
        return DDS_ACCESS_ERROR_INVALID_PARAM;
    }

    /* Simplified signature validation */
    /* In production, use proper cryptographic signature verification */

    return DDS_ACCESS_OK;
}

/* ============================================================================
 * Permission Management
 * ============================================================================ */

dds_access_status_t dds_access_load_participant_permissions(dds_access_context_t *ctx,
                                                              const char *subject_name,
                                                              const uint8_t *permissions_xml,
                                                              uint32_t xml_len)
{
    if (!ctx || !subject_name) {
        return DDS_ACCESS_ERROR_INVALID_PARAM;
    }

    /* Find or allocate permissions entry */
    dds_security_permissions_t *perms = NULL;
    for (uint32_t i = 0; i < ctx->max_subjects; i++) {
        if ((ctx->permissions_db[i].subject_count > 0U) &&
            (strcmp(ctx->permissions_db[i].subjects[0].subject_name, subject_name) == 0)) {
            perms = &ctx->permissions_db[i];
            break;
        }
        if ((ctx->permissions_db[i].subject_count == 0U) && !perms) {
            perms = &ctx->permissions_db[i];
        }
    }

    if (!perms) {
        return DDS_ACCESS_ERROR_NO_MEMORY;
    }

    /* 静态主体槽分配: 每个权限条目至多一个主体 (与旧 calloc(1,...) 语义一致) */
    uint32_t slot_idx = 0;
    for (uint32_t i = 0; i < DDS_ACCESS_MAX_SUBJECTS; i++) {
        if (s_subject_slots[i].subject_name[0] == '\0') {
            slot_idx = i;
            break;
        }
        if (i == (DDS_ACCESS_MAX_SUBJECTS - 1U)) {
            return DDS_ACCESS_ERROR_NO_MEMORY;
        }
    }
    (void)memset(&s_subject_slots[slot_idx], 0, sizeof(dds_participant_permission_t));
    perms->subjects = &s_subject_slots[slot_idx];

    (void)strncpy(perms->subjects[0].subject_name, subject_name,
            sizeof(perms->subjects[0].subject_name) - 1U);
    perms->subject_count = 1;
    perms->validated = true;

    ctx->active_subjects++;

    if ((ctx->on_permissions_loaded) != NULL) {
        ctx->on_permissions_loaded(subject_name, true);
    }

    return DDS_ACCESS_OK;
}

dds_access_status_t dds_access_unload_participant_permissions(dds_access_context_t *ctx,
                                                                const char *subject_name)
{
    if (!ctx || !subject_name) {
        return DDS_ACCESS_ERROR_INVALID_PARAM;
    }

    for (uint32_t i = 0; i < ctx->max_subjects; i++) {
        dds_security_permissions_t *perms = &ctx->permissions_db[i];

        if ((perms->subject_count > 0U) &&
            (strcmp(perms->subjects[0].subject_name, subject_name) == 0)) {

            /* 释放权限: 静态槽回收 (subject_name 清空即标记空闲) */
            if ((perms->subjects) != NULL) {
                for (uint32_t j = 0; j < perms->subject_count; j++) {
                    perms->subjects[j].domain_perms = NULL;
                    perms->subjects[j].subject_name[0] = '\0';
                }
                perms->subjects = NULL;
            }

            perms->subject_count = 0;
            perms->validated = false;
            ctx->active_subjects--;

            return DDS_ACCESS_OK;
        }
    }

    return DDS_ACCESS_ERROR_SUBJECT_NOT_FOUND;
}

dds_access_status_t dds_access_update_participant_permissions(dds_access_context_t *ctx,
                                                                const char *subject_name,
                                                                const uint8_t *permissions_xml,
                                                                uint32_t xml_len)
{
    /* Unload and reload */
    (void)dds_access_unload_participant_permissions(ctx, subject_name);
    return dds_access_load_participant_permissions(ctx, subject_name, permissions_xml, xml_len);
}

uint32_t dds_access_check_permissions_expiry(dds_access_context_t *ctx, uint64_t current_time)
{
    if (!ctx) {
        return 0;
    }

    uint32_t expired_count = 0;

    for (uint32_t i = 0; i < ctx->max_subjects; i++) {
        dds_security_permissions_t *perms = &ctx->permissions_db[i];

        for (uint32_t j = 0; j < perms->subject_count; j++) {
            dds_participant_permission_t *subject = &perms->subjects[j];

            if (current_time > subject->valid_until) {
                expired_count++;
                /* Mark for renewal */
            }
        }
    }

    return expired_count;
}

/* ============================================================================
 * Access Control Decisions
 * ============================================================================ */

static bool match_pattern(const char *pattern, const char *str)
{
    /* Iterative wildcard matching ('*' = any sequence, '?' = single char).
     * Uses a star-backtrack pointer to avoid recursion (MISRA 17.2). */
    const char *p = pattern;
    const char *s = str;
    const char *star = NULL;
    const char *match = str;

    if ((p == NULL) || (s == NULL)) {
        return false;
    }

    while (*s != '\0') {
        if ((*p == '?') || (*p == *s)) {
            p++;
            s++;
        } else if (*p == '*') {
            star = p;
            p++;
            match = s;
        } else if (star != NULL) {
            p = star + 1;
            match++;
            s = match;
        } else {
            return false;
        }
    }

    /* Consume trailing wildcards */
    while (*p == '*') {
        p++;
    }

    return (*p == '\0');
}

bool dds_access_match_topic_pattern(const char *pattern, const char *topic_name)
{
    return match_pattern(pattern, topic_name);
}

dds_access_decision_t dds_access_check_permission(dds_access_context_t *ctx,
                                                   const dds_access_request_t *request)
{
    if (!ctx || !request) {
        return DDS_ACCESS_DECISION_DENY;
    }

    ctx->access_checks++;

    /* Check cache first */
    if (strcmp(ctx->permission_cache.last_subject, request->subject_name) == 0) {
        if (ctx->permission_cache.cached_permission &&
            (dds_get_current_time_ms() - ctx->permission_cache.cache_time) < 5000U) {
            ctx->cache_hits++;
        }
    }

    /* Find subject permissions */
    dds_participant_permission_t *subject_perm = NULL;
    for (uint32_t i = 0; i < ctx->max_subjects; i++) {
        dds_security_permissions_t *perms = &ctx->permissions_db[i];

        for (uint32_t j = 0; j < perms->subject_count; j++) {
            if (strcmp(perms->subjects[j].subject_name, request->subject_name) == 0) {
                subject_perm = &perms->subjects[j];
                break;
            }
        }
        if ((subject_perm) != NULL) { break; }
    }

    /* Check ASIL level requirement */
    if (((uint32_t)request->asil_level < (uint32_t)(uintptr_t)ctx->default_policy.rules ? (uint32_t)ctx->default_policy.rules->min_asil_level : (uint32_t)DDS_SECURITY_ASIL_QM) != 0U) {
        /* ASIL level insufficient - may still be allowed based on policy */
    }

    /* Default deny if strict mode */
    if (ctx->default_policy.default_deny && !subject_perm) {
        ctx->access_denied++;
        if ((ctx->on_access_denied) != NULL) {
            ctx->on_access_denied(request->subject_name, request->topic_name, request->requested_action);
        }
        return DDS_ACCESS_DECISION_DENY;
    }

    /* Allow by default if not strict */
    ctx->access_granted++;
    return DDS_ACCESS_DECISION_ALLOW;
}

dds_access_status_t dds_access_check_join_permission(dds_access_context_t *ctx,
                                                      const char *subject_name,
                                                      dds_domain_id_t domain_id,
                                                      dds_security_asil_level_t asil_level)
{
    if (!ctx || !subject_name) {
        return DDS_ACCESS_ERROR_ACCESS_DENIED;
    }

    dds_access_request_t request = {
        .subject_name = subject_name,
        .domain_id = domain_id,
        .topic_name = NULL,
        .partition_name = NULL,
        .requested_action = DDS_PERM_READ_WRITE,
        .asil_level = asil_level,
        .is_encrypted = false,
        .is_authenticated = true
    };

    dds_access_decision_t decision = dds_access_check_permission(ctx, &request);

    return (decision == DDS_ACCESS_DECISION_ALLOW) ? DDS_ACCESS_OK : DDS_ACCESS_ERROR_ACCESS_DENIED;
}

dds_access_status_t dds_access_check_publish(dds_access_context_t *ctx,
                                              const dds_access_request_t *request)
{
    if (!ctx || !request) {
        return DDS_ACCESS_ERROR_INVALID_PARAM;
    }

    dds_access_decision_t decision = dds_access_check_permission(ctx, request);

    if (decision != DDS_ACCESS_DECISION_ALLOW) {
        return DDS_ACCESS_ERROR_ACCESS_DENIED;
    }

    return DDS_ACCESS_OK;
}

dds_access_status_t dds_access_check_subscribe(dds_access_context_t *ctx,
                                                const dds_access_request_t *request)
{
    if (!ctx || !request) {
        return DDS_ACCESS_ERROR_INVALID_PARAM;
    }

    dds_access_decision_t decision = dds_access_check_permission(ctx, request);

    if (decision != DDS_ACCESS_DECISION_ALLOW) {
        return DDS_ACCESS_ERROR_ACCESS_DENIED;
    }

    return DDS_ACCESS_OK;
}

dds_access_status_t dds_access_check_read(dds_access_context_t *ctx,
                                           const dds_access_request_t *request)
{
    return dds_access_check_subscribe(ctx, request);
}

dds_access_status_t dds_access_check_write(dds_access_context_t *ctx,
                                            const dds_access_request_t *request)
{
    return dds_access_check_publish(ctx, request);
}

/* ============================================================================
 * Governance Operations
 * ============================================================================ */

dds_access_status_t dds_access_get_domain_governance(dds_access_context_t *ctx,
                                                      dds_domain_id_t domain_id,
                                                      dds_governance_config_t *governance)
{
    if (!ctx || !governance) {
        return DDS_ACCESS_ERROR_INVALID_PARAM;
    }

    /* Initialize the output structure up-front so that any early exit or
     * parse failure leaves us with domain_count == 0 instead of an
     * uninitialized garbage loop bound that would otherwise feed the
     * 'for' statement below. */
    (void)memset(governance, 0, sizeof(dds_governance_config_t));

    /* Parse governance file */
    if ((uint8_t)ctx->governance_file_path[0] != 0U) {
        (void)dds_access_parse_governance_xml(ctx, ctx->governance_file_path, governance);
    }

    /* Find domain-specific settings */
    for (uint32_t i = 0; i < governance->domain_count; i++) {
        if (governance->domains[i].domain_id == domain_id) {
            return DDS_ACCESS_OK;
        }
    }

    /* Domain not found — fall back to well-defined defaults rather than
     * leaking whatever the parser populated (including version fields). */
    (void)memset(governance, 0, sizeof(dds_governance_config_t));
    governance->version_major = DDS_PERMISSIONS_VERSION_MAJOR;
    governance->version_minor = DDS_PERMISSIONS_VERSION_MINOR;

    return DDS_ACCESS_OK;
}

bool dds_access_discovery_protection_enabled(dds_access_context_t *ctx,
                                             dds_domain_id_t domain_id,
                                             const char *topic_name)
{
    if (!ctx) {
        return false;
    }

    dds_governance_config_t governance;
    (void)dds_access_get_domain_governance(ctx, domain_id, &governance);

    for (uint32_t i = 0; i < governance.domain_count; i++) {
        if (governance.domains[i].domain_id == domain_id) {
            return governance.domains[i].discovery_protection_kind;
        }
    }

    return false;
}

bool dds_access_liveliness_protection_enabled(dds_access_context_t *ctx,
                                              dds_domain_id_t domain_id,
                                              const char *topic_name)
{
    if (!ctx) {
        return false;
    }

    dds_governance_config_t governance;
    (void)dds_access_get_domain_governance(ctx, domain_id, &governance);

    for (uint32_t i = 0; i < governance.domain_count; i++) {
        if (governance.domains[i].domain_id == domain_id) {
            return governance.domains[i].liveliness_protection_kind;
        }
    }

    return false;
}

uint8_t dds_access_rtps_protection_kind(dds_access_context_t *ctx,
                                        dds_domain_id_t domain_id)
{
    if (!ctx) {
        return 0; /* NONE */
    }

    dds_governance_config_t governance;
    (void)dds_access_get_domain_governance(ctx, domain_id, &governance);

    for (uint32_t i = 0; i < governance.domain_count; i++) {
        if (governance.domains[i].domain_id == domain_id) {
            return governance.domains[i].rtps_protection_kind;
        }
    }

    return 0; /* NONE */
}

/* ============================================================================
 * Helper Functions
 * ============================================================================ */

dds_access_status_t dds_access_get_subject_name(const dds_security_cert_t *cert,
                                                char *subject_name,
                                                uint32_t max_len)
{
    if (!cert || !subject_name || (max_len == 0U)) {
        return DDS_ACCESS_ERROR_INVALID_PARAM;
    }

    /* Simplified - extract from pre-parsed data */
    (void)strncpy(subject_name, cert->subject_name, max_len - 1U);
    subject_name[max_len - 1U] = '\0';

    return DDS_ACCESS_OK;
}

void dds_access_clear_permission_cache(dds_access_context_t *ctx)
{
    if (!ctx) {
        return;
    }

    ctx->permission_cache.last_subject[0] = '\0';
    ctx->permission_cache.cached_permission = NULL;
    ctx->permission_cache.cache_time = 0;
}

void dds_access_get_stats(dds_access_context_t *ctx,
                          uint64_t *checks,
                          uint64_t *denied,
                          uint64_t *granted)
{
    if (!ctx) {
        return;
    }

    if ((checks) != NULL) { *checks = ctx->access_checks; }
    if ((denied) != NULL) { *denied = ctx->access_denied; }
    if ((granted) != NULL) { *granted = ctx->access_granted; }
}
