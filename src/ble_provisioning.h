/**
 * ble_provisioning.h - BLE 辅助配网模块
 *
 * 通过 BLE GATT Server 接收手机端发送的 Wi-Fi 凭证并自动连接。
 * 配网服务 UUID: 0000FFFF-0000-1000-8000-00805F9B34FB
 *   - SSID     (FFF1, Write)   接收 Wi-Fi 名称
 *   - Password (FFF2, Write)   接收 Wi-Fi 密码
 *   - Status   (FFF3, Notify)  回传连接状态
 *
 * 状态码:
 *   0x01 - 正在连接
 *   0x02 - 连接成功
 *   0x03 - 密码错误
 *   0x04 - 找不到网络
 *   0x05 - 连接超时
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** 配网状态 */
typedef enum {
    PROV_IDLE = 0,
    PROV_CONNECTING,
    PROV_SUCCESS,
    PROV_FAILED_WRONG_PASSWORD,
    PROV_FAILED_NETWORK_NOT_FOUND,
    PROV_FAILED_TIMEOUT
} prov_state_t;

/**
 * 初始化 BLE GATT Server，开始广播
 * 必须在 WiFi 初始化之前调用
 */
void ble_provisioning_init(void);

/**
 * 每帧调用（非阻塞），处理待配网请求和 Wi-Fi 连接状态
 */
void ble_provisioning_update(void);

/**
 * 获取当前配网状态
 */
prov_state_t ble_provisioning_get_state(void);

/**
 * 获取已连接的 SSID（仅 PROV_SUCCESS 时有效）
 */
const char *ble_provisioning_get_ssid(void);

/**
 * 获取本机 IP 地址（仅 PROV_SUCCESS 时有效）
 */
const char *ble_provisioning_get_ip(void);

/**
 * 重置配网状态（断开 Wi-Fi，重新进入 IDLE）
 */
void ble_provisioning_reset(void);

#ifdef __cplusplus
}
#endif
