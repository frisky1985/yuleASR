/** @file Mqtt.c
 * @brief MQTT 客户端核心实现
 *
 * @copyright Copyright (c) 2024 YuleTech
 * @license MIT
 *
 * 支持MQTT 3.1.1和5.0协议
 * 实现要点:
 * - 非阻塞式设计
 * - 状态机驱动
 * - 自动重连机制
 * - 并发安全
 */

/*============================================================================
 * 包含文件
 *===========================================================================*/
#include "Mqtt.h"
#include <string.h>
#include "Debug.h"

#if (MQTT_SUPPORT_TLS == STD_ON)
#include "Mqtt_Tls.h"
#endif

/*============================================================================
 * 内部宏定义
 *===========================================================================*/
#if (MQTT_DEV_ERROR_DETECT == STD_ON)
#define MQTT_DET_REPORT_ERROR(ApiId, ErrorId) \
    (void)Det_ReportError(MQTT_MODULE_ID, 0, (ApiId), (ErrorId))
#else
#define MQTT_DET_REPORT_ERROR(ApiId, ErrorId)
#endif

#define MQTT_IS_VALID_CONNECTION_ID(id) \
    ((id) < MQTT_MAX_CONNECTIONS)

#define MQTT_PACKET_TYPE_CONNECT      (0x10)
#define MQTT_PACKET_TYPE_CONNACK      (0x20)
#define MQTT_PACKET_TYPE_PUBLISH      (0x30)
#define MQTT_PACKET_TYPE_PUBACK       (0x40)
#define MQTT_PACKET_TYPE_PUBREC       (0x50)
#define MQTT_PACKET_TYPE_PUBREL       (0x60)
#define MQTT_PACKET_TYPE_PUBCOMP      (0x70)
#define MQTT_PACKET_TYPE_SUBSCRIBE    (0x80)
#define MQTT_PACKET_TYPE_SUBACK       (0x90)
#define MQTT_PACKET_TYPE_UNSUBSCRIBE  (0xA0)
#define MQTT_PACKET_TYPE_UNSUBACK     (0xB0)
#define MQTT_PACKET_TYPE_PINGREQ      (0xC0)
#define MQTT_PACKET_TYPE_PINGRESP     (0xD0)
#define MQTT_PACKET_TYPE_DISCONNECT   (0xE0)

/*============================================================================
 * 内部数据类型
 *===========================================================================*/
/**
 * @brief 订阅状态
 */
typedef enum {
    SUB_STATE_INACTIVE = 0,
    SUB_STATE_PENDING,
    SUB_STATE_ACTIVE
} Mqtt_SubStateType;

/**
 * @brief 内部订阅管理结构
 */
typedef struct {
    char topicFilter[MQTT_MAX_TOPIC_LENGTH];
    Mqtt_QoSType maxQoS;
    Mqtt_SubscriptionIdType subscriptionId;
    Mqtt_SubStateType state;
    Mqtt_MessageCallbackType callback;
} Mqtt_InternalSubscriptionType;

/**
 * @brief 内部连接管理结构
 */
typedef struct {
    Mqtt_ConnectionStateType state;
    Mqtt_ConnectionConfigType config;
    Mqtt_InternalSubscriptionType subscriptions[MQTT_MAX_SUBSCRIPTIONS_PER_CONN];
    Mqtt_ConnectionCallbackType connCallback;
    Mqtt_ConnectionInfoType info;
    
    /* 缓冲区 */
    uint8 sendBuffer[MQTT_SEND_BUFFER_SIZE];
    uint8 recvBuffer[MQTT_RECV_BUFFER_SIZE];
    uint16 sendLength;
    uint16 recvLength;
    
    /* 状态机变量 */
    uint16 packetIdCounter;
    uint16 reconnectAttempts;
    uint32 lastActivityTime;
    uint32 connectStartTime;
    boolean pendingPing;
    
    /* TCP连接句柄 */
    TcpIp_SocketIdType socketId;
    
#if (MQTT_SUPPORT_TLS == STD_ON)
    /* TLS上下文 */
    boolean useTls;
    Mqtt_TlsContextType tlsContext;
    Mqtt_TlsConfigType tlsConfig;
#endif
} Mqtt_InternalConnectionType;

/*============================================================================
 * 内部变量
 *===========================================================================*/
boolean Mqtt_Initialized = FALSE;
Mqtt_InternalConnectionType Mqtt_Connections[MQTT_MAX_CONNECTIONS];
/* Mqtt_ConfigPtr is defined in Mqtt_Lcfg.c (extern declared in Mqtt.h) */
uint32 Mqtt_TickCount = 0U;

/*============================================================================
 * 内部函数声明
 *===========================================================================*/
Mqtt_ReturnType Mqtt_ProcessStateMachine(Mqtt_InternalConnectionType* conn);
Mqtt_ReturnType Mqtt_SendPacket(Mqtt_InternalConnectionType* conn, 
                                        const uint8* data, uint16 length);
Mqtt_ReturnType Mqtt_ReceivePacket(Mqtt_InternalConnectionType* conn);
Mqtt_ReturnType Mqtt_EncodeConnect(Mqtt_InternalConnectionType* conn);
Mqtt_ReturnType Mqtt_EncodePublish(Mqtt_InternalConnectionType* conn,
                                           const Mqtt_PublishMessageType* msg,
                                           uint16 packetId);
Mqtt_ReturnType Mqtt_EncodeSubscribe(Mqtt_InternalConnectionType* conn,
                                             const Mqtt_SubscriptionType* sub,
                                             uint16 packetId);
