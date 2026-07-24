/**
 * softap_server.h - SoftAP + HTTP 配网服务器
 *
 * 掌机开启 SoftAP 热点 (SSID: miaomiao, 无密码)，手机连接后
 * 访问 http://192.168.4.1 打开配网页面，提交 Wi-Fi 凭证。
 *
 * 配网成功后会保存凭据到 NVS，下次开机自动连接。
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** 配网状态 */
typedef enum {
    PROV_WAITING = 0,   // 等待配网
    PROV_CONNECTING,    // 正在连接
    PROV_SUCCESS,       // 配网成功
    PROV_FAILED         // 配网失败
} prov_state_t;

/**
 * 初始化 SoftAP 模式
 * SSID: miaomiao, 无密码 (开放网络)
 */
void softap_init(void);

/**
 * 启动 HTTP 服务器（端口 80）
 */
void start_webserver(void);

/**
 * 停止 HTTP 服务器 + 关闭 SoftAP
 */
void softap_stop(void);

/**
 * 每帧调用（非阻塞），处理 Wi-Fi 连接状态
 */
void softap_update(void);

/**
 * 获取配网状态
 */
prov_state_t softap_get_state(void);

/**
 * 获取目标 Wi-Fi SSID（配网对象）
 */
const char *softap_get_ssid(void);

/**
 * 获取本机 IP（连上路由后的 IP）
 */
const char *softap_get_ip(void);

/**
 * 获取热点名称（当前为 "miaomiao"）
 */
const char *softap_get_ap_ssid(void);

/**
 * 重置配网状态
 */
void softap_reset(void);

#ifdef __cplusplus
}
#endif
