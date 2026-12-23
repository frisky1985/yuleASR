/** @file Mqtt_CertMgr.c
 * @brief MQTT证书管理模块实现 - 基于mbedTLS X.509
 *
 * @copyright Copyright (c) 2024 YuleTech
 * @license MIT
 */
/* @req SWS_Mqtt_00001 @req SWS_Mqtt_00002 @req SWS_Mqtt_00005 */


/*============================================================================
 * 包含文件
 *===========================================================================*/
#include "Mqtt_CertMgr.h"
#include <string.h>
#include "Debug.h"

/* mbedTLS X.509解析 */
#include "mbedtls/x509_crt.h"
#include "mbedtls/x509.h"
#include "mbedtls/oid.h"
#include "mbedtls/asn1.h"

/* mbedTLS 3.x removed the MBEDTLS_OID_CMP macro; the OID macros are now
 * string literals (e.g. "\x55\x04\x03"), so compare against them directly. */
#define MQTT_OID_CMP(oidStr, oidBuf)     ( (sizeof(oidStr) - 1U) == (oidBuf)->len &&       memcmp(oidStr, (oidBuf)->p, (oidBuf)->len) == 0 )

/* Name aliases for mbedTLS 3.x */
#ifndef MBEDTLS_OID_AT_ORGANIZATION_NAME
#define MBEDTLS_OID_AT_ORGANIZATION_NAME    MBEDTLS_OID_AT_ORGANIZATION
#endif
#ifndef MBEDTLS_OID_AT_STATE_PROVINCE
#define MBEDTLS_OID_AT_STATE_PROVINCE       MBEDTLS_OID_AT_STATE
#endif

/*============================================================================
 * 内部宏定义
 *===========================================================================*/
#define CERTMGR_CERT_DATA_SIZE \
    ((size_t)((uint32_t)(MQTT_CERTMGR_MAX_CERTS) * (uint32_t)(MQTT_CERTMGR_MAX_CERT_SIZE)))
#define CERTMGR_MAX_SUBJECT_LEN     (256)

/*============================================================================
 * 全局变量
 *===========================================================================*/
static boolean CertMgr_Initialized = FALSE;
static Mqtt_CertMgrConfigType CertMgr_Config;
static Mqtt_CertEntryType CertMgr_Certs[MQTT_CERTMGR_MAX_CERTS];
static uint8 CertMgr_CertDataPool[CERTMGR_CERT_DATA_SIZE];
static uint32 CertMgr_CertDataUsed = 0;
static Mqtt_CertExpiryCallbackType CertMgr_ExpiryCallback = NULL_PTR;
static Mqtt_CertReloadCallbackType CertMgr_ReloadCallback = NULL_PTR;
static uint32 CertMgr_LastCheckTime = 0;

/*============================================================================
 * 内部函数声明
 *===========================================================================*/
static sint8 CertMgr_FindCertIndex(const char* alias);
static Mqtt_ReturnType CertMgr_ParseCertInfo(const uint8* data, uint32 dataLen, 
                                              Mqtt_CertEntryType* entry);
static uint32 CertMgr_GetCurrentTime(void);
static void CertMgr_ParseSubject(const mbedtls_x509_name* name, Mqtt_CertSubjectType* subject);
static void CertMgr_ParseExtensions(const mbedtls_x509_crt* crt, Mqtt_CertExtensionsType* ext);

/*============================================================================
 * 初始化和配置
 *===========================================================================*/

Mqtt_ReturnType Mqtt_CertMgr_Init(const Mqtt_CertMgrConfigType* config)
{
    uint8 i;
    
    if ((CertMgr_Initialized) != 0U) {
        return MQTT_OK;
    }
    
    /* 清零证书数组 */
    for (i = 0; i < MQTT_CERTMGR_MAX_CERTS; i++) {
        (void)memset(&CertMgr_Certs[i], 0, sizeof(Mqtt_CertEntryType));
        CertMgr_Certs[i].isLoaded = FALSE;
    }
    
    /* 清零证书数据池 */
    (void)memset(CertMgr_CertDataPool, 0, CERTMGR_CERT_DATA_SIZE);
    CertMgr_CertDataUsed = 0;
    
    /* 保存配置 */
    if (config != NULL_PTR) {
        (void)memcpy(&CertMgr_Config, config, sizeof(Mqtt_CertMgrConfigType));
    } else {
        /* 默认配置 */
        CertMgr_Config.autoReload = TRUE;
        CertMgr_Config.checkIntervalMs = 60000; /* 60秒 */
        CertMgr_Config.strictValidation = TRUE;
        CertMgr_Config.expiryWarningDays = 30;
    }
    
    CertMgr_LastCheckTime = CertMgr_GetCurrentTime();
    CertMgr_Initialized = TRUE;
    
    return MQTT_OK;
}

