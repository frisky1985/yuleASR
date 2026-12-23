/**
 * @file CanIf_BenchCfg.h
 * @brief 性能基准专用的 CanIf 配置包装（唯一来源仍是生产 CanIf_Cfg.h）
 *
 * 为什么需要它：
 *   CanIf.c 用编译期宏 `CANIF_NUM_RX_PDUS` 约束接收侧静态表与 Hoh 查找桶。
 *   生产值 4U 无法体现 "接收表变大后派发耗时的变化"，基准需要 64U。
 *
 * 与旧 shadow 头的区别（本次收口的关键）：
 *   旧做法是在 tests/performance/CanIf_Cfg.h 里**复制**一份生产配置头并改宏，
 *   于是类型、extern 声明、PDU ID 宏都会随生产头演进而漂移（曾出现旧表 extern
 *   与 RX_LPDU 4..7 残留）。现在改为包装：
 *     1) 直接包含生产头（类型/宏/声明零复制）；
 *     2) 只对 `CANIF_NUM_RX_PDUS` 做 undef + 重定义。
 *   因此除该基准维度外，不可能再与生产配置分叉。
 *
 * 使用方式：comstack_benchmark 的所有 TU 以 `-include` 强制先包含本文件，
 * 生产 CanIf_Cfg.h 的 include guard 已置位，后续包含自动跳过。
 */

#ifndef CANIF_BENCH_CFG_H
#define CANIF_BENCH_CFG_H

/* 生产配置：类型与全部宏的唯一来源 */
#include "CanIf_Cfg.h"

/* 基准维度：接收表规模 4 -> 64（仅此一处与生产配置不同） */
#undef CANIF_NUM_RX_PDUS
#define CANIF_NUM_RX_PDUS    (64U)

#endif /* CANIF_BENCH_CFG_H */
