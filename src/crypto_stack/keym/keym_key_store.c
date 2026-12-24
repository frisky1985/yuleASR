/**
 * @file keym_key_store.c
 * @brief KeyM 密钥材料后端实现 (明文唯一持有者)
 * @version 1.0
 * @date 2026-12-24
 *
 * T1.3 密钥句柄化: 全仓唯一的明文密钥材料存储 s_keym_key_storage 位于本文件,
 * KeyM 核心只持有句柄。所有派生 (SP 800-108 / HKDF) 都在本文件内完成, 派生
 * 结果直接写入后端条目, 中间量用后立即零化, 明文不返回给调用方。
 */
/* @req SWS_KeyM_00002 */

#include <string.h>
#include "keym_key_store.h"

/* ============================================================================
 * 后端密钥池 (编译期静态分配, 无动态内存)
 * ============================================================================ */

typedef struct
{
    bool     in_use;                            /**< 条目占用标志 (句柄有效) */
    uint32_t length;                            /**< 材料长度 (字节) */
    uint8_t  data[KEYM_MAX_KEY_MATERIAL_SIZE];  /**< 明文密钥材料 */
} keym_key_store_entry_t;

/* 句柄 = 下标 + 1, 0 为无效句柄 */
static keym_key_store_entry_t s_keym_key_storage[KEYM_MAX_KEY_SLOTS];

/* ============================================================================
 * 内部函数
 * ============================================================================ */

/**
 * @brief 零化缓冲区 (volatile 写防止优化器消除)
 */
static void keym_key_store_wipe(void *buffer, uint32_t length)
{
    volatile uint8_t *p = (volatile uint8_t *)buffer;
    uint32_t i;

    if (buffer == NULL) {
        return;
    }
    for (i = 0U; i < length; i++) {
        p[i] = 0U;
    }
}

/**
 * @brief 句柄 -> 条目解析, 句柄无效/条目未占用时返回 NULL
 */
static keym_key_store_entry_t *keym_key_store_lookup(keym_key_handle_t handle)
{
    uint32_t index;

    if ((handle == KEYM_KEY_HANDLE_INVALID) || (handle > KEYM_MAX_KEY_SLOTS)) {
        return NULL;
    }
    index = (uint32_t)handle - 1U;
    if (!s_keym_key_storage[index].in_use) {
        return NULL;
    }
    return &s_keym_key_storage[index];
}

/**
 * @brief 取得可写条目: 复用已有句柄或分配新句柄, 并先零化条目内容
 */
static keym_status_t keym_key_store_acquire(keym_key_handle_t *handle, uint32_t length,
                                            keym_key_store_entry_t **entry)
{
    keym_key_store_entry_t *slot;
    uint32_t i;

    if ((handle == NULL) || (entry == NULL)) {
        return KEYM_ERROR_INVALID_PARAM;
    }
    if ((length == 0U) || (length > KEYM_MAX_KEY_MATERIAL_SIZE)) {
        return KEYM_ERROR_INVALID_PARAM;
    }

    slot = keym_key_store_lookup(*handle);
    if (slot == NULL) {
        for (i = 0U; i < KEYM_MAX_KEY_SLOTS; i++) {
            if (!s_keym_key_storage[i].in_use) {
                slot = &s_keym_key_storage[i];
                slot->in_use = true;
                *handle = (keym_key_handle_t)(i + 1U);
                break;
            }
        }
        if (slot == NULL) {
            return KEYM_ERROR_NO_MEMORY;
        }
    }

    keym_key_store_wipe(slot->data, KEYM_MAX_KEY_MATERIAL_SIZE);
    slot->length = length;
    *entry = slot;

    return KEYM_OK;
}

/* ============================================================================
 * 密钥条目生命周期
 * ============================================================================ */

keym_status_t keym_key_store_import(keym_key_handle_t *handle,
                                    const uint8_t *key_material, uint32_t length)
{
    keym_key_store_entry_t *entry = NULL;
    keym_status_t status;

    if (key_material == NULL) {
        return KEYM_ERROR_INVALID_PARAM;
    }

    status = keym_key_store_acquire(handle, length, &entry);
    if (status != KEYM_OK) {
        return status;
    }

    (void)memcpy(entry->data, key_material, length);

    return KEYM_OK;
}

keym_status_t keym_key_store_generate(keym_key_handle_t *handle,
                                      uint32_t length, uint8_t slot_seed)
{
    keym_key_store_entry_t *entry = NULL;
    keym_status_t status;
    uint32_t i;

    status = keym_key_store_acquire(handle, length, &entry);
    if (status != KEYM_OK) {
        return status;
    }

    for (i = 0U; i < length; i++) {
        entry->data[i] = (uint8_t)((i * 7U) + ((uint32_t)slot_seed * 13U));
    }

    return KEYM_OK;
}