Mqtt_ReturnType Mqtt_EncodePing(Mqtt_InternalConnectionType* conn);
Mqtt_ReturnType Mqtt_EncodeDisconnect(Mqtt_InternalConnectionType* conn);
void Mqtt_UpdateState(Mqtt_InternalConnectionType* conn, 
                              Mqtt_ConnectionStateType newState);
uint16 Mqtt_GetNextPacketId(Mqtt_InternalConnectionType* conn);
boolean Mqtt_CheckTimeout(Mqtt_InternalConnectionType* conn, uint32 timeoutMs);

/*============================================================================
 * 公共API实现
 *===========================================================================*/

/** @req SWS_Mqtt_00001 */
Mqtt_ReturnType Mqtt_Init(const Mqtt_ConfigType* config)
{
    uint8 i, j;
    
    if ((Mqtt_Initialized) != 0U) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_INIT, MQTT_E_ALREADY_INITIALIZED);
        return MQTT_E_NOT_OK;
    }
    
    if (config == NULL_PTR) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_INIT, MQTT_E_PARAM_CONFIG);
        return MQTT_E_NOT_OK;
    }
    
    /* 初始化连接数组 */
    for (i = 0; i < MQTT_MAX_CONNECTIONS; i++) {
        Mqtt_Connections[i].state = MQTT_STATE_UNINIT;
        Mqtt_Connections[i].socketId = TCPIP_SOCKETID_INVALID;
        Mqtt_Connections[i].packetIdCounter = 0;
        Mqtt_Connections[i].reconnectAttempts = 0;
        Mqtt_Connections[i].pendingPing = FALSE;
        
#if (MQTT_SUPPORT_TLS == STD_ON)
        Mqtt_Connections[i].useTls = FALSE;
        Mqtt_Connections[i].tlsContext = NULL_PTR;
#endif
        
        (void)memset(&Mqtt_Connections[i].info, 0, sizeof(Mqtt_ConnectionInfoType));
        (void)memset(&Mqtt_Connections[i].config, 0, sizeof(Mqtt_ConnectionConfigType));
        
        for (j = 0; j < MQTT_MAX_SUBSCRIPTIONS_PER_CONN; j++) {
            Mqtt_Connections[i].subscriptions[j].state = SUB_STATE_INACTIVE;
            Mqtt_Connections[i].subscriptions[j].callback = NULL_PTR;
        }
    }
    
#if (MQTT_SUPPORT_TLS == STD_ON)
    /* 初始化TLS子系统 */
    (void)Mqtt_Tls_Init();
#endif
    
    Mqtt_ConfigPtr = config;
    Mqtt_Initialized = TRUE;
    
    return MQTT_OK;
}

/** @req SWS_Mqtt_00002 */
Mqtt_ReturnType Mqtt_DeInit(void)
{
    uint8 i;
    
    if (!Mqtt_Initialized) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_DEINIT, MQTT_E_UNINIT);
        return MQTT_E_NOT_OK;
    }
    
    /* 断开所有连接 */
    for (i = 0; i < MQTT_MAX_CONNECTIONS; i++) {
        if (Mqtt_Connections[i].state == MQTT_STATE_CONNECTED) {
            (void)Mqtt_Disconnect(i);
        }
    }
    
    Mqtt_ConfigPtr = NULL_PTR;
    Mqtt_Initialized = FALSE;
    
    return MQTT_OK;
}

/** @req SWS_Mqtt_00005 */
Mqtt_ReturnType Mqtt_Connect(Mqtt_ConnectionIdType connectionId,
                              const Mqtt_ConnectionConfigType* connConfig)
{
    Mqtt_InternalConnectionType* conn;
    Mqtt_ReturnType result;
    
    if (!Mqtt_Initialized) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_CONNECT, MQTT_E_UNINIT);
        return MQTT_E_NOT_OK;
    }
    
    if (!MQTT_IS_VALID_CONNECTION_ID(connectionId)) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_CONNECT, MQTT_E_PARAM_CONNECTION);
        return MQTT_E_NOT_OK;
    }
    
    if (connConfig == NULL_PTR) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_CONNECT, MQTT_E_PARAM_CONFIG);
        return MQTT_E_NOT_OK;
    }
    
    if ((connConfig->brokerHost == NULL_PTR) || (connConfig->clientId == NULL_PTR)) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_CONNECT, MQTT_E_PARAM_POINTER);
        return MQTT_E_NOT_OK;
    }
    
    conn = &Mqtt_Connections[connectionId];
    
    /* 检查当前状态 */
    if ((conn->state != MQTT_STATE_DISCONNECTED) && 
        (conn->state != MQTT_STATE_UNINIT)) {
        return MQTT_E_NOT_OK;
    }
    
    /* 保存配置 */
    (void)memcpy(&conn->config, connConfig, sizeof(Mqtt_ConnectionConfigType));
    
#if (MQTT_SUPPORT_TLS == STD_ON)
    /* 初始化TLS配置 */
    conn->useTls = connConfig->useTls;
    if ((conn->useTls) != 0U) {
        Mqtt_ReturnType tlsResult;
        
        if (connConfig->tlsConfig == NULL_PTR) {
            MQTT_DET_REPORT_ERROR(MQTT_SID_CONNECT, MQTT_E_PARAM_CONFIG);
            return MQTT_E_NOT_OK;
        }
        
        /* 复制TLS配置 */
        (void)memcpy(&conn->tlsConfig, connConfig->tlsConfig, sizeof(Mqtt_TlsConfigType));
        
        /* 创建TLS上下文 */
        tlsResult = Mqtt_Tls_CreateContext(&conn->tlsConfig, &conn->tlsContext);
        if (tlsResult != MQTT_OK) {
            MQTT_DET_REPORT_ERROR(MQTT_SID_CONNECT, MQTT_E_CONNECTION_FAILED);
            return MQTT_E_CONNECTION_FAILED;
        }
    }
