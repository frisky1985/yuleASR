/**
 * @file keym_key_store.h
 * @brief KeyM 密钥材料后端 (唯一持有明文的位置)
 * @version 1.0
 * @date 2026-12-24
 *
 * T1.3 密钥句柄化:
 * KeyM 核心 (keym_core.c) 只持有不透明句柄 keym_key_handle_t, 明文密钥材料
 * 仅存在于本后端的静态密钥池内。所有对外接口均以句柄为入口, 任何函数都
 * 不返回明文指针; 唯一能把明文取出的是 keym_key_store_copy_out(), 且仅
 * 在 KeyM 层通过 is_exportable 策略检查后才被调用。
 *
 * 生命周期:
 *   - import / generate    分配并填充一个密钥条目, 返回句柄
 *   - derive_*             在池内完成 KDF, 派生结果直接写入目标条目
 *   - release              零化条目并归还句柄 (句柄置为 KEYM_KEY_HANDLE_INVALID)
 *   - reset                零化整个密钥池 (KeyM 反初始化)
 */

#ifndef KEYM_KEY_STORE_H
#define KEYM_KEY_STORE_H

#include "keym_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 密钥条目生命周期
 * ============================================================================ */

/**
 * @brief 导入明文密钥材料到后端密钥池
 *
 * 材料被复制进后端; 调用方缓冲区由调用方自行零化。若 *handle 已指向有效
 * 条目, 则原地覆盖 (先零化); 否则分配新条目并回写句柄。
 *
 * @param handle     入参/出参句柄
 * @param key_material 明文密钥材料
 * @param length     材料长度 (1..KEYM_MAX_KEY_MATERIAL_SIZE)
 * @return KEYM_OK / KEYM_ERROR_INVALID_PARAM / KEYM_ERROR_NO_MEMORY
 */
keym_status_t keym_key_store_import(keym_key_handle_t *handle,
                                    const uint8_t *key_material, uint32_t length);

/**
 * @brief 在密钥池内生成密钥材料
 *
 * 后端确定性伪随机填充 (host 参考实现, 目标板由 HSM RNG 替换):
 * material[i] = (uint8_t)(i * 7U + slot_seed * 13U)。
 *
 * @param handle    入参/出参句柄
 * @param length    生成长度 (1..KEYM_MAX_KEY_MATERIAL_SIZE)
 * @param slot_seed 槽位种子 (保持既有生成语义)
 * @return KEYM_OK / KEYM_ERROR_INVALID_PARAM / KEYM_ERROR_NO_MEMORY
 */
keym_status_t keym_key_store_generate(keym_key_handle_t *handle,
                                      uint32_t length, uint8_t slot_seed);

/**
 * @brief 查询密钥材料长度 (仅元数据, 不暴露明文)
 * @param handle 句柄
 * @param length 输出长度
 * @return KEYM_OK / KEYM_ERROR_KEY_NOT_FOUND
 */
keym_status_t keym_key_store_length(keym_key_handle_t handle, uint32_t *length);

/**
 * @brief 计算密钥材料 CRC-32 (IEEE 802.3), 不暴露明文
 * @param handle 句柄
 * @param crc    输出校验值
 * @return KEYM_OK / KEYM_ERROR_KEY_NOT_FOUND
 */
keym_status_t keym_key_store_crc32(keym_key_handle_t handle, uint32_t *crc);

/**
 * @brief 把密钥材料复制到调用方缓冲区 (唯一明文出口)
 *
 * 仅供 KeyM 层在 is_exportable 策略通过后调用; 本函数不做权限判断。
 *
 * @param handle       句柄
 * @param key_material 输出缓冲区
 * @param length       入: 缓冲区容量 / 出: 实际长度
 * @return KEYM_OK / KEYM_ERROR_KEY_NOT_FOUND / KEYM_ERROR_INVALID_PARAM
 */
keym_status_t keym_key_store_copy_out(keym_key_handle_t handle,
                                      uint8_t *key_material, uint32_t *length);

/* ============================================================================
 * 池内密钥派生 (明文不离开后端)
 * ============================================================================ */

/**
 * @brief NIST SP 800-108 counter-mode 派生, 结果写入后端条目
 * @param parent_handle  父密钥句柄
 * @param derived_handle 入参/出参派生密钥句柄 (无效句柄则分配)
 * @param label          Label (可为 NULL, 此时 label_len 必须为 0)
 * @param label_len      Label 长度
 * @param context        Context (可为 NULL, 此时 context_len 必须为 0)
 * @param context_len    Context 长度
 * @param derived_len    派生长度 (1..KEYM_MAX_KEY_MATERIAL_SIZE)
 * @return KEYM_OK / 其他 keym_status_t 错误
 */
keym_status_t keym_key_store_derive_sp800_108(keym_key_handle_t parent_handle,
                                              keym_key_handle_t *derived_handle,
                                              const uint8_t *label, uint32_t label_len,
                                              const uint8_t *context, uint32_t context_len,
                                              uint32_t derived_len);

/**
 * @brief HKDF-SHA256 (RFC 5869) 派生, 结果写入后端条目
 * @param parent_handle  父密钥句柄
 * @param derived_handle 入参/出参派生密钥句柄 (无效句柄则分配)
 * @param salt           盐 (NULL 且 salt_len=0 时按 RFC 5869 缺省)
 * @param salt_len       盐长度
 * @param info           上下文信息
 * @param info_len       信息长度
 * @param derived_len    派生长度 (1..KEYM_MAX_KEY_MATERIAL_SIZE)
 * @return KEYM_OK / 其他 keym_status_t 错误
 */
keym_status_t keym_key_store_derive_hkdf(keym_key_handle_t parent_handle,
                                         keym_key_handle_t *derived_handle,
                                         const uint8_t *salt, uint32_t salt_len,
                                         const uint8_t *info, uint32_t info_len,
                                         uint32_t derived_len);

/* ============================================================================
 * 释放 / 复位
 * ============================================================================ */

/**
 * @brief 零化并释放句柄指向的条目, 句柄置为 KEYM_KEY_HANDLE_INVALID
 * @param handle 句柄指针 (可为 NULL / 指向无效句柄)
 */
void keym_key_store_release(keym_key_handle_t *handle);

/**
 * @brief 零化整个密钥池 (KeyM 反初始化)
 */
void keym_key_store_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* KEYM_KEY_STORE_H */