void Mqtt_CertMgr_DeInit(void)
{
    uint8 i;
    
    if (!CertMgr_Initialized) {
        return;
    }
    
    /* 清理所有证书 */
    for (i = 0; i < MQTT_CERTMGR_MAX_CERTS; i++) {
        if ((CertMgr_Certs[i].isLoaded) != 0U) {
            (void)Mqtt_CertMgr_RemoveCert(CertMgr_Certs[i].alias);
        }
    }
    
    CertMgr_ExpiryCallback = NULL_PTR;
    CertMgr_ReloadCallback = NULL_PTR;
    CertMgr_Initialized = FALSE;
}

/*============================================================================
 * 证书存储操作
 *===========================================================================*/

Mqtt_ReturnType Mqtt_CertMgr_AddCert(const Mqtt_CertEntryType* entry)
{
    sint8 idx;
    uint8* dest;
    
    if (!CertMgr_Initialized || (entry == NULL_PTR) ||
        (entry->data == NULL_PTR) || (entry->dataLen == 0U)) {
        return MQTT_E_NOT_OK;
    }
    
    /* 检查是否已存在 */
    idx = CertMgr_FindCertIndex(entry->alias);
    if (idx >= 0) {
        /* 更新已存在的证书：先移除旧条目再新增（内联，避免与 UpdateCert 互递归，MISRA 17.2） */
        (void)Mqtt_CertMgr_RemoveCert(entry->alias);
        /* fall through to add-new path below */
    }
    
    /* 查找空位置 */
    for (idx = 0; (unsigned int)((unsigned int)(idx)) < MQTT_CERTMGR_MAX_CERTS; idx++) {
        if (!CertMgr_Certs[idx].isLoaded) {
            break;
        }
    }
    
    if ((unsigned int)((unsigned int)(idx)) >= MQTT_CERTMGR_MAX_CERTS) {
        return MQTT_E_NOT_OK; /* 证书库已满 */
    }
    
    /* 检查数据池空间 (减法形式避免 used + dataLen 的 32 位回绕) */
    if (entry->dataLen > (CERTMGR_CERT_DATA_SIZE - CertMgr_CertDataUsed)) {
        return MQTT_E_NOT_OK; /* 存储空间不足 */
    }
    
    /* 复制证书数据 */
    dest = &CertMgr_CertDataPool[CertMgr_CertDataUsed];
    (void)memcpy(dest, entry->data, entry->dataLen);
    
    /* 填充证书条目 */
    (void)memcpy(&CertMgr_Certs[idx], entry, sizeof(Mqtt_CertEntryType));
    CertMgr_Certs[idx].data = dest;
    CertMgr_Certs[idx].isLoaded = TRUE;
    
    /* 更新数据池使用量 */
    CertMgr_CertDataUsed += entry->dataLen;
    
    /* 解析证书信息 */
    (void)CertMgr_ParseCertInfo(entry->data, entry->dataLen, &CertMgr_Certs[idx]);
    
    return MQTT_OK;
}

