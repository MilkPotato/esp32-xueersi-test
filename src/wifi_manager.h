/**
 * wifi_manager.h - Wi-Fi 凭据管理与自动连接
 *
 * 使用 Arduino Preferences (NVS) 保存 Wi-Fi 凭证，
 * 开机时自动尝试连接，失败则回退到配网模式。
 */
#pragma once

#include <Arduino.h>
#include <WiFi.h>

#ifdef __cplusplus
extern "C" {
#endif

/** 检查 NVS 中是否已保存凭据 */
bool wifi_manager_has_credentials(void);

/** 保存凭据到 NVS */
void wifi_manager_save_credentials(const char *ssid, const char *password);

/** 获取已保存的 SSID */
String wifi_manager_get_ssid(void);

/** 获取已保存的密码 */
String wifi_manager_get_password(void);

/**
 * 启动时自动连接:
 *   有凭据 → 尝试连接（阻塞，最多 timeout_ms）
 *   成功 → 返回 true，WiFi 已连接
 *   失败/无凭据 → 返回 false
 */
bool wifi_manager_auto_connect(unsigned long timeout_ms);

/** 擦除已保存的凭据 */
void wifi_manager_clear_credentials(void);

#ifdef __cplusplus
}
#endif