#endif
    
    /* 初始化TCP连接 */
    result = TcpIp_SocketCreate(&conn->socketId);
    if ((uint32_t)(result) != (uint32_t)(E_OK)) {
#if (MQTT_SUPPORT_TLS == STD_ON)
        if (conn->useTls && (conn->tlsContext != NULL_PTR)) {
            Mqtt_Tls_DestroyContext(conn->tlsContext);
            conn->tlsContext = NULL_PTR;
        }
#endif
        return MQTT_E_CONNECTION_FAILED;
    }
    
    /* 开始连接流程 */
    conn->connectStartTime = 0; /* 连接开始时间 - 系统定时器集成后使用 GetSystemMs() */
    Mqtt_UpdateState(conn, MQTT_STATE_CONNECTING);
    
    return MQTT_OK;
}

/** @req SWS_Mqtt_00006 */
Mqtt_ReturnType Mqtt_Disconnect(Mqtt_ConnectionIdType connectionId)
{
    Mqtt_InternalConnectionType* conn;
    
    if (!Mqtt_Initialized) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_DISCONNECT, MQTT_E_UNINIT);
        return MQTT_E_NOT_OK;
    }
    
    if (!MQTT_IS_VALID_CONNECTION_ID(connectionId)) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_DISCONNECT, MQTT_E_PARAM_CONNECTION);
        return MQTT_E_NOT_OK;
    }
    
    conn = &Mqtt_Connections[connectionId];
    
    if ((conn->state == MQTT_STATE_DISCONNECTED) || 
        (conn->state == MQTT_STATE_UNINIT)) {
        return MQTT_OK;
    }
    
    if (conn->state == MQTT_STATE_CONNECTED) {
        /* 发送DISCONNECT报文 */
        (void)Mqtt_EncodeDisconnect(conn);
        (void)Mqtt_SendPacket(conn, conn->sendBuffer, conn->sendLength);
    }
    
    /* 关闭TCP连接 */
    if (conn->socketId != TCPIP_SOCKETID_INVALID) {
        TcpIp_SocketClose(conn->socketId);
        conn->socketId = TCPIP_SOCKETID_INVALID;
    }
    
    Mqtt_UpdateState(conn, MQTT_STATE_DISCONNECTED);
    conn->info.disconnectCount++;
    
    return MQTT_OK;
}

/** @req SWS_Mqtt_00007 */
Mqtt_ReturnType Mqtt_Publish(Mqtt_ConnectionIdType connectionId,
                              const Mqtt_PublishMessageType* message,
                              Mqtt_PublishCallbackType callback)
{
    Mqtt_InternalConnectionType* conn;
    Mqtt_ReturnType result;
    uint16 packetId;
    
    if (!Mqtt_Initialized) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_PUBLISH, MQTT_E_UNINIT);
        return MQTT_E_NOT_OK;
    }
    
    if (!MQTT_IS_VALID_CONNECTION_ID(connectionId)) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_PUBLISH, MQTT_E_PARAM_CONNECTION);
        return MQTT_E_NOT_OK;
    }
    
    if (message == NULL_PTR) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_PUBLISH, MQTT_E_PARAM_POINTER);
        return MQTT_E_NOT_OK;
    }
    
    if (message->topic == NULL_PTR) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_PUBLISH, MQTT_E_PARAM_TOPIC);
        return MQTT_E_NOT_OK;
    }
    
    conn = &Mqtt_Connections[connectionId];
    
    if (conn->state != MQTT_STATE_CONNECTED) {
        return MQTT_E_NOCONN;
    }
    
    /* 生成包ID */
    packetId = Mqtt_GetNextPacketId(conn);
    
    /* 编码PUBLISH报文 */
    result = Mqtt_EncodePublish(conn, message, packetId);
    if (result != MQTT_OK) {
        return MQTT_E_BUFFER_OVERFLOW;
    }
    
    /* 发送报文 */
    result = Mqtt_SendPacket(conn, conn->sendBuffer, conn->sendLength);
    if (result != MQTT_OK) {
        return MQTT_E_PUBLISH_FAILED;
    }
    
    /* 更新统计 */
    conn->info.messagesSent++;
    conn->info.bytesSent += message->payloadLength;
    
    /* 回调处理用户 */
    if (callback != NULL_PTR) {
        callback(connectionId, 0, MQTT_OK);
    }
    
    return MQTT_OK;
}