Mqtt_ReturnType Mqtt_CertMgr_RemoveCert(const char* alias)
{
    sint8 idx;
    
    if (!CertMgr_Initialized || (alias == NULL_PTR)) {
        return MQTT_E_NOT_OK;
    }
    
    idx = CertMgr_FindCertIndex(alias);
    if (idx < 0) {
        return MQTT_E_NOT_OK; /* 证书不存在 */
    }
    
    /* 清零证书数据(安全清除) */
    if ((CertMgr_Certs[idx].data != NULL_PTR) && (CertMgr_Certs[idx].dataLen > 0U) ) {
        (void)memset(CertMgr_Certs[idx].data, 0, CertMgr_Certs[idx].dataLen);
    }
    
    /* 清零证书条目 */
    (void)memset(&CertMgr_Certs[idx], 0, sizeof(Mqtt_CertEntryType));
    CertMgr_Certs[idx].isLoaded = FALSE;
    
    return MQTT_OK;
}

Mqtt_ReturnType Mqtt_CertMgr_GetCert(const char* alias, Mqtt_CertEntryType* entry)
{
    sint8 idx;
    
    if (!CertMgr_Initialized || (alias == NULL_PTR) || (entry == NULL_PTR)) {
        return MQTT_E_NOT_OK;
    }
    
    idx = CertMgr_FindCertIndex(alias);
    if (idx < 0) {
        return MQTT_E_NOT_OK;
    }
    
    (void)memcpy(entry, &CertMgr_Certs[idx], sizeof(Mqtt_CertEntryType));
    return MQTT_OK;
}

Mqtt_ReturnType Mqtt_CertMgr_UpdateCert(const char* alias, 
                                         const uint8* newData, 
                                         uint32 dataLen)
{
    Mqtt_ReturnType result;
    
    if (!CertMgr_Initialized || (alias == NULL_PTR) || (newData == NULL_PTR) || (dataLen == 0U) ) {
        return MQTT_E_NOT_OK;
    }
    
    /* 先删除旧证书 */
    result = Mqtt_CertMgr_RemoveCert(alias);
    if (result != MQTT_OK) {
        return result;
    }
    
    /* 创建新证书条目 */
    Mqtt_CertEntryType newEntry;
    (void)memset(&newEntry, 0, sizeof(Mqtt_CertEntryType));
    (void)strncpy(newEntry.alias, alias, sizeof(newEntry.alias) - 1U);
    newEntry.data = (uint8*)newData; /* 临时指针，AddCert会复制 */
    newEntry.dataLen = dataLen;
    newEntry.isLoaded = TRUE;
    
    result = Mqtt_CertMgr_AddCert(&newEntry);
    
    /* 触发重新加载回调 */
    if (CertMgr_ReloadCallback != NULL_PTR) {
        CertMgr_ReloadCallback(alias, result);
    }
    
    return result;
}

/*============================================================================
 * 证书加载功能
 *===========================================================================*/

Mqtt_ReturnType Mqtt_CertMgr_LoadCertForTls(const char* alias, 
                                             Mqtt_CertificateType* cert)
{
    sint8 idx;
    
    if (!CertMgr_Initialized || (alias == NULL_PTR) || (cert == NULL_PTR)) {
        return MQTT_E_NOT_OK;
    }
    
    idx = CertMgr_FindCertIndex(alias);
    if (idx < 0) {
        return MQTT_E_NOT_OK;
    }
    
    cert->data = CertMgr_Certs[idx].data;
    cert->length = CertMgr_Certs[idx].dataLen;
    cert->format = MQTT_CERT_FORMAT_PEM; /* 默认PEM */
    cert->cache = MQTT_CERT_CACHE_MEMORY;
    
    return MQTT_OK;
}

Mqtt_ReturnType Mqtt_CertMgr_LoadKeyForTls(const char* alias,
                                            const char* password,
                                            Mqtt_PrivateKeyType* key)
{
    sint8 idx;
    
    if (!CertMgr_Initialized || (alias == NULL_PTR) || (key == NULL_PTR)) {
        return MQTT_E_NOT_OK;
    }
    
    idx = CertMgr_FindCertIndex(alias);
    if (idx < 0) {
        return MQTT_E_NOT_OK;
    }
    
    key->data = CertMgr_Certs[idx].data;
    key->length = CertMgr_Certs[idx].dataLen;
    key->format = MQTT_CERT_FORMAT_PEM;
    key->type = MQTT_KEY_TYPE_ECC; /* mbedTLS配置使用ECC */
    key->password = password;
    
    return MQTT_OK;
}