keym_status_t keym_key_store_length(keym_key_handle_t handle, uint32_t *length)
{
    keym_key_store_entry_t *entry;

    if (length == NULL) {
        return KEYM_ERROR_INVALID_PARAM;
    }

    entry = keym_key_store_lookup(handle);
    if (entry == NULL) {
        return KEYM_ERROR_KEY_NOT_FOUND;
    }

    *length = entry->length;
    return KEYM_OK;
}

keym_status_t keym_key_store_crc32(keym_key_handle_t handle, uint32_t *crc)
{
    keym_key_store_entry_t *entry;

    if (crc == NULL) {
        return KEYM_ERROR_INVALID_PARAM;
    }

    entry = keym_key_store_lookup(handle);
    if (entry == NULL) {
        return KEYM_ERROR_KEY_NOT_FOUND;
    }

    *crc = keym_crc32(entry->data, entry->length);
    return KEYM_OK;
}

keym_status_t keym_key_store_copy_out(keym_key_handle_t handle,
                                      uint8_t *key_material, uint32_t *length)
{
    keym_key_store_entry_t *entry;

    if ((key_material == NULL) || (length == NULL)) {
        return KEYM_ERROR_INVALID_PARAM;
    }

    entry = keym_key_store_lookup(handle);
    if (entry == NULL) {
        return KEYM_ERROR_KEY_NOT_FOUND;
    }
    if (*length < entry->length) {
        return KEYM_ERROR_INVALID_PARAM;
    }

    (void)memcpy(key_material, entry->data, entry->length);
    *length = entry->length;

    return KEYM_OK;
}

/* ============================================================================
 * 池内密钥派生 (明文不离开后端)
 * ============================================================================ */

keym_status_t keym_key_store_derive_sp800_108(keym_key_handle_t parent_handle,
                                              keym_key_handle_t *derived_handle,
                                              const uint8_t *label, uint32_t label_len,
                                              const uint8_t *context, uint32_t context_len,
                                              uint32_t derived_len)
{
    keym_key_store_entry_t *parent;
    keym_key_store_entry_t *derived = NULL;
    keym_status_t status;

    if (derived_handle == NULL) {
        return KEYM_ERROR_INVALID_PARAM;
    }

    parent = keym_key_store_lookup(parent_handle);
    if (parent == NULL) {
        return KEYM_ERROR_KEY_NOT_FOUND;
    }
    /* 原地派生会先零化父密钥, 明确拒绝 */
    if (*derived_handle == parent_handle) {
        return KEYM_ERROR_INVALID_PARAM;
    }

    status = keym_key_store_acquire(derived_handle, derived_len, &derived);
    if (status != KEYM_OK) {
        return status;
    }

    status = keym_sp800_108_counter(parent->data, parent->length,
                                    label, label_len, context, context_len,
                                    derived->data, derived_len);
    if (status != KEYM_OK) {
        keym_key_store_release(derived_handle);
        return status;
    }

    return KEYM_OK;
}

keym_status_t keym_key_store_derive_hkdf(keym_key_handle_t parent_handle,
                                         keym_key_handle_t *derived_handle,
                                         const uint8_t *salt, uint32_t salt_len,
                                         const uint8_t *info, uint32_t info_len,
                                         uint32_t derived_len)
{
    keym_key_store_entry_t *parent;
    keym_key_store_entry_t *derived = NULL;
    keym_status_t status;

    if (derived_handle == NULL) {
        return KEYM_ERROR_INVALID_PARAM;
    }

    parent = keym_key_store_lookup(parent_handle);
    if (parent == NULL) {
        return KEYM_ERROR_KEY_NOT_FOUND;
    }
    if (*derived_handle == parent_handle) {
        return KEYM_ERROR_INVALID_PARAM;
    }

    status = keym_key_store_acquire(derived_handle, derived_len, &derived);
    if (status != KEYM_OK) {
        return status;
    }

    status = keym_hkdf_sha256(parent->data, parent->length,
                              salt, salt_len, info, info_len,
                              derived->data, derived_len);
    if (status != KEYM_OK) {
        keym_key_store_release(derived_handle);
        return status;
    }

    return KEYM_OK;
}

/* ============================================================================
 * 释放 / 复位
 * ============================================================================ */

void keym_key_store_release(keym_key_handle_t *handle)
{
    keym_key_store_entry_t *entry;

    if (handle == NULL) {
        return;
    }

    entry = keym_key_store_lookup(*handle);
    if (entry != NULL) {
        keym_key_store_wipe(entry->data, KEYM_MAX_KEY_MATERIAL_SIZE);
        entry->length = 0U;
        entry->in_use = false;
    }

    *handle = KEYM_KEY_HANDLE_INVALID;
}

void keym_key_store_reset(void)
{
    keym_key_store_wipe(&s_keym_key_storage[0], (uint32_t)sizeof(s_keym_key_storage));
}