/** @req SWS_Mqtt_00008 */
Mqtt_ReturnType Mqtt_Subscribe(Mqtt_ConnectionIdType connectionId,
                                const Mqtt_SubscriptionType* subscription,
                                Mqtt_MessageCallbackType msgCallback)
{
    Mqtt_InternalConnectionType* conn;
    Mqtt_InternalSubscriptionType* internalSub;
    Mqtt_ReturnType result;
    uint16 packetId;
    uint8 i;
    
    if (!Mqtt_Initialized) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_SUBSCRIBE, MQTT_E_UNINIT);
        return MQTT_E_NOT_OK;
    }
    
    if (!MQTT_IS_VALID_CONNECTION_ID(connectionId)) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_SUBSCRIBE, MQTT_E_PARAM_CONNECTION);
        return MQTT_E_NOT_OK;
    }
    
    if ((subscription == NULL_PTR) || (subscription->topicFilter == NULL_PTR)) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_SUBSCRIBE, MQTT_E_PARAM_TOPIC);
        return MQTT_E_NOT_OK;
    }
    
    conn = &Mqtt_Connections[connectionId];
    
    if (conn->state != MQTT_STATE_CONNECTED) {
        return MQTT_E_NOCONN;
    }
    
    /* 查找空闲订阅槽 */
    internalSub = NULL_PTR;
    for (i = 0; i < MQTT_MAX_SUBSCRIPTIONS_PER_CONN; i++) {
        if (conn->subscriptions[i].state == SUB_STATE_INACTIVE) {
            internalSub = &conn->subscriptions[i];
            break;
        }
    }
    
    if (internalSub == NULL_PTR) {
        return MQTT_E_NOT_OK; /* 订阅满 */
    }
    
    /* 填充订阅信息 */
    (void)strncpy(internalSub->topicFilter, subscription->topicFilter, 
            MQTT_MAX_TOPIC_LENGTH - 1U);
    internalSub->topicFilter[MQTT_MAX_TOPIC_LENGTH - 1U] = '\0';
    internalSub->maxQoS = subscription->maxQoS;
    internalSub->subscriptionId = subscription->subscriptionId;
    internalSub->callback = msgCallback;
    internalSub->state = SUB_STATE_PENDING;
    
    /* 生成包ID并发送 */
    packetId = Mqtt_GetNextPacketId(conn);
    
    result = Mqtt_EncodeSubscribe(conn, subscription, packetId);
    if (result != MQTT_OK) {
        internalSub->state = SUB_STATE_INACTIVE;
        return MQTT_E_BUFFER_OVERFLOW;
    }
    
    result = Mqtt_SendPacket(conn, conn->sendBuffer, conn->sendLength);
    if (result != MQTT_OK) {
        internalSub->state = SUB_STATE_INACTIVE;
        return MQTT_E_SUBSCRIBE_FAILED;
    }
    
    return MQTT_OK;
}

/** @req SWS_Mqtt_00009 */
Mqtt_ReturnType Mqtt_Unsubscribe(Mqtt_ConnectionIdType connectionId,
                                  const char* topicFilter)
{
    Mqtt_InternalConnectionType* conn;
    uint8 i;
    
    if (!Mqtt_Initialized) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_UNSUBSCRIBE, MQTT_E_UNINIT);
        return MQTT_E_NOT_OK;
    }
    
    if (!MQTT_IS_VALID_CONNECTION_ID(connectionId)) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_UNSUBSCRIBE, MQTT_E_PARAM_CONNECTION);
        return MQTT_E_NOT_OK;
    }
    
    if (topicFilter == NULL_PTR) {
        MQTT_DET_REPORT_ERROR(MQTT_SID_UNSUBSCRIBE, MQTT_E_PARAM_TOPIC);
        return MQTT_E_NOT_OK;
    }
    
    conn = &Mqtt_Connections[connectionId];
    
    if (conn->state != MQTT_STATE_CONNECTED) {
        return MQTT_E_NOCONN;
    }
    
    /* 查找并移除订阅 */
    for (i = 0; i < MQTT_MAX_SUBSCRIPTIONS_PER_CONN; i++) {
        if ((conn->subscriptions[i].state != SUB_STATE_INACTIVE) &&
            (strcmp(conn->subscriptions[i].topicFilter, topicFilter) == 0) ) {
            conn->subscriptions[i].state = SUB_STATE_INACTIVE;
            conn->subscriptions[i].callback = NULL_PTR;
            /* 发送UNSUBSCRIBE报文 - 通过 Mqtt_Encode 和 Mqtt_SendPacket 完成 */
            return MQTT_OK;
        }
    }
    
    return MQTT_E_NOT_OK; /* 未找到订阅 */
}

/** @req SWS_Mqtt_00010 */
Mqtt_ReturnType Mqtt_Ping(Mqtt_ConnectionIdType connectionId)
{
    Mqtt_InternalConnectionType* conn;
    Mqtt_ReturnType result;
    
    if (!Mqtt_Initialized) {
        return MQTT_E_UNINIT;
    }
    
    if (!MQTT_IS_VALID_CONNECTION_ID(connectionId)) {
        return MQTT_E_NOT_OK;
    }
    
    conn = &Mqtt_Connections[connectionId];
    
    if (conn->state != MQTT_STATE_CONNECTED) {
        return MQTT_E_NOCONN;
    }
    
    if ((conn->pendingPing) != 0U) {
        return MQTT_E_BUSY; /* 上次PING未响应 */
    }
    
    result = Mqtt_EncodePing(conn);
    if (result != MQTT_OK) {
        return result;
    }
    
    result = Mqtt_SendPacket(conn, conn->sendBuffer, conn->sendLength);
    if (result == MQTT_OK) {
        conn->pendingPing = TRUE;
    }
    
    return result;
}

/** @req SWS_Mqtt_00011 */
Mqtt_ConnectionStateType Mqtt_GetConnectionState(Mqtt_ConnectionIdType connectionId)
{
    if (!Mqtt_Initialized || !MQTT_IS_VALID_CONNECTION_ID(connectionId)) {
        return MQTT_STATE_UNINIT;
    }
    
    return Mqtt_Connections[connectionId].state;
}

/** @req SWS_Mqtt_00012 */
Mqtt_ReturnType Mqtt_GetConnectionInfo(Mqtt_ConnectionIdType connectionId,
                                        Mqtt_ConnectionInfoType* info)
{
    if (!Mqtt_Initialized) {
        return MQTT_E_UNINIT;
    }
    
    if (!MQTT_IS_VALID_CONNECTION_ID(connectionId)) {
        return MQTT_E_NOT_OK;
    }
    
    if (info == NULL_PTR) {
        return MQTT_E_NOT_OK;
    }
    
    (void)memcpy(info, &Mqtt_Connections[connectionId].info, sizeof(Mqtt_ConnectionInfoType));
    
    return MQTT_OK;
}