Mqtt_ReturnType Mqtt_CertMgr_LoadTrustStore(const char* caAlias,
                                             Mqtt_TrustStoreType* trustStore)
{
    sint8 idx;
    
    if (!CertMgr_Initialized || (caAlias == NULL_PTR) || (trustStore == NULL_PTR)) {
        return MQTT_E_NOT_OK;
    }
    
    /* 支持通配符 */
    if (caAlias[0] == '*') {
        /* 加载所有CA证书 */
        uint8 i;
        for (i = 0; i < MQTT_CERTMGR_MAX_CERTS; i++) {
            if (CertMgr_Certs[i].isLoaded && 
                (CertMgr_Certs[i].type == MQTT_CERT_TYPE_CA_ROOT)) {
                trustStore->caCert = CertMgr_Certs[i].data;
                trustStore->caCertLength = CertMgr_Certs[i].dataLen;
                trustStore->caFormat = MQTT_CERT_FORMAT_PEM;
                trustStore->caPath = NULL_PTR;
                trustStore->useSystemStore = FALSE;
                return MQTT_OK;
            }
        }
        return MQTT_E_NOT_OK;
    }
    
    idx = CertMgr_FindCertIndex(caAlias);
    if (idx < 0) {
        return MQTT_E_NOT_OK;
    }
    
    trustStore->caCert = CertMgr_Certs[idx].data;
    trustStore->caCertLength = CertMgr_Certs[idx].dataLen;
    trustStore->caFormat = MQTT_CERT_FORMAT_PEM;
    trustStore->caPath = NULL_PTR;
    trustStore->useSystemStore = FALSE;
    
    return MQTT_OK;
}

/*============================================================================
 * 证书验证功能
 *===========================================================================*/

Mqtt_ReturnType Mqtt_CertMgr_ValidateCert(const char* alias,
                                           Mqtt_CertStatusType* status)
{
    sint8 idx;
    mbedtls_x509_crt crt;
    int ret;
    uint32_t flags;
    uint32 currentTime;
    
    if (!CertMgr_Initialized || (alias == NULL_PTR) || (status == NULL_PTR)) {
        return MQTT_E_NOT_OK;
    }
    
    idx = CertMgr_FindCertIndex(alias);
    if (idx < 0) {
        return MQTT_E_NOT_OK;
    }
    
    /* 初始化X.509证书 */
    mbedtls_x509_crt_init(&crt);
    
    /* 解析证书 */
    ret = mbedtls_x509_crt_parse(&crt, CertMgr_Certs[idx].data, 
                                  CertMgr_Certs[idx].dataLen + 1U);
    if (ret != 0 ) {
        mbedtls_x509_crt_free(&crt);
        *status = MQTT_CERT_STATUS_INVALID_FORMAT;
        return MQTT_OK;
    }
    
    currentTime = CertMgr_GetCurrentTime();
    
    /* 检查时间有效性 */
    if (currentTime < (uint32)crt.valid_from.year * 31536000U) {
        *status = MQTT_CERT_STATUS_NOT_YET_VALID;
        mbedtls_x509_crt_free(&crt);
        return MQTT_OK;
    }
    
    if (currentTime > (uint32)crt.valid_to.year * 31536000U) {
        *status = MQTT_CERT_STATUS_EXPIRED;
        mbedtls_x509_crt_free(&crt);
        return MQTT_OK;
    }
    
    /* 使用mbedTLS验证证书 */
    ret = mbedtls_x509_crt_verify(&crt, &crt, NULL_PTR, NULL_PTR, &flags, 
                                   NULL_PTR, NULL_PTR);
    if (ret != 0 ) {
        if (((uint32_t)flags & (uint32_t)MBEDTLS_X509_BADCERT_EXPIRED) != 0U) {
            *status = MQTT_CERT_STATUS_EXPIRED;
        } else if (((uint32_t)flags & (uint32_t)MBEDTLS_X509_BADCERT_REVOKED) != 0U) {
            *status = MQTT_CERT_STATUS_REVOKED;
        } else if (((uint32_t)flags & (uint32_t)MBEDTLS_X509_BADCERT_NOT_TRUSTED) != 0U) {
            *status = MQTT_CERT_STATUS_UNTRUSTED;
        } else {
            *status = MQTT_CERT_STATUS_SIGNATURE_FAILED;
        }
        mbedtls_x509_crt_free(&crt);
        return MQTT_OK;
    }
    
    *status = MQTT_CERT_STATUS_VALID;
    mbedtls_x509_crt_free(&crt);
    return MQTT_OK;
}

