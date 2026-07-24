/**
 * pages/page_wifi.h - Wi-Fi 配网/状态页面
 */
#pragma once
#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

void page_wifi_create(lv_obj_t *root);
void page_wifi_on_show(void);
void page_wifi_on_hide(void);
void page_wifi_update(void);

/**
 * 更新 Wi-Fi 已连接信息（SSID + IP + 信号强度）
 * 由 main.cpp 或 wifi_manager 在连接成功/重连时调用
 */
void page_wifi_set_connected_info(const char *ssid, const char *ip, int rssi);

/**
 * Wi-Fi 断开时重置页面为待机状态（显示二维码）
 */
void page_wifi_reset_to_idle(void);

/**
 * 长按 A 键 3 秒触发重置确认对话框
 */
void page_wifi_trigger_reset(void);

/**
 * 重置对话框是否正在显示
 */
bool page_wifi_is_dialog_active(void);

/**
 * 处理对话框按键（当 dialog 激活时由 main.cpp 调用）
 */
bool page_wifi_handle_key(uint16_t key_code);

#ifdef __cplusplus
}
#endif