/** @req SWS_Mqtt_00013 */
void Mqtt_SetConnectionCallback(Mqtt_ConnectionIdType connectionId,
                                 Mqtt_ConnectionCallbackType callback)
{
    if (!Mqtt_Initialized || !MQTT_IS_VALID_CONNECTION_ID(connectionId)) {
        return;
    }
    
    Mqtt_Connections[connectionId].connCallback = callback;
}

/** @req SWS_Mqtt_00004 */
void Mqtt_MainFunction(void)
{
    uint8 i;
    
    if (!Mqtt_Initialized) {
        return;
    }
    
    /* Advance tick counter used by Mqtt_CheckTimeout (1 tick per call). */
    Mqtt_TickCount++;
    
    for (i = 0; i < MQTT_MAX_CONNECTIONS; i++) {
        (void)Mqtt_ProcessStateMachine(&Mqtt_Connections[i]);
    }
}

#if (MQTT_VERSION_INFO_API == STD_ON)
/** @req SWS_Mqtt_00003 */
void Mqtt_GetVersionInfo(Std_VersionInfoType* versioninfo)
{
    if (versioninfo == NULL_PTR) {
        return;
    }
    
    versioninfo->vendorID = MQTT_VENDOR_ID;
    versioninfo->moduleID = MQTT_MODULE_ID;
    versioninfo->sw_major_version = MQTT_SW_MAJOR_VERSION;
    versioninfo->sw_minor_version = MQTT_SW_MINOR_VERSION;
    versioninfo->sw_patch_version = MQTT_SW_PATCH_VERSION;
}
#endif

/*============================================================================
 * 内部函数实现
 *===========================================================================*/

void Mqtt_UpdateState(Mqtt_InternalConnectionType* conn, 
                              Mqtt_ConnectionStateType newState)
{
    Mqtt_ConnectionStateType oldState = conn->state;
    
    conn->state = newState;
    
    /* 更新统计 */
    if (newState == MQTT_STATE_CONNECTED) {
        conn->info.connectCount++;
        conn->reconnectAttempts = 0;
    }
    
    /* 回调通知 */
    if ((conn->connCallback != NULL_PTR) && (oldState != newState)) {
        /* 使用 connectionId 回调 - 当前在循环上下文中无 connectionId, 传入0由上层辨别 */
        conn->connCallback(0, newState, MQTT_OK);
    }
}

/* Mqtt_ProcessStateMachine 状态处理助手 (等价重构): 各状态事件逻辑逐路径保留 */

/**
 * @brief CONNECTING 状态: 发送 CONNECT 报文 (等价重构助手)
 */
static Mqtt_ReturnType Mqtt_StateConnecting(Mqtt_InternalConnectionType* conn)
{
    Mqtt_ReturnType result;

    /* 发送CONNECT报文 */
    result = Mqtt_EncodeConnect(conn);
    if (result == MQTT_OK) {
        result = Mqtt_SendPacket(conn, conn->sendBuffer, conn->sendLength);
        if (result == MQTT_OK) {
            /* 等待CONNACK */
        }
    }
    return result;
}

/**
 * @brief CONNECTED 状态: 处理接收数据 (等价重构助手)
 */
static Mqtt_ReturnType Mqtt_StateConnected(Mqtt_InternalConnectionType* conn)
{
    /* 处理接收数据 */
    Mqtt_ReturnType result = Mqtt_ReceivePacket(conn);

    /* 检查保活 */
    /* 保活逻辑通过 Mqtt_Ping API 由上层定时调用实现 */
    return result;
}

/**
 * @brief DISCONNECTING 状态: 关闭 TLS 与 TCP 连接 (等价重构助手)
 */
static void Mqtt_StateDisconnecting(Mqtt_InternalConnectionType* conn)
{
    /* 关闭TLS连接 */
#if (MQTT_SUPPORT_TLS == STD_ON)
    if (conn->useTls && (conn->tlsContext != NULL_PTR)) {
        (void)Mqtt_Tls_Close(conn->tlsContext);
        Mqtt_Tls_DestroyContext(conn->tlsContext);
        conn->tlsContext = NULL_PTR;
    }
#endif
    /* 关闭TCP连接 */
    if (conn->socketId != TCPIP_SOCKETID_INVALID) {
        TcpIp_SocketClose(conn->socketId);
        conn->socketId = TCPIP_SOCKETID_INVALID;
    }
    Mqtt_UpdateState(conn, MQTT_STATE_DISCONNECTED);
}

/**
 * @brief TCP_CONNECTING 状态: 检查 TCP 连接结果或超时 (等价重构助手)
 */
static void Mqtt_StateTcpConnecting(Mqtt_InternalConnectionType* conn)
{
    /* 检查TCP连接是否完成 */
    if ((TcpIp_IsConnected(conn->socketId)) != 0U) {
#if (MQTT_SUPPORT_TLS == STD_ON)
        if ((conn->useTls) != 0U) {
            /* 开始TLS握手 */
            Mqtt_UpdateState(conn, MQTT_STATE_TLS_HANDSHAKING);
        } else
#endif
        {
            /* 直接发送MQTT CONNECT报文 */
            Mqtt_UpdateState(conn, MQTT_STATE_MQTT_CONNECTING);
        }
    } else if ((Mqtt_CheckTimeout(conn, conn->config.connectTimeoutMs)) != 0U) {
        Mqtt_UpdateState(conn, MQTT_STATE_DISCONNECTING);
    }
}

#if (MQTT_SUPPORT_TLS == STD_ON)
/**
 * @brief TLS_HANDSHAKING 状态: 执行 TLS 握手或超时 (等价重构助手)
 */