Mqtt_ReturnType Mqtt_CertMgr_ValidateCertChain(const char* certAlias,
                                                const char* caAlias,
                                                boolean* isValid)
{
    sint8 certIdx, caIdx;
    mbedtls_x509_crt cert;
    mbedtls_x509_crt caCert;
    int ret;
    uint32_t flags;
    
    if (!CertMgr_Initialized || (certAlias == NULL_PTR) || (isValid == NULL_PTR)) {
        return MQTT_E_NOT_OK;
    }
    
    *isValid = FALSE;
    
    /* 查找证书 */
    certIdx = CertMgr_FindCertIndex(certAlias);
    if (certIdx < 0) {
        return MQTT_E_NOT_OK;
    }
    
    /* 初始化X.509证书 */
    mbedtls_x509_crt_init(&cert);
    mbedtls_x509_crt_init(&caCert);
    
    /* 解析证书 */
    ret = mbedtls_x509_crt_parse(&cert, CertMgr_Certs[certIdx].data,
                                  CertMgr_Certs[certIdx].dataLen + 1U);
    if (ret != 0 ) {
        mbedtls_x509_crt_free(&cert);
        mbedtls_x509_crt_free(&caCert);
        return MQTT_OK;
    }
    
    /* 解析CA证书 */
    if (caAlias != NULL_PTR) {
        caIdx = CertMgr_FindCertIndex(caAlias);
        if (caIdx >= 0) {
            ret = mbedtls_x509_crt_parse(&caCert, CertMgr_Certs[caIdx].data,
                                          CertMgr_Certs[caIdx].dataLen + 1U);
            if (ret != 0 ) {
                mbedtls_x509_crt_free(&cert);
                mbedtls_x509_crt_free(&caCert);
                return MQTT_OK;
            }
        }
    }
    
    /* 验证证书链 */
    ret = mbedtls_x509_crt_verify(&cert, &caCert, NULL_PTR, NULL_PTR, &flags,
                                   NULL_PTR, NULL_PTR);
    
    *isValid = (ret == 0 );
    
    mbedtls_x509_crt_free(&cert);
    mbedtls_x509_crt_free(&caCert);
    
    return MQTT_OK;
}

Mqtt_ReturnType Mqtt_CertMgr_CheckExpiry(const char* alias,
                                          uint32 warningDays,
                                          boolean* isExpiringSoon)
{
    sint8 idx;
    uint32 currentTime;
    uint32 warningTime;
    mbedtls_x509_crt crt;
    int ret;
    
    if (!CertMgr_Initialized || (alias == NULL_PTR) || (isExpiringSoon == NULL_PTR)) {
        return MQTT_E_NOT_OK;
    }
    
    *isExpiringSoon = FALSE;
    
    idx = CertMgr_FindCertIndex(alias);
    if (idx < 0) {
        return MQTT_E_NOT_OK;
    }
    
    /* 初始化并解析证书 */
    mbedtls_x509_crt_init(&crt);
    ret = mbedtls_x509_crt_parse(&crt, CertMgr_Certs[idx].data,
                                  CertMgr_Certs[idx].dataLen + 1U);
    if (ret != 0 ) {
        mbedtls_x509_crt_free(&crt);
        return MQTT_E_NOT_OK;
    }
    
    currentTime = CertMgr_GetCurrentTime();
    warningTime = currentTime + (warningDays * 86400U);
    
    /* 简化: 使用年份估计 */
    uint32 expireTime = (uint32)crt.valid_to.year * 31536000U;
    
    if (expireTime < warningTime) {
        *isExpiringSoon = TRUE;
    }
    
    mbedtls_x509_crt_free(&crt);
    return MQTT_OK;
}