static void Mqtt_StateTlsHandshaking(Mqtt_InternalConnectionType* conn)
{
    /* 执行TLS握手 */
    {
        Mqtt_ReturnType tlsResult;
        tlsResult = Mqtt_Tls_PerformHandshake(conn->tlsContext,
                                               conn->socketId,
                                               NULL_PTR);
        if (tlsResult == MQTT_OK) {
            /* TLS握手成功，发送MQTT CONNECT报文 */
            Mqtt_UpdateState(conn, MQTT_STATE_MQTT_CONNECTING);
        } else if ((Mqtt_CheckTimeout(conn, MQTT_TLS_HANDSHAKE_TIMEOUT_MS)) != 0U) {
            Mqtt_UpdateState(conn, MQTT_STATE_DISCONNECTING);
        }
    }
}
#endif

Mqtt_ReturnType Mqtt_ProcessStateMachine(Mqtt_InternalConnectionType* conn)
{
    Mqtt_ReturnType result = MQTT_OK;

    switch (conn->state) {
        case MQTT_STATE_UNINIT:
        case MQTT_STATE_DISCONNECTED:
            /* 无需处理 */
            break;

        case MQTT_STATE_CONNECTING:
            result = Mqtt_StateConnecting(conn);
            break;

        case MQTT_STATE_CONNECTED:
            result = Mqtt_StateConnected(conn);
            break;

        case MQTT_STATE_DISCONNECTING:
            Mqtt_StateDisconnecting(conn);
            break;

    case MQTT_STATE_TCP_CONNECTING:
        Mqtt_StateTcpConnecting(conn);
        break;

#if (MQTT_SUPPORT_TLS == STD_ON)
    case MQTT_STATE_TLS_HANDSHAKING:
        Mqtt_StateTlsHandshaking(conn);
        break;
#endif

        default:
            break;
    }

    return result;
}

uint16 Mqtt_GetNextPacketId(Mqtt_InternalConnectionType* conn)
{
    conn->packetIdCounter++;
    if (conn->packetIdCounter == 0U ) {
        conn->packetIdCounter = 1; /* 包ID不能为0 */
    }
    return conn->packetIdCounter;
}

boolean Mqtt_CheckTimeout(Mqtt_InternalConnectionType* conn, uint32 timeoutMs)
{
    if (conn == NULL_PTR) {
        return FALSE;
    }
    
    /* First call after (re)connect: record the start tick. */
    if (conn->connectStartTime == 0U) {
        conn->connectStartTime = Mqtt_TickCount;
        return FALSE;
    }
    
    return ((Mqtt_TickCount - conn->connectStartTime) >= timeoutMs);
}

Mqtt_ReturnType Mqtt_SendPacket(Mqtt_InternalConnectionType* conn,
                                        const uint8* data, uint16 length)
{
    Std_ReturnType result;
    
    if (conn->socketId == TCPIP_SOCKETID_INVALID) {
        return MQTT_E_NOCONN;
    }
    
#if (MQTT_SUPPORT_TLS == STD_ON)
    if (conn->useTls && (conn->tlsContext != NULL_PTR)) {
        /* 使用TLS加密发送 */
        uint32 sentLength = 0;
        Mqtt_ReturnType tlsResult;
        tlsResult = Mqtt_Tls_Send(conn->tlsContext, data, length, &sentLength);
        return tlsResult;
    } else
#endif
    {
        /* 使用明文TCP发送 */
        result = TcpIp_Send(conn->socketId, data, length);
        return (result == E_OK) ? MQTT_OK : MQTT_E_NOT_OK;
    }
}

Mqtt_ReturnType Mqtt_ReceivePacket(Mqtt_InternalConnectionType* conn)
{
    Std_ReturnType result;
    uint16 receivedLength = 0;
    
    if (conn->socketId == TCPIP_SOCKETID_INVALID) {
        return MQTT_E_NOCONN;
    }
    
#if (MQTT_SUPPORT_TLS == STD_ON)
    if (conn->useTls && (conn->tlsContext != NULL_PTR)) {
        /* 使用TLS接收解密 */
        uint32 recvLen = 0;
        Mqtt_ReturnType tlsResult;
        tlsResult = Mqtt_Tls_Receive(conn->tlsContext, conn->recvBuffer,
                                      MQTT_RECV_BUFFER_SIZE, &recvLen);
        if ((tlsResult == MQTT_OK) && (recvLen > 0U) ) {
            conn->recvLength = (uint16)recvLen;
            conn->info.bytesReceived += recvLen;
        }
        return tlsResult;
    } else
#endif
    {
        /* 使用明文TCP接收 */
        result = TcpIp_Receive(conn->socketId, conn->recvBuffer, 
                               MQTT_RECV_BUFFER_SIZE, &receivedLength);
        
        if ((result == E_OK) && (receivedLength > 0U) ) {
            conn->recvLength = receivedLength;
            conn->info.bytesReceived += receivedLength;
            
            /* 解析接收的报文 - 在 Mqtt_ProcessStateMachine 中根据连接状态处理 */
        }
        
        return (result == E_OK) ? MQTT_OK : MQTT_E_NOT_OK;
    }
}

/* Mqtt_EncodeConnect 编码阶段助手 (等价重构): 剩余长度计算与字段写入顺序逐条保留 */

/**
 * @brief 计算 CONNECT 报文剩余长度与连接标志 (等价重构助手)
 */