/*============================================================================
 * 证书列表操作
 *===========================================================================*/

uint8 Mqtt_CertMgr_GetCertCount(void)
{
    uint8 count = 0;
    uint8 i;
    
    if (!CertMgr_Initialized) {
        return 0;
    }
    
    for (i = 0; i < MQTT_CERTMGR_MAX_CERTS; i++) {
        if ((CertMgr_Certs[i].isLoaded) != 0U) {
            count++;
        }
    }
    
    return count;
}

Mqtt_ReturnType Mqtt_CertMgr_GetCertAliasByIndex(uint8 index,
                                                  char* alias,
                                                  uint32 aliasSize)
{
    uint8 i;
    uint8 count = 0;
    
    if (!CertMgr_Initialized || (alias == NULL_PTR) || (aliasSize == 0U) ) {
        return MQTT_E_NOT_OK;
    }
    
    for (i = 0; i < MQTT_CERTMGR_MAX_CERTS; i++) {
        if ((CertMgr_Certs[i].isLoaded) != 0U) {
            if (count == index) {
                (void)strncpy(alias, CertMgr_Certs[i].alias, aliasSize - 1U);
                alias[aliasSize - 1U] = '\0';
                return MQTT_OK;
            }
            count++;
        }
    }
    
    return MQTT_E_NOT_OK;
}

Mqtt_ReturnType Mqtt_CertMgr_FindCertByType(Mqtt_CertType type,
                                             char* alias,
                                             uint32 aliasSize)
{
    uint8 i;
    
    if (!CertMgr_Initialized || (alias == NULL_PTR) || (aliasSize == 0U) ) {
        return MQTT_E_NOT_OK;
    }
    
    for (i = 0; i < MQTT_CERTMGR_MAX_CERTS; i++) {
        if (CertMgr_Certs[i].isLoaded && (CertMgr_Certs[i].type == type)) {
            (void)strncpy(alias, CertMgr_Certs[i].alias, aliasSize - 1U);
            alias[aliasSize - 1U] = '\0';
            return MQTT_OK;
        }
    }
    
    return MQTT_E_NOT_OK;
}

/*============================================================================
 * 自动管理功能
 *===========================================================================*/

void Mqtt_CertMgr_SetExpiryCallback(Mqtt_CertExpiryCallbackType callback)
{
    CertMgr_ExpiryCallback = callback;
}

void Mqtt_CertMgr_SetReloadCallback(Mqtt_CertReloadCallbackType callback)
{
    CertMgr_ReloadCallback = callback;
}

void Mqtt_CertMgr_MainFunction(void)
{
    uint32 currentTime;
    uint8 i;
    
    if (!CertMgr_Initialized) {
        return;
    }
    
    currentTime = CertMgr_GetCurrentTime();
    
    /* 检查是否到了检查间隔 */
    if ((currentTime - CertMgr_LastCheckTime) < (CertMgr_Config.checkIntervalMs / 1000U)) {
        return;
    }
    
    CertMgr_LastCheckTime = currentTime;
    
    /* 检查所有证书的过期时间 */
    for (i = 0; i < MQTT_CERTMGR_MAX_CERTS; i++) {
        if (!CertMgr_Certs[i].isLoaded) {
            continue;
        }
        
        boolean isExpiring;
        Mqtt_ReturnType result;
        
        result = Mqtt_CertMgr_CheckExpiry(CertMgr_Certs[i].alias,
                                          CertMgr_Config.expiryWarningDays,
                                          &isExpiring);
        
        if ((result == MQTT_OK) && isExpiring && (CertMgr_ExpiryCallback != NULL_PTR)) {
            CertMgr_ExpiryCallback(CertMgr_Certs[i].alias, 
                                    CertMgr_Config.expiryWarningDays);
        }
    }
}

/*============================================================================
 * 证书导入导出
 *===========================================================================*/