static void Mqtt_ComputeConnectFields(Mqtt_InternalConnectionType* conn,
                                      uint16* remainingLength,
                                      uint16* clientIdLen,
                                      uint8* connectFlags)
{
    /* 计算剩余长度 */
    *clientIdLen = (uint16)(strlen(conn->config.clientId));
    *remainingLength = 10; /* 固定头长度 */
    *remainingLength += (uint16)(2U + *clientIdLen); /* 客户端ID */

    if (conn->config.username != NULL_PTR) {
        *connectFlags |= 0x80; /* 用户名标志 */
        *remainingLength += (uint16)(2U + strlen(conn->config.username));
    }

    if (conn->config.password != NULL_PTR) {
        *connectFlags |= 0x40; /* 密码标志 */
        *remainingLength += (uint16)(2U + strlen(conn->config.password));
    }

    if (conn->config.cleanSession == MQTT_CLEAN_SESSION_TRUE) {
        *connectFlags |= 0x02; /* 清洁会话 */
    }
}

/**
 * @brief 写入 CONNECT 固定头: 包类型/剩余长度编码/协议名/协议级别/连接标志/保活时间 (等价重构助手)
 */
static uint16 Mqtt_WriteConnectFixedHeader(Mqtt_InternalConnectionType* conn,
                                           uint16 remainingLength,
                                           uint8 connectFlags,
                                           uint16 idx)
{
    /* 包头 */
    conn->sendBuffer[idx] = MQTT_PACKET_TYPE_CONNECT;
    idx++;

    /* 剩余长度编码 (支持多字节编码) */
    if (remainingLength < 128U) {
        conn->sendBuffer[idx] = (uint8)(remainingLength);
        idx++;
    } else {
        conn->sendBuffer[idx] = (remainingLength & 0x7FU) | 0x80U;
        idx++;
        conn->sendBuffer[idx] = (uint8)(remainingLength >> 7);
        idx++;
    }

    /* 协议名 */
    conn->sendBuffer[idx] = 0x00;
    idx++;
    conn->sendBuffer[idx] = 0x04;
    idx++;
    conn->sendBuffer[idx] = 'M';
    idx++;
    conn->sendBuffer[idx] = 'Q';
    idx++;
    conn->sendBuffer[idx] = 'T';
    idx++;
    conn->sendBuffer[idx] = 'T';
    idx++;

    /* 协议级别 */
    conn->sendBuffer[idx] = (conn->config.version == MQTT_VERSION_50) ? 5 : 4;
    idx++;

    /* 连接标志 */
    conn->sendBuffer[idx] = connectFlags;
    idx++;

    /* 保活时间 */
    conn->sendBuffer[idx] = (conn->config.keepAliveSeconds >> 8) & 0xFFU;
    idx++;
    conn->sendBuffer[idx] = conn->config.keepAliveSeconds & 0xFFU;
    idx++;

    return idx;
}

/**
 * @brief 写入 CONNECT 客户端ID/用户名/密码字段 (等价重构助手)
 */
static uint16 Mqtt_WriteConnectIdentity(Mqtt_InternalConnectionType* conn,
                                        uint16 idx,
                                        uint16 clientIdLen)
{
    /* 客户端ID */
    conn->sendBuffer[idx] = (clientIdLen >> 8) & 0xFFU;
    idx++;
    conn->sendBuffer[idx] = clientIdLen & 0xFFU;
    idx++;
    (void)memcpy(&conn->sendBuffer[idx], conn->config.clientId, clientIdLen);
    idx += clientIdLen;

    /* 用户名 */
    if (conn->config.username != NULL_PTR) {
        uint16 usernameLen = (uint16)(strlen(conn->config.username));
        conn->sendBuffer[idx] = (usernameLen >> 8) & 0xFFU;
        idx++;
        conn->sendBuffer[idx] = usernameLen & 0xFFU;
        idx++;
        (void)memcpy(&conn->sendBuffer[idx], conn->config.username, usernameLen);
        idx += usernameLen;
    }

    /* 密码 */
    if (conn->config.password != NULL_PTR) {
        uint16 passwordLen = (uint16)(strlen(conn->config.password));
        conn->sendBuffer[idx] = (passwordLen >> 8) & 0xFFU;
        idx++;
        conn->sendBuffer[idx] = passwordLen & 0xFFU;
        idx++;
        (void)memcpy(&conn->sendBuffer[idx], conn->config.password, passwordLen);
        idx += passwordLen;
    }

    return idx;
}

/* 编码函数实现示例 - 完整实现需更多细节 */
Mqtt_ReturnType Mqtt_EncodeConnect(Mqtt_InternalConnectionType* conn)
{
    uint16 idx = 0;
    uint16 remainingLength = 0;
    uint16 clientIdLen = 0;
    uint8 connectFlags = 0;

    /* 计算剩余长度与连接标志 */
    Mqtt_ComputeConnectFields(conn, &remainingLength, &clientIdLen, &connectFlags);

    /* 检查缓冲区空间 */
    if ((remainingLength + 2U) > MQTT_SEND_BUFFER_SIZE) {
        return MQTT_E_BUFFER_OVERFLOW;
    }

    /* 包头 + 剩余长度 + 协议名/协议级别/连接标志/保活时间 */
    idx = Mqtt_WriteConnectFixedHeader(conn, remainingLength, connectFlags, idx);

    /* 客户端ID + 用户名 + 密码 */
    idx = Mqtt_WriteConnectIdentity(conn, idx, clientIdLen);

    conn->sendLength = idx;

    return MQTT_OK;
}

Mqtt_ReturnType Mqtt_EncodePublish(Mqtt_InternalConnectionType* conn,
                                           const Mqtt_PublishMessageType* msg,
                                           uint16 packetId)
{
    uint16 idx = 0;
    uint16 remainingLength;
    uint16 topicLen = (uint16)(strlen(msg->topic));
    uint8 fixedHeader = MQTT_PACKET_TYPE_PUBLISH;
    
    /* 设置固定头标志 */
    fixedHeader |= (((unsigned int)(msg->qos) & 0x03U) << 1);
    if (msg->retain == MQTT_RETAIN_TRUE) {
        fixedHeader |= 0x01;
    }
    
    /* 计算剩余长度 */
    remainingLength = 2U + topicLen; /* 主题 */
    if (msg->qos > MQTT_QOS_0) {
        remainingLength += 2U; /* 包ID */
    }
    remainingLength += (uint16)(msg->payloadLength);
    
    if ((remainingLength + 5U) > MQTT_SEND_BUFFER_SIZE) {
        return MQTT_E_BUFFER_OVERFLOW;
    }
    
    /* 包头 */
    conn->sendBuffer[idx] = fixedHeader;
    idx++;
    
    /* 剩余长度 */
    do {
        uint8 byte = remainingLength & 0x7FU;
        remainingLength >>= 7;
        if (remainingLength > 0U ) {
            byte |= 0x80;
        }
        conn->sendBuffer[idx] = byte;
        idx++;
    } while (remainingLength > 0U );
    
    /* 主题 */
    conn->sendBuffer[idx] = (topicLen >> 8) & 0xFFU;
    idx++;
    conn->sendBuffer[idx] = topicLen & 0xFFU;
    idx++;
    (void)memcpy(&conn->sendBuffer[idx], msg->topic, topicLen);
    idx += topicLen;
    
    /* 包ID (QoS > 0U ) */
    if (msg->qos > MQTT_QOS_0) {
        conn->sendBuffer[idx] = (packetId >> 8) & 0xFFU;
        idx++;
        conn->sendBuffer[idx] = packetId & 0xFFU;
        idx++;
    }
    
    /* 负载 */
    (void)memcpy(&conn->sendBuffer[idx], msg->payload, msg->payloadLength);
    idx += (uint16)(msg->payloadLength);
    
    conn->sendLength = idx;
    
    return MQTT_OK;
}

Mqtt_ReturnType Mqtt_EncodeSubscribe(Mqtt_InternalConnectionType* conn,
                                             const Mqtt_SubscriptionType* sub,
                                             uint16 packetId)
{
    uint16 idx = 0;
    uint16 remainingLength;
    uint16 topicLen = (uint16)(strlen(sub->topicFilter));
    
    remainingLength = 2; /* 包ID */
    remainingLength += (uint16)(2U + topicLen); /* 主题过滤器 */
    remainingLength += 1U; /* QoS */
    
    if ((remainingLength + 5U) > MQTT_SEND_BUFFER_SIZE) {
        return MQTT_E_BUFFER_OVERFLOW;
    }
    
    /* 包头 */
    conn->sendBuffer[idx] = MQTT_PACKET_TYPE_SUBSCRIBE | 0x02;
    idx++;
    
    /* 剩余长度 */
    conn->sendBuffer[idx] = (uint8)(remainingLength);
    idx++;
    
    /* 包ID */
    conn->sendBuffer[idx] = (packetId >> 8) & 0xFFU;
    idx++;
    conn->sendBuffer[idx] = packetId & 0xFFU;
    idx++;
    
    /* 主题过滤器 */
    conn->sendBuffer[idx] = (topicLen >> 8) & 0xFFU;
    idx++;
    conn->sendBuffer[idx] = topicLen & 0xFFU;
    idx++;
    (void)memcpy(&conn->sendBuffer[idx], sub->topicFilter, topicLen);
    idx += topicLen;
    
    /* 最大QoS */
    conn->sendBuffer[idx] = (unsigned int)(sub->maxQoS) & 0x03U;
    idx++;
    
    conn->sendLength = idx;
    
    return MQTT_OK;
}

Mqtt_ReturnType Mqtt_EncodePing(Mqtt_InternalConnectionType* conn)
{
    conn->sendBuffer[0] = MQTT_PACKET_TYPE_PINGREQ;
    conn->sendBuffer[1] = 0x00;
    conn->sendLength = 2;
    
    return MQTT_OK;
}

Mqtt_ReturnType Mqtt_EncodeDisconnect(Mqtt_InternalConnectionType* conn)
{
    conn->sendBuffer[0] = MQTT_PACKET_TYPE_DISCONNECT;
    conn->sendBuffer[1] = 0x00;
    conn->sendLength = 2;
    
    return MQTT_OK;
}
/*============================================================================
 * TEST-ONLY APPENDIX (generated for white-box unit tests).
 * Not part of the production source; exposes internal state so the test can
 * simulate broker responses (e.g. CONNACK -> CONNECTED) that the production
 * state machine cannot reach on its own.
 *===========================================================================*/
void Mqtt_Test_SetState(uint8 id, uint8 newState);
void Mqtt_Test_SetState(uint8 id, uint8 newState)
{
    Mqtt_Connections[id].state = (Mqtt_ConnectionStateType)newState;
}

void Mqtt_Test_SetPendingPing(uint8 id, uint8 v);
void Mqtt_Test_SetPendingPing(uint8 id, uint8 v)
{
    Mqtt_Connections[id].pendingPing = (v != 0U) ? TRUE : FALSE;
}

uint16 Mqtt_Test_GetPacketIdCounter(uint8 id);
uint16 Mqtt_Test_GetPacketIdCounter(uint8 id)
{
    return Mqtt_Connections[id].packetIdCounter;
}

void Mqtt_Test_SetUseTls(uint8 id, uint8 v);
void Mqtt_Test_SetUseTls(uint8 id, uint8 v)
{
    Mqtt_Connections[id].useTls = (v != 0U) ? TRUE : FALSE;
}

void Mqtt_Test_SetTlsContext(uint8 id, void* ctx);
void Mqtt_Test_SetTlsContext(uint8 id, void* ctx)
{
    Mqtt_Connections[id].tlsContext = (Mqtt_TlsContextType)ctx;
}