Mqtt_ReturnType Mqtt_CertMgr_ImportFromPem(const char* pemData,
                                            const char* alias,
                                            Mqtt_CertType type)
{
    Mqtt_CertEntryType entry;
    
    if (!CertMgr_Initialized || (pemData == NULL_PTR) || (alias == NULL_PTR)) {
        return MQTT_E_NOT_OK;
    }
    
    (void)memset(&entry, 0, sizeof(Mqtt_CertEntryType));
    (void)strncpy(entry.alias, alias, sizeof(entry.alias) - 1U);
    entry.type = type;
    entry.data = (uint8*)pemData;
    entry.dataLen = (uint32)(strlen(pemData));
    entry.storage = MQTT_CERT_STORAGE_RAM;
    
    return Mqtt_CertMgr_AddCert(&entry);
}

Mqtt_ReturnType Mqtt_CertMgr_ExportToPem(const char* alias,
                                          char* pemBuffer,
                                          uint32 bufferSize,
                                          uint32* writtenSize)
{
    sint8 idx;
    
    if (!CertMgr_Initialized || (alias == NULL_PTR) || (pemBuffer == NULL_PTR) || 
        (bufferSize == 0U) || (writtenSize == NULL_PTR)) {
        return MQTT_E_NOT_OK;
    }
    
    *writtenSize = 0;
    
    idx = CertMgr_FindCertIndex(alias);
    if (idx < 0) {
        return MQTT_E_NOT_OK;
    }
    
    if (CertMgr_Certs[idx].dataLen >= bufferSize) {
        return MQTT_E_NOT_OK; /* 缓冲区不足 */
    }
    
    (void)memcpy(pemBuffer, CertMgr_Certs[idx].data, CertMgr_Certs[idx].dataLen);
    pemBuffer[CertMgr_Certs[idx].dataLen] = '\0';
    *writtenSize = CertMgr_Certs[idx].dataLen;
    
    return MQTT_OK;
}

/*============================================================================
 * 内部函数实现
 *===========================================================================*/

static sint8 CertMgr_FindCertIndex(const char* alias)
{
    uint8 i;
    
    if (alias == NULL_PTR) {
        return -1;
    }
    
    for (i = 0; i < MQTT_CERTMGR_MAX_CERTS; i++) {
        if (CertMgr_Certs[i].isLoaded &&
            strcmp(CertMgr_Certs[i].alias, alias) == 0 ) {
            return (sint8)i;
        }
    }
    
    return -1;
}

static Mqtt_ReturnType CertMgr_ParseCertInfo(const uint8* data, 
                                              uint32 dataLen,
                                              Mqtt_CertEntryType* entry)
{
    mbedtls_x509_crt crt;
    int ret;
    
    if ((data == NULL_PTR) || (dataLen == 0U) || (entry == NULL_PTR)) {
        return MQTT_E_NOT_OK;
    }
    
    /* 初始化X.509证书 */
    mbedtls_x509_crt_init(&crt);
    
    /* 解析证书 */
    ret = mbedtls_x509_crt_parse(&crt, data, dataLen + 1U);
    if (ret != 0 ) {
        /* 解析失败，使用默认值 */
        mbedtls_x509_crt_free(&crt);
        
        entry->extensions.notBefore = CertMgr_GetCurrentTime();
        entry->extensions.notAfter = entry->extensions.notBefore + 31536000U;
        entry->extensions.isCA = FALSE;
        (void)strncpy(entry->subject.commonName, "Unknown", 
                sizeof(entry->subject.commonName) - 1U);
        (void)strncpy(entry->issuer.commonName, "Unknown",
                sizeof(entry->issuer.commonName) - 1U);
        return MQTT_OK;
    }
    
    /* 提取主题信息 */
    CertMgr_ParseSubject(&crt.subject, &entry->subject);
    CertMgr_ParseSubject(&crt.issuer, &entry->issuer);
    
    /* 提取扩展信息 */
    entry->extensions.notBefore = (uint32)crt.valid_from.year * 31536000U;
    entry->extensions.notAfter = (uint32)crt.valid_to.year * 31536000U;
    entry->extensions.isCA = (boolean)(crt.ca_istrue);
    entry->extensions.serialNumber = crt.serial.p ? *crt.serial.p : 0;
    
    /* 提取Key Usage */
    entry->extensions.keyUsage = (uint8)crt.key_usage;
    
    mbedtls_x509_crt_free(&crt);
    return MQTT_OK;
}

static uint32 CertMgr_GetCurrentTime(void)
{
    /* 使用mbedTLS平台时间或固定值 */
    return 1700000000U;  /* ~2023-11-14 */
}

static void CertMgr_ParseSubject(const mbedtls_x509_name* name, 
                                  Mqtt_CertSubjectType* subject)
{
    const mbedtls_x509_name* cur;
    char buf[CERTMGR_MAX_SUBJECT_LEN];
    
    if ((name == NULL_PTR) || (subject == NULL_PTR)) {
        return;
    }
    
    /* 初始化为默认值 */
    (void)strncpy(subject->commonName, "Unknown", sizeof(subject->commonName) - 1U);
    subject->organization[0] = '\0';
    subject->organizationalUnit[0] = '\0';
    subject->country[0] = '\0';
    subject->state[0] = '\0';
    subject->locality[0] = '\0';
    subject->email[0] = '\0';
    
    /* 遍历X.509名称属性 */
    for (cur = name; cur != NULL_PTR; cur = cur->next) {
        if ((cur->oid.p == NULL_PTR) || (cur->val.p == NULL_PTR)) {
            continue;
        }
        
        /* 获取属性值 */
        size_t len = cur->val.len;
        if (len >= sizeof(buf)) {
            len = sizeof(buf) - 1U;
        }
        (void)memcpy(buf, cur->val.p, len);
        buf[len] = '\0';
        
        /* 根据OID识别属性类型 */
        if ((uint32_t)(MQTT_OID_CMP(MBEDTLS_OID_AT_CN, &cur->oid)) == 0U ) {
            (void)strncpy(subject->commonName, buf, sizeof(subject->commonName) - 1U);
        } else if ((uint32_t)(MQTT_OID_CMP(MBEDTLS_OID_AT_ORGANIZATION_NAME, &cur->oid)) == 0U ) {
            (void)strncpy(subject->organization, buf, sizeof(subject->organization) - 1U);
        } else if ((uint32_t)(MQTT_OID_CMP(MBEDTLS_OID_AT_ORG_UNIT, &cur->oid)) == 0U ) {
            (void)strncpy(subject->organizationalUnit, buf, sizeof(subject->organizationalUnit) - 1U);
        } else if ((uint32_t)(MQTT_OID_CMP(MBEDTLS_OID_AT_COUNTRY, &cur->oid)) == 0U ) {
            (void)strncpy(subject->country, buf, sizeof(subject->country) - 1U);
        } else if ((uint32_t)(MQTT_OID_CMP(MBEDTLS_OID_AT_STATE_PROVINCE, &cur->oid)) == 0U ) {
            (void)strncpy(subject->state, buf, sizeof(subject->state) - 1U);
        } else if ((uint32_t)(MQTT_OID_CMP(MBEDTLS_OID_AT_LOCALITY, &cur->oid)) == 0U ) {
            (void)strncpy(subject->locality, buf, sizeof(subject->locality) - 1U);
        } else if ((uint32_t)(MQTT_OID_CMP(MBEDTLS_OID_PKCS9_EMAIL, &cur->oid)) == 0U ) {
            (void)strncpy(subject->email, buf, sizeof(subject->email) - 1U);
        }
    }
}

static void CertMgr_ParseExtensions(const mbedtls_x509_crt* crt,
                                     Mqtt_CertExtensionsType* ext)
{
    if ((crt == NULL_PTR) || (ext == NULL_PTR)) {
        return;
    }
    
    /* 提取扩展信息 */
    ext->isCA = (boolean)(crt->ca_istrue);
    ext->keyUsage = (uint8)crt->key_usage;
    ext->extKeyUsage = 0; /* mbedTLS 2.28中简化处理 */
    
    /* 提取序列号 */
    if ((crt->serial.p != NULL_PTR) && (crt->serial.len > 0U) ) {
        ext->serialNumber = 0;
        for (size_t i = 0U; (i < crt->serial.len) && (i < 4U); i++) {
            ext->serialNumber = (ext->serialNumber << 8) | crt->serial.p[i];
        }
    }
}
